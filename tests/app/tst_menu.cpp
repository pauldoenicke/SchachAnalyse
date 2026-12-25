// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_chesscom.h"

#include "analysis/game_analysis.h"
#include "menu/key_names.h"
#include "menu/mac_menu_names.h"

#include <QClipboard>
#include <QFontMetricsF>
#include <QKeySequence>
#include <QQmlExpression>
#include <QScopeGuard>
#include <QSignalSpy>

// Rule D1: every function is in the menu, with a shortcut that works and that no other function uses.
class TestMenu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase()
    {
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
        app_.reset();
    }

    void everyCommandIsInTheMenu();
    void shortcutsAreUnique();
    void shortcutsWork();
    void typingTriggersNothing_data();
    void typingTriggersNothing();
    void keyboardReachesEveryEntry();
    void staysInEveryDesktopSize();
    void namesAreComplete();
    void macRecognizesItsEntries();
    void browserLacksWhatOnlyADesktopHas();
    void tabsAreShown();
    void namesWithSpecialCharacters();

private:
    QObject *commands() { return app_->item("AppMenuBar")->property("commands").value<QObject *>(); }
    QMap<QString, QObject *> allCommands();
    QObjectList inTheMenu();
    static QList<QKeySequence> keysOf(QObject *command);

    FakeChessCom site_;
    std::unique_ptr<AppWindow> app_;
};

void TestMenu::initTestCase()
{
    site_.addMonths(3);
    app_ = std::make_unique<AppWindow>(site_.settings());
    QVERIFY(app_->open());
}

// All properties of Commands.qml that are a Command
QMap<QString, QObject *> TestMenu::allCommands()
{
    QMap<QString, QObject *> commands;
    QObject *all = this->commands();
    for (int i = all->metaObject()->propertyOffset(); i < all->metaObject()->propertyCount(); ++i) {
        const QMetaProperty property = all->metaObject()->property(i);
        auto *command = property.read(all).value<QObject *>();
        if (command && command->metaObject()->indexOfProperty("keys") >= 0)
            commands.insert(QString::fromLatin1(property.name()), command);
    }
    return commands;
}

QObjectList TestMenu::inTheMenu()
{
    QQuickItem *bar = app_->item("AppMenuBar");
    QQmlExpression walk(qmlContext(bar), bar, QStringLiteral(R"((() => {
        const found = [];
        const collect = menu => {
            for (let i = 0; i < menu.count; ++i) {
                const line = menu.itemAt(i);
                if (line.subMenu)
                    collect(line.subMenu);
                else if (line.command)
                    found.push(line.command);
            }
        };
        for (let i = 0; i < count; ++i)
            collect(menuAt(i));
        return found;
    })())"));
    QObjectList found;
    for (const QVariant &command : walk.evaluate().toList())
        found << command.value<QObject *>();
    return found;
}

QList<QKeySequence> TestMenu::keysOf(QObject *command)
{
    const QVariant keys = command->property("keys");
    if (keys.typeId() != QMetaType::QString)
        return {QKeySequence(static_cast<QKeySequence::StandardKey>(keys.toInt()))};
    return keys.toString().isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{QKeySequence(keys.toString())};
}

void TestMenu::everyCommandIsInTheMenu()
{
    const QMap<QString, QObject *> commands = allCommands();
    QVERIFY(commands.size() > 25);
    const QObjectList shown = inTheMenu();
    for (const auto &[name, command] : commands.asKeyValueRange())
        QVERIFY2(shown.count(command) == 1, qPrintable(name));
}

