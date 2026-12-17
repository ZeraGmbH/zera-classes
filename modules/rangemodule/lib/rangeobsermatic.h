#ifndef RANGEOBSERMATIC_H
#define RANGEOBSERMATIC_H

#include "rangemoduleconfigdata.h"
#include "rangemeaschannel.h"
#include <moduleactivist.h>
#include <dspinterface.h>
#include <vfmoduleparameter.h>
#include <networkconnectioninfo.h>
#include <stringvalidator.h>
#include <dspinterface.h>
#include <timertemplateqt.h>
#include "cro_channelcanchangerangeobserver.h"

// cRangeObsermatic is responsible for setting, observing, automatic setting
// and grouping measurement channel ranges. it works on a flexible list of
// system measurement channels.
// it provides its interface :
// ChannelXRange Input/Output for range setting
// ChannelXOVR   Output information of overload conditions
// RangeAutomatic ON/OFF Input
// GroupHandling ON/OFF Input
// !!! important range obsermatic must be activated after !!! activating rangemeaschannels


// We need smaller pieces - ideas:
// * Standalone prescale (maybe start here: hiding annoying details would be an enhancement)
// * Standalone range set action
//   * Send range change
//   * On range change (whatever caused it) send out gain scale 2
// * Standalone actual values observer
//   * we need values for auto overload / ranging...
//   * channel adjustment: calc / send correction values

namespace RANGEMODULE
{

class cRangeModule;

class cRangeObsermatic: public cModuleActivist
{
    Q_OBJECT
public:
    cRangeObsermatic(cRangeModule* module, QList<QStringList> groupList, cObsermaticConfPar& confpar);
    void generateVeinInterface() override;
    VfModuleComponent *m_pRangingSignal;
signals:
    void activationRepeat();
public slots:
    virtual void ActionHandler(QVector<float>* actualValues); // entry after received actual values
    void catchChannelReply(quint32 msgnr);
    void catchChannelNewRangeList();

private slots:
    void pcbserverConnect();
    void dspserverConnect();
    void readGainScale();
    void onActivationDone();

    void deactivationInit();
    void deactivationDone();

    void writeGainScale();
    void readStatus();
    void analyzeStatus();

    void onVeinRangeSet(const QVariant &rangeAlias);
    void onVeinRangeAutoSet(const QVariant &rangeAuto);
    void onVeinRangeGroupingSet(const QVariant rangeGrouping);
    void onVeinOverloadReset(const QVariant &overload); // vein cannot set!
    void onVeinPreScalingAnyChange();

    void catchInterfaceAnswer(quint32 msgnr, quint8 reply);
private:
    void observeRangeOverload();
    bool requiresOverloadReset(int channel);
    void handleOverload(const int channelIdx, bool rmsOverload, bool hardOverLoad, bool adcOverLoad);
    void setOverloadVeinComponent(bool overloadOn);

    void createCanChangeRangeObserver(cRangeMeasChannel *channel, VfModuleComponent *canChangeComponent);

    void rangeAutomatic();
    void groupHandling();
    void setRanges(bool force = false); // here we really set ranges
    void setNewRangeCoefficients(int channelIdx);
    void handleRangeSetFinished(int channelIdx, const QString &rangeName);
    void handleRangeChanged(int channelIdx, const QString &rangeName); // from CRO
    void startWriteGainScales();
    void newRangeToVeinAndConf(int channelIdx, const QString &rangeName); // Damn: There is (at least) triple housekeeping: Vein / config / channel

    QList<int> getChannelGroupAliasIdxListForChannel(int channelIdx);
    double getPreScaling(int channelIdx);

    cRangeModule *m_pModule;
    Zera::DspInterfacePtr m_dspInterface;
    Zera::PcbInterfacePtr m_pcbInterface;

    QList<QStringList> m_GroupList;
    cObsermaticConfPar& m_ConfPar;

    QList<cRangeMeasChannel*> m_RangeMeasChannelList;
    QHash<QString,cStringValidator*> m_ChannelRangeValidatorHash;
    QList<bool> m_softOvlList; // here we enter software detected overloads
    QList<bool> m_hardOvlList; // what do you think ?
    QList<bool> m_groupOvlList; // distinct group overloads: one in a group causes reset for all in the group
    QList<bool> m_maxOvlList; // here we enter overloads that occured in maximum range
    quint32 m_nWaitAfterRanging = 0;
    QSet<QString> m_channelMNamesWithPendingRangeChange;
    quint32 m_nReadStatusPending = 0;

    QList<ChannelRangeObserver::ChannelCanChangeRangeObserverPtr> m_channelCanChangeRangeObservers;

    // our interface entities
    QList<VfModuleParameter*> m_veinRangeAliasParameterList;
    QList<VfModuleComponent*> m_veinRangeOVLComponentList;
    QList<VfModuleComponent*> m_veinRangeOVLRejectionComponentList;
    QList<VfModuleComponent*> m_veinRangeActRejectionComponentList;
    QList<VfModuleComponent*> m_veinRangeActOVLRejectionComponentList;
    QList<VfModuleParameter*> m_veinRangeGroupPreScalingList;
    QList<VfModuleParameter*> m_veinRangeGroupPreScalingEnabledList;
    QList<VfModuleComponent*> m_veinRangeGroupPreScalingInfo;

    VfModuleParameter* m_veinParRangeAutomaticOnOff;
    VfModuleParameter* m_veinParGroupingOnOff;
    VfModuleParameter* m_veinParOverloadOnOff;
    VfModuleComponent* m_veinComponentOverloadMax;

    DspVarGroupClientInterface* m_gainScaleDSPVarGroup = nullptr; // copy of dsp internal correction data
    DspVarClientInterface *m_gainScaleDspVar = nullptr;
    QHash<quint32, int> m_MsgNrCmdList;

    // statemachine for activation (reading dsp correction data used for scaling)
    QState m_pcbserverConnectState;
    QState m_dspserverConnectState;
    QState m_readGainCorrState;
    QFinalState m_activationDoneState;

    // statemachine for deactivating
    QState m_deactivationInitState;
    QFinalState m_deactivationDoneState;

    // statemachine for writing dsp correction data used for scaling
    QStateMachine m_writeDspGainScaleStateMachine;
    QState m_writeGainScaleState;
    QState m_writeGainScaleRepeatState;
    QFinalState m_writeGainScaleDoneState;

    bool m_rangeSetManual = false; // we set this here after we selected a new range and enable resetting stored overloadcondition
};

}

#endif // RANGEOBSERMATIC_H
