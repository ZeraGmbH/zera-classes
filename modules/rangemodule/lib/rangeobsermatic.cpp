#include "rangemodule.h"
#include "rangemodulemeasprogram.h"
#include "rangeobsermatic.h"
#include "rangemeaschannelstatichelperfunctions.h"
#include <errormessages.h>
#include <reply.h>
#include <proxy.h>
#include <regexvalidator.h>
#include <intvalidator.h>
#include <doublevalidator.h>
#include <boolvalidator.h>
#include <math.h>
#include <scpi.h>
#include <timerfactoryqt.h>
#include <QRegularExpression>
#include <uintvalidator.h>

namespace RANGEMODULE
{

cRangeObsermatic::cRangeObsermatic(cRangeModule *module,
                                   QList<QStringList> groupList,
                                   cObsermaticConfPar& confpar) :
    cModuleActivist(QString("RangeObsermatic / %1").arg(qPrintable(module->getVeinModuleName()))),
    m_pModule(module),
    m_dspInterface(m_pModule->getServiceInterfaceFactory()->createDspInterfaceRangeObser(
        m_pModule->getEntityId(),
        m_pModule->getSharedChannelRangeObserver()->getChannelMNames(),
        false /* just for demo COM5003 ref-session - postpone better solution now */)),
    m_pcbInterface(std::make_shared<Zera::cPCBInterface>()),
    m_GroupList(groupList),
    m_ConfPar(confpar)
{
    m_pcbInterface->setClientSuperSmart(m_pModule->getNetworkConfig()->m_pcbServiceConnectionInfo,
                                        m_pModule->getNetworkConfig()->m_tcpNetworkFactory);
    connect(m_pcbInterface.get(), &AbstractServerInterface::serverAnswer, this, &cRangeObsermatic::catchInterfaceAnswer);

    m_dspInterface->setClientSuperSmart(m_pModule->getNetworkConfig()->m_dspServiceConnectionInfo,
                                        m_pModule->getNetworkConfig()->m_tcpNetworkFactory);
    connect(m_dspInterface.get(), &AbstractServerInterface::serverAnswer, this, &cRangeObsermatic::catchInterfaceAnswer);

    m_pcbserverConnectState.addTransition(m_pcbInterface->getClientSmart().get(), &Zera::ProxyClient::connected, &m_dspserverConnectState);
    m_dspserverConnectState.addTransition(m_dspInterface->getClientSmart().get(), &Zera::ProxyClient::connected, &m_readGainCorrState);
    m_readGainCorrState.addTransition(this, &cRangeObsermatic::activationContinue, &m_activationDoneState);

    m_activationMachine.addState(&m_pcbserverConnectState);
    m_activationMachine.addState(&m_dspserverConnectState);
    m_activationMachine.addState(&m_readGainCorrState);
    m_activationMachine.addState(&m_activationDoneState);
    m_activationMachine.setInitialState(&m_pcbserverConnectState);

    connect(&m_pcbserverConnectState, &QState::entered, this, &cRangeObsermatic::pcbserverConnect);
    connect(&m_dspserverConnectState, &QState::entered, this, &cRangeObsermatic::dspserverConnect);
    connect(&m_readGainCorrState, &QState::entered, this, &cRangeObsermatic::readGainScale);
    connect(&m_activationDoneState, &QState::entered, this, &cRangeObsermatic::onActivationDone);

    m_deactivationInitState.addTransition(this, &cRangeObsermatic::deactivationContinue, &m_deactivationDoneState);
    m_deactivationMachine.addState(&m_deactivationInitState);
    m_deactivationMachine.addState(&m_deactivationDoneState);
    m_deactivationMachine.setInitialState(&m_deactivationInitState);

    connect(&m_deactivationInitState, &QState::entered, this, &cRangeObsermatic::deactivationInit);
    connect(&m_deactivationDoneState, &QState::entered, this, &cRangeObsermatic::deactivationDone);

    m_writeGainScaleState.addTransition(this, &cRangeObsermatic::activationContinue, &m_writeGainScaleDoneState);
    m_writeGainScaleState.addTransition(this, &cRangeObsermatic::activationRepeat, &m_writeGainScaleRepeatState);
    m_writeGainScaleRepeatState.addTransition(this, &cRangeObsermatic::activationContinue, &m_writeGainScaleState);
    m_writeDspGainScaleStateMachine.addState(&m_writeGainScaleState);
    m_writeDspGainScaleStateMachine.addState(&m_writeGainScaleRepeatState);
    m_writeDspGainScaleStateMachine.addState(&m_writeGainScaleDoneState);
    m_writeDspGainScaleStateMachine.setInitialState(&m_writeGainScaleState);
    connect(&m_writeGainScaleState, &QState::entered, this, &cRangeObsermatic::writeGainScale);
}

void cRangeObsermatic::ActionHandler(QVector<float> *actualValues)
{
    Q_UNUSED(actualValues)
    if (m_channelMNamesWithPendingRangeChange.isEmpty()) {
        if (m_nWaitAfterRanging > 0) {
            m_nWaitAfterRanging--;
        }
        else {
            observeRangeOverload();
            rangeAutomatic();
            groupHandling();
            setRanges();
        }
    }
}

void cRangeObsermatic::createCanChangeRangeObserver(cRangeMeasChannel *channel, VfModuleComponent *canChangeComponent)
{
    VeinStorage::AbstractComponentPtr rangeAutomaticComponent = m_pModule->getStorageDb()->getFutureComponent(
        m_pModule->getEntityId(),
        "PAR_RangeAutomatic");
    ChannelRangeObserver::ChannelPtr croChannel = m_pModule->getSharedChannelRangeObserver()->getChannel(channel->getMName());
    ChannelRangeObserver::ChannelCanChangeRangeObserverPtr observerCanChangeRange =
        std::make_shared<ChannelRangeObserver::ChannelCanChangeRangeObserver>(croChannel, rangeAutomaticComponent);
    m_channelCanChangeRangeObservers.append(observerCanChangeRange);

    canChangeComponent->setValue(observerCanChangeRange->canChangeRange());
    connect(observerCanChangeRange.get(), &ChannelRangeObserver::ChannelCanChangeRangeObserver::sigCanChangeRangeChanged, this, [=]() {
        canChangeComponent->setValue(observerCanChangeRange->canChangeRange());
    });
}

void cRangeObsermatic::generateVeinInterface()
{
    VfModuleComponent *pComponent;
    VfModuleParameter *pParameter;

    const QStringList channelMNames = m_pModule->getSharedChannelRangeObserver()->getChannelMNames();
    const QString unknownStr = "Unkown";
    for (int channelIdx = 0; channelIdx < channelMNames.count(); channelIdx++) {
        cRangeMeasChannel *channel = m_pModule->getMeasChannel(channelMNames.at(channelIdx));

        QString key = QString("PAR_Channel%1Range").arg(channelIdx+1);
        pParameter = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           key,
                                           QString("Channel's range"),
                                           unknownStr,
                                           true); // we prefer deferred notification for synchronization purpose

        m_veinRangeAliasParameterList.append(pParameter); // for internal use
        m_pModule->m_veinModuleParameterMap[key] = pParameter; // for modules use

        m_RangeMeasChannelList.append(channel);

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("SIG_Channel%1OVL").arg(channelIdx+1),
                                           QString("Channels overload status"),
                                           QVariant(int(0)) );

