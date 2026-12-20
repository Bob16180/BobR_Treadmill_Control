#include <gtest/gtest.h>
#include <limits>
#include <utility>

#include "Tools/testsettings.h"
#include "characteristics/characteristicnotifier2acd.h"
#include "characteristics/characteristicwriteprocessor2ad9.h"
#include "devices/elliptical.h"
#include "devices/ftmsbike/ftmsbike.h"
#include "devices/ypootreadmill/ypoom5control.h"
#include "devices/treadmill.h"
#include "devices/horizontreadmill/horizontreadmill.h"
#include "devices/nordictrackifitadbtreadmill/nordictrackifitadbtreadmill.h"
#include "devices/kingsmithr2treadmill/kingsmithnativesteps.h"
#include "devices/treadmillbridgesafety.h"

namespace {
class ControlPointTestTreadmill : public treadmill {
  public:
    void changeSpeed(double value) override { receivedSpeed = value; }
    void changeInclination(double grade, double) override { receivedIncline = grade; }
    void start() override { ++startCalls; }
    void stop(bool) override { ++stopCalls; }
    void invokeBaseSpeed(double value) { treadmill::changeSpeed(value); }
    void invokeBaseStart() { treadmill::start(); }
    double pendingSpeed() const { return requestSpeed; }
    int8_t pendingStart() const { return requestStart; }
    void reportSpeed(double value) { Speed = value; }
    void reportIncline(double value) { Inclination = value; }
    void setStepCountForTest(double steps) { StepCount = steps; }
    void addStepsForTest(double steps) { StepCount += steps; }
    double receivedSpeed = -1;
    double receivedIncline = -100;
    unsigned startCalls = 0;
    unsigned stopCalls = 0;
};

class ControlPointTestElliptical : public elliptical {
  public:
    bool inclinationAvailableByHardware() override { return true; }
    void changeInclination(double grade, double) override { receivedIncline = grade; }
    double receivedIncline = -100;
};

class FtmsTreadmillControlTest : public ::testing::Test {
  protected:
    TestSettings settings{QStringLiteral("QZTests"), QStringLiteral("FtmsTreadmillControl")};
    ControlPointTestTreadmill treadmill;
    CharacteristicWriteProcessor2AD9 processor{1, 0, &treadmill, nullptr};
    void SetUp() override {
        settings.activate();
        treadmill.setAutoResistance(true);
        treadmill.reportSpeed(3.0);
    }
};
} // namespace

TEST_F(FtmsTreadmillControlTest, RejectsTrainingAppSpeedTargets) {
    for (const char *packet : {"027800", "025807"}) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex(packet), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800202"));
    }
    EXPECT_DOUBLE_EQ(treadmill.receivedSpeed, -1);
}

TEST_F(FtmsTreadmillControlTest, DeviceLayerDoesNotQueueSoftwareSpeedOrStart) {
    treadmill.invokeBaseSpeed(5.0);
    treadmill.invokeBaseStart();

    EXPECT_DOUBLE_EQ(treadmill.pendingSpeed(), -1);
    EXPECT_EQ(treadmill.pendingStart(), -1);
    EXPECT_EQ(treadmill.startCalls, 0u);
}

TEST_F(FtmsTreadmillControlTest, DecodesSignedInclineAndHighBitPositiveTargets) {
    struct Example {
        const char *packet;
        double incline;
    };
    for (const auto &example : {Example{"03c4ff", -6}, Example{"03f6ff", -1}, Example{"030000", 0},
                                Example{"038200", 13}, Example{"039600", 15}}) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex(example.packet), reply), CP_OK);
        EXPECT_DOUBLE_EQ(treadmill.receivedIncline, example.incline) << example.packet;
    }
}

