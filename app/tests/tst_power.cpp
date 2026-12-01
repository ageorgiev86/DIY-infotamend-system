#include "carstate.h"
#include "power.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class TestPower : public QObject
{
    Q_OBJECT

private slots:
    void ignitionOnByDefault()
    {
        CarState car;
        Power power(&car, 5, {});
        QCOMPARE(power.state(), QStringLiteral("on"));
    }

    void standbyThenBackOn()
    {
        CarState car;
        Power power(&car, 60, {});
        car.setIgnition(false);
        QCOMPARE(power.state(), QStringLiteral("standby"));
        QCOMPARE(power.remaining(), 60);
        QTRY_COMPARE_WITH_TIMEOUT(power.remaining(), 58, 3000);     // counts down
        car.setIgnition(true);                                     // engine started again
        QCOMPARE(power.state(), QStringLiteral("on"));
        QTest::qWait(1200);
        QCOMPARE(power.state(), QStringLiteral("on"));             // and stays on
    }

    void shutsDownAfterTheDelay()
    {
        QTemporaryDir dir;
        const QString marker = dir.filePath(QStringLiteral("shutdown"));
        CarState car;
        Power power(&car, 2, { QStringLiteral("touch"), marker });
        car.setIgnition(false);
        QTRY_COMPARE_WITH_TIMEOUT(power.state(), QStringLiteral("shutdown"), 4000);
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(marker), 3000);
        car.setIgnition(true);                                     // too late: it is shutting down
        QCOMPARE(power.state(), QStringLiteral("shutdown"));
    }

    void noCommandOnThePc()
    {
        CarState car;
        Power power(&car, 0, {});
        car.setIgnition(false);
        QCOMPARE(power.state(), QStringLiteral("shutdown"));       // delay 0: at once, but runs nothing
    }
};

QTEST_GUILESS_MAIN(TestPower)
#include "tst_power.moc"
