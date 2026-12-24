#include "test_range_scpi.h"
#include "scpimodulenetclientblocked.h"
#include "scpimodule.h"
#include <timemachineobject.h>
#include <timerfactoryqtfortest.h>
#include <timemachinefortest.h>
#include <QSignalSpy>
#include <QTest>

QTEST_MAIN(test_range_scpi)

constexpr int rangeChangeDelay = 100;

void test_range_scpi::initTestCase()
{
    qputenv("QT_FATAL_CRITICALS", "1");
    TimerFactoryQtForTest::enableTest();
}

void test_range_scpi::scpiQueryAndCommand()
{
    // We put all in here to save time - starting module-manager takes
    // significant amount of time and if one fails trouble is near anyway...
    ModuleManagerTestRunner testRunner(":/session-range-scpi.json");
    ScpiModuleNetClientBlocked client;

    // initial state queries
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:GROUPING?"), "1");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:RNGAUTO?"), "0");
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE:CATALOG?"), "250V;8V;100mV");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE:CATALOG?"), "10A;5A;2.5A;1.0A;500mA;250mA;100mA;50mA;25mA");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IAUX:RANGE:CATALOG?"), "--");
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE?"), "250V");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE?"), "10A");
    QCOMPARE(client.sendReceive("SENSE:RNG1:OVERLOAD?"), "0");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:ENABLEIGNORERMSVAL?"), "0");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:UL1:INVERTPHASE?"), "0");

    // set valid ranges currently active again
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE 250V;|*OPC?"), "+1");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE 10A;|*OPC?"), "+1");
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE 250V;|*STB?"), "+0");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE 10A;|*STB?"), "+0");

    // set valid grouping / automatic again
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:GROUPING 1;|*OPC?"), "+1");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:RNGAUTO 0;|*OPC?"), "+1");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:GROUPING 1;|*STB?"), "+0");
    QCOMPARE(client.sendReceive("CONFIGURATION:RNG1:RNGAUTO 0;|*STB?"), "+0");

    // change to valid ranges
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE 8V;|*OPC?"), "+1");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE 5A;|*OPC?"), "+1");

    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE 8V;|*STB?"), "+0");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE 5A;|*STB?"), "+0");

    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE 8V;|*OPC?|*STB?"), "+1+0"); // Hmm where is \n?
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE 5A;|*OPC?|*STB?"), "+1+0");

    // set invalid ranges
    QCOMPARE(client.sendReceive("SENSE:RNG1:UL1:RANGE FOO;|*STB?"), "+4");
    QCOMPARE(client.sendReceive("*CLS|*STB?"), "+0");
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL1:RANGE BAR;|*STB?"), "+4");
    QCOMPARE(client.sendReceive("*CLS|*STB?"), "+0");
}

void test_range_scpi::rangeChangeWithDelay()
{
    ModuleManagerTestRunner testRunner(":/session-range-scpi.json");
    testRunner.setRangeGetSetDelay(rangeChangeDelay);

    SCPIMODULE::cSCPIModule *scpiModule = qobject_cast<SCPIMODULE::cSCPIModule*>(testRunner.getModule(9999));
    QVERIFY(scpiModule != nullptr);
    SCPIMODULE::ScpiTestClient scpiClient(scpiModule);
    scpiClient.sendScpiCmds("CONFIGURATION:RNG1:GROUPING 0;");
    TimeMachineObject::feedEventLoop();

    QSignalSpy spyScpiAnswer(&scpiClient, &SCPIMODULE::ScpiTestClient::sigScpiResponseSorted);

    // check initial range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer[0][0], "250V");


    // set existing range again
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 250V;");
    TimeMachineObject::feedEventLoop(); //No delay needed, this request doesn't reach services, range-module handles it
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "");

    // check range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "250V");


    // set a range different than existing
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 8V;");
    TimeMachineForTest::getInstance()->processTimers(rangeChangeDelay);
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "");

    // check range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "8V");


    // set range different than existing twice, back to back same request
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 250V;");
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 250V;");
    QCOMPARE(scpiClient.getUnhandledResponses(), 2);
    TimeMachineObject::feedEventLoop();
    // The 2nd request doesn't reach services, range-module handles it with dummy notification
    QCOMPARE(scpiClient.getUnhandledResponses(), 1);
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "");
    TimeMachineForTest::getInstance()->processTimers(rangeChangeDelay);
    QCOMPARE(spyScpiAnswer.count(), 2);
    QCOMPARE(spyScpiAnswer[1][0], "");

    // check range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer[0][0], "250V");


    // 1st request: Change to a different range
    // 2nd request: Change to a different range (while request 1 is not yet processed)
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 8V;");
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 100mV;");
    TimeMachineForTest::getInstance()->processTimers(rangeChangeDelay);
    // We receive response of second range set first
    QCOMPARE(scpiClient.getUnhandledResponses(), 1);
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "");
    TimeMachineForTest::getInstance()->processTimers(rangeChangeDelay);
    QCOMPARE(spyScpiAnswer.count(), 2);
    QCOMPARE(spyScpiAnswer[1][0], "");

    // check range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer[0][0], "100mV");


    // 1st request: Change to a different range
    // 2nd request: Change to an existing range (while request 1 is not yet processed)
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 250V;");
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE 100mV;");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(scpiClient.getUnhandledResponses(), 1); //2nd request handled by range-module, no delay
    QCOMPARE(spyScpiAnswer.count(), 1);
    QCOMPARE(spyScpiAnswer[0][0], "");
    TimeMachineForTest::getInstance()->processTimers(rangeChangeDelay);
    QCOMPARE(spyScpiAnswer.count(), 2); // 1st request sent to services, response with delay
    QCOMPARE(spyScpiAnswer[1][0], "");

    // check range
    spyScpiAnswer.clear();
    scpiClient.sendScpiCmds("SENSE:RNG1:UL1:RANGE?");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(spyScpiAnswer[0][0], "250V");
}

