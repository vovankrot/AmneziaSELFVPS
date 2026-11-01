#include "containers_defs.h"

#include "QJsonObject"
#include "QJsonDocument"

QDebug operator<<(QDebug debug, const amnezia::DockerContainer &c)
{
    QDebugStateSaver saver(debug);
    debug.nospace() << ContainerProps::containerToString(c);

    return debug;
}

amnezia::DockerContainer ContainerProps::containerFromString(const QString &container)
{
    QMetaEnum metaEnum = QMetaEnum::fromType<DockerContainer>();
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        DockerContainer c = static_cast<DockerContainer>(i);
        if (container == containerToString(c))
            return c;
    }
    return DockerContainer::None;
}

QString ContainerProps::containerToString(amnezia::DockerContainer c)
{
    if (c == DockerContainer::None)
        return "none";
    if (c == DockerContainer::Cloak)
        return "amnezia-openvpn-cloak";
    if (c == DockerContainer::Awg)
        return "amnezia-awg";
    if (c == DockerContainer::Awg2)
        return "amnezia-awg2";
    QMetaEnum metaEnum = QMetaEnum::fromType<DockerContainer>();
    QString containerKey = metaEnum.valueToKey(static_cast<int>(c));

    return "amnezia-" + containerKey.toLower();
}

QString ContainerProps::containerTypeToString(amnezia::DockerContainer c)
{
    if (c == DockerContainer::None)
        return "none";
    if (c == DockerContainer::Ipsec)
        return "ikev2";
    if (c == DockerContainer::Awg)
        return "awg";
    if (c == DockerContainer::Awg2)
        return "awg";
    QMetaEnum metaEnum = QMetaEnum::fromType<DockerContainer>();
    QString containerKey = metaEnum.valueToKey(static_cast<int>(c));

    return containerKey.toLower();
}

QVector<amnezia::Proto> ContainerProps::protocolsForContainer(amnezia::DockerContainer container)
{
    switch (container) {
    case DockerContainer::None: return {};

    case DockerContainer::OpenVpn: return { Proto::OpenVpn };

    case DockerContainer::ShadowSocks: return { Proto::OpenVpn, Proto::ShadowSocks };

    case DockerContainer::Cloak: return { Proto::OpenVpn, Proto::ShadowSocks, Proto::Cloak };

    case DockerContainer::Ipsec: return { Proto::Ikev2 /*, Protocol::L2tp */ };

    case DockerContainer::Xray: return { Proto::Xray };

    case DockerContainer::XrayReality: return { Proto::Xray };

    case DockerContainer::SSXray: return { Proto::SSXray };

    case DockerContainer::Hysteria2: return { Proto::Hysteria2 };

    case DockerContainer::AnyTls: return { Proto::AnyTls };
    case DockerContainer::NaiveProxy: return { Proto::NaiveProxy };
    case DockerContainer::Mieru: return { Proto::Mieru };

    case DockerContainer::Dns: return { Proto::Dns };

    case DockerContainer::Sftp: return { Proto::Sftp };

    case DockerContainer::Socks5Proxy: return { Proto::Socks5Proxy };

    case DockerContainer::Awg: return { Proto::Awg };
    case DockerContainer::Awg2: return { Proto::Awg };
    default: return { defaultProtocol(container) };
    }
}

QList<DockerContainer> ContainerProps::allContainers()
{
    QMetaEnum metaEnum = QMetaEnum::fromType<DockerContainer>();
    QList<DockerContainer> all;
    for (int i = 0; i < metaEnum.keyCount(); ++i) {
        all.append(static_cast<DockerContainer>(i));
    }

    return all;
}

