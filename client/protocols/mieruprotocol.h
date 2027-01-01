#ifndef MIERUPROTOCOL_H
#define MIERUPROTOCOL_H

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

class MieruProtocol : public VpnProtocol
{
    Q_OBJECT
public:
    MieruProtocol(const QJsonObject &configuration, QObject *parent = nullptr);
    ~MieruProtocol() override;

    ErrorCode start() override;
    void stop() override;
    bool stopsAsynchronously() const override { return true; }

private:
    ErrorCode startMieruProcess();
    void startTcpProbe(bool fallback = false);
    void startUdpProbe(bool fallback = false);
    ErrorCode startTun2Socks();
    void configureTun2Socks();
    void setupRouting();
    QString writeConfigToTempFile();

    QJsonObject m_profile;
    QString m_configPath;       // path to temporary JSON file (cleaned on stop)
    int m_socksPort = 10809;

    Settings::RouteMode m_routeMode;
    QList<QHostAddress> m_dnsServers;
    QString m_remoteAddress;
    bool m_publicDnsFallback = false;

    QPointer<QProcess> m_mieruProcess; // runs as the same user as the client
    QSharedPointer<IpcProcessInterfaceReplica> m_tun2socksProcess;
    bool m_stopping = false;
    QPointer<AsyncIpcSequence> m_routingSetup;
    QPointer<AsyncProcessRequest> m_processRequest;
    QPointer<AsyncSocksProbe> m_startupProbe;
    QPointer<AsyncSocksUdpProbe> m_udpProbe;
    quint64 m_startGeneration = 0;
};

#endif // MIERUPROTOCOL_H
