#include "test_range_automatic.h"
#include "demodspvaluesrange.h"
#include "vf_client_component_setter.h"
#include <mocktcpnetworkfactory.h>
#include <testfactoryi2cctrl.h>
#include "testfactoryzdspsupport.h"
#include <tcpnetworkfactory.h>
#include <clamp.h>
#include <timemachinefortest.h>
#include <timerfactoryqtfortest.h>
#include <testloghelpers.h>
#include <xmldocumentcompare.h>
#include <vs_dumpjson.h>
#include <QDir>
#include <QTest>

QTEST_MAIN(test_range_automatic)

static int constexpr waitingTimeForRangeDecrease = 3000;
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
    m_tcpFactory = VeinTcp::MockTcpNetworkFactory::create();
    TimerFactoryQtForTest::enableTest();
    setupServices();
}

void test_range_automatic::init()
{
    TimeMachineForTest::reset();
    TestLogHelpers::copyFile(":/mt310s2-rangemodule.xml", tmpConf);

    m_licenseSystem = std::make_unique<TestLicenseSystem>();
    m_serviceInterfaceFactory = std::make_shared<TestFactoryServiceInterfaces>();
    m_modmanSetupFacade = std::make_unique<ModuleManagerSetupFacade>(m_licenseSystem.get());
    m_modMan = std::make_unique<TestModuleManager>(m_modmanSetupFacade.get(),
                                                   m_serviceInterfaceFactory,
                                                   m_tcpFactory);

    m_modMan->loadAllAvailableModulePlugins();
    m_modMan->setupConnections();
    m_modMan->loadSession(":/session-minimal-on-tmp.json");
    m_modMan->waitUntilModulesAreReady();
}

void test_range_automatic::cleanup()
{
    QDir dir(tmpPath);
    dir.removeRecursively();

    m_modMan->destroyModulesAndWaitUntilAllShutdown();
    m_modMan = nullptr;
    TimeMachineObject::feedEventLoop();
    m_modmanSetupFacade = nullptr;
    m_serviceInterfaceFactory = nullptr;
    m_licenseSystem = nullptr;
    m_testPcbServer->removeAllClamps();
    TimeMachineObject::feedEventLoop();
}

void test_range_automatic::cleanupTestCase()
{
    m_dspServer = nullptr;
    m_testPcbServer = nullptr;
    TimeMachineObject::feedEventLoop();
    m_resmanServer = nullptr;
    TimeMachineObject::feedEventLoop();
}

void test_range_automatic::defaultRangesAndSetting()
{
    QCOMPARE(getCurrentRanges(), QStringList() << "250V" << "250V" << "250V" << "10A" << "10A" << "10A" << "250V" << "--");
}

void test_range_automatic::activeGroupingChangeSingleRange()
{
    m_testPcbServer->addClamp(cClamp::CL120A, "IAUX");
    TimeMachineObject::feedEventLoop();

    // Initial state with grouping
    setVfComponent(rangeEntityId, RangeGroupingComponent, 1);
    QCOMPARE(getCurrentRanges(), QStringList() << "250V" << "250V" << "250V" << "10A" << "10A" << "10A" << "250V" << "--");

    setVfComponent(rangeEntityId, UL1RangeComponent, "100mV");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "250V" << "--");

    setVfComponent(rangeEntityId, UL2RangeComponent, "8V");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "10A" << "10A" << "10A" << "250V" << "--");

    setVfComponent(rangeEntityId, UAUXRangeComponent, "8V");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "10A" << "10A" << "10A" << "8V" << "--");

    setVfComponent(rangeEntityId, UL3RangeComponent, "100mV");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "8V" << "--");

    setVfComponent(rangeEntityId, IAUXRangeComponent, "C100A");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "10A" << "10A" << "10A" << "8V" << "C100A");

    setVfComponent(rangeEntityId, IL1RangeComponent, "25mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "25mA" << "25mA" << "25mA" << "8V" << "C100A");

    setVfComponent(rangeEntityId, IL2RangeComponent, "100mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "100mA" << "100mA" << "100mA" << "8V" << "C100A");

    setVfComponent(rangeEntityId, IL3RangeComponent, "250mA");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "250mA" << "250mA" << "250mA" << "8V" << "C100A");

    setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "100mV" << "100mV" << "100mV" << "250mA" << "250mA" << "250mA" << "8V" << "C50A");
}