TEST_F(FtmsTreadmillControlTest, OnlyRequestControlAndInclineAreForwarded) {
    QList<QByteArray> forwarded;
    QObject::connect(&processor, &CharacteristicWriteProcessor2AD9::ftmsCharacteristicChanged,
                     [&forwarded](const QLowEnergyCharacteristic &, const QByteArray &data) {
                         forwarded.append(data);
                     });
    for (const char *packet : {"00", "07", "0801", "027800"}) {
        const QByteArray data = QByteArray::fromHex(packet);
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, data, reply), CP_OK);
        if (data.at(0) == FTMS_REQUEST_CONTROL) {
            EXPECT_EQ(reply, QByteArray::fromHex("800001"));
        } else {
            EXPECT_EQ(reply, QByteArray::fromHex("80") + data.left(1) + QByteArray::fromHex("02"));
        }
    }
    EXPECT_EQ(forwarded, QList<QByteArray>{QByteArray::fromHex("00")});
    EXPECT_EQ(treadmill.startCalls, 0u);
    EXPECT_EQ(treadmill.stopCalls, 0u);
    EXPECT_DOUBLE_EQ(treadmill.receivedSpeed, -1);
}

TEST_F(FtmsTreadmillControlTest, RequiresSupervisionAndPhysicalMotionForIncline) {
    QByteArray reply;
    treadmill.setAutoResistance(false);
    ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("030a00"), reply), CP_OK);
    EXPECT_EQ(reply, QByteArray::fromHex("800304"));
    EXPECT_DOUBLE_EQ(treadmill.receivedIncline, -100);

    treadmill.setAutoResistance(true);
    treadmill.reportSpeed(0.0);
    reply.clear();
    ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("030a00"), reply), CP_OK);
    EXPECT_EQ(reply, QByteArray::fromHex("800304"));
    EXPECT_DOUBLE_EQ(treadmill.receivedIncline, -100);
}

TEST(TreadmillBridgeSafetyTest, InclineTargetsAreBoundedAndStepped) {
    double target = 0;
    ASSERT_TRUE(TreadmillBridgeSafety::nextInclineTarget(0, 5, -3, 15, target));
    EXPECT_DOUBLE_EQ(target, 0.5);
    ASSERT_TRUE(TreadmillBridgeSafety::nextInclineTarget(2, -3, -3, 15, target));
    EXPECT_DOUBLE_EQ(target, 1.5);
    EXPECT_FALSE(TreadmillBridgeSafety::nextInclineTarget(16, 5, -3, 15, target));
    EXPECT_FALSE(TreadmillBridgeSafety::nextInclineTarget(0, 5, 15, -3, target));
}

TEST(TreadmillBridgeSafetyTest, MotionRequiresPositivePhysicalSpeed) {
    EXPECT_FALSE(TreadmillBridgeSafety::machineIsMoving(0.49));
    EXPECT_TRUE(TreadmillBridgeSafety::machineIsMoving(0.5));
    EXPECT_FALSE(TreadmillBridgeSafety::machineIsMoving(std::numeric_limits<double>::quiet_NaN()));
}

TEST(TreadmillBridgeSafetyTest, InclineStepsAreRateLimitedAndMonotonic) {
    EXPECT_TRUE(TreadmillBridgeSafety::inclineStepReady(0, -1));
    EXPECT_FALSE(TreadmillBridgeSafety::inclineStepReady(4999, 0));
    EXPECT_TRUE(TreadmillBridgeSafety::inclineStepReady(5000, 0));
    EXPECT_FALSE(TreadmillBridgeSafety::inclineStepReady(4999, 5000));
}

TEST_F(FtmsTreadmillControlTest, TreadmillAdvertisesInclineButNotSpeedControl) {
    const auto control = treadmill.virtualTreadmillControl();
    EXPECT_TRUE(control.enabled);
    EXPECT_TRUE(control.speedRange.isEmpty());
    EXPECT_FALSE(control.inclineRange.isEmpty());
}

class NordictrackUdpSafetyTestDevice : public nordictrackifitadbtreadmill {
  public:
    NordictrackUdpSafetyTestDevice() : nordictrackifitadbtreadmill(false, false) {}
    void reportDisplayedSpeed(double speed) { Speed = speed; }
    void queueCommands() {
        requestSpeed = 5;
        requestInclination = 2;
        requestStart = 1;
        requestStop = 1;
        requestPause = 1;
    }
    bool commandsCleared() const {
        return requestSpeed == -1 && requestInclination == -100 && requestStart == -1 && requestStop == -1 &&
               requestPause == -1;
    }
};

