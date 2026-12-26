// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "application.h"
#include "engine_program.h"
#include "game/game_session.h"
#include "load/game_loader.h"
#include "search/player_search.h"
#include "settings/appearance.h"

#include <QDeadlineTimer>
#include <QFile>
#include <QGuiApplication>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

// The main window as the app loads it, with access to the objects behind it.
class AppWindow
{
public:
    explicit AppWindow(const GameSourceSettings &sources = withoutInternet(), const EngineProvider &engines = withoutEngine(),
                       const RoomWays &rooms = directRooms(), bool isPhone = false)
    {
        QObject::connect(&engine_, &QQmlEngine::warnings, &engine_, [this](const QList<QQmlError> &warnings) {
            for (const QQmlError &warning : warnings)
                errors_ << warning.toString();
        });
        loadWindow(engine_, sources, engines, rooms, isPhone);
        if (!engine_.rootObjects().isEmpty())
            window_ = qobject_cast<QQuickWindow *>(engine_.rootObjects().constFirst());
    }

    // Every request fails at once, because nothing listens at this address.
    static GameSourceSettings withoutInternet()
    {
        GameSourceSettings settings;
        settings.servers = {QUrl(QStringLiteral("http://127.0.0.1:1")), QUrl(QStringLiteral("http://127.0.0.1:1"))};
        settings.http.retryDelay = std::chrono::milliseconds(1);
        return settings;
    }

    static EngineProvider withoutEngine() { return engineProgram(QStringLiteral("/does/not/exist")); }

    // As on a phone: stores the games and brings them back. The data are in XDG_DATA_HOME.
    static std::unique_ptr<AppWindow> phone(const EngineProvider &engines = withoutEngine())
    {
        return std::make_unique<AppWindow>(withoutInternet(), engines, directRooms(), true);
    }

    // Shows the window in the given size and gives it the keyboard focus.
    bool open(const QSize &size = {1360, 860})
    {
        if (!window_)
            return false;
        resize(size);
        window_->requestActivate();
        return QTest::qWaitForWindowActive(window_);
    }

    QStringList errors() const { return errors_; }
    QQuickWindow *window() { return window_; }

    template<typename T>
    T *singleton(const char *name) { return engine_.singletonInstance<T *>("OwlMate", name); }
    GameSession *session() { return singleton<GameSession>("GameSession"); }
    GameLoader *loader() { return singleton<GameLoader>("GameLoader"); }
    PlayerSearch *search() { return singleton<PlayerSearch>("PlayerSearch"); }

