#include "testdspinterface.h"
#include <dspinterface_p.h>
#include <dspvarresolver.h>

TestDspInterface::TestDspInterface(const QStringList &valueNamesList, int entityId, DspInterfaceInjectableTypes injectType) :
    MockDspInterface(entityId),
    m_injectType(injectType),
    m_valueNamesList(valueNamesList)
{
}

void TestDspInterface::setClientSmart(const Zera::ProxyClientPtr &client)
{
    connect(client.get(), &Zera::ProxyClient::connected,
            this, &TestDspInterface::onConnect);
    cDSPInterface::setClientSmart(client);
}

quint32 TestDspInterface::dspMemoryWrite(DspVarGroupClientInterface *varGroup)
{
    QString memGroupName = varGroup->getName();
    DspVarGroupClientInterface *currentVarGroup = d_ptr->findVariableGroup(varGroup->getName());
    bool nonEmptyMemgroupFound = false;
    if(currentVarGroup) {
        const QList<DspVarClientInterface*> currentVars = currentVarGroup->getVars();
        for(int var=0; var<currentVars.size(); ++var) {
            nonEmptyMemgroupFound = true;
            DspVarClientInterface* currentVar = currentVars[var];
            if (!checkDspVar(currentVar))
                continue;

            const QString varName = currentVar->Name();
            DspDataType dataType = currentVar->datatype();

            const int varSize = currentVar->size();
            QVector<float> varValues(varSize);
            for(int varEntry=0; varEntry<currentVar->size(); ++varEntry) {
                const float* valuePointer = currentVar->data() + varEntry;
                varValues[varEntry] = *valuePointer;
                QString label;
                if(varEntry == 0)
                    label = QString("%1:%2").arg(memGroupName, varName);
                else {
                    QString entryNum = QString("0000%1").arg(varEntry).right(4);
                    label = QString("%1:%2+%3").arg(memGroupName, varName, entryNum);
                }
                // There is this nasty float/uint cast
                // see DspVarGroupClientInterface::setVarData & DspVarGroupClientInterface::writeCommand()
                double value = 0.0;
                if(dataType == dspDataTypeInt) {
                    uint* uintPointer = (uint*) valuePointer;
                    value = *uintPointer;
                }
                else
                    value = *valuePointer;
                struct TVarsWritten write = { m_transactionCount, label, value };
                m_valuesWritten.append(write);
            }
            TestDspVarWriteData dspVarData{varName, varValues, m_transactionCount};
            emit sigDspVarWrite(dspVarData);
        }
    }
    if(!nonEmptyMemgroupFound) {
        struct TVarsWritten write = { m_transactionCount, QString("No variables found for varGroup %1").arg(memGroupName), float(qQNaN()) };
        m_valuesWritten.append(write);
    }
    m_transactionCount++;
    return sendCmdResponse("");
}

QString TestDspInterface::getInterfaceTypeInfo() const
{
    return stringifyDspInterfaceInjectableTypes(m_injectType);
}

QStringList TestDspInterface::getValueList()
{
    return m_valueNamesList;
}

QJsonObject TestDspInterface::dumpAll(bool dumpVarWrite)
{
    QJsonObject dump;
    QJsonObject memGroups = dumpMemoryGroups();
    memGroups = dumpVarList(memGroups);
    dump.insert("1-MemGroups", memGroups);
    dump.insert("2-CmdList", QJsonArray::fromStringList(dumpCycListItem()));
    if(dumpVarWrite)
        dump.insert("3-VarsWritten", dumpVariablesWritten());
    return dump;
}

QJsonObject TestDspInterface::dumpMemoryGroups()
{
    const QList<DspVarGroupClientInterface*> dspMemoryDataList = d_ptr->getMemoryDataList();
    QJsonObject dumpMemGroup;
    for(DspVarGroupClientInterface* memData : dspMemoryDataList) {
        QJsonObject entry;
        entry.insert("UserMemSize", int(memData->getUserMemSize()));
        entry.insert("UserMemSizeAligned", int(memData->getUserMemSizeAligned()));
        dumpMemGroup.insert(memData->getName(), entry);
    }
    return dumpMemGroup;
}

