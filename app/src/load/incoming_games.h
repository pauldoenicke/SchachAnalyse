// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>
#include <optional>

class GameLoader;

// What another app has handed over on Android with "Open with" or "Share", as Android describes it. Any app can send
// anything, so every part may be missing or wrong.
struct IncomingIntent
{
    QString action;
    QString address; // of a file
    // The part of the address that tells which app answers for it. From Android, so that nobody can read the address in
    // two ways.
    QString authority;
    QString text;
};

// Decides what to do with it and passes it to the GameLoader. The rest of the way is in android_intents.cpp and in
// packaging/android/src, and as thin as possible, because the tests do not reach it.
class IncomingGames : public QObject
{
    Q_OBJECT

public:
    // Reads the file elsewhere, because that may take any time, and calls finishReading() with the same number.
    using Reader = std::function<void(int number, const QString &address)>;

    IncomingGames(GameLoader *loader, Reader reader, QObject *parent = nullptr);

    void receive(const IncomingIntent &intent);
    // Exactly once for every file, also if nobody waits for it any more. Nothing instead of the content means that it
    // could not be read.
    void finishReading(int number, const QString &name, const std::optional<QByteArray> &content);

private:
    GameLoader *const loader_;
    const Reader read_;
    QSet<int> reading_; // Other apps still have to deliver these.
};
