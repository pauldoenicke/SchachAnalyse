// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "archive_builder.h"
#include "engine/update/update_settings.h"
#include "tests/sources/test_server.h"

#include <QCryptographicHash>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <optional>

// Small program that behaves like the Stockfish of this version. The mode is one of tests/engine/test_engine.cpp.
inline QByteArray fakeStockfish(const QString &version, const QString &mode = {})
{
    return QStringLiteral("#!/bin/sh\nexec \"%1\" \"%2\" \"Stockfish %3\"\n").arg(QStringLiteral(TEST_ENGINE), mode, version).toUtf8();
}

// Local servers that answer like GitHub: one with the list of releases and the downloads, which it redirects to
// another one, as GitHub does.
class FakeGitHub
{
public:
    struct Asset {
        QByteArray archive;
        std::optional<QString> digest = {}; // instead of the right one
        qint64 size = -1; // instead of the right one
        QString name = QStringLiteral("stockfish-test.tar.gz");
    };

    FakeGitHub() = default;

    // Everything that a release contains, with the given program
    static QList<ArchiveEntry> contents(const QByteArray &program)
    {
        return {{"stockfish/", {}, '5'}, {"stockfish/Copying.txt", "GNU GENERAL PUBLIC LICENSE\n"}, {"stockfish/src/", {}, '5'},
                {"stockfish/src/main.cpp", "int main() {}\n"}, {"stockfish/stockfish-test", program}, {"stockfish/AUTHORS", QByteArray(3000, 'a')}};
    }

    void addRelease(const QString &tag, const Asset &asset, bool preview = false, bool draft = false)
    {
        archive = asset.archive;
        const QString digest = QStringLiteral("sha256:")
            + QString::fromLatin1(QCryptographicHash::hash(asset.archive, QCryptographicHash::Sha256).toHex());
        const QJsonObject file{{"name", asset.name}, {"size", asset.size < 0 ? asset.archive.size() : asset.size},
                               {"digest", asset.digest ? QJsonValue(*asset.digest) : QJsonValue(digest)},
                               // Never used
                               {"browser_download_url", "https://example.com/elsewhere"}};
        const QJsonObject other{{"name", "stockfish-other-system.zip"}, {"size", 5}, {"digest", digest}};
        releases.append(QJsonObject{{"tag_name", tag}, {"prerelease", preview}, {"draft", draft}, {"assets", QJsonArray{other, file}}});
    }
    // The usual case
    void addStockfish(const QString &version, const QString &mode = {})
    {
        addRelease(QStringLiteral("sf_") + version, {tarGz(contents(fakeStockfish(version, mode)))});
    }

    UpdateSettings settings() const
    {
        UpdateSettings settings;
        settings.api = site.url();
        settings.site = site.url();
        settings.storage = {storage.url()};
        settings.fileName = QStringLiteral("stockfish-test");
        settings.fileExtension = QStringLiteral(".tar.gz");
        settings.timeout = std::chrono::seconds(20);
        settings.trial.startTimeout = std::chrono::seconds(10);
        settings.trial.replyTimeout = std::chrono::seconds(10);
        return settings;
    }

    int downloads() const { return static_cast<int>(storage.requests.size()); }

    QJsonArray releases;
    QByteArray archive; // of the release that was added last
    // Replace the usual answers
    std::optional<TestResponse> listAnswer;
    std::optional<TestResponse> downloadAnswer;
    std::function<TestResponse(const TestRequest &)> storageAnswer;

    TestServer storage{[this](const TestRequest &request) { return storageAnswer ? storageAnswer(request) : part(request); }};
    TestServer site{[this](const TestRequest &request) -> TestResponse {
        if (request.path.startsWith(QStringLiteral("/repos/official-stockfish/Stockfish/releases")))
            return listAnswer.value_or(TestResponse{.body = QJsonDocument(releases).toJson()});
        if (downloadAnswer)
            return *downloadAnswer;
        return {.status = 302, .headers = {"Location: " + storage.url().toEncoded() + "/file?secret=1"}};
    }};

    // The archive, from the first byte that was asked for
    TestResponse part(const TestRequest &request) const
    {
        const QByteArray range = request.headers.value("range");
        if (range.isEmpty())
            return {.body = archive};
        const qint64 start = range.sliced(6).chopped(1).toLongLong();
        return {.status = 206, .body = archive.sliced(start),
                .headers = {"Content-Range: bytes " + QByteArray::number(start) + '-' + QByteArray::number(archive.size() - 1) + '/'
                            + QByteArray::number(archive.size())}};
    }
};