void TestMenu::shortcutsAreUnique()
{
    QHash<QString, QString> owners;
    const auto claim = [&owners](const QKeySequence &keys, const QString &owner) {
        const QString text = keys.toString(QKeySequence::PortableText);
        if (owners.contains(text))
            return false;
        owners.insert(text, owner);
        return true;
    };
    for (const auto &[name, command] : allCommands().asKeyValueRange()) {
        const QList<QKeySequence> keys = keysOf(command);
        // Only one entry has none, and it is not dangerous to say so.
        QCOMPARE(keys.isEmpty(), name == QStringLiteral("clearRecentGames"));
        for (const QKeySequence &sequence : keys) {
            QVERIFY2(!sequence.isEmpty(), qPrintable(name));
            QVERIFY2(claim(sequence, name), qPrintable(name + " and " + owners.value(sequence.toString(QKeySequence::PortableText))));
        }
    }
    for (int i = 0; i < 4; ++i) {
        QQuickItem *bar = app_->item("AppMenuBar");
        const QString title = QQmlExpression(qmlContext(bar), bar, QStringLiteral("menuAt(%1).title").arg(i)).evaluate().toString();
        const QKeySequence keys = QKeySequence::mnemonic(title);
        QVERIFY2(keys.isEmpty() || claim(keys, title), qPrintable(title)); // macOS has none.
    }
}

void TestMenu::shortcutsWork()
{
    app_->load(QStringLiteral("TestPlayer"));
    QVERIFY(AppWindow::waitUntil([this] { return !app_->search()->isLoading(); }));
    QStringList tested;
    for (const auto &[name, command] : allCommands().asKeyValueRange()) {
        const QList<QKeySequence> keys = keysOf(command);
        if (keys.isEmpty() || name == QStringLiteral("quit")) // tst_unsaved closes the window.
            continue;
        app_->startOver();
        app_->loadExample();
        app_->session()->goTo(5);
        app_->window()->setProperty("view", "analysis");
        if (name == QStringLiteral("backToGame"))
            app_->drag("a7", "a6");
        if (name == QStringLiteral("clearDrawing"))
            app_->session()->drawing()->toggle(12, 28, 1);
        if (!command->property("enabled").toBool())
            continue;
        QSignalSpy triggered(command, SIGNAL(triggered(QObject*)));
        const QKeyCombination key = keys.constFirst()[0];
        QTest::keyClick(app_->window(), key.key(), key.keyboardModifiers());
        QVERIFY2(triggered.count() == 1, qPrintable(name));
        tested << name;
        for (QWindow *window : QGuiApplication::topLevelWindows()) {
            if (window != app_->window())
                window->close();
        }
        if (name == QStringLiteral("fullScreen") || name == QStringLiteral("draw"))
            command->metaObject()->invokeMethod(command, "trigger");
        // The sheet with the filters
        QTest::keyClick(app_->window(), Qt::Key_Escape);
        app_->window()->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(app_->window()));
    }
    // What needs an analysis is disabled here.
    QVERIFY2(tested.size() >= 25, qPrintable(tested.join(' ')));
    app_->startOver();
}

void TestMenu::typingTriggersNothing_data()
{
    QTest::addColumn<QString>("type");
    QTest::newRow("input") << QStringLiteral("LoadPage");
    QTest::newRow("name of the opponent") << QStringLiteral("QuickFilters");
}

