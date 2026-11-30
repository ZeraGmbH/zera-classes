#ifndef TEST_RANGE_AUTOMATIC_H
#define TEST_RANGE_AUTOMATIC_H

#include "modulemanagertestrunner.h"
#include <testlicensesystem.h>
#include <QObject>

class test_range_automatic : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void init();
    void cleanup();

    void defaultRangesAndSetting();
    void activeGroupingChangeSingleRange();
    void testRangeAutomatic();
    void testRangeAutomaticIncreaseU();
    void testRangeAutomaticDecreaseU();
    void testRangeAutomaticIncreaseLowRangesI();
    void testRangeAutomaticIncreaseHighRangesI();
    void testRangeAutomaticDecreaseI();

    void checkRmsOverload();

    void enableAndDisableRangeAutomatic();
    void softOverloadWithRangeAutomatic();
    void addAndSelectClamp();
    void selectClampThenRangeAutomatic();
    void addRemoveClamp();
    void checkPersitency();

    void normalSineRmsOverloadWithRangeAutomatic();
    void abnormalSinePeakOverloadRangeAutomatic();
    void rmsOverloadRangeAutomaticDC();
    void peakOverloadRangeAutomaticDC();

    /*void rangeAutomaticOnRangeDecrease();
    void rangeAutomaticOnRangeDecreasePartially();
    void timerForRangeDecreaseNull();*/
    void rangeAutomaticOnGroupingOff();
    void rangeAutomaticOnGroupingOn();

    void canChangeRangeInitial();
    void canChangeRangeAfterAddingClampIAUX();
    void cannotChangeRangeAfterRangeAutomaticOn();

private:
    void fireNewActualValues(float rmsValue, bool includeIAux);
    void fireDifferentVoltageValues(QList<float> rmsValues, bool includeIAux);
    void fireNewActualValues(float rmsValue, float peakValue, bool includeIAux);
    QStringList getCurrentRanges();

    std::unique_ptr<ModuleManagerTestRunner> m_testRunner;
    TestDspInterfacePtr m_rangeModuleMeasProgramDspInterface;

    static constexpr bool withIaux = true;
    static constexpr bool withoutIaux = false;
};

#endif // TEST_RANGE_AUTOMATIC_H
