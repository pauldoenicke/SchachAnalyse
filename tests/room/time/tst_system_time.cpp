// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/time/system_time.h"

#include <QTest>

using namespace room;

class TestSystemTime : public QObject
{
    Q_OBJECT

private slots:
    void ringsOnce();
    void stopsWithTheAlarm();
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

QTEST_GUILESS_MAIN(TestSystemTime)
#include "tst_system_time.moc"