void TestMenu::typingTriggersNothing()
{
    QFETCH(QString, type);
    app_->load(QStringLiteral("TestPlayer"));
    QVERIFY(AppWindow::waitUntil([this] { return !app_->search()->isLoading(); }));
    app_->startOver();
    app_->loadExample();
    app_->session()->goTo(5);
    if (type == QStringLiteral("LoadPage"))
        QTest::keyClick(app_->window(), Qt::Key_L, Qt::ControlModifier);
    else
        QTest::keyClick(app_->window(), Qt::Key_G, Qt::ControlModifier);
    app_->window()->grabWindow();
    QQuickItem *page = app_->item(type);
    QVERIFY(page);
    QQuickItem *field = nullptr;
    QList<QQuickItem *> open{page};
    while (!open.isEmpty() && !field) {
        QQuickItem *item = open.takeFirst();
        open += item->childItems();
        if (item->isVisible() && (item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit")))
            field = item;
    }
    QVERIFY(field);
    field->forceActiveFocus();
    QCOMPARE(app_->window()->activeFocusItem(), field);
    QGuiApplication::clipboard()->setText("1. d4 *");

    std::vector<std::unique_ptr<QSignalSpy>> triggered;
    int pressed = 0;
    for (QObject *command : allCommands()) {
        triggered.push_back(std::make_unique<QSignalSpy>(command, SIGNAL(triggered(QObject*))));
        for (const QKeySequence &keys : keysOf(command)) {
            const QKeyCombination key = keys[0];
            // Everything else means the same as outside of the field.
            if (key.keyboardModifiers().testFlag(Qt::ControlModifier) && !keys.matches(QKeySequence::Paste))
                continue;
            if (key.key() >= Qt::Key_F1 && key.key() <= Qt::Key_F35)
                continue;
            QTest::keyClick(app_->window(), key.key(), key.keyboardModifiers());
            ++pressed;
            if (keys.matches(QKeySequence::Paste))
                QVERIFY(field->property("text").toString().contains("1. d4 *"));
        }
    }
    QVERIFY(pressed >= 15);
    for (const auto &spy : triggered)
        QCOMPARE(spy->count(), 0);
    QCOMPARE(app_->session()->currentNode(), 5);
    field->setProperty("text", "");
    app_->window()->setProperty("view", "analysis");
}

void TestMenu::keyboardReachesEveryEntry()
{
    if (QKeySequence::mnemonic("&Datei").isEmpty())
        QSKIP("On macOS, no key opens a menu of the app.");
    app_->startOver();
    QTest::keyClick(app_->window(), Qt::Key_D, Qt::AltModifier);
    QTRY_VERIFY(app_->itemWithText("Neue Partie"));
    QSignalSpy triggered(commands()->property("newGame").value<QObject *>(), SIGNAL(triggered(QObject*)));
    QTest::keyClick(app_->window(), Qt::Key_Down);
    QTest::keyClick(app_->window(), Qt::Key_Return);
    QCOMPARE(triggered.count(), 1);
    QTRY_VERIFY(!app_->itemWithText("Neue Partie"));
}

void TestMenu::staysInEveryDesktopSize()
{
    for (const QSize size : {QSize(480, 640), QSize(768, 1024), QSize(981, 700), QSize(1360, 860)}) {
        for (const int textSize : {100, 200}) {
            app_->appearance()->setTextSize(textSize);
            app_->resize(size);
            QQuickItem *bar = app_->item("AppMenuBar");
            QVERIFY2(bar, QByteArray::number(size.width()));
            for (const char *title : {"&Datei", "&Partie", "A&nalyse", "&Ansicht"})
                QVERIFY(AppWindow::area(app_->itemWithText(title)).right() <= size.width());
        }
    }
    app_->appearance()->setTextSize(100);
    // As on a phone
    app_->resize({375, 812});
    QVERIFY(!app_->item("AppMenuBar"));
    app_->resize({1360, 860});
}

// Rule L6, with letters a bit wider than those of DejaVu Sans, one of the widest fonts
void TestMenu::namesAreComplete()
{
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&] {
        QGuiApplication::setFont(font);
        app_->appearance()->setTextSize(100);
        app_->resize({1360, 860});
    });
    QFont wide = font;
    wide.setPixelSize(100);
    wide.setStretch(qRound(100 * 540 / QFontMetricsF(wide).horizontalAdvance(QStringLiteral("Aussehen"))));
    QGuiApplication::setFont(wide);
    app_->appearance()->setTextSize(200);
    for (const QSize size : {QSize(480, 640), QSize(1360, 860)}) {
        app_->resize(size);
        for (const char *title : {"&Datei", "&Partie", "A&nalyse", "&Ansicht"}) {
            app_->openMenu(title);
            QTRY_VERIFY(app_->item("AppMenuItem"));
            app_->window()->grabWindow();
            int names = 0;
            QList<QQuickItem *> open{app_->window()->contentItem()};
            while (!open.isEmpty()) {
                QQuickItem *item = open.takeLast();
                if (!item->isVisible())
                    continue;
                open += item->childItems();
                if (!QByteArray(item->metaObject()->className()).startsWith("AppMenuItem"))
                    continue;
                auto *line = item->property("contentItem").value<QQuickItem *>();
                QQuickItem *label = line->childItems().constFirst();
                QVERIFY2(!label->property("truncated").toBool(), qPrintable(label->property("text").toString()));
                QVERIFY(AppWindow::area(item).right() <= size.width());
                ++names;
            }
            QVERIFY(names >= 5);
            QTest::keyClick(app_->window(), Qt::Key_Escape);
            QTRY_VERIFY(!app_->item("AppMenuItem"));
        }
    }
}

