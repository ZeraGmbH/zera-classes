#include "testsniffer.h"
#include <testloghelpers.h>
#include <timemachinefortest.h>
#include <vs_dumpjson.h>
#include <QString>

void TestSniffer::sniffDspVarWrites(const QList<TestDspInterfacePtr> &testDspInterfaces, int limitVarSize)
{
    for (const TestDspInterfacePtr &interface : testDspInterfaces) {
        const QString dspInterfaceInfo = interface->getInterfaceTypeInfo();
        connect(interface.get(), &TestDspInterface::sigDspVarWrite, this, [=](const TestDspVarWriteData &dspVar) {
            onDspVariableWrite(dspVar, limitVarSize, dspInterfaceInfo);
        });
    }
}

void TestSniffer::sniffScpiIoServer(ScpiConnection *server, ScpiRecordype type, const QString &serverLabel)
{
    connect(server, &ScpiConnection::sigNotifyScpiIo, this, [=](const QString &scpi, const QString &response) {
        onScpiCmdExecutionDone(scpi, response, type, serverLabel);
    });
}

void TestSniffer::sniffVeinTouchValues(VeinStorage::AbstractDatabase *veinStorage, const QList<int> &entities)
{
    for (int entityId : entities) {
        const QStringList componentNames = veinStorage->getComponentList(entityId);
        for (const QString &componentName : componentNames) {
            const VeinStorage::AbstractComponentPtr veinComponent = veinStorage->findComponent(entityId, componentName);
            connect(veinComponent.get(), &VeinStorage::AbstractComponent::sigValueSet, this, [=](const QVariant &setValue) {
                onVeinValueSet(entityId, componentName, setValue, "VeinSet");
            });
        }
    }
}

void TestSniffer::sniffVeinChangeValues(VeinStorage::AbstractDatabase *veinStorage, const QList<int> &entities)
{
    for (int entityId : entities) {
        const QStringList componentNames = veinStorage->getComponentList(entityId);
        for (const QString &componentName : componentNames) {
            const VeinStorage::AbstractComponentPtr veinComponent = veinStorage->findComponent(entityId, componentName);
            connect(veinComponent.get(), &VeinStorage::AbstractComponent::sigValueChange, this, [=](const QVariant &setValue) {
                onVeinValueSet(entityId, componentName, setValue, "VeinChange");
            });
        }
    }
}

void TestSniffer::addComment(const QString &comment)
{
    QJsonObject jsonComment;
    jsonComment["Am a"] = "Comment";
    jsonComment["comment"] = "--- " + comment + " ---";
    jsonComment["timeMs"] = TimeMachineForTest::getInstance()->getCurrentTimeMs();

    m_signalsCollected.append(jsonComment);
}

QByteArray TestSniffer::dump() const
{
    QJsonObject json;
    json["signals"] = m_signalsCollected;
    return TestLogHelpers::dump(json);
}

int TestSniffer::getDspVarWrittenCount() const
{
    return m_dspVariablesWritten.count();
}

float TestSniffer::findFirstDspWriteValue(const QString &dspVarName, int dspChannelNr) const
{
    for (int varIdx=0; varIdx<m_dspVariablesWritten.size(); ++varIdx) {
        if (m_dspVariablesWritten[varIdx].variableName == dspVarName)
            return m_dspVariablesWritten[varIdx].valuesWritten[dspChannelNr];
    }
    qCritical("No DSP write for group: %s found", qPrintable(dspVarName));
    return qQNaN();
}

QList<TestSniffer::DspVarValue> TestSniffer::findAllDspWriteValues(const QString &dspVarName, int dspChannelNr) const
{
    QList<DspVarValue> valuesFound;
    for (int varIdx=0; varIdx<m_dspVariablesWritten.size(); ++varIdx) {
        if (m_dspVariablesWritten[varIdx].variableName == dspVarName) {
            const DspVarWrite &var = m_dspVariablesWritten[varIdx];
            const float &value = var.valuesWritten[dspChannelNr];
            valuesFound.append(DspVarValue{value, var.timeMs});
        }
    }
    return valuesFound;
}

void TestSniffer::clear()
{
    m_signalsCollected = QJsonArray();
    m_dspVariablesWritten.clear();
}

void TestSniffer::onDspVariableWrite(const TestDspVarWriteData &dspVar, int limitVarSize, const QString &dspInterfaceInfo)
{
    QJsonObject jsonDspVar;
    int timeMs = TimeMachineForTest::getInstance()->getCurrentTimeMs();
    jsonDspVar["Am a"] = "DspVarWrite @ " + dspInterfaceInfo;
    jsonDspVar["varName"] = dspVar.varName;
    jsonDspVar["timeMs"] = timeMs;
    jsonDspVar["transActionNo"] = dspVar.transactionCount;

    QJsonArray values;
    int arrMax = dspVar.values.count();
    if (limitVarSize != 0 && limitVarSize<arrMax)
        arrMax = limitVarSize;

    for (int i=0; i<arrMax; ++i)
        values.append(QString::number(dspVar.values[i], 'g', 7).toDouble()); // We cannot add more digits - why exactly???
    jsonDspVar["varValues"] = values;
    m_signalsCollected.append(jsonDspVar);

    m_dspVariablesWritten.append(DspVarWrite{dspVar.varName, dspVar.values, timeMs});
}

void TestSniffer::onScpiCmdExecutionDone(const QString &scpi, const QString &response, ScpiRecordype type, const QString &serverLabel)
{
    QJsonObject jsonScpiVar;
    cSCPICommand cmd = scpi;
    bool isQuery = cmd.isQuery(0) || cmd.isQuery(1);
    bool doLog = false;
    if (isQuery && (type == queryOnly  || type == all))
        doLog = true;
    else if (!isQuery && (type == cmdOnly || type == all))
        doLog = true;

    if (doLog) {
        jsonScpiVar["Am a"] = serverLabel;
        jsonScpiVar["scpiCmd"] = scpi;
        jsonScpiVar["scpiResponse"] = response;
        jsonScpiVar["timeMs"] = TimeMachineForTest::getInstance()->getCurrentTimeMs();
        m_signalsCollected.append(jsonScpiVar);
    }
}

void TestSniffer::onVeinValueSet(int entityId, const QString &componentName, const QVariant &setValue, const QString &accessLabel)
{
    QJsonObject jsonVeinSet;
    jsonVeinSet["Am a"] = accessLabel;
    jsonVeinSet["veinComponent"] = QString("%1 / %2").arg(entityId).arg(componentName);
    jsonVeinSet["veinValue"] = VeinStorage::DumpJson::convertToJsonValue(setValue);
    jsonVeinSet["timeMs"] = TimeMachineForTest::getInstance()->getCurrentTimeMs();
    m_signalsCollected.append(jsonVeinSet);
}
