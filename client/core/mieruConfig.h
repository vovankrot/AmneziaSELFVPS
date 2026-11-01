#pragma once
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

namespace MieruConfig {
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
