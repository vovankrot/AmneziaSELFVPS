#pragma once
#include "configurator_base.h"
class MieruConfigurator : public ConfiguratorBase
{
    Q_OBJECT
public:
    using ConfiguratorBase::ConfiguratorBase;
    QString createConfig(const ServerCredentials &credentials, DockerContainer container,
                         const QJsonObject &containerConfig, ErrorCode &errorCode) override;
};
