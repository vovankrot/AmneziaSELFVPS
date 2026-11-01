#include "naiveProxyConfigModel.h"

#include "protocols/protocols_defs.h"
#include "core/naiveProxyConfig.h"

NaiveProxyConfigModel::NaiveProxyConfigModel(QObject *parent) : QAbstractListModel(parent)
{
}

int NaiveProxyConfigModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return 1;
}

bool NaiveProxyConfigModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return false;
    }

    switch (role) {
    case Roles::SiteRole:
        if (!value.toString().isEmpty() && !NaiveProxyConfig::validDomain(value.toString()) && !NaiveProxyConfig::publicIPv4(value.toString())) return false;
        m_protocolConfig.insert(config_key::site, value.toString().toLower()); break;
    case Roles::PortRole: {
        bool ok = false; const int port = value.toString().toInt(&ok);
        if (!ok || port < 1 || port > 65535 || port == 80) return false;
        m_protocolConfig.insert(config_key::port, QString::number(port)); break;
    }
    default: return false;
    }

    emit dataChanged(index, index, QList { role });
    return true;
}

QVariant NaiveProxyConfigModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return false;
    }

    switch (role) {
    case Roles::SiteRole: return m_protocolConfig.value(config_key::site).toString(protocols::naiveproxy::defaultDomain);
    case Roles::PortRole: return m_protocolConfig.value(config_key::port).toString(protocols::naiveproxy::defaultPort);
    }

    return QVariant();
}

void NaiveProxyConfigModel::updateModel(const QJsonObject &config)
{
    beginResetModel();
    m_container = ContainerProps::containerFromString(config.value(config_key::container).toString());

    m_fullConfig = config;
    QJsonObject protocolConfig = config.value(config_key::naiveproxy).toObject();

    m_protocolConfig.insert(config_key::transport_proto,
                            protocolConfig.value(config_key::transport_proto)
                                    .toString(ProtocolProps::transportProtoToString(
                                            ProtocolProps::defaultTransportProto(Proto::NaiveProxy), Proto::NaiveProxy)));
    m_protocolConfig.insert(config_key::port, protocolConfig.value(config_key::port).toString(protocols::naiveproxy::defaultPort));
    m_protocolConfig.insert(config_key::site, protocolConfig.value(config_key::site).toString(protocols::naiveproxy::defaultDomain));

    endResetModel();
}

QJsonObject NaiveProxyConfigModel::getConfig()
{
    m_fullConfig.insert(config_key::naiveproxy, m_protocolConfig);
    return m_fullConfig;
}

QHash<int, QByteArray> NaiveProxyConfigModel::roleNames() const
{
    QHash<int, QByteArray> roles;

    roles[SiteRole] = "site";
    roles[PortRole] = "port";

    return roles;
}
