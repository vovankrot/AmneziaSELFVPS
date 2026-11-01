#ifndef PROTOCOLS_DEFS_H
#define PROTOCOLS_DEFS_H

#include <QDebug>
#include <QMetaEnum>
#include <QObject>

namespace amnezia
{
    namespace config_key
    {

        // Json config strings
        constexpr char hostName[] = "hostName";
        constexpr char userName[] = "userName";
        constexpr char password[] = "password";
        constexpr char port[] = "port";
        constexpr char local_port[] = "local_port";

        constexpr char dns1[] = "dns1";
        constexpr char dns2[] = "dns2";

        constexpr char serverIndex[] = "serverIndex";
        constexpr char description[] = "description";
        constexpr char name[] = "name";
        constexpr char cert[] = "cert";
        constexpr char config[] = "config";

        constexpr char containers[] = "containers";
        constexpr char container[] = "container";
        constexpr char defaultContainer[] = "defaultContainer";

        constexpr char vpnproto[] = "protocol";
        constexpr char protocols[] = "protocols";

        constexpr char remote[] = "remote";
        constexpr char transport_proto[] = "transport_proto";
        constexpr char cipher[] = "cipher";
        constexpr char hash[] = "hash";
        constexpr char ncp_disable[] = "ncp_disable";
        constexpr char tls_auth[] = "tls_auth";

        constexpr char client_priv_key[] = "client_priv_key";
        constexpr char client_pub_key[] = "client_pub_key";
        constexpr char server_priv_key[] = "server_priv_key";
        constexpr char server_pub_key[] = "server_pub_key";
        constexpr char psk_key[] = "psk_key";
        constexpr char mtu[] = "mtu";
        constexpr char allowed_ips[] = "allowed_ips";
        constexpr char persistent_keep_alive[] = "persistent_keep_alive";

        constexpr char client_ip[] = "client_ip"; // internal ip address

        constexpr char site[] = "site";
        constexpr char block_outside_dns[] = "block_outside_dns";

        // XRay advanced (mKCP + FinalMask) keys. by vovankrot
        constexpr char maskType[] = "maskType";
        constexpr char packetSize[] = "packetSize";
        constexpr char kcpMtu[] = "kcpMtu";
        constexpr char kcpTti[] = "kcpTti";
        constexpr char kcpUplinkCapacity[] = "kcpUplinkCapacity";
        constexpr char kcpDownlinkCapacity[] = "kcpDownlinkCapacity";
        constexpr char kcpCongestion[] = "kcpCongestion";
        constexpr char kcpReadBufferSize[] = "kcpReadBufferSize";
        constexpr char kcpWriteBufferSize[] = "kcpWriteBufferSize";

        constexpr char subnet_address[] = "subnet_address";
        constexpr char subnet_mask[] = "subnet_mask";
        constexpr char subnet_cidr[] = "subnet_cidr";

        constexpr char additional_client_config[] = "additional_client_config";
        constexpr char additional_server_config[] = "additional_server_config";

        // proto config keys
        constexpr char last_config[] = "last_config";

        constexpr char isThirdPartyConfig[] = "isThirdPartyConfig";
        constexpr char isObfuscationEnabled[] = "isObfuscationEnabled";

        constexpr char junkPacketCount[] = "Jc";
        constexpr char junkPacketMinSize[] = "Jmin";
        constexpr char junkPacketMaxSize[] = "Jmax";
        constexpr char initPacketJunkSize[] = "S1";
        constexpr char responsePacketJunkSize[] = "S2";
        constexpr char cookieReplyPacketJunkSize[] = "S3";
        constexpr char transportPacketJunkSize[] = "S4";
        constexpr char initPacketMagicHeader[] = "H1";
        constexpr char responsePacketMagicHeader[] = "H2";
        constexpr char underloadPacketMagicHeader[] = "H3";
        constexpr char transportPacketMagicHeader[] = "H4";
        constexpr char specialJunk1[] = "I1";
        constexpr char specialJunk2[] = "I2";
        constexpr char specialJunk3[] = "I3";
        constexpr char specialJunk4[] = "I4";
        constexpr char specialJunk5[] = "I5";

