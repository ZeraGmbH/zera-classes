#include "test_range_automatic.h"
#include "demodspvaluesrange.h"
#include "testsniffer.h"
#include "vf_client_component_setter.h"
#include <mocktcpnetworkfactory.h>
#include <testfactoryi2cctrl.h>
#include <timemachinefortest.h>
#include <timerfactoryqtfortest.h>
#include <testloghelpers.h>
#include <xmldocumentcompare.h>
#include <vs_dumpjson.h>
#include <QDir>
#include <QTest>

QTEST_MAIN(test_range_automatic)

static int constexpr rangeEntityId = 1020;
static const char* UL1RangeComponent("PAR_Channel1Range");
static const char* UL2RangeComponent("PAR_Channel2Range");
static const char* UL3RangeComponent("PAR_Channel3Range");
static const char* IL1RangeComponent("PAR_Channel4Range");
static const char* IL2RangeComponent("PAR_Channel5Range");
static const char* IL3RangeComponent("PAR_Channel6Range");
static const char* UAUXRangeComponent("PAR_Channel7Range");
static const char* IAUXRangeComponent("PAR_Channel8Range");
static const char* RangeAutomaticComponent("PAR_RangeAutomatic");
static const char* RangeGroupingComponent("PAR_ChannelGrouping");

static const char* tmpPath = "/tmp/rangemodule";
static const char* tmpConf = "/tmp/rangemodule/module.xml";

void test_range_automatic::initTestCase()
{
    qputenv("QT_FATAL_CRITICALS", "1");
    TimerFactoryQtForTest::enableTest();
}

void test_range_automatic::init()
{
    TimeMachineForTest::reset();
    TestLogHelpers::copyFile(":/mt310s2-rangemodule.xml", tmpConf);
    m_testRunner = std::make_unique<ModuleManagerTestRunner>(":/session-minimal-on-tmp.json", /*initialAdjPermission=*/true);
}

void test_range_automatic::cleanup()
{
    m_testRunner->removeAllHotplugDevices();
    TimeMachineObject::feedEventLoop();
    m_testRunner.reset();
    TimeMachineObject::feedEventLoop();

    QDir dir(tmpPath);
    dir.removeRecursively();
}

void test_range_automatic::defaultRangesAndSetting()
{
    QCOMPARE(getCurrentRanges(), QStringList() << "250V" << "250V" << "250V" << "10A" << "10A" << "10A" << "250V" << "--");
}

void test_range_automatic::activeGroupingChangeSingleRange()
{
    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IAUX", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    // Initial state with grouping
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 1);
    QCOMPARE(getCurrentRanges(), QStringList() << "250V" << "250V" << "250V" << "10A" << "10A" << "10A" << "250V" << "--");

    m_testRunner->setVfComponent(rangeEntityId, UL1RangeComponent, "100mV");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "250V" << "--");

    m_testRunner->setVfComponent(rangeEntityId, UL2RangeComponent, "8V");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "10A" << "10A" << "10A" << "250V" << "--");

    m_testRunner->setVfComponent(rangeEntityId, UAUXRangeComponent, "8V");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "10A" << "10A" << "10A" << "8V" << "--");

    m_testRunner->setVfComponent(rangeEntityId, UL3RangeComponent, "100mV");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "8V" << "--");

    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "C100A");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "8V" << "C100A");

    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "25mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "25mA" << "25mA" << "25mA" << "8V" << "C100A");

    m_testRunner->setVfComponent(rangeEntityId, IL2RangeComponent, "100mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "100mA" << "100mA" << "100mA" << "8V" << "C100A");

    m_testRunner->setVfComponent(rangeEntityId, IL3RangeComponent, "250mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "250mA" << "250mA" << "250mA" << "8V" << "C100A");

    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "250mA" << "250mA" << "250mA" << "8V" << "C50A");
}