void test_range_automatic::testRangeAutomatic()
{
    fireNewActualValues(4, withIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(0, withIaux);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle.
    //So, fire an extra interrupt.
    fireNewActualValues(0, withIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(15, withIaux);
    //After setting new range (above 100mV, 25mA), all range related processing is disabled for 1 Actual value interrupt cycle.
    //So, fire an extra interrupt.
    fireNewActualValues(15, withIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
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
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();                                                             // range decrease from 250V to 100mV
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");

    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withIaux);      // stay in U-Range 100mV
    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withIaux);      // extra interrupt
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");

    fireNewActualValues(0.1 * ovrRejectionFactor * outsideRangeLimit, withIaux);    // switch in U-Range 8V
    fireNewActualValues(0.1 * ovrRejectionFactor * outsideRangeLimit, withIaux);    // extra interrupt
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(8 * ovrRejectionFactor * midOfHysteresis, withIaux);        // stay in U-Range 8V
    fireNewActualValues(8 * ovrRejectionFactor * midOfHysteresis, withIaux);        // extra interrupt
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(8 * ovrRejectionFactor * outsideRangeLimit, withIaux);      // switch in U-Range to 250V
    fireNewActualValues(8 * ovrRejectionFactor * outsideRangeLimit, withIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
}


void test_range_automatic::testRangeAutomaticDecreaseU()
{
    // Decreasing uses NOT hysteresis region
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    fireNewActualValues(250, withoutIaux);     // switch to 250V set U-Range to 250V
    fireNewActualValues(250, withoutIaux);     // extra interrupt
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");

    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);       // stay in U-Range 250V
    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);       // extra interrupt
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");

    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);        // switch in U-Range 8V
    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in U-Range 8V
    fireNewActualValues(0.1 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);      // switch in U-Range 0.1V
    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
}