        // AmneziaWG 3 keys. These are the literal names used in the .conf file, so they
        // double as both the JSON keys and the config-line labels. by vovankrot
        constexpr char headerProtectionKey[] = "HeaderProtectionKey";
        constexpr char contentPaddingAddition[] = "ContentPaddingAddition";
        constexpr char rekeyAfterTime[] = "RekeyAfterTime";
        constexpr char rekeyTimeout[] = "RekeyTimeout";
        constexpr char rejectAfterTime[] = "RejectAfterTime";
        constexpr char keepaliveTimeout[] = "KeepaliveTimeout";
        constexpr char maxHandshakeAttempts[] = "MaxHandshakeAttempts";
        constexpr char randomTrailers[] = "RandomTrailers";
        constexpr char disableCookies[] = "DisableCookies";

        constexpr char protocolVersion[] = "protocol_version";

        constexpr char openvpn[] = "openvpn";
        constexpr char wireguard[] = "wireguard";
        constexpr char shadowsocks[] = "shadowsocks";
        constexpr char cloak[] = "cloak";
        constexpr char sftp[] = "sftp";
        constexpr char awg[] = "awg";
        constexpr char xray[] = "xray";
        constexpr char ssxray[] = "ssxray";
        constexpr char hysteria2[] = "hysteria2";
        constexpr char anytls[] = "anytls";
        constexpr char naiveproxy[] = "naiveproxy";
        constexpr char mieru[] = "mieru";
        constexpr char socks5proxy[] = "socks5proxy";

        constexpr char configVersion[] = "config_version";

        constexpr char splitTunnelSites[] = "splitTunnelSites";
        constexpr char splitTunnelType[] = "splitTunnelType";

        constexpr char splitTunnelApps[] = "splitTunnelApps";
        constexpr char appSplitTunnelType[] = "appSplitTunnelType";

        constexpr char allowedDnsServers[] = "allowedDnsServers";

        constexpr char killSwitchOption[] = "killSwitchOption";
        constexpr char bypassRuSitesGeo[] = "bypassRuSitesGeo";
        constexpr char xrayRouterConfig[] = "xray_router_config";

        constexpr char crc[] = "crc";

        constexpr char clientId[] = "clientId";

        constexpr char nameOverriddenByUser[] = "nameOverriddenByUser";

    }

    namespace protocols
    {
        // Lowest port a new obfuscated-protocol install may use.
        //
        // On the RKN/TSPU path this fork targets, the port number decides whether the
        // tunnel survives: well-known UDP ports are inspected and dropped, high ports
        // are not. Measured on a flagged IP -- UDP/443 dies, a high port carries
        // traffic on the same server, same second. XRay in particular used to install
        // on 443 by default, which is the single worst choice available: it is the
        // protocol most dependent on evading DPI and it was landing on the most
        // scrutinised port.
        //
        // Enforced in InstallController::install so it applies to every install path,
        // and used as the floor for the randomised port in getPortForInstall.
        constexpr int minObfuscatedPort = 30000;
        constexpr int maxObfuscatedPort = 50000;

        namespace dns
        {
            constexpr char amneziaDnsIp[] = "172.29.172.254";
        }

        namespace openvpn
        {
            constexpr char defaultSubnetAddress[] = "10.8.0.0";
            constexpr char defaultSubnetMask[] = "255.255.255.0";
            constexpr char defaultSubnetCidr[] = "24";
            constexpr char defaultMtu[] = "1500";

            constexpr char serverConfigPath[] = "/opt/amnezia/openvpn/server.conf";
            constexpr char caCertPath[] = "/opt/amnezia/openvpn/pki/ca.crt";
            constexpr char clientCertPath[] = "/opt/amnezia/openvpn/pki/issued";
            constexpr char taKeyPath[] = "/opt/amnezia/openvpn/ta.key";
            constexpr char clientsDirPath[] = "/opt/amnezia/openvpn/clients";
            constexpr char defaultPort[] = "1194";
            constexpr char defaultTransportProto[] = "udp";
            constexpr char defaultCipher[] = "AES-256-GCM";
            constexpr char defaultHash[] = "SHA512";
            constexpr bool defaultBlockOutsideDns = true;
            constexpr bool defaultNcpDisable = false;
            constexpr bool defaultTlsAuth = true;
            constexpr char ncpDisableString[] = "ncp-disable";
            constexpr char tlsAuthString[] = "tls-auth /opt/amnezia/openvpn/ta.key 0";

            constexpr char defaultAdditionalClientConfig[] = "";
            constexpr char defaultAdditionalServerConfig[] = "";
        }