void test_range_automatic::testRangeAutomatic()
{
    fireNewActualValues(4, withIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(0, withIaux);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle.
    //So, fire an extra interrupt.
    fireNewActualValues(0, withIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(15, withIaux);
    //After setting new range (above 100mV, 25mA), all range related processing is disabled for 1 Actual value interrupt cycle.
    //So, fire an extra interrupt.
    fireNewActualValues(15, withIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
}

constexpr double ovrRejectionFactor = 1.2499999;
constexpr double enterRangeLimit    = 0.9499999;
constexpr double midOfHysteresis    = 0.97; // (keepRangeLimit + enterRangeLimit) / 2;
constexpr double keepRangeLimit     = 0.99;
constexpr double outsideRangeLimit  = 1.0;


void test_range_automatic::testRangeAutomaticIncreaseU()
{
    // Increasing uses hysteresis region
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    fireNewActualValues(0.1, withIaux);     // set U-Range to 100mV
    fireNewActualValues(0.1, withIaux);     // extra interrupt
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();                                                             // range decrease from 250V to 100mV
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");

    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withIaux);      // stay in U-Range 100mV
    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withIaux);      // extra interrupt
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");

    fireNewActualValues(0.1 * ovrRejectionFactor * outsideRangeLimit, withIaux);    // switch in U-Range 8V
    fireNewActualValues(0.1 * ovrRejectionFactor * outsideRangeLimit, withIaux);    // extra interrupt
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(8 * ovrRejectionFactor * midOfHysteresis, withIaux);        // stay in U-Range 8V
    fireNewActualValues(8 * ovrRejectionFactor * midOfHysteresis, withIaux);        // extra interrupt
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(8 * ovrRejectionFactor * outsideRangeLimit, withIaux);      // switch in U-Range to 250V
    fireNewActualValues(8 * ovrRejectionFactor * outsideRangeLimit, withIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
}


void test_range_automatic::testRangeAutomaticDecreaseU()
{
    // Decreasing uses NOT hysteresis region
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    fireNewActualValues(250, withoutIaux);     // switch to 250V set U-Range to 250V
    fireNewActualValues(250, withoutIaux);     // extra interrupt
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");

    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);       // stay in U-Range 250V
    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);       // extra interrupt
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");

    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);        // switch in U-Range 8V
    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in U-Range 8V
    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);      // switch in U-Range 0.1V
    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
}


void test_range_automatic::testRangeAutomaticIncreaseLowRangesI()
{
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    // test hysteresis from range 25mA up to 100mA
    fireNewActualValues(0, withoutIaux);         // switch to 25mA range
    fireNewActualValues(0, withoutIaux);         // extra interrupt
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(0.025 * ovrRejectionFactor * midOfHysteresis, withoutIaux);    // stay in I-Range 25mA
    fireNewActualValues(0.025 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);  // switch in I-Range 50mA
    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    fireNewActualValues(0.05 * ovrRejectionFactor * midOfHysteresis, withoutIaux);     // stay in I-Range 50mA
    fireNewActualValues(0.05 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    fireNewActualValues(0.05 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);   // switch in I-Range 100mA
    fireNewActualValues(0.05 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");
}


void test_range_automatic::testRangeAutomaticIncreaseHighRangesI()
{
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    // test hysteresis from range 2.5A up to 10A
    fireNewActualValues(2.0, withoutIaux);     // switch to 2.5A range
    fireNewActualValues(2.0, withoutIaux);     // extra interrupt
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in I-Range 2.5A
    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);    // switch in I-Range 5A
    fireNewActualValues(2.5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);        // stay in I-Range 5A
    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);      // switch in I-Range 10A
    fireNewActualValues(5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
}


void test_range_automatic::testRangeAutomaticDecreaseI()
{
    // Decreasing uses NOT hysteresis region
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    fireNewActualValues(10, withoutIaux);      // switch to 10A set I-Range to 10A
    fireNewActualValues(10, withoutIaux);      // extra interrupt
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);        // stay in I-Range 10A
    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    fireNewActualValues(5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);        // switch in I-Range 5A
    fireNewActualValues(5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in I-Range 5A
    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);      // switch in I-Range 2.5A
    fireNewActualValues(2.5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");
}

void test_range_automatic::checkRmsOverload()
{
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);      // switch off range automaic
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 1);
    m_testRunner->setVfComponent(rangeEntityId, UL1RangeComponent, "8V");
    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "10A");
    m_testRunner->setVfComponent(rangeEntityId, UAUXRangeComponent, "8V");

    TestSniffer sniffer;
    sniffer.sniffScpiIoServer(m_testRunner->getPcbServer(), TestSniffer::all);
    //sniffer.sniffDspVarWrites(m_testRunner->findAllDspInterfaceByEntityId(rangeEntityId), channelCountInpected);
    sniffer.sniffVeinChangeValues(m_testRunner->getVeinStorageDb(), QList<int>() << rangeEntityId);

    sniffer.addComment("Before overload");
    fireNewActualValues(6, withoutIaux);
    fireNewActualValues(6, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    TimeMachineForTest::getInstance()->processTimers(501);

    sniffer.addComment("Cause overload U");
    fireNewActualValues(10.1, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 1);

    TimeMachineForTest::getInstance()->processTimers(501);

    sniffer.addComment("Before range change"); // Interesting: Although range does not change we see lots of activity
    m_testRunner->setVfComponent(rangeEntityId, UL1RangeComponent, "250V");
    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "10A");
    m_testRunner->setVfComponent(rangeEntityId,"PAR_Overload", 0);
    //fireNewActualValues(10.1);
    //fireNewActualValues(10.1);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);

    QVERIFY(TestLogHelpers::compareAndLogOnDiffJsonSrc("serviceDumps/checkRmsOverload.json", sniffer.dump(), TEST_SRC_DIR));
}