void test_range_automatic::testRangeAutomaticIncreaseLowRangesI()
{
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    // test hysteresis from range 25mA up to 100mA
    fireNewActualValues(0, withoutIaux);         // switch to 25mA range
    fireNewActualValues(0, withoutIaux);         // extra interrupt
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(0.025 * ovrRejectionFactor * midOfHysteresis, withoutIaux);    // stay in I-Range 25mA
    fireNewActualValues(0.025 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);  // switch in I-Range 50mA
    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    fireNewActualValues(0.05 * ovrRejectionFactor * midOfHysteresis, withoutIaux);     // stay in I-Range 50mA
    fireNewActualValues(0.05 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    fireNewActualValues(0.05 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);   // switch in I-Range 100mA
    fireNewActualValues(0.05 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");
}


void test_range_automatic::testRangeAutomaticIncreaseHighRangesI()
{
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    // test hysteresis from range 2.5A up to 10A
    fireNewActualValues(2, withoutIaux);     // switch to 2.5A range
    fireNewActualValues(2, withoutIaux);     // extra interrupt
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in I-Range 2.5A
    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);    // switch in I-Range 5A
    fireNewActualValues(2.5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);        // stay in I-Range 5A
    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);      // switch in I-Range 10A
    fireNewActualValues(5 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
}


void test_range_automatic::testRangeAutomaticDecreaseI()
{
    // Decreasing uses NOT hysteresis region
    // Logic of hysteresis to stay in range needs this conditions
    // (rms > Urvalue_range * ovrRejectionFactor * enterRangeLimit) && (rms < Urvalue_range * ovrRejectionFactor * keepRangeLimit)

    fireNewActualValues(10, withoutIaux);      // switch to 10A set I-Range to 10A
    fireNewActualValues(10, withoutIaux);      // extra interrupt
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);        // stay in I-Range 10A
    fireNewActualValues(5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    fireNewActualValues(5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);        // switch in I-Range 5A
    fireNewActualValues(5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);      // stay in I-Range 5A
    fireNewActualValues(2.5 * ovrRejectionFactor * midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    fireNewActualValues(2.5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);      // switch in I-Range 2.5A
    fireNewActualValues(2.5 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "2.5A");
}

void test_range_automatic::checkRmsOverload()
{
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);      // switch off range automaic
    setVfComponent(rangeEntityId, RangeGroupingComponent, 1);
    setVfComponent(rangeEntityId, UL1RangeComponent, "8V");
    setVfComponent(rangeEntityId, IL1RangeComponent, "10A");
    setVfComponent(rangeEntityId, UAUXRangeComponent, "8V");

    fireNewActualValues(6, withoutIaux);
    fireNewActualValues(6, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(10.1, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 1);

    setVfComponent(rangeEntityId, UL1RangeComponent, "250V");
    setVfComponent(rangeEntityId, IL1RangeComponent, "10A");
    setVfComponent(rangeEntityId,"PAR_Overload", 0);
    //fireNewActualValues(10.1);
    //fireNewActualValues(10.1);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
}

void test_range_automatic::enableAndDisableRangeAutomatic()
{
    fireNewActualValues(0, withoutIaux);

    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV"); //unchanged
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA"); //unchanged
}

void test_range_automatic::softOverloadWithRangeAutomatic()
{
    fireNewActualValues(4, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    //Introduce overload condition
    fireNewActualValues(15, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(15, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    //Remove overload condition
    fireNewActualValues(0.5, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    //After setting new range (above 8V, 5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(0.5, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "500mA");
}

void test_range_automatic::addAndSelectClamp()
{
    setVfComponent(rangeEntityId, RangeGroupingComponent, 0);
    m_testPcbServer->addClamp(cClamp::CL120A, "IL1");
    TimeMachineObject::feedEventLoop();

    setVfComponent(rangeEntityId, IL1RangeComponent, "100mA");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");
    QCOMPARE(getVfComponent(rangeEntityId, IL2RangeComponent), "10A"); //default

    setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C10A");
    QCOMPARE(getVfComponent(rangeEntityId, IL2RangeComponent), "10A");
}

void test_range_automatic::selectClampThenRangeAutomatic()
{
    setVfComponent(rangeEntityId, RangeGroupingComponent, 0);
    m_testPcbServer->addClamp(cClamp::CL120A, "IL1");
    TimeMachineObject::feedEventLoop();
    setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");

    fireNewActualValues(4, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C5A");

    fireNewActualValues(25, withoutIaux); //overload
    //After setting new range (above 8V, C5A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(25, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, "PAR_Overload"), 0);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C100A");

    fireNewActualValues(25, withoutIaux);
    //After setting new range (above 250V, C100A), all range related processing is disabled for 1 Actual value interrupt cycle
    //So, fire an extra interrupt.
    fireNewActualValues(25, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C50A");
}

void test_range_automatic::addRemoveClamp()
{
    setVfComponent(rangeEntityId, RangeGroupingComponent, 0);

    // range automatic OFF
    m_testPcbServer->addClamp(cClamp::CL120A, "IL1");
    TimeMachineObject::feedEventLoop();
    setVfComponent(rangeEntityId, IL1RangeComponent, "C50mA");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C50mA");

    m_testPcbServer->removeAllClamps();
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");//switches to max range

    // range automatic ON
    m_testPcbServer->addClamp(cClamp::CL120A, "IL1");
    TimeMachineObject::feedEventLoop();
    setVfComponent(rangeEntityId, IL1RangeComponent, "C10A");

    fireNewActualValues(4, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "C5A");

    m_testPcbServer->removeAllClamps();
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");//first switches to max

    fireNewActualValues(4, withoutIaux);//this interrupt is ignored
    fireNewActualValues(4, withoutIaux);//one more interrupt, as RangeAutomatic is called only after interrupt
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");
}

void test_range_automatic::checkPersitency()
{
    // At the time of writing range module writes config file on change of
    // range-grouping, change of range-automatic and user changing range
    fireNewActualValues(4, withIaux); // necessary to get reproducible results on range automatic on below

    bool allOK = true;
    QCOMPARE(getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    setVfComponent(rangeEntityId, RangeGroupingComponent, 0); // this causes config save
    QByteArray dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpGroupingSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    fireNewActualValues(4, withIaux); // necessary to get reproducible results on range automatic on
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, RangeAutomaticComponent), 0);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1); // this causes config save
    TimeMachineObject::feedEventLoop();
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpAutomaticSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    // Following is about range alias "--" / name "0A" insanity:
    // shipped configuration has "0A" / config stored gets "--"
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 0); // with automatic on we cannot change range
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "--");
    m_testPcbServer->addClamp(cClamp::CL120A, "IAUX");
    TimeMachineObject::feedEventLoop();

    // We are interested in vein valid ranges PAR_Channel8Range -> "--"
    VeinStorage::AbstractDatabase *veinStorageDb = m_modmanSetupFacade->getStorageSystem()->getDb();
    QByteArray jsonDumped = VeinStorage::DumpJson::dumpToByteArray(veinStorageDb, QList<int>() << rangeEntityId);
    if (!TestLogHelpers::compareAndLogOnDiffJsonSrc("veinDumps/dumpInitialClamp.json", jsonDumped, TEST_SRC_DIR))
        allOK = false;

    // set valid / unset valid "--"
    setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;
    setVfComponent(rangeEntityId, IAUXRangeComponent, "--");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "--");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXUnset.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    // set valid / unset invalid "0A"
    setVfComponent(rangeEntityId, IAUXRangeComponent, "C50A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    setVfComponent(rangeEntityId, IAUXRangeComponent, "0A");
    QCOMPARE(getCurrentRanges(), QStringList() << "8V" << "8V" << "8V" << "5A" << "5A" << "5A" << "8V" << "C50A");
    dumped = TestLogHelpers::loadFile(tmpConf);
    if (!XmlDocumentCompare::compareXmlSrc("configDumps/dumpIAUXSet.xml", dumped, TEST_SRC_DIR))
        allOK = false;

    QVERIFY(allOK);
}

void test_range_automatic::normalSineRmsOverloadWithRangeAutomatic()
{
    fireNewActualValues(0.05, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    //Introduce RMS overload
    fireNewActualValues(1, withoutIaux);
    //Extra interrupt needed after range change
    fireNewActualValues(1, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(1, withoutIaux);
    fireNewActualValues(1, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //new range
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "1.0A");
}

void test_range_automatic::abnormalSinePeakOverloadRangeAutomatic()
{
    fireNewActualValues(0.05, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");

    //Introduce Peak overload only (special abnormal sine signal which has only peak overload)
    fireNewActualValues(0.05, 1, withoutIaux); //rms is still 0.05
    //Extra interrupt needed after range change
    fireNewActualValues(0.05, 1, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(0.05, 1, withoutIaux);
    fireNewActualValues(0.05, 1, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //new range
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "1.0A");
}

void test_range_automatic::rmsOverloadRangeAutomaticDC()
{
    fireNewActualValues(4, 4, withoutIaux); //Same RMS and Peak value, to imitate DC
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "5A");

    //Introduce RMS overload
    fireNewActualValues(10, 10, withoutIaux);
    //Extra interrupt needed after range change
    fireNewActualValues(10, 10, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(10, 10, withoutIaux);
    fireNewActualValues(10, 10, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
}

void test_range_automatic::peakOverloadRangeAutomaticDC()
{
    fireNewActualValues(0.08, 0.08, withoutIaux); //Same RMS and Peak value
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "100mA");

    //Introduce Peak overload
    fireNewActualValues(0.08, 0.2, withoutIaux); //Generate a peak overload
    //Extra interrupt needed after range change
    fireNewActualValues(0.08, 0.2, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V"); //After overload we go to max ranges
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(0.08, 0.2, withoutIaux);
    fireNewActualValues(0.08, 0.2, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V"); //Now we have the final ranges
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "250mA");
}

/*void test_range_automatic::rangeAutomaticOnRangeDecrease()
{
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    fireNewActualValues(0, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease-1);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    TimeMachineForTest::getInstance()->processTimers(1);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    float rms = 0.025 * ovrRejectionFactor * outsideRangeLimit;
    fireNewActualValues(rms, withoutIaux);
    //After setting new range, all range related processing is disabled for 1 Actual value interrupt cycle.
    //So, fire an extra interrupt.
    fireNewActualValues(rms, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");
}

void test_range_automatic::rangeAutomaticOnRangeDecreasePartially()
{
    float rms = 0.025 * ovrRejectionFactor * outsideRangeLimit;
    fireNewActualValues(rms, withoutIaux);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A"); // if timer expires -> IL1RangeComponent == 50mA

    fireNewActualValues(0, withoutIaux);
    fireNewActualValues(0, withoutIaux);
    //Lower actValues makes the timer starts again
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "25mA");

    //Increase range to 10A
    fireNewActualValues(15, withIaux);
    fireNewActualValues(15, withIaux);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");

    fireNewActualValues(0, withoutIaux);
    fireNewActualValues(0, withoutIaux);
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A"); // if timer expires -> IL1RangeComponent == 25mA

    //new actValues -> IL1RangeComponent = 50 mA (timer restarts)
    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    fireNewActualValues(0.025 * ovrRejectionFactor * outsideRangeLimit, withoutIaux);
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "10A");
    TimeMachineForTest::getInstance()->processTimers(waitingTimeForRangeDecrease /2);
    QCOMPARE(getVfComponent(rangeEntityId, IL1RangeComponent), "50mA");
}

void test_range_automatic::timerForRangeDecreaseNull()
{
    setVfComponent(rangeEntityId, "PAR_RangeTimer", 0);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);
    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    fireNewActualValues(8 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineForTest::getInstance()->processTimers(1);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");

    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);      // switch in U-Range 0.1V
    fireNewActualValues(0.1 * ovrRejectionFactor * enterRangeLimit, withoutIaux);
    TimeMachineForTest::getInstance()->processTimers(1);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");

    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);
    fireNewActualValues(8 * ovrRejectionFactor *  midOfHysteresis, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
}*/

void test_range_automatic::rangeAutomaticOnGroupingOff()
{
    QList<float> rmsVotageValues = QList<float>() << 200 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    setVfComponent(rangeEntityId, RangeGroupingComponent, 0);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UAUXRangeComponent), "250V");

    rmsVotageValues = QList<float>() << 1 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    /*QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    TimeMachineObject::feedEventLoop();*/
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");    // After waiting time -> range decrease
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "250V");

    rmsVotageValues = QList<float>() << 0.1 << 5 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "100mV");
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
}

void test_range_automatic::rangeAutomaticOnGroupingOn()
{
    QList<float> rmsVotageValues = QList<float>() << 200 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    QCOMPARE(getVfComponent(rangeEntityId, RangeGroupingComponent), 1);
    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UL3RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UAUXRangeComponent), "250V");

    rmsVotageValues = QList<float>() << 1 << 210 << 220 << 220;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "250V");
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "250V");

    rmsVotageValues = QList<float>() << 5 << 5 << 5 << 5 ;
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    fireDifferentVoltageValues(rmsVotageValues, withoutIaux);
    TimeMachineObject::feedEventLoop();
    QCOMPARE(getVfComponent(rangeEntityId, UL1RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, UL2RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, UL3RangeComponent), "8V");
    QCOMPARE(getVfComponent(rangeEntityId, UAUXRangeComponent), "8V");
}

void test_range_automatic::canChangeRangeInitial()
{
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);
}