QMap<DockerContainer, QString> ContainerProps::containerHumanNames()
{
    return { { DockerContainer::None, "Not installed" },
             { DockerContainer::OpenVpn, "OpenVPN" },
             { DockerContainer::ShadowSocks, "OpenVPN over SS" },
             { DockerContainer::Cloak, "OpenVPN over Cloak" },
             { DockerContainer::WireGuard, "WireGuard" },
             // Awg2 is the container id (amnezia-awg2 on the server), not a protocol
             // generation. Which AmneziaWG generation actually runs now depends on the
             // header-protection switch: off behaves as v2, on is v3. Hardcoding "v2"
             // in the label was therefore wrong either way, and read as "the update
             // did not install". No version in the name; the AmneziaWG settings page
             // is where the generation is chosen.
             { DockerContainer::Awg, QObject::tr("AmneziaWG (legacy)") },
             { DockerContainer::Awg2, "AmneziaWG" },
             { DockerContainer::Xray, "XRay (mKCP)" },
             { DockerContainer::Ipsec, QObject::tr("IPsec") },
             { DockerContainer::SSXray, "Shadowsocks (XRay)"},
             { DockerContainer::Hysteria2, "Hysteria 2"},
             { DockerContainer::AnyTls, "AnyTLS"},
             { DockerContainer::NaiveProxy, "NaïveProxy + Hysteria2"},
             { DockerContainer::Mieru, "Mieru"},
             { DockerContainer::XrayReality, "XRay (REALITY)" },

             { DockerContainer::TorWebSite, QObject::tr("Website in Tor network") },
             { DockerContainer::Dns, QObject::tr("AmneziaDNS") },
             { DockerContainer::Sftp, QObject::tr("SFTP file sharing service") },
             { DockerContainer::Socks5Proxy, QObject::tr("SOCKS5 proxy server") } };
}

QMap<DockerContainer, QString> ContainerProps::containerDescriptions()
{
    return { { DockerContainer::Mieru, QObject::tr("Mieru: единый зашифрованный канал для TCP и UDP без домена и TLS-сертификата. Транспорт до VPS — TCP, UDP или TCP + UDP со случайным выбором для нового соединения. Перед подключением проверяются оба типа трафика; исключения приложений используют существующий механизм.") }, { DockerContainer::NaiveProxy, QObject::tr("Гибрид: TCP и DNS через NaïveProxy, UDP через Hysteria2 на том же VPS. Домен необязателен: сертификат можно выпустить на IP. TCP 80 нужен для автоматического продления.") }, { DockerContainer::OpenVpn,
               QObject::tr("OpenVPN is the most popular VPN protocol, with flexible configuration options. It uses its "
                           "own security protocol with SSL/TLS for key exchange.") },
             { DockerContainer::ShadowSocks,
               QObject::tr("Shadowsocks masks VPN traffic, making it resemble normal web traffic, but it may still be detected by certain analysis systems.") },
             { DockerContainer::Cloak,
               QObject::tr("OpenVPN over Cloak - OpenVPN with VPN masquerading as web traffic and protection against "
                           "active-probing detection. It is very resistant to detection, but offers low speed.") },
             { DockerContainer::WireGuard,
               QObject::tr("WireGuard - popular VPN protocol with high performance, high speed and low power "
                           "consumption.") },
             { DockerContainer::Awg,
               QObject::tr("AmneziaWG is a special protocol from Amnezia based on WireGuard. "
                           "It provides high connection speed and ensures stable operation even in the most challenging network conditions.") },
             { DockerContainer::Awg2,
                             QObject::tr("AmneziaWG is a modified WireGuard-based protocol with traffic obfuscation. "
                                                     "It can perform well in some networks, but real-world resistance to blocking depends on the current DPI/TSPU profile.") },
             { DockerContainer::Xray,
                             QObject::tr("XRay over mKCP with salamander obfuscation. UDP transport that masks traffic as "
                                                     "random noise rather than mimicking HTTPS -- survives DPI that clamps REALITY's TLS handshake on a flagged server IP, "
                                                     "at the cost of a lower throughput ceiling than a plain TCP connection.") },
             { DockerContainer::XrayReality,
                             QObject::tr("XRay with REALITY and XHTTP -- real TLS handshake against a genuine site (e.g. a major CDN), "
                                                     "so it looks like ordinary HTTPS, with traffic framed as HTTP request/response chunks instead of a raw "
                                                     "persistent stream. Fast on a clean connection. Gets clamped by DPI that has already flagged the server's "
                                                     "IP; use the mKCP variant there instead.") },
             { DockerContainer::Ipsec,
               QObject::tr("IKEv2/IPsec -  Modern stable protocol, a bit faster than others, restores connection after "
                           "signal loss. It has native support on the latest versions of Android and iOS.") },

             { DockerContainer::TorWebSite, QObject::tr("Deploy a WordPress site on the Tor network in two clicks.") },
             { DockerContainer::Dns,
               QObject::tr("Replace the current DNS server with your own. This will increase your privacy level.") },
             { DockerContainer::Sftp,
               QObject::tr("Create a file vault on your server to securely store and transfer files.") },
             { DockerContainer::Socks5Proxy,
               QObject::tr("") },
             { DockerContainer::SSXray,
               QObject::tr("Shadowsocks proxy via XRay core. Lightweight, fast, and resistant to DPI detection.") },
             { DockerContainer::Hysteria2,
               QObject::tr("Hysteria 2 — QUIC/UDP-based VPN with HTTPS masquerading and Brutal congestion control. "
                           "Very fast on lossy networks; UDP-only.") },
             { DockerContainer::AnyTls,
               QObject::tr("AnyTLS — TLS-in-TLS proxy with multiplexing. Looks like ordinary HTTPS traffic, TCP-based.") } };
}