void test_range_automatic::enableAndDisableRangeAutomatic()
{
    fireNewActualValues(0, withoutIaux);

    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV"); //unchanged
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "25mA"); //unchanged
}

void test_range_automatic::softOverloadWithRangeAutomatic()
{
    fireNewActualValues(4, withoutIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    //Introduce overload condition
    fireNewActualValues(15, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(15, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    //Remove overload condition
    fireNewActualValues(0.5, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(0.5, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "500mA");
}

void test_range_automatic::addAndSelectClamp()
{
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 0);

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IL1", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "100mA");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL2RangeComponent), "10A"); //default

    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C10A");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL2RangeComponent), "10A");
}

void test_range_automatic::selectClampThenRangeAutomatic()
{
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 0);

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IL1", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");

    fireNewActualValues(4, withoutIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C5A");

    fireNewActualValues(25, withoutIaux); //overload
    //After setting new range (above 8V, C5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(25, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C100A");

    fireNewActualValues(25, withoutIaux);
    //After setting new range (above 250V, C100A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(25, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C50A");
}

void test_range_automatic::addRemoveClamp()
{
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 0);

    // range automatic OFF
    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IL1", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "C50mA");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C50mA");

    m_testRunner->removeAllHotplugDevices();
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");//switches to max range

    // range automatic ON
    m_testRunner->addClamps(clampParams);
    TimeMachineObject::feedEventLoop();
    m_testRunner->setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");

    fireNewActualValues(4, withoutIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "C5A");

    m_testRunner->removeAllHotplugDevices();
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");//first switches to max

    fireNewActualValues(4, withoutIaux);//this interrupt is ignored
    fireNewActualValues(4, withoutIaux);//one more interrupt, as RangeAutomatic is called only after interrupt
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");
}

void test_range_automatic::checkPersitency()
{
    // At the time of writing range module writes config file on change of
    // range-grouping, change of range-automatic and user changing range
    fireNewActualValues(4, withIaux); // necessary to get reproducible results on range automatic on below

    bool allOK = true;
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 0); // this causes config save
    QByteArray dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpGroupingSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    fireNewActualValues(4, withIaux); // necessary to get reproducible results on range automatic on
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, RangeAutomaticComponent), 0);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1); // this causes config save
    TimeMachineObject::feedEventLoop();
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpAutomaticSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    // Following is about range alias "--" / name "0A" insanity:
    // shipped configuration has "0A" / config stored gets "--"
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 0); // with automatic on we cannot change range
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "--");

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IAUX", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    // We are interested in vein valid ranges PAR_Channel8Range -> "--"
    VeinStorage::AbstractDatabase *veinStorageDb = m_testRunner->getVeinStorageDb();
    QByteArray jsonDumped = VeinStorage::DumpJson::dumpToByteArray(veinStorageDb, QList<int>() << rangeEntityId);
    if (!TestLogHelpers::compareAndLogOnDiffJsonSrc("veinDumps/dumpInitialClamp.json", jsonDumped, TEST_SRC_DIR))
        allOK = false;

    // set valid / unset valid "--"
    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;
    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "--");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "--");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXUnset.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    // set valid / unset invalid "0A"
    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    m_testRunner->setVfComponent(rangeEntityId, IAUXRangeComponent, "0A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    QVERIFY(allOK);
}

