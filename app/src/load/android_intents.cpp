// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/android_intents.h"

#include "core/notation/pgn_reader.h"
#include "load/game_loader.h"
#include "load/incoming_games.h"

#include <QCoreApplication>
#include <QJniArray>
#include <QJniEnvironment>
#include <QJniObject>
#include <QPointer>

#include <functional>

// packaging/android/src/io/github/pauldoenicke/owlmate/IncomingIntents.java
Q_DECLARE_JNI_CLASS(IncomingIntents, "io/github/pauldoenicke/owlmate/IncomingIntents")

namespace {

QPointer<IncomingGames> games; // Only used in the thread of the user interface.

// Java calls from threads of its own.
void withGames(const std::function<void(IncomingGames &)> &action)
{
    QMetaObject::invokeMethod(qApp, [action] {
        if (games)
            action(*games);
    }, Qt::QueuedConnection);
}

QString textOf(jstring text)
{
    return text ? QJniObject(text).toString() : QString();
}

} // namespace

// Outside of the namespace, because the macro of Qt opens one itself.
static void intentReceived(JNIEnv *, jclass, jstring action, jstring address, jstring authority, jstring text)
{
    withGames([intent = IncomingIntent{textOf(action), textOf(address), textOf(authority), textOf(text)}](IncomingGames &to) {
        to.receive(intent);
    });
}
Q_DECLARE_JNI_NATIVE_METHOD(intentReceived)

static void fileRead(JNIEnv *, jclass, jint number, jstring name, jbyteArray bytes)
{
    std::optional<QByteArray> content;
    if (bytes)
        content = QJniArray<jbyte>(bytes).toContainer<QByteArray>();
    withGames([number, name = textOf(name), content](IncomingGames &to) { to.finishReading(number, name, content); });
}
Q_DECLARE_JNI_NATIVE_METHOD(fileRead)

void receiveAndroidIntents(GameLoader *loader)
{
    using QtJniTypes::IncomingIntents;
    if (!QJniEnvironment().registerNativeMethods<IncomingIntents>({Q_JNI_NATIVE_METHOD(intentReceived), Q_JNI_NATIVE_METHOD(fileRead)}))
        return;
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    const auto intents = activity.callMethod<IncomingIntents>("incomingIntents");
    games = new IncomingGames(loader, [intents](int number, const QString &address) {
        // One byte more than allowed, so that the loader notices what is too long.
        intents.callMethod<void>("read", jint(number), address, jint(core::kMaxPgnBytes + 1));
    }, loader);
    intents.callMethod<void>("start");
}