QMap<DockerContainer, QString> ContainerProps::containerDetailedDescriptions()
{
    return { { DockerContainer::Mieru, QObject::tr("Mieru: единый зашифрованный канал для TCP и UDP без домена и TLS-сертификата. Транспорт до VPS — TCP, UDP или TCP + UDP со случайным выбором для нового соединения. Перед подключением проверяются оба типа трафика; исключения приложений используют существующий механизм.") }, { DockerContainer::NaiveProxy, QObject::tr("Единое подключение NaïveProxy + Hysteria2 для Windows x64 и VPS Linux x64. Установите Hysteria2 на этот VPS до настройки гибрида. NaïveProxy использует отдельный TCP-порт (по умолчанию 8443), а доверенный сертификат на IP или домен выпускается и продлевается через свободный TCP 80. REALITY на 443 можно сохранить. Оба канала проверяются до включения TUN; ошибка UDP останавливает всё подключение. DNS идёт по TCP на 1.1.1.1 внутри NaïveProxy. Раздельная маршрутизация сайтов недоступна.") },
        { DockerContainer::OpenVpn,
          QObject::tr("OpenVPN is one of the most popular and reliable VPN protocols. "
                      "It uses SSL/TLS encryption, supports a wide variety of devices and operating systems, "
                      "and is continuously improved by the community due to its open-source nature. "
                      "It provides a good balance between speed and security but is easily recognized by DPI systems, "
                      "making it susceptible to blocking.\n"
                      "\nFeatures:\n"
                      "* Available on all AmneziaVPN platforms\n"
                      "* Normal battery consumption on mobile devices\n"
                      "* Flexible customization for various devices and OS\n"
                      "* Operates over both TCP and UDP protocols") },
        { DockerContainer::ShadowSocks,
          QObject::tr("Shadowsocks is based on the SOCKS5 protocol and encrypts connections using AEAD cipher. "
                      "Although designed to be discreet, it doesn't mimic a standard HTTPS connection and can be detected by some DPI systems. "
                      "Due to limited support in Amnezia, we recommend using the AmneziaWG protocol.\n"
                      "\nFeatures:\n"
                      "* Available in AmneziaVPN only on desktop platforms\n"
                      "* Customizable encryption protocol\n"
                      "* Detectable by some DPI systems\n"
                      "* Operates over TCP protocol\n") },
        { DockerContainer::Cloak,
          QObject::tr("This combination includes the OpenVPN protocol and the Cloak plugin, specifically designed to protect against blocking.\n"
                      "\nOpenVPN securely encrypts all internet traffic between your device and the server.\n"
                      "\nThe Cloak plugin further protects the connection from DPI detection. "
                      "It modifies traffic metadata to disguise VPN traffic as regular web traffic and prevents detection through active probing. "
                      "If an incoming connection fails authentication, Cloak serves a fake website, making your VPN invisible to traffic analysis systems.\n"
                      "\nIn regions with heavy internet censorship, we strongly recommend using OpenVPN with Cloak from your first connection.\n"
                      "\nFeatures:\n"
                      "* Available on all AmneziaVPN platforms\n"
                      "* High power consumption on mobile devices\n"
                      "* Flexible configuration options\n"
                      "* Undetectable by DPI systems\n"
                      "* Operates over TCP protocol on port 443") },
        { DockerContainer::WireGuard,
          QObject::tr("WireGuard is a modern, streamlined VPN protocol offering stable connectivity and excellent performance across all devices. "
                      "It uses fixed encryption settings, delivering lower latency and higher data transfer speeds compared to OpenVPN. "
                      "However, WireGuard is easily identifiable by DPI systems due to its distinctive packet signatures, making it susceptible to blocking.\n"
                      "\nFeatures:\n"
                      "* Available on all AmneziaVPN platforms\n"
                      "* Low power consumption on mobile devices\n"
                      "* Minimal configuration required\n"
                      "* Easily detected by DPI systems (susceptible to blocking)\n"
                      "* Operates over UDP protocol") },
        { DockerContainer::Awg2,
          QObject::tr("AmneziaWG is a modern VPN protocol based on WireGuard, "
                      "combining simplified architecture with high performance across all devices. "
                                            "It adds obfuscation on top of WireGuard, but practical resistance to blocking depends on the current network environment and DPI/TSPU rules.\n"
                                            "\nUse it when you specifically need a WireGuard-like path and have validated it on the target network.\n"
                      "\nFeatures:\n"
                      "* Available on all AmneziaVPN platforms\n"
                      "* Low battery consumption on mobile devices\n"
                      "* Minimal settings required\n"
                                            "* Obfuscation effectiveness varies by network\n"
                      "* Operates over UDP protocol") },
        { DockerContainer::Xray,
          QObject::tr("XRay running VLESS over mKCP with salamander masking, this fork's default XRay variant. "
                      "Every packet is XORed into pseudo-random noise instead of imitating a known protocol, "
                      "which is what keeps it working on a server IP that DPI has already flagged -- REALITY's genuine "
                      "TLS handshake gets clamped on such an IP regardless of the site it mimics, while noise has "
                      "nothing for DPI to fingerprint.\n"
                      "\nFeatures:\n"
                      "* Resistant to DPI even on a flagged server IP\n"
                      "* UDP transport with a configurable throughput ceiling (Advanced XRay settings)\n"
                      "* Minimal battery consumption on devices\n"
                      "* Operates over mKCP (UDP)") },
        { DockerContainer::XrayReality,
          QObject::tr("REALITY is a protocol developed by the creators of XRay, designed specifically to combat high levels of internet censorship. "
                      "It performs a genuine TLS handshake against a real site (e.g. a major CDN) and forwards anyone who isn't "
                      "the real client to that site unmodified, so probing it just finds an ordinary website with a valid certificate. "
                      "This fork pairs REALITY with XHTTP rather than XTLS-Vision: traffic is framed as HTTP request/response chunks "
                      "instead of a raw persistent TCP stream, which is a different evasion mechanism from Vision's stream padding "
                      "(Vision does not work correctly over XHTTP -- it relies on manipulating raw TCP framing that HTTP request/response "
                      "boundaries break). This is this fork's second, independently installable XRay variant -- installing it does not "
                      "touch or remove the mKCP XRay container.\n"
                      "\nUnlike older protocols such as VMess and plain VLESS, REALITY needs no self-signed certificate DPI could "
                      "fingerprint, since the certificate it presents is the real site's own.\n"
                      "\nFeatures:\n"
                      "* Real TLS handshake -- looks like ordinary HTTPS to DPI\n"
                      "* Faster than mKCP on a clean (unflagged) server IP\n"
                      "* Gets clamped by DPI that has already flagged the server's IP -- use the mKCP variant there\n"
                      "* Operates over XHTTP (packet-up mode) + REALITY on port 443") },
        { DockerContainer::Ipsec,
          QObject::tr("IKEv2, combined with IPSec encryption, is a modern and reliable VPN protocol. "
                      "It reconnects quickly when switching networks or devices, making it ideal for dynamic network environments. "
                      "While it provides good security and speed, it's easily recognized by DPI systems and susceptible to blocking.\n"
                      "\nFeatures:\n"
                      "* Available in AmneziaVPN only on Windows\n"
                      "* Low battery consumption on mobile devices\n"
                      "* Minimal configuration required\n"
                      "* Detectable by DPI analysis systems(easily blocked)\n"
                      "* Operates over UDP protocol(ports 500 and 4500)") },

        { DockerContainer::TorWebSite, QObject::tr("Website in Tor network") },
        { DockerContainer::Dns, QObject::tr("DNS Service") },
        { DockerContainer::Sftp,
          QObject::tr("After installation, Amnezia will create a\n\n file storage on your server. "
                      "You will be able to access it using\n FileZilla or other SFTP clients, "
                      "as well as mount the disk on your device to access\n it directly from your device.\n\n"
                      "For more detailed information, you can\n find it in the support section under \"Create SFTP file storage.\" ") },
        { DockerContainer::Socks5Proxy, QObject::tr("SOCKS5 proxy server") },
        { DockerContainer::SSXray,
          QObject::tr("Shadowsocks proxy implemented with XRay core.\n"
                      "Lightweight protocol that effectively masks VPN traffic as regular web data.\n"
                      "\nFeatures:\n"
                      "* Fast and lightweight\n"
                      "* Resistant to DPI detection\n"
                      "* Good choice when XRay VLESS is not available") },
        { DockerContainer::Hysteria2,
          QObject::tr("Hysteria 2 is a modern censorship-resistant proxy built on QUIC.\n"
                      "It runs over UDP and uses HTTPS masquerading: unauthenticated clients see a real-looking website.\n"
                      "\nFeatures:\n"
                      "* QUIC/UDP transport — fast on lossy mobile networks\n"
                      "* HTTPS-style masquerade against active probing\n"
                      "* Brutal congestion control for high throughput\n"
                      "* Will not work on networks that block UDP") },
        { DockerContainer::AnyTls,
          QObject::tr("AnyTLS is a TLS-in-TLS multiplexed proxy.\n"
                      "It looks like ordinary HTTPS traffic to DPI, and uses TCP — so it works on UDP-blocked networks.\n"
                      "\nFeatures:\n"
                      "* TCP transport — works where UDP is blocked\n"
                      "* TLS-in-TLS framing — hard to fingerprint\n"
                      "* Connection multiplexing reduces latency") }
    };
}

