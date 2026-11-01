#include "naiveproxy_configurator.h"
#include "core/controllers/serverController.h"
#include "core/naiveProxyConfig.h"
#include <QJsonDocument>
#include <QUrl>
#include <QSslCertificate>
#include <QCryptographicHash>
#include "core/networkUtilities.h"

QString NaiveProxyConfigurator::createConfig(const ServerCredentials &credentials, DockerContainer container,
                                            const QJsonObject &containerConfig, ErrorCode &errorCode)
{
    const auto settings = containerConfig.value(amnezia::config_key::naiveproxy).toObject();
    QString domain = settings.value(amnezia::config_key::site).toString().toLower();
    if (domain.isEmpty()) domain = NetworkUtilities::getIPAddress(credentials.hostName);
    bool portOk = false;
    const int port = settings.value(amnezia::config_key::port).toString("8443").toInt(&portOk);
    if ((!NaiveProxyConfig::validDomain(domain) && !NaiveProxyConfig::publicIPv4(domain))
        || !portOk || port < 1 || port > 65535 || port == 80) {
        errorCode = ErrorCode::InternalError;
        return {};
    }
    const QString password = m_serverController->getTextFileFromContainer(container, credentials,
        amnezia::protocols::naiveproxy::passwordPath, errorCode).trimmed();
    if (errorCode != ErrorCode::NoError) return {};
    if (!QRegularExpression("^[0-9a-f]{64}$").match(password).hasMatch()) {
        errorCode = ErrorCode::InternalError;
        return {};
    }
    QUrl proxy;
    proxy.setScheme("https"); proxy.setHost(domain); proxy.setPort(port);
    proxy.setUserName("selfvps"); proxy.setPassword(password);
    const QString serverYaml = m_serverController->getTextFileFromContainer(DockerContainer::Hysteria2, credentials,
        amnezia::protocols::hysteria2::configPath, errorCode);
    if (errorCode != ErrorCode::NoError) return {};
    const auto listen = QRegularExpression(QStringLiteral("(?m)^listen:[ \\t]*:([0-9]+)[ \\t]*$")).match(serverYaml);
    if (!listen.hasMatch() || listen.captured(1).toUInt() < 1 || listen.captured(1).toUInt() > 65535) {
        errorCode = ErrorCode::InternalError; return {};
    }
    auto read = [&](const QString &path) -> QString {
        if (errorCode != ErrorCode::NoError) return QString();
        return QString::fromUtf8(m_serverController->getTextFileFromContainer(DockerContainer::Hysteria2, credentials, path, errorCode)).trimmed();
    };
    const auto auth = read(amnezia::protocols::hysteria2::passwordPath);
    const auto obfs = read(amnezia::protocols::hysteria2::obfsPasswordPath);
    const auto sni = read(amnezia::protocols::hysteria2::masqueradeHostPath);
    const QSslCertificate cert(read(amnezia::protocols::hysteria2::certPath).toUtf8(), QSsl::Pem);
    const QString address = NetworkUtilities::getIPAddress(credentials.hostName);
    const QJsonObject udp {{"server", address + ":" + listen.captured(1)}, {"auth", auth},
        {"tls", QJsonObject {{"sni", sni}, {"insecure", true},
            {"pinSHA256", QString::fromLatin1(cert.digest(QCryptographicHash::Sha256).toHex())}}},
        {"obfs", QJsonObject {{"type", "salamander"}, {"salamander", QJsonObject {{"password", obfs}}}}}};
    if (errorCode != ErrorCode::NoError) return {};
    if (cert.isNull() || !NaiveProxyConfig::validUdpConfig(udp, address)) {
        errorCode = ErrorCode::TlsCertificateTrustMissing; return {};
    }
    const QJsonObject profile {{"listen", "socks://127.0.0.1:10811"},
                              {"proxy", proxy.toString(QUrl::FullyEncoded)}, {"udp_hysteria", udp}};
    errorCode = ErrorCode::NoError;
    return QString::fromUtf8(QJsonDocument(profile).toJson(QJsonDocument::Compact));
}