TEST_F(FtmsTreadmillControlTest, NordictrackUdpRejectsControlDespiteReportedOrExternalSpeed) {
    settings.qsettings.setValue(QZSettings::virtual_device_enabled, false);
    settings.qsettings.setValue(QZSettings::nordictrack_ifit_adb_remote, false);
    NordictrackUdpSafetyTestDevice device;
    CharacteristicWriteProcessor2AD9 udpProcessor{1, 0, &device, nullptr};
    device.setAutoResistance(true);
    EXPECT_FALSE(device.virtualTreadmillControl().enabled);
    EXPECT_FALSE(device.canStartStop());

    for (double speed : {0.0, 5.0}) {
        device.reportDisplayedSpeed(speed);
        EXPECT_FALSE(device.machineIsMoving());
        QByteArray reply;
        ASSERT_EQ(udpProcessor.writeProcess(0x2AD9, QByteArray::fromHex("030a00"), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800302"));
    }
    device.speedSensor(8);
    EXPECT_FALSE(device.machineIsMoving());
    for (const char *packet : {"00", "027800", "07", "0801"}) {
        const QByteArray command = QByteArray::fromHex(packet);
        QByteArray reply;
        ASSERT_EQ(udpProcessor.writeProcess(0x2AD9, command, reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("80") + command.left(1) + QByteArray::fromHex("02"));
    }

    device.queueCommands();
    ASSERT_TRUE(QMetaObject::invokeMethod(&device, "update", Qt::DirectConnection));
    EXPECT_TRUE(device.commandsCleared());

    QUdpSocket observer;
    ASSERT_TRUE(observer.bind(QHostAddress::LocalHost, 8003));
    QUdpSocket telemetry;
    const QByteArray packet("Changed KPH 5.0\n");
    ASSERT_EQ(telemetry.writeDatagram(packet, QHostAddress::LocalHost, 8002), packet.size());
    device.queueCommands();
    ASSERT_TRUE(QMetaObject::invokeMethod(&device, "processPendingDatagrams", Qt::DirectConnection));
    EXPECT_TRUE(device.commandsCleared());
    EXPECT_FALSE(observer.waitForReadyRead(200));
}

TEST_F(FtmsTreadmillControlTest, SharedDecoderPreservesEllipticalInclineRouting) {
    ControlPointTestElliptical elliptical;
    CharacteristicWriteProcessor2AD9 ellipticalProcessor(1, 0, &elliptical, nullptr);
    for (const auto &example : {std::pair<const char *, double>{"030a00", 1},
                                {"038200", 13}, {"03c4ff", -6}}) {
        QByteArray reply;
        ASSERT_EQ(ellipticalProcessor.writeProcess(0x2AD9, QByteArray::fromHex(example.first), reply), CP_OK);
        EXPECT_DOUBLE_EQ(elliptical.receivedIncline, example.second);
    }
}

TEST_F(FtmsTreadmillControlTest, PreservesDeclineInVirtualTreadmillTelemetry) {
    settings.qsettings.setValue(QZSettings::bike_cadence_sensor, false);
    settings.qsettings.setValue(QZSettings::real_inclination_to_virtual_treamill_bridge, false);
    CharacteristicNotifier2ACD notifier(&treadmill);
    for (double incline : {-6.0, -1.0, 0.0, 1.0, 15.0}) {
        treadmill.reportIncline(incline);
        QByteArray packet;
        ASSERT_EQ(notifier.notify(packet), CN_OK);
        double reportedSpeed = 0;
        double reportedIncline = 0;
        ASSERT_TRUE(YpooM5Control::readTelemetry(reinterpret_cast<const uint8_t *>(packet.constData()),
                                                packet.size(), reportedSpeed, reportedIncline));
        EXPECT_DOUBLE_EQ(reportedIncline, incline);
    }
}

TEST_F(FtmsTreadmillControlTest, NewWorkoutStartsStepCountAtZero) {
    treadmill.setStepCountForTest(120.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 120.0);

    // A new workout should start at zero even when the device stays connected.
    treadmill.clearStats();
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 0.0);

    // Cadence-based steps must continue accumulating from the new session offset.
    treadmill.addStepsForTest(15.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 15.0);

    treadmill.clearStats();
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 0.0);
    treadmill.addStepsForTest(8.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 8.0);
}

TEST(KingsmithNativeStepsTest, UsesRealCounterDeltaRatherThanLifetimeTotal) {
    KingsmithNativeSteps tracker;
    EXPECT_DOUBLE_EQ(tracker.update(1965, 1000, true, true).delta, 0);
    const auto sample = tracker.update(1968, 3000, true, true);
    EXPECT_DOUBLE_EQ(sample.delta, 3);
    EXPECT_DOUBLE_EQ(sample.cadence, 90);
    EXPECT_DOUBLE_EQ(tracker.update(1968, 5000, true, true).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(1970, 7000, true, true).delta, 2);
}

TEST(KingsmithNativeStepsTest, HandlesResetPauseAndNewSessionWithoutDoubleCounting) {
    KingsmithNativeSteps tracker;
    tracker.update(2300, 1000, true, true);
    EXPECT_DOUBLE_EQ(tracker.update(2304, 3000, true, true).delta, 4);
    EXPECT_DOUBLE_EQ(tracker.update(0, 5000, true, false).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(3, 7000, true, true).delta, 3);
    EXPECT_DOUBLE_EQ(tracker.update(5, 9000, false, true).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(7, 11000, true, true).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(9, 13000, true, true).delta, 2);
    tracker.reset();
    EXPECT_DOUBLE_EQ(tracker.update(1000, 15000, true, true).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(1004, 17000, true, true).delta, 4);
}

TEST(KingsmithNativeStepsTest, IgnoresInvalidCountersAndCadenceSpikes) {
    KingsmithNativeSteps tracker;
    tracker.update(100, 1000, true, true);
    EXPECT_DOUBLE_EQ(tracker.update(-1, 2000, true, true).delta, 0);
    EXPECT_DOUBLE_EQ(tracker.update(103.5, 2000, true, true).delta, 0);
    const auto valid = tracker.update(104, 3000, true, true);
    EXPECT_DOUBLE_EQ(valid.delta, 4);
    EXPECT_DOUBLE_EQ(valid.cadence, 120);
    EXPECT_DOUBLE_EQ(tracker.update(108, 3000, true, true).cadence, 0);
    EXPECT_DOUBLE_EQ(tracker.update(120, 4000, true, true).cadence, 0);
    EXPECT_DOUBLE_EQ(tracker.update(121, 5000, true, false).cadence, 0);
}

// Exercise the actual guard shared by physical speed and incline commands.
class DomyosTcFtmsControlTestAccess {
  public:
    static void select(horizontreadmill &device, bool domyosTc) { device.domyos_tc_treadmill = domyosTc; }
    static void requested(horizontreadmill &device) { device.domyos_tc_ftms_control_requested = true; }
    static bool needsPreamble(horizontreadmill &device) { return device.domyosTcNeedsFtmsPreamble(); }
    static void report(horizontreadmill &device, double machine, double displayed) {
        device.rawSpeed = machine;
        device.Speed = displayed;
    }
    static void disconnect(horizontreadmill &device) {
        device.controllerStateChanged(QLowEnergyController::UnconnectedState);
    }
};

TEST(DomyosTcFtmsControl, FirstTargetAndReconnectRequirePreambleEvenWhenMoving) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, true);
    DomyosTcFtmsControlTestAccess::report(device, 8, 8);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::requested(device);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::disconnect(device);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::requested(device);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
}

TEST(DomyosTcFtmsControl, UsesPhysicalSpeedNotExternalSensorSpeed) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, true);
    DomyosTcFtmsControlTestAccess::requested(device);
    DomyosTcFtmsControlTestAccess::report(device, 0, 8);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::report(device, 8, 0);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
}

TEST(DomyosTcFtmsControl, OtherModelsKeepLegacyPreambleDecision) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, false);
    DomyosTcFtmsControlTestAccess::requested(device);
    for (double machine : {0.0, 8.0}) {
        DomyosTcFtmsControlTestAccess::report(device, machine, machine);
        EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    }
}