void test_range_automatic::normalSineRmsOverloadWithRangeAutomatic()
{
    fireNewActualValues(0.05, withoutIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    //Introduce RMS overload
    fireNewActualValues(1, withoutIaux);
    //Extra interrupt needed after range change
    fireNewActualValues(1, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(1, withoutIaux);
    fireNewActualValues(1, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //new range
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "1.0A");
}

void test_range_automatic::abnormalSinePeakOverloadRangeAutomatic()
{
    fireNewActualValues(0.05, withoutIaux);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    //Introduce Peak overload only (special abnormal sine signal which has only peak overload)
    fireNewActualValues(0.05, 1, withoutIaux); //rms is still 0.05
    //Extra interrupt needed after range change
    fireNewActualValues(0.05, 1, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(0.05, 1, withoutIaux);
    fireNewActualValues(0.05, 1, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //new range
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "1.0A");
}

void test_range_automatic::rmsOverloadRangeAutomaticDC()
{
    fireNewActualValues(4, 4, withoutIaux); //Same RMS and Peak value, to imitate DC
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    //Introduce RMS overload
    fireNewActualValues(10, 10, withoutIaux);
    //Extra interrupt needed after range change
    fireNewActualValues(10, 10, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(10, 10, withoutIaux);
    fireNewActualValues(10, 10, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
}

void test_range_automatic::peakOverloadRangeAutomaticDC()
{
    fireNewActualValues(0.08, 0.08, withoutIaux); //Same RMS and Peak value
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");

    //Introduce Peak overload
    fireNewActualValues(0.08, 0.2, withoutIaux); //Generate a peak overload
    //Extra interrupt needed after range change
    fireNewActualValues(0.08, 0.2, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(0.08, 0.2, withoutIaux);
    fireNewActualValues(0.08, 0.2, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //Now we have the final ranges
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, IL1RangeComponent), "250mA");
}

void test_range_automatic::rangeAutomaticOnGroupingOff()
{
    QList<float> rmsVotageValues = QList<float>() << 200 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    m_testRunner->setVfComponent(rangeEntityId, RangeGroupingComponent, 0);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UAUXRangeComponent), "250V");

    rmsVotageValues = QList<float>() << 1 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    /*QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    TimeMachineObject::feedEventLoop();*/
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");    // After waiting time -> range decrease
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "250V");

    rmsVotageValues = QList<float>() << 0.1 << 5 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
}

void test_range_automatic::rangeAutomaticOnGroupingOn()
{
    QList<float> rmsVotageValues = QList<float>() << 200 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UAUXRangeComponent), "250V");

    rmsVotageValues = QList<float>() << 1 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "250V");

    rmsVotageValues = QList<float>() << 5 << 5 << 5 << 5 ;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL2RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UL3RangeComponent), "8V");
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, UAUXRangeComponent), "8V");
}

void test_range_automatic::canChangeRangeInitial()
{
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);
}

void test_range_automatic::canChangeRangeAfterAddingClampIAUX()
{
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IAUX", ClampTypeBasics::CL120A});
    m_testRunner->addClamps(clampParams);

    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), true);
}

void test_range_automatic::cannotChangeRangeAfterRangeAutomaticOn()
{
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), false);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    m_testRunner->setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);

    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(m_testRunner->getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);
}

static constexpr int rangeChannelCount = 8;

void test_range_automatic::fireNewActualValues(float rmsValue, bool includeIAux)
{
    TestDspInterfacePtr dspInterface = m_testRunner->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

    DemoDspValuesRange rangeValues(rangeChannelCount);
    for(int i = 0; i < rangeChannelCount; i++) {
        if ((i == 7) && !includeIAux)
            rangeValues.setRmsPeakDCValue(i, 0);
        else
            rangeValues.setRmsPeakDCValue(i, rmsValue);
    }
    dspInterface->fireActValInterrupt(rangeValues.getDspValues(), /* dummy */ 0);
    TimeMachineObject::feedEventLoop();
}

void test_range_automatic::fireDifferentVoltageValues(QList<float> rmsValues, bool includeIAux)
{
    TestDspInterfacePtr dspInterface = m_testRunner->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

    DemoDspValuesRange rangeValues(rangeChannelCount);
    for(int i = 0; i < rangeChannelCount; i++) {
        if ((i == 7) && !includeIAux)
            rangeValues.setRmsPeakDCValue(i, 0);
        else {
            rangeValues.setRmsPeakDCValue(0, rmsValues[0]);
            rangeValues.setRmsPeakDCValue(1, rmsValues[1]);
            rangeValues.setRmsPeakDCValue(2, rmsValues[2]);
            rangeValues.setRmsPeakDCValue(6, rmsValues[3]);
        }
    }
    dspInterface->fireActValInterrupt(rangeValues.getDspValues(), /* dummy */ 0);
    TimeMachineObject::feedEventLoop();
}

void test_range_automatic::fireNewActualValues(float rmsValue, float peakValue, bool includeIAux)
{
    TestDspInterfacePtr dspInterface =
        m_testRunner->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

    DemoDspValuesRange rangeValues(rangeChannelCount);
    for(int i = 0; i < rangeChannelCount; i++) {
        if ((i == 7) && !includeIAux)
            rangeValues.setRmsPeakDCValue(i, 0, 0);
        else
            rangeValues.setRmsPeakDCValue(i, rmsValue, peakValue);
    }
    dspInterface->fireActValInterrupt(rangeValues.getDspValues(), /* dummy */ 0);
    TimeMachineObject::feedEventLoop();
}

QStringList test_range_automatic::getCurrentRanges()
{
    QStringList ranges;

    for(int i = 0; i < rangeChannelCount; i++) {
        const QString componentName = QString("PAR_Channel%1Range").arg(i+1);
        ranges.append(m_testRunner->getVfComponent(rangeEntityId, componentName).toString());
    }
    return ranges;
}
