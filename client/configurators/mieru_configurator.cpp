#include "mieru_configurator.h"
#include "core/mieruConfig.h"
#include "core/networkUtilities.h"
#include <QJsonDocument>

QString MieruConfigurator::createConfig(const ServerCredentials &credentials, DockerContainer container,
                                      const QJsonObject &containerConfig, ErrorCode &errorCode)
{
    const auto settings = containerConfig.value(amnezia::config_key::mieru).toObject();
    const QString password = QString::fromUtf8(m_serverController->getTextFileFromContainer(
        container, credentials, amnezia::protocols::mieru::passwordPath, errorCode)).trimmed();
    if (errorCode != ErrorCode::NoError) return {};
    const auto transport = settings.value(amnezia::config_key::transport_proto).toString("tcp");
    const QJsonObject profile {{"server", NetworkUtilities::getIPAddress(credentials.hostName)},
        {"port", settings.value(amnezia::config_key::port).toString(amnezia::protocols::mieru::defaultPort).toInt()},
        {"transport", transport == "tcpandudp" ? QStringLiteral("TCP+UDP") : transport.toUpper()},
        {"user", "selfvps"}, {"password", password}};
    if (!MieruConfig::validProfile(profile)) { errorCode = ErrorCode::InternalError; return {}; }
    errorCode = ErrorCode::NoError;
    return QString::fromUtf8(QJsonDocument(profile).toJson(QJsonDocument::Compact));
}
