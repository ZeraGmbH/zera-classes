#ifndef TESTSNIFFER_H
#define TESTSNIFFER_H

#include "testdspinterface.h"
#include <scpiconnection.h>
#include <vs_abstractdatabase.h>
#include <QJsonArray>

class TestSniffer : public QObject
{
    Q_OBJECT
public:
    // ----- What to sniff -----
    void sniffDspVarWrites(const QList<TestDspInterfacePtr> &testDspInterfaces, int limitVarSize=0);

    enum ScpiRecordype {
        queryOnly,
        cmdOnly,
        all
    };
    void sniffScpiIoServer(ScpiConnection* server, ScpiRecordype type, const QString &serverLabel = "mt310s2d");

    void sniffVeinTouchValues(VeinStorage::AbstractDatabase* veinStorage, const QList<int> &entities);
    void sniffVeinChangeValues(VeinStorage::AbstractDatabase* veinStorage, const QList<int> &entities);

    // To add sections for analysis
    void addComment(const QString &comment);


    // ----- Results -----
    void clear(); // remove?
    QByteArray dump() const; // JSON / all

    int getDspVarWrittenCount() const;

    // Test specific DSP var writes
    float findFirstDspWriteValue(const QString &dspVarName, int dspChannelNr) const;
    struct DspVarValue {
        float channelvalueWritten;
        int timeMs;
    };
    QList<DspVarValue> findAllDspWriteValues(const QString &dspVarName, int dspChannelNr) const;

private:
    void onDspVariableWrite(const TestDspVarWriteData &dspVar, int limitVarSize, const QString &dspInterfaceInfo);
    void onScpiCmdExecutionDone(const QString &scpi, const QString &response, ScpiRecordype type, const QString &serverLabel);
    void onVeinValueSet(int entityId, const QString &componentName, const QVariant &setValue, const QString &accessLabel);

    QJsonArray m_signalsCollected;
    struct DspVarWrite {
        QString variableName;
        QVector<float> valuesWritten;
        int timeMs;
    };
    QList<DspVarWrite> m_dspVariablesWritten;
};

#endif // TESTSNIFFER_H
