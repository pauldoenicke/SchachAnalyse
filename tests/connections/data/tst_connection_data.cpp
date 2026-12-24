// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/connections/example_data.h"

#include <QRandomGenerator>
#include <QTest>

using namespace connections;

class TestConnectionData : public QObject
{
    Q_OBJECT

private slots:
    void bytesContainEverything()
    {
        QCOMPARE(std::get<Offer>(readOffer(writeOffer(exampleOffer()))), exampleOffer());
        QCOMPARE(std::get<Answer>(readAnswer(writeAnswer(exampleAnswer()))), exampleAnswer());

        Offer offer = exampleOffer();
        offer.peer.candidates = {{Candidate::Kind::Host, QUuid::createUuid(), 1},
                                 {Candidate::Kind::Relayed, QHostAddress(QStringLiteral("::1")), 65535}};
        QCOMPARE(std::get<Offer>(readOffer(writeOffer(offer))), offer);
    }

    void offerIdBelongsToOneOffer()
    {
        Offer other = exampleOffer();
        other.peer.candidates[0].port++;
        QCOMPARE(offerId(exampleOffer()), offerId(exampleOffer()));
        QVERIFY(offerId(other) != offerId(exampleOffer()));
    }

    void otherKindAndVersionAreRecognized()
    {
        QCOMPARE(std::get<DataProblem>(readOffer(writeAnswer(exampleAnswer()))), DataProblem::AnswerInsteadOfOffer);
        QCOMPARE(std::get<DataProblem>(readAnswer(writeOffer(exampleOffer()))), DataProblem::OfferInsteadOfAnswer);
        QByteArray newer = writeOffer(exampleOffer());
        newer[0] = 2;
        QCOMPARE(std::get<DataProblem>(readOffer(newer)), DataProblem::OtherVersion);
        QCOMPARE(std::get<DataProblem>(readAnswer(newer)), DataProblem::OtherVersion);
        // Even if everything behind the version is different
        QCOMPARE(std::get<DataProblem>(readOffer(newer.first(1))), DataProblem::OtherVersion);
    }

    void incompleteAndLongDataAreInvalid()
    {
        const QByteArray bytes = writeOffer(exampleOffer());
        for (qsizetype size = 2; size < bytes.size(); ++size)
            QCOMPARE(std::get<DataProblem>(readOffer(bytes.first(size))), DataProblem::Invalid);
        QCOMPARE(std::get<DataProblem>(readOffer(bytes + '\0')), DataProblem::Invalid);
    }

    void invalidDescriptions_data()
    {
        QTest::addColumn<PeerDescription>("peer");
        const auto add = [](const char *name, const std::function<void(PeerDescription &)> &change) {
            PeerDescription peer = examplePeer();
            change(peer);
            QTest::newRow(name) << peer;
        };
        const auto addAddress = [&add](const char *address) {
            add(address, [address](PeerDescription &peer) {
                peer.candidates[0].address = QHostAddress(QString::fromLatin1(address));
            });
        };
        add("user with line break", [](PeerDescription &peer) { peer.iceUser = "abc\r\na=x"; });
        add("short user", [](PeerDescription &peer) { peer.iceUser = "abc"; });
        add("long user", [](PeerDescription &peer) { peer.iceUser = QByteArray(33, 'a'); });
        add("password with space", [](PeerDescription &peer) { peer.icePassword[3] = ' '; });
        add("short password", [](PeerDescription &peer) { peer.icePassword.chop(3); });
        add("short fingerprint", [](PeerDescription &peer) { peer.fingerprint.chop(1); });
        add("no candidates", [](PeerDescription &peer) { peer.candidates.clear(); });
        add("many candidates", [](PeerDescription &peer) { peer.candidates.resize(9, Candidate(peer.candidates[0])); });
        add("no port", [](PeerDescription &peer) { peer.candidates[1].port = 0; });
        add("name of a router", [](PeerDescription &peer) {
            peer.candidates[2].address = QUuid::createUuid();
        });
        add("no name", [](PeerDescription &peer) { peer.candidates[0].address = QUuid(); });
        for (const char *address : {"", "0.0.0.0", "0.1.2.3", "255.255.255.255", "224.0.0.251", "::", "ff02::1",
                                    "::ffff:192.0.2.1", "fe80::1%1"})
            addAddress(address);
    }

    void invalidDescriptions()
    {
        QFETCH(PeerDescription, peer);
        QVERIFY(!isValid(peer));
    }

    // Whatever is read is valid, and there is only one way to write it.
    void randomDataAreHarmless()
    {
        QRandomGenerator random(20261224);
        const QByteArray original = writeOffer(exampleOffer());
        int valid = 0;
        for (int i = 0; i < 200'000; ++i) {
            QByteArray bytes = original;
            for (int changes = random.bounded(1, 4); changes > 0; --changes) {
                const qsizetype position = random.bounded(bytes.size());
                switch (random.bounded(3)) {
                case 0: bytes[position] = char(random.bounded(256)); break;
                case 1: bytes.remove(position, random.bounded(1, 20)); break;
                default: bytes.insert(position, random.bounded(1, 20), char(random.bounded(256)));
                }
                if (bytes.isEmpty())
                    break;
            }
            const std::variant<Offer, DataProblem> result = readOffer(bytes);
            if (const Offer *offer = std::get_if<Offer>(&result)) {
                ++valid;
                QVERIFY(isValid(offer->peer));
                QCOMPARE(writeOffer(*offer), bytes);
            }
            readAnswer(bytes);
        }
        QVERIFY(valid > 0);
    }
};

QTEST_GUILESS_MAIN(TestConnectionData)
#include "tst_connection_data.moc"
