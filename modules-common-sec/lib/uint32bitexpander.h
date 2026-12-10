#ifndef UINT32BITEXPANDER_H
#define UINT32BITEXPANDER_H

#include <timerelapsedtemplateqt.h>
#include <timerfactoryqt.h>

// Assumptions - see tests
// * actual is countining upwards mononotonic
// * final is close to actual
class UInt32BitExpander
{
public:
    // * We had to learn the hard way that sec and friends sporadically come
    //   along with timer values from previous measurement. They caused
    //   us detect a wraparound on next value belonging to the new measurement.
    // * Let's not call this a hack - it simply makes the code more robust and
    //   no 32 bit timer around runs with 2³² / 10s => 429 496 729.6Hz ~ 400Mhz
    //   (remember nominal frequency is 0.2MHz)
    static constexpr int SafeDelayBeforFirstWraparound = 10*1000;

    // 64Bit overflow tests runs @20Mhz to reduce test time
    // In that measurement we allow 1.5s open window
    static constexpr quint32 Allowed32BitOverflowWithMargin = 1.5 * 20e6;
    static constexpr quint32 MinValFor32BitOverflow = std::numeric_limits<quint32>::max() - Allowed32BitOverflowWithMargin;

    void resetForNextPeriod();

    void setActual32(quint32 value);
    quint64 getActualExpanded64() const;

    static double uint64ToDbl(const quint64 &value);

private:
    TimerElapsedTemplateQtPtr m_elapsedTimerForStartPeriod = TimerFactoryQt::createElapsed();

    quint32 m_actualLower = 0;
    quint32 m_actualUpper = 0;
};

#endif // UINT32BITEXPANDER_H