void test_range_automatic::canChangeRangeAfterAddingClampIAUX()
{
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    m_testPcbServer->addClamp(cClamp::CL120A, "IAUX");
    TimeMachineObject::feedEventLoop();

    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), true);
}

void test_range_automatic::cannotChangeRangeAfterRangeAutomaticOn()
{
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    setVfComponent(rangeEntityId, RangeAutomaticComponent, 1);

    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), false);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);

    setVfComponent(rangeEntityId, RangeAutomaticComponent, 0);

    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel1UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel2UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel3UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel4UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel5UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel6UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel7UserCanChange"), true);
    QCOMPARE(getVfComponent(rangeEntityId, "INF_Channel8UserCanChange"), false);
}

void test_range_automatic::setupServices()
{
    m_resmanServer = std::make_unique<ResmanRunFacade>(m_tcpFactory);
    TimeMachineObject::feedEventLoop();
    m_testPcbServer = std::make_unique<TestServerForSenseInterfaceMtxxxs2>(std::make_shared<TestFactoryI2cCtrl>(true), m_tcpFactory);
    m_dspServer = std::make_unique<MockZdsp1d>(std::make_shared<TestFactoryZdspSupport>(), m_tcpFactory);
    TimeMachineObject::feedEventLoop();
}

static constexpr int rangeChannelCount = 8;

