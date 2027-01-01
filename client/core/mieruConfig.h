#pragma once
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include "protocols/protocols_defs.h"

namespace MieruConfig {
inline QString clientTransport(const QJsonObject &settings)
{
    const auto transport = settings.value(amnezia::config_key::transport_proto).toString("tcp");
    return transport == "tcpandudp" ? QStringLiteral("TCP+UDP") : transport.toUpper();
}

inline int configuredPort(const QJsonObject &settings)
{
    const auto port = settings.value(amnezia::config_key::port);
    return port.isDouble() ? port.toInt() : port.toString(amnezia::protocols::mieru::defaultPort).toInt();
}

inline bool portChanged(const QJsonObject &previous, const QJsonObject &updated)
{
    return configuredPort(previous) != configuredPort(updated);
}

inline bool validProfile(const QJsonObject &profile, const QString &expectedServer = {})
{
    if (profile.keys() != QStringList {"password", "port", "server", "transport", "user"}) return false;
    const auto server = profile.value("server").toString();
    const QHostAddress address(server);
    const auto number = profile.value("port");
    const auto transport = profile.value("transport").toString();
    static const QRegularExpression password(QStringLiteral("\\A[0-9a-f]{64}\\z"));
    return address.protocol() == QAbstractSocket::IPv4Protocol && address.toString() == server
        && address.toIPv4Address() != 0 && address.toIPv4Address() < 0xe0000000U
        && !address.isNull() && !address.isMulticast() && !address.isLoopback() && !address.isLinkLocal()
        && (expectedServer.isEmpty() || server == expectedServer)
        && number.isDouble() && number.toDouble() == number.toInt() && number.toInt() >= 1025 && number.toInt() <= 65535
        && (transport == "TCP" || transport == "UDP" || transport == "TCP+UDP") && profile.value("user") == "selfvps"
        && password.match(profile.value("password").toString()).hasMatch();
}

inline QJsonObject withLocalTransport(const QJsonObject &previous, const QJsonObject &updated)
{
    using namespace amnezia;
    auto settings = previous;
    settings.insert(config_key::port, updated.value(config_key::port));
    settings.insert(config_key::transport_proto, updated.value(config_key::transport_proto));

    auto profile = QJsonDocument::fromJson(previous.value(config_key::last_config).toString().toUtf8()).object();
    if (validProfile(profile) && !portChanged(previous, updated)) {
        profile.insert("port", configuredPort(settings));
        profile.insert("transport", clientTransport(settings));
        if (validProfile(profile)) {
            settings.insert(config_key::last_config, QString::fromUtf8(QJsonDocument(profile).toJson(QJsonDocument::Compact)));
            return settings;
        }
    }
    settings.remove(config_key::last_config);
    return settings;
}

inline QJsonObject client(const QJsonObject &profile, int localPort)
{
    QJsonArray bindings;
    const auto transport = profile.value("transport").toString();
    const QStringList transports = transport == "TCP+UDP" ? QStringList {"TCP", "UDP"} : QStringList {transport};
    for (const auto &protocol : transports)
        bindings.append(QJsonObject {{"port", profile.value("port")}, {"protocol", protocol}});
    const QJsonObject remote {{"ipAddress", profile.value("server")}, {"portBindings", bindings}};
    const QJsonObject selected {{"profileName", "selfvps"},
        {"user", QJsonObject {{"name", profile.value("user")}, {"password", profile.value("password")}}},
        {"servers", QJsonArray {remote}}, {"mtu", 1400}, {"handshakeMode", "HANDSHAKE_STANDARD"}};
    return QJsonObject {{"profiles", QJsonArray {selected}}, {"activeProfile", "selfvps"},
        {"rpcPort", 0}, {"socks5Port", localPort}, {"socks5ListenLAN", false}, {"loggingLevel", "WARN"}};
}
}
