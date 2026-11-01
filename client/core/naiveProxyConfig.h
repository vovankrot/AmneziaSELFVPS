#pragma once
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>

namespace NaiveProxyConfig {
inline bool publicIPv4(const QString &host)
{
    const QHostAddress ip(host);
    if (ip.protocol() != QAbstractSocket::IPv4Protocol || ip.toString() != host) return false;
    const quint32 value = ip.toIPv4Address();
    const auto first = value >> 24, second = (value >> 16) & 255;
    return first != 0 && first != 10 && first != 127 && first < 224
        && !(first == 100 && second >= 64 && second <= 127)
        && !(first == 169 && second == 254) && !(first == 172 && second >= 16 && second <= 31)
        && !(first == 192 && second == 168) && !(first == 198 && (second == 18 || second == 19));
}
inline bool validDomain(const QString &domain)
{
    if (domain.size() > 253 || !QHostAddress(domain).isNull()) return false;
    static const QRegularExpression pattern(QStringLiteral(
        "\\A(?:[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\\.)+[a-zA-Z]{2,63}\\z"));
    return pattern.match(domain).hasMatch();
}

inline bool validProfile(const QJsonObject &profile)
{
    auto keys = profile.keys(); keys.removeAll("udp_hysteria");
    if (keys != QStringList {"listen", "proxy"}) return false;
    const QUrl listen(profile.value("listen").toString(), QUrl::StrictMode);
    const QUrl proxy(profile.value("proxy").toString(), QUrl::StrictMode);
    return listen.isValid() && listen.scheme() == "socks" && listen.host() == "127.0.0.1"
        && listen.port() > 0 && listen.port() <= 65535 && listen.userInfo().isEmpty()
        && listen.path().isEmpty() && !listen.hasQuery() && !listen.hasFragment()
        && proxy.isValid() && proxy.scheme() == "https" && (validDomain(proxy.host()) || publicIPv4(proxy.host()))
        && proxy.port() > 0 && proxy.port() <= 65535 && proxy.port() != 80 && !proxy.userName().isEmpty() && !proxy.password().isEmpty()
        && proxy.path().isEmpty() && !proxy.hasQuery() && !proxy.hasFragment();
}

inline bool validUdpConfig(const QJsonObject &config, const QString &server)
{
    if (config.keys() != QStringList {"auth", "obfs", "server", "tls"}) return false;
    const QUrl endpoint("socks://" + config.value("server").toString(), QUrl::StrictMode);
    const auto tls = config.value("tls").toObject();
    const auto obfs = config.value("obfs").toObject();
    const auto salamander = obfs.value("salamander").toObject();
    static const QRegularExpression pin(QStringLiteral("\\A[0-9a-fA-F]{64}\\z"));
    return endpoint.isValid() && endpoint.host() == server && endpoint.port() > 0 && endpoint.port() <= 65535
        && endpoint.userInfo().isEmpty() && endpoint.path().isEmpty() && !endpoint.hasQuery() && !endpoint.hasFragment()
        && !config.value("auth").toString().isEmpty() && config.value("auth").toString().size() <= 256
        && tls.keys() == QStringList {"insecure", "pinSHA256", "sni"}
        && tls.value("insecure").isBool() && tls.value("insecure").toBool()
        && pin.match(tls.value("pinSHA256").toString()).hasMatch() && validDomain(tls.value("sni").toString())
        && obfs.keys() == QStringList {"salamander", "type"} && obfs.value("type") == "salamander"
        && salamander.keys() == QStringList {"password"} && !salamander.value("password").toString().isEmpty()
        && salamander.value("password").toString().size() <= 256;
}

// Every DNS packet is rewritten to TCP and chained through Naive's SOCKS.
// No freedom outbound: non-DNS UDP cannot silently escape to the physical NIC.
inline QJsonObject router(int upstreamPort, int udpPort = 0)
{
    const QJsonObject server {{"address", "127.0.0.1"}, {"port", upstreamPort}};
    const QJsonObject proxy {{"tag", "proxy"}, {"protocol", "socks"},
        {"settings", QJsonObject {{"servers", QJsonArray {server}}}}};
    const QJsonObject dns {{"tag", "dns-tcp"}, {"protocol", "dns"},
        {"settings", QJsonObject {{"rewriteNetwork", "tcp"}, {"rewriteAddress", "1.1.1.1"},
            {"rules", QJsonArray {QJsonObject {{"action", "direct"}}}}}},
        {"streamSettings", QJsonObject {{"sockopt", QJsonObject {{"dialerProxy", "proxy"}}}}}};
    const QJsonObject inbound {{"tag", "socks-in"}, {"listen", "127.0.0.1"},
        {"port", 10812}, {"protocol", "socks"},
        {"settings", QJsonObject {{"auth", "password"}, {"udp", true}, {"ip", "127.0.0.1"}}}};
    QJsonObject result {
        {"log", QJsonObject {{"loglevel", "warning"}}},
        {"inbounds", QJsonArray {inbound}},
        {"outbounds", QJsonArray {proxy, dns,
            QJsonObject {{"tag", "blocked"}, {"protocol", "blackhole"}}}},
        {"routing", QJsonObject {{"domainStrategy", "AsIs"}, {"rules", QJsonArray {
            QJsonObject {{"type", "field"}, {"inboundTag", QJsonArray {"socks-in"}},
                {"port", "53"}, {"outboundTag", "dns-tcp"}},
            QJsonObject {{"type", "field"}, {"network", "udp"}, {"outboundTag", "blocked"}}
        }}}}
    };
    if (udpPort > 0) {
        auto outbounds = result.value("outbounds").toArray();
        outbounds.append(QJsonObject {{"tag", "udp-hysteria"}, {"protocol", "socks"},
            {"settings", QJsonObject {{"servers", QJsonArray {QJsonObject {{"address", "127.0.0.1"}, {"port", udpPort}}}}}}});
        result.insert("outbounds", outbounds);
        auto routing = result.value("routing").toObject();
        auto rules = routing.value("rules").toArray();
        auto udp = rules[1].toObject(); udp.insert("outboundTag", "udp-hysteria"); rules[1] = udp;
        routing.insert("rules", rules); result.insert("routing", routing);
    }
    return result;
}

inline bool isLoopbackRouter(const QJsonObject &config)
{
    if (config.keys() != QStringList {"inbounds", "log", "outbounds", "routing"}) return false;
    const auto outbounds = config.value("outbounds").toArray();
    if (outbounds.size() != 3 && outbounds.size() != 4) return false;
    const auto servers = outbounds.first().toObject().value("settings").toObject().value("servers").toArray();
    if (servers.size() != 1) return false;
    const int port = servers.first().toObject().value("port").toInt();
    if (port < 1 || port > 65535) return false;
    int udpPort = 0;
    if (outbounds.size() == 4) {
        const auto udpServers = outbounds[3].toObject().value("settings").toObject().value("servers").toArray();
        if (udpServers.size() != 1) return false;
        udpPort = udpServers.first().toObject().value("port").toInt();
        if (udpPort < 1 || udpPort > 65535 || udpPort == port) return false;
    }
    const auto expected = router(port, udpPort);
    if (config.value("outbounds") != expected.value("outbounds")
        || config.value("log") != expected.value("log")
        || config.value("routing") != expected.value("routing")) return false;
    const auto inbounds = config.value("inbounds").toArray();
    if (inbounds.size() != 1) return false;
    const auto inbound = inbounds.first().toObject();
    return inbound.keys() == QStringList {"listen", "port", "protocol", "settings", "tag"}
        && inbound.value("listen") == "127.0.0.1" && inbound.value("protocol") == "socks"
        && inbound.value("tag") == "socks-in";
}
}