void test_range_automatic::fireNewActualValues(float rmsValue, bool includeIAux)
{
    TestDspInterfacePtr dspInterface = m_serviceInterfaceFactory->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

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
    TestDspInterfacePtr dspInterface = m_serviceInterfaceFactory->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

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
        m_serviceInterfaceFactory->findDspInterfaceByType(INJECT_RANGE_PROGRAM);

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

void test_range_automatic::setVfComponent(int entityId, QString componentName, QVariant newValue)
{
    QVariant oldValue = getVfComponent(entityId, componentName);
    QEvent* event = VfClientComponentSetter::generateEvent(entityId, componentName, oldValue, newValue);
    emit m_modmanSetupFacade->getStorageSystem()->sigSendEvent(event); // could be any event system
    TimeMachineObject::feedEventLoop();
}

QVariant test_range_automatic::getVfComponent(int entityId, QString componentName)
{
    return m_modmanSetupFacade->getStorageSystem()->getDb()->getStoredValue(entityId, componentName);
}

QStringList test_range_automatic::getCurrentRanges()
{
    QStringList ranges;

    for(int i = 0; i < rangeChannelCount; i++) {
        const QString componentName = QString("PAR_Channel%1Range").arg(i+1);
        ranges.append(getVfComponent(rangeEntityId, componentName).toString());
    }
    return ranges;
}