amnezia::ServiceType ContainerProps::containerService(DockerContainer c)
{
    return ProtocolProps::protocolService(defaultProtocol(c));
}

Proto ContainerProps::defaultProtocol(DockerContainer c)
{
    switch (c) {
    case DockerContainer::None: return Proto::Any;
    case DockerContainer::OpenVpn: return Proto::OpenVpn;
    case DockerContainer::Cloak: return Proto::Cloak;
    case DockerContainer::ShadowSocks: return Proto::ShadowSocks;
    case DockerContainer::WireGuard: return Proto::WireGuard;
    case DockerContainer::Awg2: return Proto::Awg;
    case DockerContainer::Awg: return Proto::Awg;
    case DockerContainer::Xray: return Proto::Xray;
    case DockerContainer::XrayReality: return Proto::Xray;
    case DockerContainer::Ipsec: return Proto::Ikev2;
    case DockerContainer::SSXray: return Proto::SSXray;
    case DockerContainer::Hysteria2: return Proto::Hysteria2;
    case DockerContainer::AnyTls: return Proto::AnyTls;
    case DockerContainer::NaiveProxy: return Proto::NaiveProxy;
    case DockerContainer::Mieru: return Proto::Mieru;

    case DockerContainer::TorWebSite: return Proto::TorWebSite;
    case DockerContainer::Dns: return Proto::Dns;
    case DockerContainer::Sftp: return Proto::Sftp;
    case DockerContainer::Socks5Proxy: return Proto::Socks5Proxy;
    default: return Proto::Any;
    }
}