        m_veinRangeOVLComponentList.append(pComponent);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("INF_Channel%1OVLREJ").arg(channelIdx+1),
                                           QString("Channel's maximum range peak rejection"),
                                           QVariant(double(0.0)) );

        m_veinRangeOVLRejectionComponentList.append(pComponent);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("INF_Channel%1ActREJ").arg(channelIdx+1),
                                           QString("Channel's actual rejection"),
                                           QVariant(double(0.0)) );

        m_veinRangeActRejectionComponentList.append(pComponent);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("INF_Channel%1ActOVLREJ").arg(channelIdx+1),
                                           QString("Channel's actual range peak rejection"),
                                           QVariant(double(0.0)) );

        m_veinRangeActOVLRejectionComponentList.append(pComponent);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);

        m_softOvlList.append(false);
        m_hardOvlList.append(false);
        m_groupOvlList.append(false);
        m_maxOvlList.append(false);

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("INF_Channel%1UserCanChange").arg(channelIdx+1),
                                           QString("User can change range"),
                                           true);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);
        pComponent->setScpiInfo("SENSE", QString("%1:RANGE").arg(channel->getAlias()), SCPI::isQuery);
        createCanChangeRangeObserver(channel, pComponent);
    }

    for(int i=0; i < m_GroupList.length();++i) {
        QString key = QString("PAR_PreScalingGroup%1").arg(i);
        pParameter = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           key,
                                           QString("Scaling factor for group k (see configuration)"),
                                           QVariant("1/1"),
                                           false);

        pParameter->setUnit("");
        pParameter->setValidator(new cRegExValidator("^[1-9][0-9]*\\/[1-9][0-9]*(\\*\\((1|sqrt\\(3\\)|1\\/sqrt\\(3\\))\\))?$"));
        if(m_GroupList.at(i).contains("UL1"))
            pParameter->setValue("1/1*(1)");

        m_veinRangeGroupPreScalingList.append(pParameter);
        m_pModule->m_veinModuleParameterMap[key] = pParameter;

        // activate preScaling for U and I
        pParameter = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           key = QString("PAR_PreScalingEnabledGroup%1").arg(i),
                                           QString("Enable prescaling for group"),
                                           QVariant(0),
                                           false);

        pParameter->setValidator(new cBoolValidator());
        pParameter->setUnit("");

        m_veinRangeGroupPreScalingEnabledList.append(pParameter);
        m_pModule->m_veinModuleParameterMap[key] = pParameter;

        pComponent = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                           QString("INF_PreScalingInfoGroup%1").arg(i),
                                           QString("Channel's actual range peak rejection"),
                                           QVariant(double(1.0)) );


        m_veinRangeGroupPreScalingInfo.append(pComponent);
        m_pModule->m_veinComponentsWithMetaAndScpi.append(pComponent);
    }

    // Support GUI
    if (m_GroupList.count() > 0) {
        for (int i = 0; i < m_GroupList.count(); i++) {
            QString groupMems = m_GroupList.at(i).join(";");
            VfModuleMetaData *pMetaData = new VfModuleMetaData(QString("ChannelGroup%1").arg(i+1), QVariant(groupMems));
            m_pModule->m_veinModuleMetaDataList.append(pMetaData); // only for module use
        }
    }

    m_veinParRangeAutomaticOnOff = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                                      QString("PAR_RangeAutomatic"),
                                                      QString("Range automatic on/off"),
                                                      int(m_ConfPar.m_nRangeAutoAct.m_nActive)); // bool validator casts to int...
    m_veinParRangeAutomaticOnOff->setValidator(new cBoolValidator());
    m_veinParRangeAutomaticOnOff->setScpiInfo("CONFIGURATION", "RNGAUTO", SCPI::isQuery|SCPI::isCmdwP);
    m_pModule->m_veinModuleParameterMap["PAR_RangeAutomatic"] = m_veinParRangeAutomaticOnOff; // for modules use

    m_veinParGroupingOnOff = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                                QString("PAR_ChannelGrouping"),
                                                QString("Channel grouping on/off"),
                                                int(m_ConfPar.m_nGroupAct.m_nActive));
    m_veinParGroupingOnOff->setValidator(new cBoolValidator());
    m_veinParGroupingOnOff->setScpiInfo("CONFIGURATION", "GROUPING", SCPI::isQuery|SCPI::isCmdwP);
    m_pModule->m_veinModuleParameterMap["PAR_ChannelGrouping"] = m_veinParGroupingOnOff; // for modules use

    m_veinParOverloadOnOff = new VfModuleParameter(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                                QString("PAR_Overload"),
                                                QString("Overload"),
                                                int(0));
    m_veinParOverloadOnOff->setValidator(new cBoolValidator());
    m_veinParOverloadOnOff->setScpiInfo("SENSE", "OVERLOAD", SCPI::isQuery|SCPI::isCmdwP);
    m_pModule->m_veinModuleParameterMap["PAR_Overload"] = m_veinParOverloadOnOff; // for modules use

    m_veinComponentOverloadMax = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                                    QString("INF_OverloadMax"),
                                                    QString("Maximum range overload condition"),
                                                    QVariant(0));
    m_pModule->m_veinComponentsWithMetaAndScpi.append(m_veinComponentOverloadMax);

    m_pRangingSignal = new VfModuleComponent(m_pModule->getEntityId(), m_pModule->getValidatorEventSystem(),
                                             QString("SIG_Ranging"),
                                             QString("Signal on changing ranges"),
                                             QVariant(0));
    m_pModule->m_veinComponentsWithMetaAndScpi.append(m_pRangingSignal);
}