    // Like QTest::qWaitFor(), but looks every millisecond. With many short waits, that saves most of the time.
    template<typename Condition>
    static bool waitUntil(const Condition &condition)
    {
        const QDeadlineTimer deadline(10'000);
        while (!condition()) {
            if (deadline.hasExpired())
                return false;
            QCoreApplication::processEvents();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QTest::qSleep(1);
        }
        return true;
    }

    // Games arrive after the call has returned. These wait for the result.
    void load(const QString &text) { loader()->loadText(text); waitForLoader(); }
    void loadFile(const QUrl &url) { loader()->loadFile(url); waitForLoader(); }
    void openArguments(const QStringList &arguments) { ::openArguments(engine_, arguments); }
    void loadExample() { loader()->loadExample(); waitForLoader(); }
    void waitForLoader()
    {
        if (!waitUntil([this] { return loader()->source()->state() != GameSource::State::Loading; }))
            qFatal("The game does not arrive.");
    }
    Appearance *appearance() { return singleton<Appearance>("Appearance"); }

    void resize(const QSize &size)
    {
        window_->setMinimumSize({});
        window_->resize(size);
        // The new size arrives as an event.
        QCoreApplication::processEvents();
        // Some errors only occur when drawing. Layouts settle then, too.
        window_->grabWindow();
    }

    // First visible item of this QML or C++ type
    QQuickItem *item(const QString &type) { return find(window_->contentItem(), [&](QQuickItem *item) {
        const QString name = QString::fromLatin1(item->metaObject()->className());
        return name == type || name.startsWith(type + QStringLiteral("_QML"));
    }); }
    // First visible item with this text, for example a button. Special spaces and hyphens count as usual ones.
    QQuickItem *itemWithText(const QString &text) { return find(window_->contentItem(), [&](QQuickItem *item) {
        QString shown = item->property("text").toString();
        shown.replace(QChar::Nbsp, u' ').remove(QChar::SoftHyphen);
        return shown == text && item->isEnabled();
    }); }

    // Button of the shown move
    QQuickItem *current(QQuickItem *root) { return find(root, [](QQuickItem *item) { return item->property("current").toBool(); }); }

    static QRectF area(QQuickItem *item) { return item->mapRectToScene(QRectF(0, 0, item->width(), item->height())); }
    static QPoint center(QQuickItem *item) { return area(item).center().toPoint(); }

    // title with the mark for the keyboard, for example "&Datei". macOS has no such keys.
    void openMenu(const QString &title)
    {
        const QKeySequence keys = QKeySequence::mnemonic(title);
        if (keys.isEmpty())
            click(itemWithText(title));
        else
            QTest::keyClick(window_, keys[0].key(), keys[0].keyboardModifiers());
    }

    // New game without the question about unsaved moves
    void startOver()
    {
        session()->markSaved();
        session()->newGame();
    }

    // name such as e4
    QPoint square(const char *name)
    {
        QQuickItem *board = item(QStringLiteral("Board"));
        const double size = board->property("squareSize").toDouble();
        int column = name[0] - 'a';
        int row = '8' - name[1];
        if (board->property("flipped").toBool()) {
            column = 7 - column;
            row = 7 - row;
        }
        return board->mapToScene({(column + 0.5) * size, (row + 0.5) * size}).toPoint();
    }

    // A question only takes a click after a moment.
    void waitForQuestion()
    {
        if (!waitUntil([this] { return !find(window_->contentItem(), [](QQuickItem *item) { return item->objectName() == u"answerGuard"; }); }))
            qFatal("The question takes no answer.");
    }
    void click(const char *name, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = {})
    {
        QTest::mouseClick(window_, button, modifiers, square(name));
    }
    void click(QQuickItem *item)
    {
        // Layouts settle when drawing. Something that has just opened may still move.
        window_->grabWindow();
        waitForQuestion();
        QTest::mouseClick(window_, Qt::LeftButton, {}, center(item));
    }

    void drag(const char *from, const char *to, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = {})
    {
        QTest::mousePress(window_, button, modifiers, square(from));
        QTest::mouseMove(window_, (square(from) + square(to)) / 2);
        QTest::mouseMove(window_, square(to));
        QTest::mouseRelease(window_, button, modifiers, square(to));
    }

    // Position without the counters
    QString board() { return QString::fromStdString(session()->board()->position().fen()).section(u' ', 0, 0); }

private:
    template<typename Condition>
    static QQuickItem *find(QQuickItem *root, const Condition &matches)
    {
        if (!root->isVisible())
            return nullptr;
        if (matches(root))
            return root;
        for (QQuickItem *child : root->childItems()) {
            if (QQuickItem *found = find(child, matches))
                return found;
        }
        return nullptr;
    }

    QStringList errors_;
    QQmlApplicationEngine engine_;
    QQuickWindow *window_ = nullptr;
};

// Keeps settings and desktop of the person who runs this untouched. Call it before creating the application.
inline void isolateFromDesktop(const QTemporaryDir &home)
{
    qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
    qputenv("XDG_DATA_HOME", home.path().toUtf8());
    qputenv("XDG_CACHE_HOME", home.path().toUtf8());
#ifndef Q_OS_LINUX
    // Qt ignores these variables here. The settings would be in the registry or in the preferences of the user.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home.path());
    QStandardPaths::setTestModeEnabled(true);
#endif
    // No windows on the screen, even if the environment asks for a different platform
    qputenv("QT_QPA_PLATFORM", "offscreen");
    // No dialogs of the desktop either, they would appear in spite of that.
    qunsetenv("QT_QPA_PLATFORMTHEME");
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
}

// Like QTEST_MAIN, but isolated
template<typename Test>
int runAppTest(int argc, char **argv)
{
    const QTemporaryDir home;
    isolateFromDesktop(home);
    QGuiApplication app(argc, argv);
    setApplicationInfo();
    // Questions wait that long before they take a click.
    QGuiApplication::styleHints()->setMouseDoubleClickInterval(20);
#ifndef Q_OS_LINUX
    // The folder for tests stays. Results that an earlier run has left there would arrive all at once.
    QFile::remove(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/analysis.cache"));
#endif
    Test test;
    return QTest::qExec(&test, argc, argv);
}