QString ContainerProps::containerTypeToProtocolString(DockerContainer c)
{
    if (c == DockerContainer::None)
        return "none";

    Proto p = defaultProtocol(c);
    return ProtocolProps::protoToString(p);
}

bool ContainerProps::isSupportedByCurrentPlatform(DockerContainer c)
{
    // The bundled native Naive client is currently Windows x64 only.
    if (c == DockerContainer::NaiveProxy || c == DockerContainer::Mieru) {
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
        return true;
#else
        return false;
#endif
    }
    // Desktop-hardened: hide 100% DPI-detectable protocols
    // and legacy AWG (less obfuscation than AWG2)
    switch (c) {
    case DockerContainer::OpenVpn:
    case DockerContainer::WireGuard:
    case DockerContainer::Ipsec:
    case DockerContainer::Awg:
        return false;
    default: break;
    }

#ifdef Q_OS_WINDOWS
    return true;

#elif defined(Q_OS_IOS)
    // Standard iOS build (without Network Extension limitations)
    switch (c) {
    case DockerContainer::WireGuard: return true;
    case DockerContainer::OpenVpn: return true;
    case DockerContainer::Awg2: return true;
    case DockerContainer::Awg: return true;
    case DockerContainer::Xray: return true;
    case DockerContainer::XrayReality: return true;
    case DockerContainer::Cloak: return true;
    case DockerContainer::SSXray: return true;
        //    case DockerContainer::ShadowSocks: return true;
    default:
        return false;
    }

#elif defined(MACOS_NE)
    // macOS build using Network Extension – allow OpenVPN for parity with iOS.
    switch (c) {
    case DockerContainer::OpenVpn: return true;
    case DockerContainer::WireGuard: return true;
    case DockerContainer::Awg2: return true;
    case DockerContainer::Awg: return true;
    case DockerContainer::Xray: return true;
    case DockerContainer::XrayReality: return true;
    case DockerContainer::SSXray: return true;
    case DockerContainer::Cloak:
    case DockerContainer::ShadowSocks:
        return false;
    default:
        return false;
    }
#elif defined(Q_OS_MAC)
    switch (c) {
    case DockerContainer::WireGuard: return true;
    case DockerContainer::Ipsec: return false;
    default: return true;
    }

#elif defined(Q_OS_ANDROID)
    switch (c) {
    case DockerContainer::WireGuard: return true;
    case DockerContainer::OpenVpn: return true;
    case DockerContainer::ShadowSocks: return false;
    case DockerContainer::Awg2: return true;
    case DockerContainer::Awg: return true;
    case DockerContainer::Cloak: return true;
    case DockerContainer::Xray: return true;
    case DockerContainer::XrayReality: return true;
    case DockerContainer::SSXray: return true;
    default: return false;
    }

#elif defined(Q_OS_LINUX)
    switch (c) {
    case DockerContainer::Ipsec: return false;
    default: return true;
    }

#else
    return false;
#endif
}

