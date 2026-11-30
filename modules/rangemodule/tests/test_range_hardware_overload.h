#ifndef TEST_RANGE_HARDWARE_OVERLOAD_H
#define TEST_RANGE_HARDWARE_OVERLOAD_H

#include "modulemanagertestrunner.h"

// The idea of this test is to record behaviour on hardware overload (as found in COM5003)
// We found that hardware overload is more ore less ignored. That scared initially but after
// reading commit da3d80c05e8d730360d56fc40d4b33309256be02 and further talks we face the following
// situation:
// * Hardware overload protection is slow - not only when switching on ramped
// * Hardware overload protection is not designed to survive high currents!!!
// * Software overload protection has saved device (with sources ramping current)
//
// =>
// * Hardware protection is unreliable and activation is to avoid
// * Software has the task of saving device => One reason more to not add undetected regressions...

class test_range_hardware_overload : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void init();
    void cleanup();

    void noRangeAutoNoRangeGroupingNoActualValues();
    void noRangeAutoNoRangeGroupingWithActualValues();
    void noRangeAutoNoRangeGroupingWithActualValuesChangeRange();

private:
    void fireActualValues(const TestDspInterfacePtr &dspInterfaceProg, double uRms, double iRms, double frequency);

    std::unique_ptr<ModuleManagerTestRunner> m_testRunner;
    TestDspInterfacePtr m_sampleDspInterfaceProg;
    TestDspInterfacePtr m_sampleDspInterfaceObserv;
    TestDspInterfacePtr m_sampleDspInterfaceAdj;
};

#endif // TEST_RANGE_HARDWARE_OVERLOAD_H