void cRangeObsermatic::handleOverload(const int channelIdx, bool rmsOverload, bool hardOverLoad, bool peakOverLoad)
{
    cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);
    const QString channelRangeName = m_RangeMeasChannelList.at(channelIdx)->getCurrRangeName();
    qInfo("Overload channel %i / Range %s: RMS %i / PEAK %i / Hard %i",
          channelIdx,
          qPrintable(channelRangeName),
          rmsOverload,
          peakOverLoad,
          hardOverLoad);
    // we mark each overload condition if possible (range automatic) we unmark it
    // but there was an edge on this entity

    // if an overload is recovered by rangeautomatic during running measurement
    QString maxRangeName = rangeMeasChannel->getMaxRangeName(m_ConfPar.getCurrentRangeName(channelIdx));
    if (channelRangeName == maxRangeName) { // in case ovrload was in max. range
        m_maxOvlList.replace(channelIdx, true);
        m_veinComponentOverloadMax->setValue(1);
    }

    m_ConfPar.setCurrentRangeName(channelIdx, maxRangeName); // we preset the max. range here
    m_veinRangeOVLComponentList.at(channelIdx)->setValue(QVariant(1)); // set interface overload
    m_softOvlList.replace(channelIdx, true);
}

void cRangeObsermatic::observeRangeOverload()
{
    bool markOverload = false;
    qint32 nrActValues = m_RangeMeasChannelList.count();
    for (int i = 0; i < nrActValues; i++) {
        cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(i);
        // the overload observation must consider the prescaling
        double prescalingFac = getPreScaling(i);
        // for test overload we take the rms value with/without dc depending on configuration
        // and for overload condition of adc test, we take the peakvalues including dc
        const RangeChannelData *channelData = rangeMeasChannel->getSharedChannelData();
        bool rmsOverload = rangeMeasChannel->isRMSOverload(channelData->getRmsValue()*prescalingFac); // rms
        bool peakOverLoad = rangeMeasChannel->isPeakOverload(channelData->getPeakValue()*prescalingFac); //peak
        bool hardOverLoad = m_hardOvlList.at(i);
        if ( rmsOverload || peakOverLoad || hardOverLoad) { // if any overload ?
            markOverload = true;
            handleOverload(i, rmsOverload, hardOverLoad, peakOverLoad);
        }
        else {
            m_veinRangeOVLComponentList.at(i)->setValue(QVariant(0));
            m_softOvlList.replace(i, false);
        }
    }
    setOverloadVeinComponent(markOverload);
}

