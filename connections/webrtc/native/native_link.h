// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "connections/webrtc/native/certificate.h"
#include "connections/webrtc/native/inbox.h"
#include "connections/webrtc/web_rtc_settings.h"

#include <QTimer>

#include <memory>
#include <optional>

namespace rtc {
class DataChannel;
class PeerConnection;
} // namespace rtc

namespace connections {

// Link with libdatachannel.
//
// The library looks for a way for 40 seconds and then gives up, but players need minutes to pass on their texts. So
// this class starts attempt after attempt. All of them have the same certificate, password and port, that is why a
// description once sent stays valid, and why a lost connection can come back with it.
class NativeLink : public Link
{
    Q_OBJECT

public:
    NativeLink(Side side, const WebRtcSettings &settings);
    ~NativeLink() override;

    void start() override;
    void setRemote(const PeerDescription &remote) override;
    void send(const QByteArray &message) override;
    void close() override;
    void wakeUp() override;

private:
    void beginAttempt();
    // The library reports nothing about it any more. An open connection still sends what is waiting.
    void endAttempt();
    void connectToRemote();
    void retryLater();
    void handleEvents();
    void handle(Inbox::State state);
    void describe();
    bool isRightPeer() const;

    const Side m_side;
    const WebRtcSettings m_settings;
    const Certificate m_certificate;
    const std::string m_iceUser;
    const std::string m_icePassword;
    quint16 m_port = 0; // chosen by the first attempt
    std::optional<PeerDescription> m_remote;

    bool m_isDescribed = false; // since start()
    bool m_isOpen = false;
    bool m_isSearching = false; // The current attempt knows the remote side.
    QTimer m_gathering;
    QTimer m_handshake;
    QTimer m_retry;

    // The current attempt
    std::shared_ptr<rtc::PeerConnection> m_peer;
    std::shared_ptr<rtc::DataChannel> m_channel;
    std::shared_ptr<Inbox> m_inbox;
};

} // namespace connections
