#include "abstractfactoryserviceinterfaces.h"


QString stringifyDspInterfaceInjectableTypes(DspInterfaceInjectableTypes type)
{
    switch (type) {
    case INJECT_RANGE_PROGRAM:
        return "Rangemodule program";
    case INJECT_RANGE_OBSERV:
        return "Rangemodule observer";
    case INJECT_RANGE_ADJUST:
        return "Rangemodule adjustment";
    case INJECT_RMS:
        return "RmsModule";
    case INJECT_DFT:
        return "DftModule";
    case INJECT_FFT:
        return "FftModule";
    case INJECT_SUPER:
        return "DspSuperModule";
    case INJECT_REFERENCE_PROGRAM:
        return "ReferenceModule program";
    case INJECT_REFERENCE_ADJUST:
        return "ReferenceModule adjustment";
    case INJECT_POWER1:
        return "Power1Module";
    case INJECT_OSCI:
        return "OsciModule";
    case INJECT_THD:
        return "ThdModule";
    default:
        return "Undefined";
    }
}