enum rangeObsermaticCmds
{
    readgainscale,
    writegainScale,
    resetstatus,
    readstatus,
};

void cRangeObsermatic::rangeAutomatic()
{
    if (m_ConfPar.m_nRangeAutoAct.m_nActive == 1) {
        bool unmarkOverload = true;

        for (int channelIdx = 0; channelIdx < m_RangeMeasChannelList.count(); channelIdx++) { // we test all channels
            if (!m_maxOvlList.at(channelIdx)) { // no range automatic if there was overload in max range
                cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);

                if (!m_hardOvlList.at(channelIdx)) {
                    if (!m_softOvlList.at(channelIdx)) {
                        const QString range = m_ConfPar.getCurrentRangeName(channelIdx);
                        const RangeChannelData *channelData = rangeMeasChannel->getSharedChannelData();
                        const double scaleFactor = getPreScaling(channelIdx);
                        const QString optimalRange = rangeMeasChannel->getOptimalRange(channelData->getRmsValue() * scaleFactor,
                                                                                   channelData->getPeakValue() * scaleFactor,
                                                                                   range);

                        m_ConfPar.setCurrentRangeName(channelIdx, optimalRange);
                    }
                }
                else {
                    unmarkOverload = false;
                    m_MsgNrCmdList[rangeMeasChannel->resetStatus()] = resetstatus;
                }
            }
            else
                unmarkOverload = false;
        }
        if (unmarkOverload)  // if we could recover all overloads
            m_veinParOverloadOnOff->setValue(QVariant(int(0)));
    }
}

void cRangeObsermatic::groupHandling()
{
    // preset group overload flags in any case
    for(auto &groupOvl : m_groupOvlList)
        groupOvl = false;

    if (m_ConfPar.m_nGroupAct.m_nActive == 1) {
        const QStringList channelAliases = m_pModule->getSharedChannelRangeObserver()->getChannelAliases();
        for (int groupIdx = 0; groupIdx < m_GroupList.count(); groupIdx++) {
            QList<int> channelIdxList;
            const QStringList grouplist = m_GroupList.at(groupIdx); // we fetch 1 list of all our grouplists
            for(const QString& group : grouplist) {
                if (channelAliases.contains(group)) // and look if all channels of that grouplist are present
                    channelIdxList.append(channelAliases.indexOf(group));
            }
            if (grouplist.count() == channelIdxList.count()) {
                // we found all entries of grouplist in our channel alias list, means group is completely present
                // so we can group now
                double maxUrValue= 0.0;
                int maxIndex = 0;
                bool groupNeedsOverloadReset = false;
                // first we search for the range with max upper range value
                for (int idxInChannelIdxList = 0; idxInChannelIdxList < channelIdxList.count(); idxInChannelIdxList++) {
                    const int channelIdx = channelIdxList.at(idxInChannelIdxList);
                    const QString rangeName = m_ConfPar.getCurrentRangeName(channelIdx);
                    double rngUrValue = m_RangeMeasChannelList.at(channelIdx)->getUrValue(rangeName);
                    if (maxUrValue < rngUrValue) {
                        bool allPossible = true;
                        for (int l = 0; l <channelIdxList.count(); l++)
                            allPossible = allPossible && m_RangeMeasChannelList.at(channelIdxList.at(l))->isPossibleRange(rangeName);
                        // but we only take the new maximum value if all channels support this range
                        if (allPossible) {
                            maxUrValue = rngUrValue;
                            maxIndex = channelIdx;
                        }
                    }
                    if(requiresOverloadReset(channelIdx))
                        groupNeedsOverloadReset = true;
                }

                // then we set all channels in grouplist to that range and pass overload
                // to all channels in the group
                //
                // Background on group extra overload flags:
                // Prerequisite: Channels detect overload (of any kind) non syncronously.
                // An example what happend and made extra group handling necessary:
                // 1. Obsermatic detects I1 overload and presets I1 to max range
                // 2. Grouping presets ALL current ranges to max range
                // 3. setRange switches all current ranges to max but resets overload only
                //    for I1
                // 3. Next Obsermatic detects late I2+I3 overloads. Since ranges are already
                //    in max range no overload reset will be sent to I2+I3 so they end up in
                //    max range with overload -> range automatic stops until user resets
                //    overload manually
                QString newRange = m_ConfPar.getCurrentRangeName(maxIndex);
                for (int j = 0; j < channelIdxList.count(); j++) {
                    const int k = channelIdxList.at(j);
                    m_ConfPar.setCurrentRangeName(k, newRange);
                    if(groupNeedsOverloadReset) {
                        qInfo("Group overload channel %i set.", k);
                        m_groupOvlList.replace(k, true);
                    }
                }
            }
        }
    }
}

