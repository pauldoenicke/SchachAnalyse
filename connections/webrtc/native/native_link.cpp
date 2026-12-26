// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/native/native_link.h"

#include "connections/webrtc/candidate_choice.h"
#include "connections/webrtc/session_description.h"

#include <QCoreApplication>
#include <QPointer>
#include <QRandomGenerator>

#include <rtc/rtc.hpp>

#include <mutex>
#include <utility>

namespace connections {

namespace {

using namespace std::chrono_literals;

// The port of the attempt before becomes free a moment after its end.
constexpr auto kRetryDelay = 250ms;
// How long a closed connection may take to send the rest.
constexpr auto kFarewell = 2s;
// The largest message of a room several times over
constexpr std::size_t kLargestBacklog = 4 * 1024 * 1024;

void prepareLibrary()
{
    static std::once_flag once;
    std::call_once(once, [] {
        // Otherwise it would start one thread for every core.
        rtc::SetThreadPoolSize(2);
        // By default, SCTP gives up after 13 seconds without an answer. This way it is the 30 seconds of ICE that
        // decide. After an interruption, it goes on within five seconds.
        rtc::SctpSettings settings;
        settings.maxRetransmitAttempts = 10;
        settings.maxRetransmitTimeout = 5s;
        rtc::SetSctpSettings(settings);
    });
}

// Characters of RFC 8839. 24 of them have 144 bits.
std::string randomIceText(int size)
{
    QByteArray bytes(size / 4 * 3, Qt::Uninitialized);
    QRandomGenerator::system()->generate(bytes.begin(), bytes.end());
    return bytes.toBase64().toStdString();
}

} // namespace

NativeLink::NativeLink(Side side, const WebRtcSettings &settings)
    : m_side(side), m_settings(settings), m_certificate(createCertificate()), m_iceUser(randomIceText(4)),
      m_icePassword(randomIceText(24))
{
    prepareLibrary();
    m_gathering.setSingleShot(true);
    connect(&m_gathering, &QTimer::timeout, this, &NativeLink::describe);
    m_handshake.setSingleShot(true);
    connect(&m_handshake, &QTimer::timeout, this, [this] {
        endAttempt();
        retryLater();
    });
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &NativeLink::beginAttempt);
}

NativeLink::~NativeLink()
{
    endAttempt();
}

void NativeLink::start()
{
    close();
    m_isDescribed = false;
    m_gathering.start(m_settings.gathering);
    beginAttempt();
}

void NativeLink::close()
{
    m_gathering.stop();
    m_retry.stop();
    endAttempt();
}

void NativeLink::wakeUp()
{
    if (m_isOpen || (!m_peer && !m_retry.isActive()))
        return;
    if (!m_isDescribed) {
        // The time for gathering may be over already, but it was spent asleep. So the whole beginning counts again.
        start();
        return;
    }
    endAttempt();
    retryLater();
}

void NativeLink::setRemote(const PeerDescription &remote)
{
    if (m_remote == remote)
        return;
    m_remote = remote;
    if (!m_peer || m_isOpen)
        return; // The next attempt uses it.
    if (!m_isSearching && m_side == Side::Host) {
        connectToRemote();
    } else {
        endAttempt();
        retryLater();
    }
}

void NativeLink::beginAttempt()
{
    if (m_side == Side::Guest && !m_remote)
        return;
    endAttempt();
    m_inbox = std::make_shared<Inbox>(this, [this] { handleEvents(); });
    m_isSearching = false;

    rtc::Configuration configuration;
    if (!m_settings.stunHost.isEmpty())
        configuration.iceServers.emplace_back(m_settings.stunHost.toStdString(), m_settings.stunPort);
    if (!m_settings.onlyAddress.isEmpty())
        configuration.bindAddress = m_settings.onlyAddress.toStdString();
    if (m_port != 0)
        configuration.portRangeBegin = configuration.portRangeEnd = m_port;
    configuration.certificatePemFile = m_certificate.certificate;
    configuration.keyPemFile = m_certificate.key;
    configuration.disableAutoNegotiation = true;
    configuration.maxMessageSize = kLargestLinkMessage;

    try {
        m_peer = std::make_shared<rtc::PeerConnection>(configuration);
        m_peer->onGatheringStateChange([inbox = m_inbox](rtc::PeerConnection::GatheringState state) {
            if (state == rtc::PeerConnection::GatheringState::Complete)
                inbox->add(Inbox::State::Gathered);
        });
        m_peer->onStateChange([inbox = m_inbox](rtc::PeerConnection::State state) {
            using State = rtc::PeerConnection::State;
            if (state == State::Disconnected || state == State::Failed || state == State::Closed)
                inbox->add(Inbox::State::Closed);
        });
        m_peer->onIceStateChange([inbox = m_inbox](rtc::PeerConnection::IceState state) {
            if (state == rtc::PeerConnection::IceState::Connected)
                inbox->add(Inbox::State::Found);
        });
        // Both sides only use the one that they have agreed on.
        m_peer->onDataChannel([inbox = m_inbox](const std::shared_ptr<rtc::DataChannel> &) {
            inbox->add(Inbox::State::Closed);
        });

        if (m_side == Side::Guest)
            connectToRemote();
        rtc::DataChannelInit init;
        init.negotiated = true;
        init.id = kDataChannelId;
        m_channel = m_peer->createDataChannel("room", init);
        m_channel->onOpen([inbox = m_inbox] { inbox->add(Inbox::State::Opened); });
        m_channel->onClosed([inbox = m_inbox] { inbox->add(Inbox::State::Closed); });
        m_channel->onMessage([inbox = m_inbox](rtc::message_variant message) {
            if (const rtc::binary *bytes = std::get_if<rtc::binary>(&message))
                inbox->add(QByteArray(reinterpret_cast<const char *>(bytes->data()), qsizetype(bytes->size())));
            else
                inbox->add(Inbox::State::Closed); // We never send text.
        });
        m_peer->setLocalDescription(m_side == Side::Host ? rtc::Description::Type::Offer
                                                         : rtc::Description::Type::Answer,
                                    {m_iceUser, m_icePassword});
        if (m_side == Side::Host && m_remote)
            connectToRemote();
    } catch (const std::exception &) {
        // Usually because the port is still in use
        endAttempt();
        retryLater();
    }
}

