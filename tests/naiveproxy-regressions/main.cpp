#include "core/naiveProxyConfig.h"
#include "core/asyncSocksUdpProbe.h"
#include <QEventLoop>
#include "core/scripts_registry.h"
#include "core/protocolInstallHealth.h"
#include "ui/models/protocols/naiveProxyConfigModel.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Failed at line %d\n", __LINE__); return 1; } } while (false)
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    using namespace amnezia;
    if (argc == 5 && QString(argv[1]) == "--udp-probe") {
        QEventLoop loop; bool success = false;
        new AsyncSocksUdpProbe(&loop, QString(argv[2]).toUShort(), [&](bool ok) { success = ok; loop.quit(); },
                              QHostAddress(QString(argv[3])), QString(argv[4]).toUShort(), 2500);
        loop.exec(); return success ? 0 : 1;
    }
    if ((argc == 4 || argc == 5) && QString(argv[1]) == "--router") {
        QFile output(QString::fromLocal8Bit(argv[3]));
        CHECK(output.open(QIODevice::WriteOnly));
        output.write(QJsonDocument(NaiveProxyConfig::router(QString(argv[2]).toInt(), argc == 5 ? QString(argv[4]).toInt() : 0)).toJson());
        return 0;
    }
    CHECK(int(DockerContainer::XrayReality) == 16);
    CHECK(int(Proto::Socks5Proxy) == 15);
    CHECK(ContainerProps::containerFromString("amnezia-naiveproxy") == DockerContainer::NaiveProxy);
    CHECK(ContainerProps::defaultProtocol(DockerContainer::NaiveProxy) == Proto::NaiveProxy);
    CHECK(ProtocolProps::getPortForInstall(Proto::NaiveProxy) == 8443);
    CHECK(ProtocolProps::defaultPortChangeable(Proto::NaiveProxy));
    CHECK(!ContainerProps::supportsSiteSplitTunneling(DockerContainer::NaiveProxy));
    CHECK(!ContainerProps::supportsUserManagement(DockerContainer::NaiveProxy));
    for (const QString domain : {"vpn.example.com", "VPN.EXAMPLE.COM", "a-b.example"}) CHECK(NaiveProxyConfig::validDomain(domain));
    for (const QString domain : {"localhost", "127.0.0.1", "bad;id.example", "https://vpn.example", "-bad.example", "a..example", "x.example\n"}) CHECK(!NaiveProxyConfig::validDomain(domain));
    QJsonObject profile {{"listen", "socks://127.0.0.1:10811"}, {"proxy", "https://selfvps:secret@vpn.example.com:443"}};
    CHECK(NaiveProxyConfig::validProfile(profile));
    for (const QString bad : {"http://a:b@vpn.example.com:443", "https://vpn.example.com:443", "https://a:b@127.0.0.1:443", "https://a:b@vpn.example.com:80"}) {
        auto changed = profile; changed["proxy"] = bad; CHECK(!NaiveProxyConfig::validProfile(changed));
    }
    auto changed = profile; changed["listen"] = "socks://0.0.0.0:10811"; CHECK(!NaiveProxyConfig::validProfile(changed));
    changed = profile; changed["ssl-key-log-file"] = "secrets"; CHECK(!NaiveProxyConfig::validProfile(changed));
    auto router = NaiveProxyConfig::router(10811);
    CHECK(NaiveProxyConfig::isLoopbackRouter(router));
    auto outbounds = router["outbounds"].toArray();
    auto outbound = outbounds[0].toObject(); outbound["protocol"] = "freedom"; outbounds[0] = outbound;
    router["outbounds"] = outbounds; CHECK(!NaiveProxyConfig::isLoopbackRouter(router));
    router = NaiveProxyConfig::router(10811); router["dns"] = QJsonObject{}; CHECK(!NaiveProxyConfig::isLoopbackRouter(router));
    CHECK(!NaiveProxyConfig::isLoopbackRouter(QJsonObject{}));
    CHECK(NaiveProxyConfig::isLoopbackRouter(NaiveProxyConfig::router(10811, 10813)));
    CHECK(!NaiveProxyConfig::isLoopbackRouter(NaiveProxyConfig::router(10811, 10811)));
    CHECK(NaiveProxyConfig::publicIPv4("8.8.8.8"));
    for (const QString ip : {"127.0.0.1", "10.0.0.1", "192.168.0.1", "172.16.0.1", "100.64.0.1", "999.1.1.1", "8.8.8.8\n"}) CHECK(!NaiveProxyConfig::publicIPv4(ip));
    auto ipProfile = profile; ipProfile["proxy"] = "https://user:password@8.8.8.8:8443";
    CHECK(NaiveProxyConfig::validProfile(ipProfile));
    const QJsonObject udp {{"server", "8.8.8.8:45474"}, {"auth", "test-only"},
        {"tls", QJsonObject {{"sni", "www.bing.com"}, {"insecure", true}, {"pinSHA256", QString(64, 'a')}}},
        {"obfs", QJsonObject {{"type", "salamander"}, {"salamander", QJsonObject {{"password", "test-only"}}}}}};
    CHECK(NaiveProxyConfig::validUdpConfig(udp, "8.8.8.8"));
    CHECK(!NaiveProxyConfig::validUdpConfig(udp, "1.1.1.1"));
    auto badUdp = udp; badUdp["tls"] = QJsonObject {{"insecure", true}};
    CHECK(!NaiveProxyConfig::validUdpConfig(badUdp, "8.8.8.8"));
    badUdp = udp; badUdp["tls-key-log"] = "secrets";
    CHECK(!NaiveProxyConfig::validUdpConfig(badUdp, "8.8.8.8"));
    NaiveProxyConfigModel model;
    model.updateModel(QJsonObject {{"container", "amnezia-naiveproxy"}, {"naiveproxy", QJsonObject {{"site", "vpn.example.com"}, {"last_config", "old password"}}}});
    CHECK(!model.setData(model.index(0), "bad;name", NaiveProxyConfigModel::SiteRole));
    CHECK(model.setData(model.index(0), "new.example.com", NaiveProxyConfigModel::SiteRole));
    CHECK(!model.setData(model.index(1), "other.example.com", NaiveProxyConfigModel::SiteRole));
    CHECK(model.setData(model.index(0), "8443", NaiveProxyConfigModel::PortRole));
    CHECK(!model.setData(model.index(0), "80", NaiveProxyConfigModel::PortRole));
    CHECK(model.getConfig()["naiveproxy"].toObject()["site"] == "new.example.com");
    CHECK(!model.getConfig()["naiveproxy"].toObject().contains("last_config"));
    CHECK(ProtocolInstallHealth::probe("amnezia-naiveproxy", ProtocolInstallHealth::Kind::NaiveProxy, 443).contains("pidof caddy"));
    std::puts("NaiveProxy registry, model, profile and loopback policy checks passed");
}