void cRangeObsermatic::setRanges(bool force)
{
    bool change = false;
    for (int channelIdx = 0; channelIdx < m_RangeMeasChannelList.count(); channelIdx++) { // we set all channels if needed
        // check if channel is in group
        QString rangeName = m_ConfPar.getCurrentRangeName(channelIdx);
        cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);
        if (!rangeMeasChannel->isPossibleRange(rangeName)) { // we test whether this range is possible, otherwise we take the max. range
            rangeName = rangeMeasChannel->getMaxRangeName(rangeName);
            m_ConfPar.setCurrentRangeName(channelIdx, rangeName);
        }

        if (rangeName != m_RangeMeasChannelList.at(channelIdx)->getCurrRangeName() || force) {
            if (!change) // signal is only set once regardingless there is more than 1 range to change
                m_pRangingSignal->setValue(QVariant(int(1)));
            change = true;

            // set range
            rangeMeasChannel->setRange(rangeName);
            m_channelMNamesWithPendingRangeChange.insert(rangeMeasChannel->getMName());

            setNewRangeCoefficients(channelIdx);

            // reset hard overload AFTER change of range.
            if (requiresOverloadReset(channelIdx) || m_groupOvlList.at(channelIdx) || force) {
                qInfo("Reset overload channel %i", channelIdx);
                m_MsgNrCmdList[rangeMeasChannel->resetStatus()] = resetstatus;
                m_hardOvlList.replace(channelIdx, false);
                m_maxOvlList.replace(channelIdx, false);
                m_groupOvlList.replace(channelIdx, false);
                m_veinComponentOverloadMax->setValue(0);
            }
        }
        else // for condition (range == m_actChannelRangeList.at(i)) => in-case the 'range' is already being processed by services
            m_veinRangeAliasParameterList.at(channelIdx)->sendDummyNotificationForRangeChange();
    }

    if (change) {
        if (m_writeDspGainScaleStateMachine.isRunning())
            emit activationRepeat();
        else
            m_writeDspGainScaleStateMachine.start(); // we write all correction after each range setting
    }
    // setRanges (=this function :) is called
    // * periodically in ActionHandler
    // * here and there on special occasions
    // =>
    // * readStatus is called periodically
    // * since readStatus/analyzeStatus ignore pending status-queries, we
    //   make sure that we receive an overload status AFTER range changes
    //   finished.
    readStatus(); // get overload status
}

void cRangeObsermatic::setNewRangeCoefficients(int channelIdx)
{
    cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList[channelIdx];
    double actUrValue = RangeMeasChannelStaticHelperFunctions::getUrValueRangeAct(rangeMeasChannel);
    double actRejection = RangeMeasChannelStaticHelperFunctions::getRejectionRangeAct(rangeMeasChannel);
    // The scaling factor is multplied with the inverse presaling value
    double scaleToDsp = (actUrValue / actRejection) * (1 / getPreScaling(channelIdx));
    quint8 dspChannel = rangeMeasChannel->getDSPChannelNr();
    m_gainScaleDspVar->setValue(dspChannel, scaleToDsp);

    // we first set information of channels actual urvalue
    m_veinRangeActRejectionComponentList.at(channelIdx)->setValue(actUrValue);
    // we additional set information of channels actual urvalue incl. reserve
    double maxUrValue = RangeMeasChannelStaticHelperFunctions::getUrValueMaxRangeAct(rangeMeasChannel);
    m_veinRangeActOVLRejectionComponentList.at(channelIdx)->setValue(maxUrValue);
}

QList<int> cRangeObsermatic::getChannelGroupAliasIdxListForChannel(int channelIdx)
{
    if (m_ConfPar.m_nGroupAct.m_nActive == 1) {
        const QStringList channelAliases = m_pModule->getSharedChannelRangeObserver()->getChannelAliases();
        QString channelAlias = channelAliases.at(channelIdx);
        for (const QStringList &aliasesInGroup : qAsConst(m_GroupList)) {
            if (aliasesInGroup.contains(channelAlias)) {
                QList<int> indexlist;
                for(const QString &group : aliasesInGroup)
                    indexlist.append(channelAliases.indexOf(group));
                return indexlist;
            }
        }
    }
    return QList<int>() << channelIdx; // grouping not active or channel in no group (AUX)
}

bool cRangeObsermatic::requiresOverloadReset(int channel)
{
    // We need overload reset in case of
    // * hard overload: no explanation required - righty?
    // * soft overload: In many cases particularly when running on
    //   sources switching load with ramps our soft detection is faster
    //   and hard overloads are generated later (while we are changing
    //   range already)
    // Avoid resetting hard-overload in max range + range-automatic: It
    // would cause a infinite loop: We reset hard-overload -> hardware
    // sets it / we reset hard-overload -> hardware...
    return (m_hardOvlList.at(channel) || m_softOvlList.at(channel)) &&
           (m_ConfPar.m_nRangeAutoAct.m_nActive != 1 || !m_maxOvlList.at(channel));
}

