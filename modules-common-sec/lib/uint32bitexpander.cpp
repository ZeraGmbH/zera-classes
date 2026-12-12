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
        if (value < m_actualLower) {
            if (m_actualLower >= MinValFor32BitOverflow) {
                m_actualUpper++;
                qInfo("Upper 32bit updated. Last 0x%08X / Next 0x%08X", m_actualLower, value);
            }
            else
                qCritical("Invalid upper 32bit flip detected! Last 0x%08X / Next 0x%08X", m_actualLower, value);
        }
    }
    m_actualLower = value;
}

quint64 UInt32BitExpander::getActualExpanded64() const
{
    return (static_cast<quint64>(m_actualUpper) << 32) | m_actualLower;
}

double UInt32BitExpander::uint64ToDbl(const quint64 &value)
{
    return static_cast<double>(value);
}