QStringList ContainerProps::fixedPortsForContainer(DockerContainer c)
{
    switch (c) {
    case DockerContainer::Ipsec: return QStringList { "500", "4500" };
    default: return {};
    }
}

bool ContainerProps::isEasySetupContainer(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Cloak: return true;
    case DockerContainer::Xray: return true;
    case DockerContainer::Hysteria2: return true;
    default: return false;
    }
}

QString ContainerProps::easySetupHeader(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Cloak: return tr("Recommended");
    case DockerContainer::Xray: return tr("Alternative");
    case DockerContainer::Hysteria2: return tr("Fastest");
    default: return "";
    }
}

QString ContainerProps::easySetupDescription(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Cloak: return tr("OpenVPN over Cloak will be installed. "
                                           "This is the most field-proven camouflage option in this fork: slower, but resistant to active probing and DPI blocking.");
    case DockerContainer::Xray: return tr("XRay VLESS + REALITY + XHTTP will be installed with randomized path and traffic padding. "
                                          "Use it when the server path is updated for the current XRay configuration.");
    case DockerContainer::Hysteria2: return tr("Hysteria 2 will be installed. QUIC/UDP transport with HTTPS masquerading — "
                                               "fastest option on stable networks that allow outbound UDP.");
    default: return "";
    }
}

int ContainerProps::easySetupOrder(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Cloak: return 1;
    case DockerContainer::Xray: return 2;
    case DockerContainer::Hysteria2: return 3;
    default: return 0;
    }
}

bool ContainerProps::isShareable(DockerContainer container)
{
    switch (container) {
    case DockerContainer::TorWebSite: return false;
    case DockerContainer::Dns: return false;
    case DockerContainer::Sftp: return false;
    case DockerContainer::Socks5Proxy: return false;
    default: return true;
    }
}

bool ContainerProps::supportsUserManagement(DockerContainer container)
{
    switch (container) {
    case DockerContainer::OpenVpn:
    case DockerContainer::ShadowSocks:
    case DockerContainer::Cloak:
    case DockerContainer::WireGuard:
    case DockerContainer::Awg:
    case DockerContainer::Awg2:
    case DockerContainer::Xray:
    case DockerContainer::XrayReality:
        return true;
    default:
        return false;
    }
}

bool ContainerProps::supportsSiteSplitTunneling(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Xray:
    case DockerContainer::XrayReality:
    case DockerContainer::SSXray:
        return true;
    default:
        return false;
    }
}

bool ContainerProps::isAwgContainer(DockerContainer container)
{
    return container == DockerContainer::Awg || container == DockerContainer::Awg2;
}


QJsonObject ContainerProps::getProtocolConfigFromContainer(const Proto protocol, const QJsonObject &containerConfig)
{
    QString protocolConfigString = containerConfig.value(ProtocolProps::protoToString(protocol))
    .toObject()
            .value(config_key::last_config)
            .toString();

    return QJsonDocument::fromJson(protocolConfigString.toUtf8()).object();
}

int ContainerProps::installPageOrder(DockerContainer container)
{
    switch (container) {
    case DockerContainer::Cloak: return 1;
    case DockerContainer::Xray: return 2;
    case DockerContainer::SSXray: return 3;
    case DockerContainer::Hysteria2: return 4;
    case DockerContainer::AnyTls: return 5;
    case DockerContainer::NaiveProxy: return 9;
    case DockerContainer::Mieru: return 10;
    case DockerContainer::XrayReality: return 6;
    case DockerContainer::Awg2: return 7;
    case DockerContainer::ShadowSocks: return 8;
    default: return 99;
    }
}