void test_range_scpi::catalogChangeOnScpiByClamp()
{
    ModuleManagerTestRunner testRunner(":/session-range-scpi.json");
    ScpiModuleNetClientBlocked client;

    QCOMPARE(client.sendReceive("SENSE:RNG1:IAUX:RANGE:CATALOG?"), "--");

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IAUX", ClampTypeBasics::CL120A});
    testRunner.addClamps(clampParams);
    QCOMPARE(client.sendReceive("SENSE:RNG1:IAUX:RANGE:CATALOG?"), "C100A;C50A;C10A;C5A;C1A;C500mA;C100mA;C50mA;C10mA;--");
    testRunner.removeAllHotplugDevices();
}

void test_range_scpi::catalogChangeOnScpiByAdjMode()
{
    ModuleManagerTestRunner testRunner(":/session-range-scpi.json");
    ScpiModuleNetClientBlocked client;
    Zera::cPCBInterface pcbInterface;
    const NetworkConnectionInfo netInfo("127.0.0.1", 6307);
    pcbInterface.setClientSuperSmart(netInfo, VeinTcp::MockTcpNetworkFactory::create());

    QCOMPARE(client.sendReceive("SENSE:RNG1:IL3:RANGE:CATALOG?"), "10A;5A;2.5A;1.0A;500mA;250mA;100mA;50mA;25mA");

    pcbInterface.setMMode("ADJ");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL3:RANGE:CATALOG?"), "10A;5A;2.5A;1.0A;500mA;250mA;100mA;50mA;25mA;8V;5V;2V;1V;500mV;200mV;100mV;50mV;20mV;10mV;5mV;2mV");

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IL3", ClampTypeBasics::CL120A});
    testRunner.addClamps(clampParams);
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL3:RANGE:CATALOG?"), "C100A;C50A;C10A;C5A;C1A;C500mA;C100mA;C50mA;C10mA;10A;5A;2.5A;1.0A;500mA;250mA;100mA;50mA;25mA;8V;5V;2V;1V;500mV;200mV;100mV;50mV;20mV;10mV;5mV;2mV");

    pcbInterface.setMMode("AC");
    TimeMachineObject::feedEventLoop();
    QCOMPARE(client.sendReceive("SENSE:RNG1:IL3:RANGE:CATALOG?"), "C100A;C50A;C10A;C5A;C1A;C500mA;C100mA;C50mA;C10mA;10A;5A;2.5A;1.0A;500mA;250mA;100mA;50mA;25mA");

    testRunner.removeAllHotplugDevices();
}

void test_range_scpi::catalogChangeOnScpiByClampMultipleClients()
{
    ModuleManagerTestRunner testRunner(":/session-range-scpi.json");
    SCPIMODULE::ScpiTestClient client1(getScpiModule(testRunner));
    SCPIMODULE::ScpiTestClient client2(getScpiModule(testRunner));

    QCOMPARE(sendReceive(client1, "SENSE:RNG1:IAUX:RANGE:CATALOG?"), "--");
    QCOMPARE(sendReceive(client2, "SENSE:RNG1:UAUX:RANGE:CATALOG?"), "250V;8V;100mV");
    QCOMPARE(sendReceive(client2, "SENSE:RNG1:IAUX:RANGE:CATALOG?"), "--");

    QList<AbstractMockAllServices::clampParam> clampParams;
    clampParams.append({"IAUX", ClampTypeBasics::CL120A});
    testRunner.addClamps(clampParams);
    QCOMPARE(sendReceive(client1, "SENSE:RNG1:IAUX:RANGE:CATALOG?"), "C100A;C50A;C10A;C5A;C1A;C500mA;C100mA;C50mA;C10mA;--");
    QCOMPARE(sendReceive(client2, "SENSE:RNG1:UAUX:RANGE:CATALOG?"), "250V;8V;100mV");
    QCOMPARE(sendReceive(client2, "SENSE:RNG1:IAUX:RANGE:CATALOG?"), "C100A;C50A;C10A;C5A;C1A;C500mA;C100mA;C50mA;C10mA;--");

    QCOMPARE(client1.getUnhandledResponses(), 0);
    QCOMPARE(client2.getUnhandledResponses(), 0);
    QCOMPARE(client1.getAllHandledResponseCount(), 2);
    QCOMPARE(client2.getAllHandledResponseCount(), 4);
    testRunner.removeAllHotplugDevices();
}

SCPIMODULE::cSCPIModule *test_range_scpi::getScpiModule(ModuleManagerTestRunner &testRunner)
{
    return qobject_cast<SCPIMODULE::cSCPIModule*>(testRunner.getModule(9999));
}

QString test_range_scpi::sendReceive(SCPIMODULE::ScpiTestClient &client, const QString &scpi, bool removeLineFeedOnReceive)
{
    return client.sendReceiveNotSorted(scpi, removeLineFeedOnReceive);
}