        namespace shadowsocks
        {
            constexpr char ssKeyPath[] = "/opt/amnezia/shadowsocks/shadowsocks.key";
            constexpr char defaultPort[] = "6789";
            constexpr char defaultLocalProxyPort[] = "8585";
            constexpr char defaultCipher[] = "chacha20-ietf-poly1305";
        }

        namespace xray
        {
            constexpr char serverConfigPath[] = "/opt/amnezia/xray/server.json";
            constexpr char accessLogPath[] = "/opt/amnezia/xray/access.log";
            constexpr char uuidPath[] = "/opt/amnezia/xray/xray_uuid.key";
            constexpr char PublicKeyPath[] = "/opt/amnezia/xray/xray_public.key";
            constexpr char PrivateKeyPath[] = "/opt/amnezia/xray/xray_private.key";
            constexpr char shortidPath[] = "/opt/amnezia/xray/xray_short_id.key";
            constexpr char xhttpPathPath[] = "/opt/amnezia/xray/xray_xhttp_path.key";
            constexpr char salamanderKeyPath[] = "/opt/amnezia/xray/xray_salamander.key";
            constexpr char defaultSite[] = "www.cloudflare.com";

            // Kept for parsing configs that carry no explicit port. It is NOT what a
            // new install gets -- see minObfuscatedPort below.
            constexpr char defaultPort[] = "443";
            constexpr char defaultLocalProxyPort[] = "10808";
            constexpr char defaultLocalAddr[] = "10.33.0.2";

            // Advanced (user-tunable) mKCP + FinalMask parameters. These are the STOCK
            // values this fork ships with -- the "Reset to defaults" button restores them.
            // uplink/downlinkCapacity is a HARD MB/s ceiling, not a hint: lowering it to 12
            // capped a 300 Mbit/s link at 90 Mbit/s. Keep at 100 unless you know why.
            // by vovankrot
            constexpr char defaultMaskType[] = "salamander";
            constexpr char defaultPacketSize[] = "512-1200";
            constexpr int defaultKcpMtu = 1350;
            constexpr int defaultKcpTti = 50;
            constexpr int defaultKcpUplinkCapacity = 100;
            constexpr int defaultKcpDownlinkCapacity = 100;
            constexpr bool defaultKcpCongestion = true;
            constexpr int defaultKcpReadBufferSize = 2;
            constexpr int defaultKcpWriteBufferSize = 2;
        }

        namespace ssxray
        {
            constexpr char serverConfigPath[] = "/opt/amnezia/ssxray/server.json";
            constexpr char passwordPath[] = "/opt/amnezia/ssxray/ss_password.key";
            constexpr char defaultCipher[] = "2022-blake3-aes-256-gcm";

            constexpr char defaultPort[] = "15327";
            constexpr char defaultLocalProxyPort[] = "10800";
        }

        namespace hysteria2
        {
            // Server-side paths inside the Docker container.
            constexpr char configPath[] = "/opt/amnezia/hysteria2/config.yaml";
            constexpr char passwordPath[] = "/opt/amnezia/hysteria2/hysteria2_password.key";
            constexpr char certPath[] = "/opt/amnezia/hysteria2/hysteria2_server.crt";
            constexpr char masqueradeHostPath[] = "/opt/amnezia/hysteria2/hysteria2_masquerade_host.key";
            constexpr char obfsPasswordPath[] = "/opt/amnezia/hysteria2/hysteria2_obfs_password.key";

            // Hysteria 2 is UDP. With salamander obfs the packets are random noise
            // (not recognizable QUIC), so we deliberately AVOID udp/443 — RKN/TSPU
            // throttles the QUIC port hardest. A high non-443 port + obfs passes
            // (verified: plain UDP to :443 and :40000 dropped, obfs on :44444 passed).
            constexpr char defaultPort[] = "44443";
            constexpr char defaultLocalProxyPort[] = "10809";
            constexpr char defaultLocalAddr[] = "10.34.0.2";
            constexpr char defaultMasqueradeHost[] = "www.bing.com";
        }

        namespace mieru
        {
            constexpr char passwordPath[] = "/opt/amnezia/mieru/password.key";
            constexpr char defaultPort[] = "43881";
            constexpr char defaultLocalAddr[] = "10.37.0.2";
        }

