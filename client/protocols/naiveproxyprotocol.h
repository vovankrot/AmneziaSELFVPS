#ifndef NAIVEPROXYPROTOCOL_H
#define NAIVEPROXYPROTOCOL_H

#include <QHostAddress>
#include <QPointer>
#include <QProcess>
#include <QSharedPointer>
#include <QString>
#include <QTemporaryFile>

#include "core/ipcclient.h"
#include "settings.h"
#include "vpnprotocol.h"
#include <QPointer>

class AsyncIpcSequence;
class AsyncProcessRequest;
class AsyncReplicaReady;
class AsyncSocksProbe;
class AsyncSocksUdpProbe;

class NaiveProxyProtocol : public VpnProtocol
{
    Q_OBJECT
public:
    NaiveProxyProtocol(const QJsonObject &configuration, QObject *parent = nullptr);
    ~NaiveProxyProtocol() override;

    ErrorCode start() override;
    void stop() override;
    bool stopsAsynchronously() const override { return true; }

private:
    ErrorCode startNaiveProcess();
    void afterHelperStarted();
    void startUdpHelper();
    void startXrayRouter();
    ErrorCode startTun2Socks();
    void configureTun2Socks();
    void setupRouting();
    QString writeConfigToTempFile();
    quint16 remotePort() const;

    QJsonObject m_clientConfig;
    QString m_configPath;       // path to temporary JSON file (cleaned on stop)
    int m_socksPort = 10811;

    Settings::RouteMode m_routeMode;
    QList<QHostAddress> m_dnsServers;
    QString m_remoteAddress;
    QString m_masqueradeHost;

    QJsonObject m_xrayRouterConfig;
    QString m_xrayRouterUser;
    QString m_xrayRouterPassword;
    int m_xrayRouterSocksPort = 0;

    QPointer<QProcess> m_naiveProcess; // runs as the same user as the client
    QPointer<QProcess> m_udpProcess;
    QJsonObject m_udpConfig;
    QString m_udpConfigPath;
    int m_udpSocksPort = 0;
    QSharedPointer<IpcProcessInterfaceReplica> m_tun2socksProcess;
    bool m_stopping = false;
    QPointer<AsyncIpcSequence> m_routingSetup;
    QPointer<AsyncIpcSequence> m_startupSequence;
    QPointer<AsyncProcessRequest> m_processRequest;
    QPointer<AsyncReplicaReady> m_startupReady;
    QPointer<AsyncSocksProbe> m_startupProbe;
    QPointer<AsyncSocksUdpProbe> m_udpProbe;
    quint64 m_startGeneration = 0;
};

#endif // NAIVEPROXYPROTOCOL_H
