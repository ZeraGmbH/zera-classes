#ifndef SCPIMODULECOMMONFUNCTIONS_H
#define SCPIMODULECOMMONFUNCTIONS_H

#include <QString>

class ScpiModuleCommonFunctions
{
public:
    static bool isQuery(const QString &scpi);
};

#endif // SCPIMODULECOMMONFUNCTIONS_H
