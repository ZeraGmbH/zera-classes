#include "uint32bitexpander.h"

void UInt32BitExpander::resetForNextPeriod()
{
    m_actualLower = 0;
    m_actualUpper = 0;

    m_elapsedTimerForStartPeriod->start();
}

void UInt32BitExpander::setActual32(quint32 value)
{
    if (m_elapsedTimerForStartPeriod->getElapsedMs() >= SafeDelayBeforFirstWraparound) {
        if (value < m_actualLower && m_actualLower >= MinValFor32BitOverflow) {
            m_actualUpper++;
            qInfo("Upper 32bit updated. Last %u / Next %u", m_actualLower, value);
        }
    }
    m_actualLower = value;
}

quint64 UInt32BitExpander::getActualExpanded64() const
{
    if (m_actualUpper > 0)
        qInfo("Upper 32bit value larger than 0: Upper %u / Lower %u", m_actualUpper, m_actualLower);
    return (static_cast<quint64>(m_actualUpper) << 32) | m_actualLower;
}

double UInt32BitExpander::uint64ToDbl(const quint64 &value)
{
    return static_cast<double>(value);
}