void cRangeObsermatic::pcbserverConnect()
{
    Zera::Proxy::getInstance()->startConnectionSmart(m_pcbInterface->getClientSmart());
}

void cRangeObsermatic::dspserverConnect()
{
    Zera::Proxy::getInstance()->startConnectionSmart(m_dspInterface->getClientSmart());
}

void cRangeObsermatic::readGainScale()
{
    m_gainScaleDSPVarGroup = m_dspInterface->createVariableGroup("SCALEMEM");
    m_gainScaleDspVar = m_gainScaleDSPVarGroup->addDspVar("GAINCORRECTION2", 32, dspDataTypeFloat, dspInternalSegment);
    m_MsgNrCmdList[m_dspInterface->dspMemoryRead(m_gainScaleDSPVarGroup)] = readgainscale;
}

void cRangeObsermatic::onActivationDone()
{
    for (int channelIdx = 0; channelIdx < m_RangeMeasChannelList.count(); ++channelIdx) {
        const cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);
        connect(rangeMeasChannel, &cRangeMeasChannel::sigRangeSetFinished, this, [=](const QString &rangeName) {
            handleRangeSetFinished(channelIdx, rangeName);
        });
        connect(rangeMeasChannel, &cRangeMeasChannel::sigRangeChanged, this, [=](const QString &rangeName) {
            handleRangeChanged(channelIdx, rangeName);
        });
    }
    // our initial range set from configuration
    setRanges(true);

    // we already read all gain2corrections, set default ranges, default automatic, grouping and scaling values
    // lets now connect signals so we become alive
    const QStringList channelMNames = m_pModule->getSharedChannelRangeObserver()->getChannelMNames();
    for (int i = 0; i < channelMNames.count(); i++) {
        connect(m_veinRangeAliasParameterList.at(i), &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinRangeSet);
    }

    for (int i = 0; i < m_veinRangeGroupPreScalingList.length(); i++) {
        connect(m_veinRangeGroupPreScalingList.at(i), &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinPreScalingAnyChange);
        connect(m_veinRangeGroupPreScalingEnabledList.at(i), &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinPreScalingAnyChange);
    }

    connect(m_veinParRangeAutomaticOnOff, &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinRangeAutoSet);
    connect(m_veinParGroupingOnOff, &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinRangeGroupingSet);
    connect(m_veinParOverloadOnOff, &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinOverloadReset);

    for (int i = 0; i < m_RangeMeasChannelList.count(); i++) {
        const cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(i);
        double maxUrMaxRange = RangeMeasChannelStaticHelperFunctions::getUrValueMaxRangeMax(rangeMeasChannel);
        m_veinRangeOVLRejectionComponentList.at(i)->setValue(maxUrMaxRange);
    }

    // we also have the information needed to set param validators and scpi information now
    cStringValidator *sValidator;
    const QStringList channelAliases = m_pModule->getSharedChannelRangeObserver()->getChannelAliases();
    for (int i = 0; i < channelAliases.count(); i++) {
        const QString channelAlias = channelAliases.at(i);

        const QString rangeAliasList = m_RangeMeasChannelList.at(i)->getAvailAliasList();
        sValidator = new cStringValidator(rangeAliasList);
        m_veinRangeAliasParameterList.at(i)->setValidator(sValidator);
        m_ChannelRangeValidatorHash[channelMNames.at(i)] = sValidator; // systemchannelname, stringvalidator

        // we also set the channel name alias and its unit
        m_veinRangeAliasParameterList.at(i)->setChannelName(channelAlias);
        m_veinRangeAliasParameterList.at(i)->setScpiInfo("SENSE", QString("%1:RANGE").arg(channelAlias), SCPI::isQuery|SCPI::isCmdwP);
        // we want to support querying the channels ranges
        VfModuleMetaInfoContainer* scpiInfo = new VfModuleMetaInfoContainer("SENSE", QString("%1:RANGE:CATALOG").arg(channelAlias),
                                                                    SCPI::isQuery,
                                                                    m_veinRangeAliasParameterList.at(i)->getComponentName(),
                                                                    SCPI::isCatalog);
        m_pModule->m_scpiCommandWithoutVeinComponentList.append(scpiInfo);

        m_veinRangeOVLRejectionComponentList.at(i)->setChannelName(channelAlias);
        m_veinRangeActRejectionComponentList.at(i)->setChannelName(channelAlias);
        m_veinRangeActOVLRejectionComponentList.at(i)->setChannelName(channelAlias);
    }

    m_bActive = true;
    emit activated();
}

void cRangeObsermatic::deactivationInit()
{
    m_bActive = false;
    Zera::Proxy::getInstance()->releaseConnectionSmart(m_dspInterface->getClientSmart());
    disconnect(m_dspInterface.get(), 0, this, 0); // we disconnect from our dsp interface
    emit deactivationContinue();
}