        namespace naiveproxy
        {
            constexpr char passwordPath[] = "/opt/amnezia/naiveproxy/password.key";
            constexpr char defaultPort[] = "8443";
            constexpr char defaultLocalProxyPort[] = "10811";
            constexpr char defaultLocalAddr[] = "10.36.0.2";
            constexpr char defaultDomain[] = "";
        }

        namespace anytls
        {
            constexpr char passwordPath[] = "/opt/amnezia/anytls/anytls_password.key";

            constexpr char defaultPort[] = "8443";
            constexpr char defaultLocalProxyPort[] = "10810";
            constexpr char defaultLocalAddr[] = "10.35.0.2";
            constexpr char defaultSni[] = "www.microsoft.com";
        }

        namespace cloak
        {
            constexpr char ckPublicKeyPath[] = "/opt/amnezia/cloak/cloak_public.key";
            constexpr char ckBypassUidKeyPath[] = "/opt/amnezia/cloak/cloak_bypass_uid.key";
            constexpr char ckAdminKeyPath[] = "/opt/amnezia/cloak/cloak_admin_uid.key";
            constexpr char defaultPort[] = "443";
            constexpr char defaultRedirSite[] = "tile.openstreetmap.org";
            constexpr char defaultCipher[] = "chacha20-poly1305";
        }

        namespace wireguard
        {
            constexpr char defaultSubnetAddress[] = "10.8.1.0";
            constexpr char defaultSubnetMask[] = "255.255.255.0";
            constexpr char defaultSubnetCidr[] = "24";

            constexpr char defaultPort[] = "51820";

#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS) || defined(MACOS_NE)
            constexpr char defaultMtu[] = "1280";
#else
            constexpr char defaultMtu[] = "1376";
#endif
            constexpr char serverConfigPath[] = "/opt/amnezia/wireguard/wg0.conf";
            constexpr char serverPublicKeyPath[] = "/opt/amnezia/wireguard/wireguard_server_public_key.key";
            constexpr char serverPskKeyPath[] = "/opt/amnezia/wireguard/wireguard_psk.key";

        }

        namespace sftp
        {
            constexpr char defaultUserName[] = "sftp_user";

        } // namespace sftp

        namespace awg
        {
            constexpr char defaultPort[] = "55424";
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS) || defined(MACOS_NE)
            constexpr char defaultMtu[] = "1280";
#else
            constexpr char defaultMtu[] = "1376";
#endif

            constexpr char serverConfigPath[] = "/opt/amnezia/awg/awg0.conf";
            constexpr char serverLegacyConfigPath[] = "/opt/amnezia/awg/wg0.conf";
            constexpr char serverPublicKeyPath[] = "/opt/amnezia/awg/wireguard_server_public_key.key";
            constexpr char serverPskKeyPath[] = "/opt/amnezia/awg/wireguard_psk.key";
            // AmneziaWG 3 header protection key. Written by configure_container.sh on
            // install; absent on containers created before AWG3, which is how the client
            // feature-detects and silently falls back to plain AWG2 behaviour.
            constexpr char serverHeaderProtectionKeyPath[] = "/opt/amnezia/awg/awg_header_protection.key";

            constexpr char defaultJunkPacketCount[] = "3";
            constexpr char defaultJunkPacketMinSize[] = "10";
            constexpr char defaultJunkPacketMaxSize[] = "30";
            constexpr char defaultInitPacketJunkSize[] = "15";
            constexpr char defaultResponsePacketJunkSize[] = "18";
            constexpr char defaultCookieReplyPacketJunkSize[] = "20";
            constexpr char defaultTransportPacketJunkSize[] = "23";

            constexpr char defaultInitPacketMagicHeader[] = "1020325451";
            constexpr char defaultResponsePacketMagicHeader[] = "3288052141";
            constexpr char defaultTransportPacketMagicHeader[] = "2528465083";
            constexpr char defaultUnderloadPacketMagicHeader[] = "1766607858";
            constexpr char defaultSpecialJunk1[] = "<r 2><b 0x858000010001000000000669636c6f756403636f6d0000010001c00c000100010000105a00044d583737>";
            constexpr char defaultSpecialJunk2[] = "";
            constexpr char defaultSpecialJunk3[] = "";
            constexpr char defaultSpecialJunk4[] = "";
            constexpr char defaultSpecialJunk5[] = "";

