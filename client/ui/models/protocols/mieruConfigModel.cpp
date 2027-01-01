#include "mieruConfigModel.h"
#include "core/mieruConfig.h"
#include "protocols/protocols_defs.h"
using namespace amnezia;
QVariant MieruConfigModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() != 0) return {};
    if (role == PortRole) return m_protocolConfig.value(config_key::port).toString(protocols::mieru::defaultPort);
    if (role == TransportRole) return m_protocolConfig.value(config_key::transport_proto).toString("tcp");
    return {};
}
bool MieruConfigModel::setData(const QModelIndex &index, const QVariant &value, int role) {
    if (!index.isValid() || index.row() != 0) return false;
    if (role == PortRole) {
        bool ok = false; const int port = value.toString().toInt(&ok);
        if (!ok || port < 1025 || port > 65535) return false;
        m_protocolConfig.insert(config_key::port, QString::number(port));
    } else if (role == TransportRole) {
        const auto transport = value.toString();
        if (transport != "tcp" && transport != "udp" && transport != "tcpandudp") return false;
        m_protocolConfig.insert(config_key::transport_proto, transport);
    } else return false;
    emit dataChanged(index,index,{role}); return true;
}
void MieruConfigModel::updateModel(const QJsonObject &config) {
    beginResetModel(); m_fullConfig = config; m_protocolConfig = {};
    const auto saved = config.value(config_key::mieru).toObject();
    m_protocolConfig.insert(config_key::port, QString::number(MieruConfig::configuredPort(saved)));
    m_protocolConfig.insert(config_key::transport_proto,saved.value(config_key::transport_proto).toString("tcp"));
    endResetModel();
}
QJsonObject MieruConfigModel::getConfig() const {
    auto config = m_fullConfig;
    config.insert(config_key::mieru, m_protocolConfig);
    return config;
}
bool MieruConfigModel::portChanged() const {
    return MieruConfig::portChanged(m_fullConfig.value(config_key::mieru).toObject(), m_protocolConfig);
}
QHash<int,QByteArray> MieruConfigModel::roleNames() const { return {{PortRole,"port"},{TransportRole,"transportProto"}}; }