void cRangeObsermatic::deactivationDone()
{
    emit deactivated();
}

void cRangeObsermatic::writeGainScale()
{
    if (m_bActive)
        m_MsgNrCmdList[m_dspInterface->dspMemoryWrite(m_gainScaleDSPVarGroup)] = writegainScale;
}

void cRangeObsermatic::readStatus()
{
    if(m_bActive) {
        for (int channelIdx = 0; channelIdx < m_RangeMeasChannelList.count(); channelIdx++) { // we read status from all channels
            cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);
            m_MsgNrCmdList[rangeMeasChannel->readStatus()] = readstatus;
            m_nReadStatusPending++;
        }
    }
}

void cRangeObsermatic::analyzeStatus()
{
    for (int channelIdx = 0; channelIdx < m_RangeMeasChannelList.count(); channelIdx++) { // we test all channels
        cRangeMeasChannel *rangeMeasChannel = m_RangeMeasChannelList.at(channelIdx);
        m_hardOvlList.replace(channelIdx, rangeMeasChannel->isHWOverload());
    }
}

void cRangeObsermatic::onVeinRangeSet(const QVariant &rangeAlias)
{
    VfModuleParameter *pParameter = qobject_cast<VfModuleParameter*>(sender()); // get sender of updated signal
    const QString rangeName = ChannelRangeObserver::Range::getNameFromAlias(rangeAlias.toString());

    // * ranges use deferred notification: new value in param 'range' / old value from getValue()
    // * SCPI requires notification to finish command
    // => on no change: just send notification
    if (rangeAlias == pParameter->getValue().toString()) {
        pParameter->setValue(rangeAlias);
        return;
    }

    int channelIdx = m_veinRangeAliasParameterList.indexOf(pParameter);
    // in case of active grouping we have to set all the ranges in that group if possible
    // so we fetch a list of index for all channels in group, in case of inactive grouping
    // the list will contain only 1 index
    const QList<int> chnGroupIndexlist = getChannelGroupAliasIdxListForChannel(channelIdx);
    for (int channelIdxFromGroup : chnGroupIndexlist) {
        if (m_RangeMeasChannelList.at(channelIdxFromGroup)->isPossibleRange(rangeName)) {
            m_ConfPar.setCurrentRangeName(channelIdxFromGroup, rangeName);
            m_rangeSetManual = true;
        }
        // if we find a channel in a group that hasn't the wanted range we reset grouping!
        else {
            m_ConfPar.m_nGroupAct.m_nActive = 0;
            m_veinParGroupingOnOff->setValue(0);
        }
    }
    setRanges();
    emit m_pModule->parameterChanged();
}

// called when range automatic becomes on or off
void cRangeObsermatic::onVeinRangeAutoSet(const QVariant &rangeAuto)
{
    m_ConfPar.m_nRangeAutoAct.m_nActive = rangeAuto.toInt();
    if (m_ConfPar.m_nRangeAutoAct.m_nActive == 1) {
        rangeAutomatic(); // call once if switched to automatic
        groupHandling();  // check for grouping
        setRanges();
    }
    emit m_pModule->parameterChanged();
}

// called when grouping becomes on or off
void cRangeObsermatic::onVeinRangeGroupingSet(const QVariant rangeGrouping)
{
    m_ConfPar.m_nGroupAct.m_nActive = rangeGrouping.toInt();
    if ( m_ConfPar.m_nGroupAct.m_nActive == 1 ) {
        groupHandling(); // call once if switched to grouphandling
        setRanges();
    }
    emit m_pModule->parameterChanged();
}

void cRangeObsermatic::setOverloadVeinComponent(bool overloadOn)
{
    disconnect(m_veinParOverloadOnOff, 0, this, 0); // we don't want a signal here
    if (overloadOn)
        m_veinParOverloadOnOff->setValue(QVariant(1));
    else if (m_rangeSetManual) // only after manuell setting of range
        m_veinParOverloadOnOff->setValue(QVariant(0));

    m_rangeSetManual = false;
    connect(m_veinParOverloadOnOff, &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinOverloadReset);
}

void cRangeObsermatic::onVeinOverloadReset(const QVariant &overload)
{
    disconnect(m_veinParOverloadOnOff, 0, this, 0); // we don't want a signal here
    if (overload.toInt() == 0) // allthough there is a validation for this value we only accept 0 here
        // and then we force setting new ranges
        setRanges(true);

    // in each case we reset overload here
    m_veinParOverloadOnOff->setValue(0);
    connect(m_veinParOverloadOnOff, &VfModuleParameter::sigValueChanged, this, &cRangeObsermatic::onVeinOverloadReset);
}