void NativeLink::connectToRemote()
{
    m_isSearching = true;
    try {
        m_peer->setRemoteDescription(
            {writeSessionDescription(*m_remote, m_side == Side::Host ? Side::Guest : Side::Host).toStdString(),
             m_side == Side::Host ? rtc::Description::Type::Answer : rtc::Description::Type::Offer});
    } catch (const std::exception &) {
        m_inbox->add(Inbox::State::Closed);
    }
}

void NativeLink::endAttempt()
{
    m_handshake.stop();
    if (m_inbox)
        m_inbox->close();
    m_inbox.reset();
    m_channel.reset();
    if (!m_peer)
        return;
    const std::shared_ptr<rtc::PeerConnection> peer = std::exchange(m_peer, nullptr);
    if (std::exchange(m_isOpen, false) && qApp) {
        peer->close();
        QTimer::singleShot(kFarewell, qApp, [peer] { });
    }
}

void NativeLink::retryLater()
{
    m_retry.start(kRetryDelay);
}

void NativeLink::handleEvents()
{
    // Whoever receives a signal may close or start this link, or delete it.
    const std::shared_ptr<Inbox> inbox = m_inbox;
    const QPointer<NativeLink> self(this);
    if (!inbox)
        return; // The attempt has just ended.
    for (const Inbox::Event &event : inbox->take()) {
        if (const Inbox::State *state = std::get_if<Inbox::State>(&event))
            handle(*state);
        else if (m_isOpen)
            emit received(std::get<QByteArray>(event));
        if (!self || m_inbox != inbox)
            return;
    }
}

void NativeLink::handle(Inbox::State state)
{
    switch (state) {
    case Inbox::State::Gathered:
        describe();
        break;
    case Inbox::State::Found:
        m_handshake.start(m_settings.handshake);
        break;
    case Inbox::State::Opened:
        m_handshake.stop();
        if (!isRightPeer()) {
            endAttempt();
            retryLater();
            break;
        }
        m_isOpen = true;
        emit opened();
        break;
    case Inbox::State::Closed: {
        const bool wasOpen = m_isOpen;
        endAttempt();
        if (wasOpen)
            emit closed();
        else
            retryLater();
        break;
    }
    }
}

void NativeLink::describe()
{
    if (m_isDescribed)
        return;
    if (!m_peer && m_port != 0) {
        // Another program has taken the port in the meantime.
        m_port = 0;
        m_gathering.start(m_settings.gathering);
        beginAttempt();
        return;
    }
    PeerDescription own;
    if (m_peer && m_peer->localDescription())
        own = readSessionDescription(QByteArray::fromStdString(*m_peer->localDescription()));
    for (const Candidate &candidate : std::as_const(own.candidates)) {
        if (candidate.kind == Candidate::Kind::Host)
            m_port = candidate.port;
    }
    own.candidates = chooseCandidates(own.candidates, preferredAddresses());
    if (!isValid(own)) {
        close();
        emit failed(PairingProblem::NoNetwork);
        return;
    }
    m_isDescribed = true;
    m_gathering.stop();
    emit described(own);
}

// libdatachannel refuses a wrong certificate itself. But with Mbed TLS, it lets a guest in that shows none at all.
bool NativeLink::isRightPeer() const
{
    const rtc::CertificateFingerprint fingerprint = m_peer->remoteFingerprint();
    return fingerprint.algorithm == rtc::CertificateFingerprint::Algorithm::Sha256 && m_remote
        && QByteArray::fromHex(QByteArray::fromStdString(fingerprint.value)) == m_remote->fingerprint;
}

void NativeLink::send(const QByteArray &message)
{
    if (!m_isOpen)
        return;
    try {
        if (m_channel->bufferedAmount() + std::size_t(message.size()) <= kLargestBacklog) {
            m_channel->send(reinterpret_cast<const rtc::byte *>(message.constData()), std::size_t(message.size()));
            return;
        }
    } catch (const std::exception &) {
        // It has just been closed.
    }
    m_inbox->add(Inbox::State::Closed);
}

} // namespace connections
