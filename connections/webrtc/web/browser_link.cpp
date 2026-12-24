// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/web/browser_link.h"

#include "connections/webrtc/candidate_choice.h"
#include "connections/webrtc/session_description.h"

#include <emscripten/bind.h>

namespace {

constexpr double kLargestBacklog = 4 * 1024 * 1024;

// JavaScript only knows functions, so the link travels along as a number. No event comes after close(), which the
// destructor calls.
void handleLinkEvent(quintptr link, std::string event, emscripten::val data)
{
    reinterpret_cast<connections::BrowserLink *>(link)->handleEvent(event, data);
}

} // namespace

EMSCRIPTEN_BINDINGS(schachanalyse_browser_link)
{
    emscripten::function("schachanalyseLinkEvent", &handleLinkEvent);
}

namespace connections {

BrowserLink::BrowserLink(Side side, const WebRtcSettings &settings) : m_side(side)
{
    using emscripten::val;
    val options = val::object();
    options.set("isHost", side == Side::Host);
    options.set("stun", settings.stunHost.isEmpty()
                    ? std::string()
                    : QStringLiteral("stun:%1:%2").arg(settings.stunHost).arg(settings.stunPort).toStdString());
    options.set("gathering", double(settings.gathering.count()));
    options.set("channel", kDataChannelId);
    options.set("largestBacklog", kLargestBacklog);
    const val onEvent = val::module_property("schachanalyseLinkEvent")
                            .call<val>("bind", val::undefined(), reinterpret_cast<quintptr>(this));
    m_link = val::module_property("schachanalyseCreateLink")(options, onEvent);
}

BrowserLink::~BrowserLink()
{
    BrowserLink::close();
}

void BrowserLink::start()
{
    m_link.call<void>("start");
}

void BrowserLink::setRemote(const PeerDescription &remote)
{
    const Side other = m_side == Side::Host ? Side::Guest : Side::Host;
    m_link.call<void>("setRemote", writeSessionDescription(remote, other).toStdString());
}

void BrowserLink::send(const QByteArray &message)
{
    // The browser needs its own copy, because the memory of the app can move.
    const emscripten::val view(emscripten::typed_memory_view(
        std::size_t(message.size()), reinterpret_cast<const unsigned char *>(message.constData())));
    m_link.call<bool>("send", emscripten::val::global("Uint8Array").new_(view));
}

void BrowserLink::close()
{
    m_link.call<void>("close");
}

void BrowserLink::handleEvent(const std::string &event, const emscripten::val &data)
{
    if (event == "described") {
        describe(data.as<std::string>());
    } else if (event == "opened") {
        emit opened();
    } else if (event == "received") {
        QByteArray message(data["length"].as<int>(), Qt::Uninitialized);
        emscripten::val(emscripten::typed_memory_view(std::size_t(message.size()),
                                                      reinterpret_cast<unsigned char *>(message.data())))
            .call<void>("set", data);
        emit received(message);
    } else if (event == "closed") {
        emit closed();
    } else {
        emit failed(PairingProblem::NoNetwork);
    }
}

void BrowserLink::describe(const std::string &sessionDescription)
{
    PeerDescription own = readSessionDescription(QByteArray::fromStdString(sessionDescription));
    own.candidates = chooseCandidates(own.candidates, preferredAddresses());
    if (isValid(own)) {
        emit described(own);
    } else {
        close();
        emit failed(PairingProblem::NoNetwork);
    }
}

} // namespace connections