            // --- AmneziaWG 3 ---------------------------------------------------
            // Header protection encrypts the low-entropy header fields that make a
            // WireGuard packet identifiable in the first place: handshakes and cookies
            // are encrypted whole, transport packets have their 16-byte header
            // encrypted. It requires S1..S4 >= 8 as crypto-padding/nonce space -- our
            // defaults above (15/18/20/23) already satisfy that.
            //
            // ContentPaddingAddition replaces WireGuard's fixed 16-byte alignment with
            // a random per-packet addition, so packet sizes stop forming the regular
            // ladder that size-based classifiers look for. Range form "min-max".
            //
            // Only headerProtectionKey has to be identical on both peers; everything
            // below is client-side and may differ per device. Empty string means "do
            // not emit the line at all", which is what keeps pre-AWG3 servers working.
            constexpr char defaultContentPaddingAddition[] = "40-200";
            constexpr char defaultRekeyAfterTime[] = "";
            constexpr char defaultRekeyTimeout[] = "";
            constexpr char defaultRejectAfterTime[] = "";
            constexpr char defaultKeepaliveTimeout[] = "";
            constexpr char defaultMaxHandshakeAttempts[] = "";

            constexpr char awgV1_5[] = "1.5";
            constexpr char awgV2[] = "2";
            // Recorded when a container is installed with header protection on. The
            // generation is a property of the CONFIGURATION, not of the binaries:
            // an AWG3-capable client talking to a server that mints no header
            // protection key is running v2, and labelling it v3 would be a lie.
            constexpr char awgV3[] = "3";
        }

        namespace socks5Proxy
        {
            constexpr char defaultUserName[] = "proxy_user";
            constexpr char defaultPort[] = "38080";

            constexpr char proxyConfigPath[] = "/usr/local/3proxy/conf/3proxy.cfg";
        }

    } // namespace protocols

    namespace ProtocolEnumNS
    {
        Q_NAMESPACE

        enum TransportProto {
            Udp,
            Tcp,
            TcpAndUdp
        };
        Q_ENUM_NS(TransportProto)

        enum Proto {
            Any = 0,
            OpenVpn,
            ShadowSocks,
            Cloak,
            WireGuard,
            Awg,
            Ikev2,
            L2tp,
            Xray,
            SSXray,
            Hysteria2,
            AnyTls,

            // non-vpn
            TorWebSite,
            Dns,
            Sftp,
            Socks5Proxy,
            NaiveProxy,
            Mieru
        };
        Q_ENUM_NS(Proto)

        enum ServiceType {
            None = 0,
            Vpn,
            Other
        };
        Q_ENUM_NS(ServiceType)
    } // namespace ProtocolEnumNS

    using namespace ProtocolEnumNS;

    class ProtocolProps : public QObject
    {
        Q_OBJECT

    public:
        Q_INVOKABLE static QList<Proto> allProtocols();

        // spelling may differ for various protocols - TCP for OpenVPN, tcp for others
        Q_INVOKABLE static TransportProto transportProtoFromString(QString p);
        Q_INVOKABLE static QString transportProtoToString(TransportProto proto, Proto p = Proto::Any);

        Q_INVOKABLE static Proto protoFromString(QString p);
        Q_INVOKABLE static QString protoToString(Proto p);

        Q_INVOKABLE static QMap<Proto, QString> protocolHumanNames();
        Q_INVOKABLE static QMap<Proto, QString> protocolDescriptions();

        Q_INVOKABLE static ServiceType protocolService(Proto p);

        Q_INVOKABLE static int getPortForInstall(Proto p);

        Q_INVOKABLE static int defaultPort(Proto p);
        Q_INVOKABLE static bool defaultPortChangeable(Proto p);

        Q_INVOKABLE static TransportProto defaultTransportProto(Proto p);
        Q_INVOKABLE static bool defaultTransportProtoChangeable(Proto p);

        Q_INVOKABLE static QString key_proto_config_data(Proto p);
        Q_INVOKABLE static QString key_proto_config_path(Proto p);

        static QString getProtocolVersion(const QJsonObject &protocolConfig);
        static QString getProtocolVersionString(const QJsonObject &protocolConfig);
    };
} // namespace amnezia

QDebug operator<<(QDebug debug, const amnezia::Proto &p);

#endif // PROTOCOLS_DEFS_H
