// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/candidate_choice.h"
#include "connections/webrtc/session_description.h"
#include "tests/connections/example_data.h"

#include <QTest>

using namespace connections;
using Kind = Candidate::Kind;

namespace {

Candidate candidate(Kind kind, const char *address, quint16 port = 5000)
{
    return {kind, QHostAddress(QString::fromLatin1(address)), port};
}

} // namespace

class TestSessionDescription : public QObject
{
    Q_OBJECT

private slots:
    void descriptionStaysComplete()
    {
        PeerDescription peer = examplePeer();
        peer.candidates += {{Kind::Host, QUuid::createUuid(), 9}, candidate(Kind::Relayed, "198.51.100.1")};
        const QByteArray text = writeSessionDescription(peer, Side::Host);
        QCOMPARE(readSessionDescription(text), peer);
        QVERIFY(text.contains("\r\na=setup:actpass\r\n"));
        QVERIFY(writeSessionDescription(peer, Side::Guest).contains("\r\na=setup:active\r\n"));
        QVERIFY(text.contains("a=fingerprint:sha-256 00:11:22:33:"));
    }

    void uselessCandidatesAreLeftOut()
    {
        const PeerDescription peer = readSessionDescription(
            "v=0\r\n"
            "a=candidate:1 1 UDP 2122317823 192.168.0.2 5000 typ host\r\n"
            "a=candidate:1 1 udp 2122317823 192.168.0.2 5000 typ host generation 0 network-id 1\r\n"
            "a=candidate:1 2 UDP 2122317823 192.168.0.3 5000 typ host\r\n"
            "a=candidate:2 1 TCP 2105458943 192.168.0.2 9 typ host tcptype active\r\n"
            "a=candidate:3 1 UDP 2105458943 192.168.0.2\r\n"
            "a=candidate:4 1 UDP 2105458943 fe80::1%eth0 5000 typ host\r\n"
            "a=candidate:5 1 UDP 2105458943 printer.local 5000 typ host\r\n"
            "a=candidate:6 1 UDP 1677721855 203.0.113.7 6000 typ srflx raddr 192.168.0.2 rport 5000\r\n");
        QCOMPARE(peer.candidates, QList<Candidate>({candidate(Kind::Host, "192.168.0.2"),
                                                    candidate(Kind::Reflexive, "203.0.113.7", 6000)}));
        QVERIFY(peer.iceUser.isEmpty());
        QVERIFY(!isValid(peer));
    }

    // A device with many virtual networks only tells the addresses that matter.
    void fewAddressesAreChosen()
    {
        const QList<Candidate> all = {
            candidate(Kind::Reflexive, "203.0.113.7"), candidate(Kind::Host, "172.17.0.1"),
            candidate(Kind::Host, "172.18.0.1"),       candidate(Kind::Host, "2001:db8::aaaa"),
            candidate(Kind::Host, "2001:db8::bbbb"),   candidate(Kind::Host, "2001:db8::cccc"),
            candidate(Kind::Host, "192.168.0.2"),
        };
        const QList<Candidate> chosen = chooseCandidates(
            all, {QHostAddress(QStringLiteral("192.168.0.2")), QHostAddress(QStringLiteral("2001:db8::cccc"))});
        QCOMPARE(chosen, QList<Candidate>({
                             candidate(Kind::Host, "2001:db8::cccc"), candidate(Kind::Host, "192.168.0.2"),
                             candidate(Kind::Host, "172.17.0.1"), candidate(Kind::Reflexive, "203.0.113.7"),
                         }));
    }
};

QTEST_GUILESS_MAIN(TestSessionDescription)
#include "tst_session_description.moc"
