#ifndef ABSTRACTFACTORYSERVICEINTERFACES_H
#define ABSTRACTFACTORYSERVICEINTERFACES_H

#include <measmodeselector.h>
#include <dspinterface.h>
#include <memory>

enum DspInterfaceInjectableTypes {
    INJECT_NOT_SUPPORTED,

    INJECT_RANGE_PROGRAM,
    INJECT_RANGE_OBSERV,
    INJECT_RANGE_ADJUST,
    INJECT_RMS,
    INJECT_DFT,
    INJECT_FFT,
    INJECT_SUPER,
    INJECT_REFERENCE_PROGRAM,
    INJECT_REFERENCE_ADJUST,
    INJECT_POWER1,
    INJECT_OSCI,
    INJECT_THD
};

QString stringifyDspInterfaceInjectableTypes(DspInterfaceInjectableTypes type);


class AbstractFactoryServiceInterfaces
{
public:
    virtual void resetInterfaces() {}
    virtual Zera::DspInterfacePtr createDspInterfaceRangeProg(int entityId, const QStringList &valueChannelList, bool isReference) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceRangeObser(int entityId, const QStringList &valueChannelList, bool isReference) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceRangeAdj(int entityId, const QStringList &valueChannelList, bool isReference) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceDft(int entityId, const QStringList &valueChannelList, int dftOrder) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceFft(int entityId, const QStringList &valueChannelList, int fftOrder) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceRms(int entityId, const QStringList &valueChannelList) = 0;
    virtual Zera::DspInterfacePtr createDspInterfacePower1(int entityId, MeasModeSelector* measMode) = 0;
    virtual Zera::DspInterfacePtr createDspInterfacePower2(int entityId, MeasModeSelector* measMode) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceThdn(int entityId, const QStringList &valueChannelList) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceOsci(int entityId, const QStringList &valueChannelList, int interpolation) = 0;
    virtual Zera::DspInterfacePtr createDspInterfacePeriodAverage(int entityId, const QStringList &valueChannelList, int maxPeriodCount, int initialPeriodCount) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceMode(int entityId) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceRefProg(int entityId, const QStringList &valueChannelList) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceRefAdj(int entityId) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceStatus(int entityId) = 0;
    virtual Zera::DspInterfacePtr createDspInterfaceDspSuper(int entityId) = 0;
};

typedef std::shared_ptr<AbstractFactoryServiceInterfaces> AbstractFactoryServiceInterfacesPtr;

#endif // ABSTRACTFACTORYSERVICEINTERFACES_H
