// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/time/system_time.h"

#include <QTest>

#ifdef Q_OS_LINUX
#include <time.h>
#endif

using namespace room;

class TestSystemTime : public QObject
{
    Q_OBJECT

private slots:
    void ringsOnce();
    void stopsWithTheAlarm();
    void wakesUpInTime();
    void goesOnDuringSleep();
};

void TestSystemTime::ringsOnce()
{
    SystemTime time;
    int rings = 0;
    const std::unique_ptr<Alarm> alarm = time.createAlarm([&] { ++rings; });
    alarm->setAt(time.now() + std::chrono::hours(1)); // replaced
    alarm->setAt(time.now() - milliseconds(5));
    QCOMPARE(rings, 0);
    QTRY_COMPARE(rings, 1);
    QCoreApplication::processEvents();
    QCOMPARE(rings, 1);
    const milliseconds soon = time.now() + milliseconds(3);
    alarm->setAt(soon);
    QTRY_COMPARE(rings, 2);
    QVERIFY(time.now() >= soon);
}

void TestSystemTime::stopsWithTheAlarm()
{
    SystemTime time;
    int rings = 0;
    std::unique_ptr<Alarm> alarm = time.createAlarm([&] { ++rings; });
    alarm->setAt(time.now());
    alarm.reset();
    QCoreApplication::processEvents();
    QCOMPARE(rings, 0);
}

void TestSystemTime::wakesUpInTime()
{
    SystemTime time;
    time.wakeUp(); // without any alarm
    int rings = 0;
    const std::unique_ptr<Alarm> due = time.createAlarm([&] { ++rings; });
    const std::unique_ptr<Alarm> later = time.createAlarm([&] { rings += 100; });
    const std::unique_ptr<Alarm> unused = time.createAlarm([&] { rings += 1000; });
    due->setAt(time.now());
    later->setAt(time.now() + std::chrono::hours(1));
    time.wakeUp();
    QTRY_COMPARE(rings, 1);
    // Whoever has rung stays silent.
    time.wakeUp();
    QTest::qWait(5);
    QCOMPARE(rings, 1);
}

// The usual clock stands still then, and the app would not notice that the other side has given up.
void TestSystemTime::goesOnDuringSleep()
{
#ifdef Q_OS_LINUX
    timespec boot{};
    QCOMPARE(clock_gettime(CLOCK_BOOTTIME, &boot), 0);
    const milliseconds expected = std::chrono::seconds(boot.tv_sec) + milliseconds(boot.tv_nsec / 1'000'000);
    const milliseconds difference = SystemTime().now() - expected;
    QVERIFY(difference >= milliseconds(0) && difference < std::chrono::minutes(1));
#else
    QSKIP("Cannot be told apart here without putting the device to sleep.");
#endif
}

QTEST_GUILESS_MAIN(TestSystemTime)
#include "tst_system_time.moc"
