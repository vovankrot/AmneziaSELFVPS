#include "protocols_defs.h"

#include <QRandomGenerator>
#include <QJsonObject>

using namespace amnezia;

QDebug operator<<(QDebug debug, const amnezia::ProtocolEnumNS::Proto &p)
{
    QDebugStateSaver saver(debug);
    debug.nospace() << ProtocolProps::protoToString(p);

    return debug;
}

amnezia::Proto ProtocolProps::protoFromString(QString proto)
{
    QMetaEnum metaEnum = QMetaEnum::fromType<Proto>();
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        Proto p = static_cast<Proto>(i);
        if (proto == protoToString(p))
            return p;
    }
    return Proto::Any;
}

QString ProtocolProps::protoToString(amnezia::Proto p)
{
    if (p == Proto::Any)
        return "";

    QMetaEnum metaEnum = QMetaEnum::fromType<Proto>();
    QString protoKey = metaEnum.valueToKey(static_cast<int>(p));
    return protoKey.toLower();
}

QList<amnezia::Proto> ProtocolProps::allProtocols()
{
    QMetaEnum metaEnum = QMetaEnum::fromType<Proto>();
    QList<Proto> all;
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        all.append(static_cast<Proto>(i));
    }

    return all;
}

TransportProto ProtocolProps::transportProtoFromString(QString p)
{
    QMetaEnum metaEnum = QMetaEnum::fromType<TransportProto>();
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        TransportProto tp = static_cast<TransportProto>(i);
        if (p.toLower() == transportProtoToString(tp).toLower())
            return tp;
    }
    return TransportProto::Udp;
}

QString ProtocolProps::transportProtoToString(TransportProto proto, Proto p)
{
    QMetaEnum metaEnum = QMetaEnum::fromType<TransportProto>();
    QString protoKey = metaEnum.valueToKey(static_cast<int>(proto));
    return protoKey.toLower();
}

QMap<amnezia::Proto, QString> ProtocolProps::protocolHumanNames()
{
    return { { Proto::OpenVpn, "OpenVPN" },
             { Proto::ShadowSocks, "Shadowsocks" },
             { Proto::Cloak, "Cloak" },
             { Proto::WireGuard, "WireGuard" },
             { Proto::Awg, "AmneziaWG" },
             { Proto::Ikev2, "IKEv2" },
             { Proto::L2tp, "L2TP" },
             { Proto::Xray, "XRay" },
             { Proto::SSXray, "Shadowsocks"},
             { Proto::Hysteria2, "Hysteria 2" },
             { Proto::AnyTls, "AnyTLS" },
             { Proto::NaiveProxy, "NaïveProxy" },
             { Proto::Mieru, "Mieru" },


             { Proto::TorWebSite, "Website in Tor network" },
             { Proto::Dns, "DNS Service" },
             { Proto::Sftp, QObject::tr("SFTP service") },
             { Proto::Socks5Proxy, QObject::tr("SOCKS5 proxy server") } };
}

QMap<amnezia::Proto, QString> ProtocolProps::protocolDescriptions()
{
    return {};
}

amnezia::ServiceType ProtocolProps::protocolService(Proto p)
{
    switch (p) {
    case Proto::Any: return ServiceType::None;

    case Proto::OpenVpn: return ServiceType::Vpn;
    case Proto::Cloak: return ServiceType::Vpn;
    case Proto::ShadowSocks: return ServiceType::Vpn;
    case Proto::WireGuard: return ServiceType::Vpn;
    case Proto::Awg: return ServiceType::Vpn;
    case Proto::Ikev2: return ServiceType::Vpn;
    case Proto::Xray: return ServiceType::Vpn;
    case Proto::SSXray: return ServiceType::Vpn;
    case Proto::Hysteria2: return ServiceType::Vpn;
    case Proto::AnyTls: return ServiceType::Vpn;
    case Proto::NaiveProxy: return ServiceType::Vpn;
    case Proto::Mieru: return ServiceType::Vpn;

    case Proto::TorWebSite: return ServiceType::Other;
    case Proto::Dns: return ServiceType::Other;
    case Proto::Sftp: return ServiceType::Other;
    case Proto::Socks5Proxy: return ServiceType::Other;
    default: return ServiceType::Other;
    }
}

int ProtocolProps::getPortForInstall(Proto p)
{
    switch (p) {
    case Awg:
    case WireGuard:
    case ShadowSocks:
    case SSXray:
    case OpenVpn:
    case Socks5Proxy:
    case AnyTls:
    // Xray and Hysteria2 belong here too, and their absence was doing real damage:
    // they fell through to defaultPort(), so a new XRay install landed on 443 -- the
    // most inspected UDP port there is -- while every other obfuscated protocol got a
    // high random one. On a flagged IP that is the difference between a tunnel that
    // carries traffic and one that connects and then sits silent. by vovankrot
    case Xray:
    case Hysteria2:
    case Mieru:
        return QRandomGenerator::global()->bounded(protocols::minObfuscatedPort, protocols::maxObfuscatedPort);
    default:
        return defaultPort(p);
    }
}

