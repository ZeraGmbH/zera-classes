#include <xmlconfigreader.h>
#include "basemoduleconfiguration.h"

BaseModuleConfiguration::BaseModuleConfiguration()
{
    m_pXMLReader = new Zera::XMLConfig::cReader();
}

BaseModuleConfiguration::~BaseModuleConfiguration()
{
    delete m_pXMLReader;
}
