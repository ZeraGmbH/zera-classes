#include "test_uint32expander.h"
#include "uint32bitexpander.h"
#include <timerfactoryqtfortest.h>
#include <timemachinefortest.h>
#include <QTest>

QTEST_MAIN(test_uint32expander)

void test_uint32expander::initTestCase()
{
    TimerFactoryQtForTest::enableTest();
}

void test_uint32expander::init()
{
    TimeMachineForTest::reset();
}

void test_uint32expander::initZero()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    QCOMPARE(expander.getActualExpanded64(), 0);
}

void test_uint32expander::setValueOnce()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(42);
    QCOMPARE(expander.getActualExpanded64(), 42);
}

void test_uint32expander::setValueTwiceWithoutOverflow()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(1);
    expander.setActual32(2);
    QCOMPARE(expander.getActualExpanded64(), 2);
}

void test_uint32expander::setValueTwiceWithoutOverflowEqual()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(42);
    expander.setActual32(42);
    QCOMPARE(expander.getActualExpanded64(), 42);
}

void test_uint32expander::setValueTwiceWithOverflow()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 42);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 3);

    const quint64 expected = (1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 3;
    QCOMPARE(expander.getActualExpanded64(), expected);
}

void test_uint32expander::setValueTwiceWithOverflowRejected()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(42);
    expander.setActual32(3);

    QCOMPARE(expander.getActualExpanded64(), 3);
}

void test_uint32expander::setValueMultipleOverflow()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 42);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 41);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 40);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 39);

    const quint64 expected = 3*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 39;
    QCOMPARE(expander.getActualExpanded64(), expected);
}

void test_uint32expander::setValueTwiceWithOverflowThenReset()
{
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    UInt32BitExpander expander;

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 42);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 3);

    const quint64 expected = (1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 3;
    QCOMPARE(expander.getActualExpanded64(), expected);

    expander.resetForNextPeriod();
    QCOMPARE(expander.getActualExpanded64(), 0);
}

void test_uint32expander::doubleLimits()
{
    QCOMPARE(UInt32BitExpander::uint64ToDbl(1ULL << 32), 4294967296.0);
    QCOMPARE(UInt32BitExpander::uint64ToDbl(1ULL << 53), 9007199254740992.0);

    const quint64 im2 = (1ULL << 53)-2;
    const quint64 im1 = im2+1;
    const quint64 i0 = im2+2;
    const quint64 i1 = im2 + 3;

    const double dm2 = UInt32BitExpander::uint64ToDbl(im2);
    const double dm1 = UInt32BitExpander::uint64ToDbl(im1);
    const double d0 = UInt32BitExpander::uint64ToDbl(i0);
    const double d1 = UInt32BitExpander::uint64ToDbl(i1);

    QCOMPARE(dm2, 9007199254740990.0);
    QCOMPARE(dm1, 9007199254740991.0);
    QCOMPARE(d0 , 9007199254740992.0);

    // rounding (might fail due to arch/compiler)
    // see https://stackoverflow.com/questions/2044124/what-happens-in-c-when-an-integer-type-is-cast-to-a-floating-point-type-or-vic
    // 'For reference, this is what ISO-IEC 14882-2003 says' .. second part
    // For our use case:
    // * reaching values 2⁵³ is highly unlikely
    // * even if: inacurracy caused by rounding is way below what we can measure
    QCOMPARE(d1 , 9007199254740992.0);
}

void test_uint32expander::setHighValueBeforeSafeDelaySetLowValue()
{
    UInt32BitExpander expander;

    expander.setActual32(1000);
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound-1);

    expander.setActual32(42);
    QCOMPARE(expander.getActualExpanded64(), 42);
}

void test_uint32expander::setHighValueAfterSafeDelaySetLowValue()
{
    UInt32BitExpander expander;

    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 1000);

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 42);
    QCOMPARE(expander.getActualExpanded64(), (1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 42);
}

void test_uint32expander::safeDelaySequenceSameValue()
{
    UInt32BitExpander expander;

    expander.setActual32(1000);
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound-1);
    expander.setActual32(1000);
    QCOMPARE(expander.getActualExpanded64(), 1000);

    TimeMachineForTest::getInstance()->processTimers(1);
    expander.setActual32(1000);
    QCOMPARE(expander.getActualExpanded64(), 1000);
}

void test_uint32expander::safeDelaySequenceIncreasing()
{
    UInt32BitExpander expander;

    expander.setActual32(1000);
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound-1);
    expander.setActual32(1001);
    QCOMPARE(expander.getActualExpanded64(), 1001);

    TimeMachineForTest::getInstance()->processTimers(1);
    expander.setActual32(1002);
    QCOMPARE(expander.getActualExpanded64(), 1002);
}

void test_uint32expander::safeDelaySequenceOverflow()
{
    UInt32BitExpander expander;

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 1000);
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound-1);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 1001);
    QCOMPARE(expander.getActualExpanded64(), UInt32BitExpander::MinValFor32BitOverflow + 1001);

    TimeMachineForTest::getInstance()->processTimers(1);
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 1000);
    QCOMPARE(expander.getActualExpanded64(), (1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 1000);
}

void test_uint32expander::seqenceToCheck32BitOverflowWindow()
{
    UInt32BitExpander expander;
    TimeMachineForTest::getInstance()->processTimers(UInt32BitExpander::SafeDelayBeforFirstWraparound);

    // valid 32bit flip
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 2);
    QCOMPARE(expander.getActualExpanded64(), UInt32BitExpander::MinValFor32BitOverflow + 2);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 1*(1ULL << 32));

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow + 1);
    QCOMPARE(expander.getActualExpanded64(), 1*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow + 1);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 2*(1ULL << 32));

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow);
    QCOMPARE(expander.getActualExpanded64(), 2*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32));

    // invalid 32bit flip
    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow-1);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow-1);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32));

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow-2);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow-2);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32));

    expander.setActual32(UInt32BitExpander::MinValFor32BitOverflow-3);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32) + UInt32BitExpander::MinValFor32BitOverflow-3);
    expander.setActual32(0);
    QCOMPARE(expander.getActualExpanded64(), 3*(1ULL << 32));
}
