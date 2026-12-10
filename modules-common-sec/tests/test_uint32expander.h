#ifndef TEST_UINT32EXPANDER_H
#define TEST_UINT32EXPANDER_H

#include <QObject>

class test_uint32expander : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void init();

    void initZero();
    void setValueOnce();
    void setValueTwiceWithoutOverflow();
    void setValueTwiceWithoutOverflowEqual();
    void setValueTwiceWithOverflow();
    void setValueTwiceWithOverflowRejected();
    void setValueMultipleOverflow();

    void setValueTwiceWithOverflowThenReset();

    void doubleLimits();

    // safe delay
    void setHighValueBeforeSafeDelaySetLowValue();
    void setHighValueAfterSafeDelaySetLowValue();
    void safeDelaySequenceSameValue();
    void safeDelaySequenceIncreasing();
    void safeDelaySequenceOverflow();

    void seqenceToCheck32BitOverflowWindow();
};

#endif // TEST_UINT32EXPANDER_H