QJsonObject TestDspInterface::dumpVarList(QJsonObject inData)
{
    const QStringList varList = d_ptr->varList2String().split(";", Qt::SkipEmptyParts);
    QMap<QString, QJsonArray> memGroupVariables;
    for(const QString &var : varList) {
        // see: DspVarGroupClientInterface::VarListLong
        // ts << QString("%1,%2,%3,%4,%5;").arg(m_groupName, pDspVar->Name()).arg(pDspVar->size()).arg(pDspVar->datatype()).arg(seg);
        const QStringList entry = var.split(",", Qt::SkipEmptyParts);
        QString memGroup = entry[0];
        QString varName = entry[1];
        int size = entry[2].toInt();
        int dataType = entry[3].toInt();
        int segment = entry[4].toInt();
        QJsonObject jsonVar;
        jsonVar.insert("Name", varName);
        jsonVar.insert("Size", size);
        jsonVar.insert("TypeData", dspVarDataTypeToJson(dataType));
        jsonVar.insert("Segment", dspVarSegmentToJson(segment));

        memGroupVariables[memGroup].append(jsonVar);
    }
    QJsonObject outData = inData;
    for(auto iter=memGroupVariables.constBegin(); iter!=memGroupVariables.constEnd(); iter++) {
        QJsonObject group = outData[iter.key()].toObject();
        group.insert("Variables", iter.value());
        outData.insert(iter.key(), group);
    }
    return outData;
}

QStringList TestDspInterface::dumpCycListItem()
{
    return d_ptr->getCyclicCmdListForTest();
}

QJsonObject TestDspInterface::dumpVariablesWritten()
{
    QJsonObject values;
    for(int i=0; i<m_valuesWritten.count(); ++i) {
        const TVarsWritten& entry = m_valuesWritten[i];
        QString num = QString("0000%1").arg(entry.transcationCount).right(4);
        QString key = QString("WriteNo: %1 / Handle:Variable: %2").arg(num, entry.groupVarName);
        values.insert(key,
                      QString("%1").arg(entry.dataWritten, -1, 'g', 6).toDouble());
    }
    return values;
}

void TestDspInterface::onConnect()
{
    Q_D(Zera::cDSPInterface);
    setEntityId(d->getEntityId()); // fire & forget
}

QString TestDspInterface::dspVarDataTypeToJson(int type)
{
    switch(type) {
    case dspDataTypeFloat:
        return "dspDataTypeFloat";
    case dspDataTypeInt:
        return "dspDataTypeInt";
    default:
        qFatal("Unknown DSP var type");
    }
}

QString TestDspInterface::dspVarSegmentToJson(int segment)
{
    switch(segment) {
    case dspInternalSegment:
        return "dspInternalSegment";
    case moduleLocalSegment:
        return "moduleLocalSegment";
    case moduleAlignedMemorySegment:
        return "moduleAlignedMemorySegment";
    case moduleGlobalSegment:
        return "moduleGlobalSegment";
    default:
        qFatal("Unknown DSP var segment");
    }
}

bool TestDspInterface::checkDspVar(DspVarClientInterface *dspVar)
{
    if (dspVar->getSegmentType() == dspInternalSegment) {
        DspVarResolver resolver;
        QString varName = dspVar->Name();
        const DspVarServerPtr dspServerVarFound = resolver.getDspVar(varName);
        if (dspServerVarFound == nullptr) {
            qCritical("%s not found in internal DSP variables", qPrintable(varName));
            return false;
        }
        if (dspVar->datatype() != dspServerVarFound->type) {
            qCritical("%s has wrong type", qPrintable(varName));
            return false;
        }
        if (dspVar->size() != dspServerVarFound->size) {
            qCritical("%s has wrong size", qPrintable(varName));
            return false;
        }
    }
    return true;
}
