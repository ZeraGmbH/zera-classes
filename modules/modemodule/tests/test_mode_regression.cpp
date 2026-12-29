#include "test_mode_regression.h"
#include "modulemanagertestrunner.h"
#include <testloghelpers.h>
#include <QTest>

QTEST_MAIN(test_mode_regression)

static int constexpr modeEntityId = 1000;

void test_mode_regression::dumpDspSetup()
{
    ModuleManagerTestRunner testRunner(":/sessions/minimal.json");
    TestDspInterfacePtr modeDspInterface = testRunner.findDspInterfaceByEntityId(modeEntityId);

    QString measProgramDumped = TestLogHelpers::dump(modeDspInterface->dumpAll(true));
    QVERIFY(TestLogHelpers::compareAndLogOnDiffJsonSrc("dspSourceDumps/dumpMeasProgram.json", measProgramDumped, TEST_SRC_DIR));
}
