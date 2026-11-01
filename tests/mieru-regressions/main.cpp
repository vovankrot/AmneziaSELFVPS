#include "core/mieruConfig.h"
#include "core/protocolInstallHealth.h"
#include "ui/models/protocols/mieruConfigModel.h"
#include "containers/containers_defs.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QFile>
#include <cstdio>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr,"Failed line %d\n",__LINE__); return 1; } } while (false)
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    if (argc==5 && QString(argv[1])=="--client") {
        QFile input(QString::fromLocal8Bit(argv[2])); CHECK(input.open(QIODevice::ReadOnly));
        const auto profile=QJsonDocument::fromJson(input.readAll()).object(); CHECK(MieruConfig::validProfile(profile));
        const int port=QString(argv[3]).toInt(); CHECK(port>=1025 && port<=65535);
        QFile output(QString::fromLocal8Bit(argv[4])); CHECK(output.open(QIODevice::WriteOnly));
        output.write(QJsonDocument(MieruConfig::client(profile,port)).toJson()); return 0;
    }
    using namespace amnezia;
    CHECK(int(Proto::NaiveProxy)==16 && int(DockerContainer::NaiveProxy)==17);
    CHECK(ContainerProps::containerFromString("amnezia-mieru")==DockerContainer::Mieru);
    CHECK(ContainerProps::defaultProtocol(DockerContainer::Mieru)==Proto::Mieru);
    CHECK(ProtocolProps::defaultTransportProto(Proto::Mieru)==TransportProto::Tcp);
    CHECK(ProtocolProps::defaultTransportProtoChangeable(Proto::Mieru));
    CHECK(int(TransportProto::Udp)==0 && int(TransportProto::Tcp)==1 && int(TransportProto::TcpAndUdp)==2);
    CHECK(ProtocolProps::transportProtoToString(TransportProto::TcpAndUdp,Proto::Mieru)=="tcpandudp");
    CHECK(!ContainerProps::supportsSiteSplitTunneling(DockerContainer::Mieru));
    CHECK(!ContainerProps::supportsUserManagement(DockerContainer::Mieru));
    QJsonObject profile {{"server","8.8.8.8"},{"port",43881},{"transport","TCP"},{"user","selfvps"},{"password",QString(64,'a')}};
    CHECK(MieruConfig::validProfile(profile,"8.8.8.8"));
    CHECK(!MieruConfig::validProfile(profile,"1.1.1.1"));
    for (const auto key : {"rpcPort","socks5ListenLAN","httpProxyPort","loggingLevel"}) {
        auto bad=profile; bad.insert(key,true); CHECK(!MieruConfig::validProfile(bad));
    }
    for (int port : {0,80,1024,65536}) { auto bad=profile; bad.insert("port",port); CHECK(!MieruConfig::validProfile(bad)); }
    for (const QString host : {"127.0.0.1","0.0.0.0","example.com","8.8.8.8\n","224.0.0.1"}) {
        auto bad=profile; bad.insert("server",host); CHECK(!MieruConfig::validProfile(bad));
    }
    auto bad=profile; bad.insert("transport","TCP,UDP"); CHECK(!MieruConfig::validProfile(bad));
    bad=profile; bad.insert("password","short"); CHECK(!MieruConfig::validProfile(bad));
    profile.insert("transport","UDP"); CHECK(MieruConfig::validProfile(profile));
    const auto config=MieruConfig::client(profile,23001);
    CHECK(config.value("rpcPort")==0 && config.value("socks5ListenLAN")==false && !config.contains("httpProxyPort"));
    CHECK(config.value("socks5Port")==23001);
    const auto selected=config.value("profiles").toArray().first().toObject();
    CHECK(selected.value("handshakeMode")=="HANDSHAKE_STANDARD");
    CHECK(selected.value("servers").toArray().size()==1);
    for (const QString mode : {"TCP","UDP","TCP+UDP"}) {
        profile.insert("transport",mode); CHECK(MieruConfig::validProfile(profile));
        const auto generated=MieruConfig::client(profile,23001);
        const auto bindings=generated.value("profiles").toArray().first().toObject().value("servers").toArray().first()
            .toObject().value("portBindings").toArray();
        CHECK(bindings.size()==(mode=="TCP+UDP" ? 2 : 1));
        CHECK(bindings.first().toObject().value("protocol")== (mode=="UDP" ? "UDP" : "TCP"));
        CHECK(bindings.first().toObject().value("port")==43881);
        if (mode=="TCP+UDP") CHECK(bindings.last().toObject().value("protocol")=="UDP" && bindings.last().toObject().value("port")==43881);
    }
    MieruConfigModel model;
    model.updateModel(QJsonObject {{"container","amnezia-mieru"},{"mieru",QJsonObject {{"port","43881"},{"transport_proto","tcp"},{"last_config","old credentials"}}}});
    CHECK(model.setData(model.index(0),"udp",MieruConfigModel::TransportRole));
    CHECK(model.setData(model.index(0),"50001",MieruConfigModel::PortRole));
    CHECK(!model.setData(model.index(1),"tcp",MieruConfigModel::TransportRole));
    CHECK(!model.setData(model.index(0),"1024",MieruConfigModel::PortRole));
    CHECK(!model.setData(model.index(0),"invalid",MieruConfigModel::TransportRole));
    CHECK(!model.getConfig().value("mieru").toObject().contains("last_config"));
    CHECK(model.setData(model.index(0),"tcpandudp",MieruConfigModel::TransportRole));
    const auto saved=model.getConfig();
    CHECK(saved.value("mieru").toObject().value("transport_proto")=="tcpandudp");
    model.updateModel(saved); CHECK(model.data(model.index(0),MieruConfigModel::TransportRole)=="tcpandudp");
    CHECK(!model.getConfig().value("mieru").toObject().contains("last_config"));
    const auto health=ProtocolInstallHealth::probe("amnezia-mieru",ProtocolInstallHealth::Kind::Mieru,43881);
    CHECK(health.contains("pidof mita") && health.contains("/proc/net/tcp") && health.contains("/proc/net/udp"));
    std::puts("Mieru registry, profile, generated configuration, model and health checks passed");
}