void cRangeObsermatic::onVeinPreScalingAnyChange()
{
    for(int i=0; i<m_veinRangeGroupPreScalingInfo.length(); ++i){
        double factor = 1;
        if(i < m_veinRangeGroupPreScalingList.length()) {
            if(m_veinRangeGroupPreScalingEnabledList.at(i)->getValue().toBool() == true) {
                QString equation=m_veinRangeGroupPreScalingList.at(i)->getValue().toString();
                QStringList fac=equation.split("*");
                if(fac.length()>0){
                    double num = fac.at(0).split("/")[1].toDouble();
                    double denom = fac.at(0).split("/")[0].toDouble();
                    factor = num / denom;
                }
                // the correction factor is the inverse of the transformer ratio
                if(fac.length()>1) {
                    if (fac.at(1) == "(sqrt(3))")
                        factor = factor/sqrt(3);
                    else if(fac.at(1) == "(1/sqrt(3))")
                        factor = factor*sqrt(3);
                }
            }
        }

        m_veinRangeGroupPreScalingInfo.at(i)->setValue(factor);
        for(int channel = 0; channel<m_RangeMeasChannelList.length(); ++channel)
            m_RangeMeasChannelList.at(channel)->getSharedChannelData()->setPreScaling(getPreScaling(channel));
    }
    setRanges(true);
}

void cRangeObsermatic::handleRangeSetFinished(int channelIdx, const QString &rangeName)
{
    const QString &channelMName = m_RangeMeasChannelList[channelIdx]->getMName();
    newRangeToVeinAndConf(channelIdx, rangeName);

    if (m_channelMNamesWithPendingRangeChange.remove(channelMName) && m_channelMNamesWithPendingRangeChange.isEmpty()) {
        m_pRangingSignal->setValue(QVariant(0));
        m_nWaitAfterRanging = 1;
    }
}

void cRangeObsermatic::handleRangeChanged(int channelIdx, const QString &rangeName)
{
    // Our changes are handled in handleRangeSetFinished
    const QString &channelMName = m_RangeMeasChannelList[channelIdx]->getMName();
    if (m_channelMNamesWithPendingRangeChange.contains(channelMName))
        return;

    // Most likely changed by others - e.g generator - OR high frequent range set on SCPI (which can be
    // a matter of non blocking in test)
    newRangeToVeinAndConf(channelIdx, rangeName);
    setNewRangeCoefficients(channelIdx);
    if (!m_writeDspGainScaleStateMachine.isRunning())
        m_writeDspGainScaleStateMachine.start();
}

void cRangeObsermatic::newRangeToVeinAndConf(int channelIdx, const QString &rangeName)
{
    const QString rangeAlias = ChannelRangeObserver::Range::getAliasFromName(rangeName);
    m_veinRangeAliasParameterList.at(channelIdx)->setValue(rangeAlias);
    m_ConfPar.setCurrentRangeName(channelIdx, rangeName);
}

void cRangeObsermatic::catchInterfaceAnswer(quint32 msgnr, quint8 reply)
{
    if (msgnr == 0) { // 0 was reserved for async. messages
    }
    else {
        // because rangemodulemeasprogram, adjustment and rangeobsermatic share the same dsp interface
        if (m_MsgNrCmdList.contains(msgnr)) {
            int cmd = m_MsgNrCmdList.take(msgnr);
            switch (cmd) {
            case readgainscale:
                if (reply == ack)
                    emit activationContinue();
                else
                    notifyError(readdspgaincorrErrMsg);
                break;
            case writegainScale:
                if (reply == ack)
                    emit activationContinue();
                else
                    notifyError(writedspgaincorrErrMsg);
                break;
            }
        }
    }
}

void cRangeObsermatic::catchChannelReply(quint32 msgnr)
{
    int cmd = m_MsgNrCmdList.take(msgnr);
    switch (cmd) {
    case resetstatus: // for the moment we do nothing here
        break;
    case readstatus:
        if (m_nReadStatusPending > 0) {
            m_nReadStatusPending--;
            if (m_nReadStatusPending == 0)
                analyzeStatus();
        }
        break;

    default:
        break;
    }
}

void cRangeObsermatic::catchChannelNewRangeList()
{
    cRangeMeasChannel* channel = qobject_cast<cRangeMeasChannel*>(QObject::sender());
    m_ChannelRangeValidatorHash[channel->getMName()]->setValidator(channel->getAvailAliasList());
    m_pModule->exportMetaData();
    setRanges(true); // after a new range list was detected, we force setting ranges because it may be that the actual range disappeared
}


double cRangeObsermatic::getPreScaling(int channelIdx)
{
    double prescaleValue = 1;
    int groupPresacalingIdxFound = -1;
    const QStringList channelAliases = m_pModule->getSharedChannelRangeObserver()->getChannelAliases();
    if(channelIdx < channelAliases.length()){
        QString alias = channelAliases.at(channelIdx);
        for(int groupListIdx = 0; groupListIdx<m_GroupList.length(); groupListIdx++) {
            if(m_GroupList[groupListIdx].contains(alias))
                groupPresacalingIdxFound = groupListIdx;
        }
    }

    if(groupPresacalingIdxFound < m_veinRangeGroupPreScalingList.length() && groupPresacalingIdxFound > -1)
        prescaleValue = m_veinRangeGroupPreScalingInfo.at(groupPresacalingIdxFound)->getValue().toDouble();
    return prescaleValue;
}

}