int ProtocolProps::defaultPort(Proto p)
{
    switch (p) {
    case Proto::Any: return -1;
    case Proto::OpenVpn: return QString(protocols::openvpn::defaultPort).toInt();
    case Proto::Cloak: return QString(protocols::cloak::defaultPort).toInt();
    case Proto::ShadowSocks: return QString(protocols::shadowsocks::defaultPort).toInt();
    case Proto::WireGuard: return QString(protocols::wireguard::defaultPort).toInt();
    case Proto::Awg: return QString(protocols::awg::defaultPort).toInt();
    case Proto::Xray: return QString(protocols::xray::defaultPort).toInt();
    case Proto::SSXray: return QString(protocols::shadowsocks::defaultPort).toInt();
    case Proto::Hysteria2: return QString(protocols::hysteria2::defaultPort).toInt();
    case Proto::AnyTls: return QString(protocols::anytls::defaultPort).toInt();
    case Proto::NaiveProxy: return 8443;
    case Proto::Mieru: return 43881;
    case Proto::Ikev2: return -1;
    case Proto::L2tp: return -1;

    case Proto::TorWebSite: return -1;
    case Proto::Dns: return 53;
    case Proto::Sftp: return 222;
    case Proto::Socks5Proxy: return 38080;
    default: return -1;
    }
}

bool ProtocolProps::defaultPortChangeable(Proto p)
{
    switch (p) {
    case Proto::Any: return false;
    case Proto::OpenVpn: return true;
    case Proto::Cloak: return true;
    case Proto::ShadowSocks: return true;
    case Proto::WireGuard: return true;
    case Proto::Awg: return true;
    case Proto::Ikev2: return false;
    case Proto::L2tp: return false;
    case Proto::Xray: return true;
    case Proto::SSXray: return true;
    case Proto::Hysteria2: return true;
    case Proto::AnyTls: return true;
    case Proto::NaiveProxy: return true;
    case Proto::Mieru: return true;

    case Proto::TorWebSite: return false;
    case Proto::Dns: return false;
    case Proto::Sftp: return true;
    case Proto::Socks5Proxy: return true;
    default: return false;
    }
}

TransportProto ProtocolProps::defaultTransportProto(Proto p)
{
    switch (p) {
    case Proto::Any: return TransportProto::Udp;
    case Proto::OpenVpn: return TransportProto::Udp;
    case Proto::Cloak: return TransportProto::Tcp;
    case Proto::ShadowSocks: return TransportProto::TcpAndUdp;
    case Proto::WireGuard: return TransportProto::Udp;
    case Proto::Awg: return TransportProto::Udp;
    case Proto::Ikev2: return TransportProto::Udp;
    case Proto::L2tp: return TransportProto::Udp;
    case Proto::Xray: return TransportProto::Tcp;
    case Proto::SSXray: return TransportProto::Tcp;
    case Proto::Hysteria2: return TransportProto::Udp;
    case Proto::AnyTls: return TransportProto::Tcp;
    case Proto::NaiveProxy: return TransportProto::Tcp;
    case Proto::Mieru: return TransportProto::Tcp;

    // non-vpn
    case Proto::TorWebSite: return TransportProto::Tcp;
    case Proto::Dns: return TransportProto::Udp;
    case Proto::Sftp: return TransportProto::Tcp;
    case Proto::Socks5Proxy: return TransportProto::Tcp;
    }

    // Every enumerator is handled above, but an enum variable can legally hold a
    // value outside that set (e.g. from a static_cast of stored settings), so the
    // compiler still needs a return here (MSVC C4715). Udp is the safest default:
    // it matches the majority of the VPN protocols. by vovankrot
    return TransportProto::Udp;
}

bool ProtocolProps::defaultTransportProtoChangeable(Proto p)
{
    switch (p) {
    case Proto::Any: return false;
    case Proto::OpenVpn: return true;
    case Proto::Cloak: return false;
    case Proto::ShadowSocks: return false;
    case Proto::WireGuard: return false;
    case Proto::Awg: return false;
    case Proto::Ikev2: return false;
    case Proto::L2tp: return false;
    case Proto::Xray: return false;
    case Proto::SSXray: return false;
    case Proto::Hysteria2: return false;
    case Proto::AnyTls: return false;
    case Proto::NaiveProxy: return false;
    case Proto::Mieru: return true;

    // non-vpn
    case Proto::TorWebSite: return false;
    case Proto::Dns: return false;
    case Proto::Sftp: return false;
    case Proto::Socks5Proxy: return false;
    default: return false;
    }
    return false;
}

QString ProtocolProps::key_proto_config_data(Proto p)
{
    return protoToString(p) + "_config_data";
}

QString ProtocolProps::key_proto_config_path(Proto p)
{
    return protoToString(p) + "_config_path";
}

QString ProtocolProps::getProtocolVersion(const QJsonObject &protocolConfig)
{
    return protocolConfig.value(config_key::protocolVersion).toString();
}

QString ProtocolProps::getProtocolVersionString(const QJsonObject &protocolConfig)
{
    auto version = getProtocolVersion(protocolConfig);

    if (version == protocols::awg::awgV3) return QObject::tr(" (version 3)");
    if (version == protocols::awg::awgV2) return QObject::tr(" (version 2)");
    if (version == protocols::awg::awgV1_5) return QObject::tr(" (version 1.5)");
    return "";
}