// Qt compares the beginning of the text with these words.
void TestMenu::macRecognizesItsEntries()
{
    const MacMenuNames names;
    const QString settings = names.translate("QCocoaMenuItem", "Preference", nullptr, -1);
    const QString quit = names.translate("QCocoaMenuItem", "Quit", nullptr, -1);
    QVERIFY(!settings.isEmpty() && !quit.isEmpty());
    for (const auto &[name, command] : allCommands().asKeyValueRange()) {
        const QString text = command->property("text").toString();
        QCOMPARE(text.startsWith(settings, Qt::CaseInsensitive), name == QStringLiteral("appearance"));
        QCOMPARE(text.startsWith(quit, Qt::CaseInsensitive), name == QStringLiteral("quit"));
    }
    QCOMPARE(names.translate("MAC_APPLICATION_MENU", "Quit %1", nullptr, -1).arg("App"), "App beenden");
    QVERIFY(names.translate("QCocoaMenuItem", "Copy", nullptr, -1).isEmpty());
}

void TestMenu::browserLacksWhatOnlyADesktopHas()
{
    QObject *commands = this->commands();
    const auto restore = qScopeGuard([commands] { commands->setProperty("desktop", true); });
    const QStringList desktopOnly{"quit", "fullScreen", "saveAs", "stockfish"};
    for (const bool desktop : {true, false}) {
        commands->setProperty("desktop", desktop);
        for (const QString &name : desktopOnly) {
            auto *command = commands->property(qPrintable(name)).value<QObject *>();
            QCOMPARE(command->property("available").toBool(), desktop);
            QCOMPARE(command->property("enabled").toBool(), desktop);
        }
    }
}

void TestMenu::tabsAreShown()
{
    app_->loadExample();
    for (const QSize size : {QSize(1360, 860), QSize(480, 640)}) {
        app_->resize(size);
        app_->window()->setProperty("view", "load");
        QTest::keyClick(app_->window(), Qt::Key_Escape);
        QTest::keyClick(app_->window(), Qt::Key_U);
        app_->window()->grabWindow();
        QVERIFY(app_->item("GameOverview"));
        QTest::keyClick(app_->window(), Qt::Key_C);
        app_->window()->grabWindow();
        QVERIFY(app_->item("CoachText") || app_->item("CoachBubble"));
        QTest::keyClick(app_->window(), Qt::Key_L);
        app_->window()->grabWindow();
        QVERIFY(app_->item("MoveList"));
        QVERIFY(app_->item("Board"));
    }
    app_->resize({1360, 860});
}

void TestMenu::namesWithSpecialCharacters()
{
    const KeyNames names;
    QCOMPARE(names.withoutMark("&Datei"), "Datei");
    QCOMPARE(names.withoutMark("Tom && Jerry.pgn"), "Tom & Jerry.pgn");
    QCOMPARE(names.withoutMark("A&&&&B"), "A&&B");
}

int main(int argc, char **argv)
{
    return runAppTest<TestMenu>(argc, argv);
}
#include "tst_menu.moc"
