#include "mieruprotocol.h"
#include "core/mieruConfig.h"
#include "core/asyncSocksUdpProbe.h"
#include <QCryptographicHash>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QUdpSocket>
#include "core/tun2socksOutputReader.h"
#include "core/tun2socksArguments.h"
#include "core/tun2socksProcessObserver.h"
#include "core/socksRoutingSetup.h"
#include "core/localSocksUrl.h"
#include "core/asyncProcessRequest.h"
#include "core/asyncTunnelStop.h"
#include "core/asyncSocksProbe.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QThread>
#include <QTemporaryFile>

#include "core/ipcclient.h"
#include "core/networkUtilities.h"
#include "core/socksProbe.h"
#include "core/serialization/serialization.h"
#include "ipc.h"
#include "protocols/protocols_defs.h"
#include "utilities.h"

#ifdef Q_OS_MACOS
static const QString tunName = "utun22";
#else
static const QString tunName = "tun2";
#endif

namespace {
bool isAppSplitTunnelActive(const QJsonObject &config)
{
    const auto appsRouteMode = static_cast<Settings::AppsRouteMode>(
        config.value(amnezia::config_key::appSplitTunnelType).toInt());

    return appsRouteMode != Settings::AppsRouteMode::VpnAllApps
        && !config.value(amnezia::config_key::splitTunnelApps).toArray().isEmpty();
}

} // namespace

MieruProtocol::MieruProtocol(const QJsonObject &configuration, QObject *parent)
    : VpnProtocol(configuration, parent)
{
    m_vpnGateway = amnezia::protocols::mieru::defaultLocalAddr;
    m_vpnLocalAddress = amnezia::protocols::mieru::defaultLocalAddr;
    m_routeGateway = NetworkUtilities::getGatewayAndIface().first;

    m_routeMode = static_cast<Settings::RouteMode>(configuration.value(amnezia::config_key::splitTunnelType).toInt());
    m_remoteAddress = NetworkUtilities::getIPAddress(m_rawConfig.value(amnezia::config_key::hostName).toString());

    const QString primaryDns = configuration.value(amnezia::config_key::dns1).toString();
    m_dnsServers.push_back(QHostAddress(primaryDns));
    if (primaryDns != amnezia::protocols::dns::amneziaDnsIp) {
        const QString secondaryDns = configuration.value(amnezia::config_key::dns2).toString();
        if (!secondaryDns.isEmpty() && secondaryDns != primaryDns) m_dnsServers.push_back(QHostAddress(secondaryDns));
    }
    if (primaryDns == amnezia::protocols::dns::amneziaDnsIp) {
        // Mita rejects private TCP destinations, including DNS TCP fallback.
        // Keep its default policy and use public resolvers inside this tunnel.
        m_dnsServers = {QHostAddress("1.1.1.1"), QHostAddress("1.0.0.1")};
        m_rawConfig.insert(amnezia::config_key::dns1, "1.1.1.1");
        m_rawConfig.insert(amnezia::config_key::dns2, "1.0.0.1");
        m_publicDnsFallback = true;
    }

    m_profile = configuration.value(ProtocolProps::key_proto_config_data(Proto::Mieru)).toObject();
}

MieruProtocol::~MieruProtocol()
{
    qDebug() << "MieruProtocol::~MieruProtocol()";
    MieruProtocol::stop();
}

QString MieruProtocol::writeConfigToTempFile()
{
    const QString tmpDir = QDir::tempPath();
    QDir().mkpath(tmpDir);

    QTemporaryFile f(QDir(tmpDir).absoluteFilePath("mieru_XXXXXX.json"));
    if (!f.open()) {
        qWarning() << "MieruProtocol: failed to create private configuration file";
        return {};
    }
    const QByteArray bytes = QJsonDocument(MieruConfig::client(m_profile, m_socksPort)).toJson(QJsonDocument::Compact);
    if (!f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || f.write(bytes) != bytes.size() || !f.flush()) return {};
    const QString path = f.fileName();
    f.setAutoRemove(false); // Removed by stop() after the helper exits.
    f.close();
    return path;
}

ErrorCode MieruProtocol::start()
{
    if (cleanupInProgress() || cleanupFailed()) return ErrorCode::AmneziaServiceConnectionFailed;
    if (!m_stopping && (connectionState() == Vpn::Connecting || connectionState() == Vpn::Connected)) {
        qWarning() << "Ignoring duplicate protocol start";
        return ErrorCode::NoError;
    }
    qDebug() << "MieruProtocol::start()";
    m_stopping = false;
    m_completedStopSteps.clear();

    if (!MieruConfig::validProfile(m_profile, m_remoteAddress)) {
        qCritical() << "Mieru: invalid profile or mismatched server address";
        return ErrorCode::InternalError;
    }
    QFile binary(Utils::mieruPath());
    if (!binary.open(QIODevice::ReadOnly)
        || QCryptographicHash::hash(binary.readAll(), QCryptographicHash::Sha256).toHex()
            != "cfcfedb4ad5c7859f207a5a0cb89424431d28ba5df8f719f3b03995a15f73c27") {
        qCritical() << "Mieru executable missing or checksum mismatch";
        return ErrorCode::InternalError;
    }
    binary.close(); m_socksPort = 0;
    for (int attempt = 0; attempt < 100 && !m_socksPort; ++attempt) {
        const auto candidate = quint16(QRandomGenerator::system()->bounded(20000, 60000));
        QTcpServer tcp; QUdpSocket udp;
        if (tcp.listen(QHostAddress::LocalHost, candidate)
            && udp.bind(QHostAddress::LocalHost, candidate, QUdpSocket::DontShareAddress)) m_socksPort = candidate;
    }
    if (!m_socksPort) return ErrorCode::InternalError;
    if (m_publicDnsFallback)
        emit networkPolicyWarning(tr("Mieru использует DNS 1.1.1.1 и 1.0.0.1 внутри VPN вместо AmneziaDNS."));
    ++m_startGeneration;
    setConnectionState(Vpn::ConnectionState::Connecting);
    startTimeoutTimer();
    return startMieruProcess();
}

void MieruProtocol::startTcpProbe(bool fallback)
{
    const auto generation = m_startGeneration;
    const QString host = fallback ? QStringLiteral("1.1.1.1") : QStringLiteral("www.microsoft.com");
    const int timeoutMs = fallback ? 3000 : 4500;
    m_startupProbe = new AsyncSocksProbe(this, host, 443, timeoutMs, quint16(m_socksPort), {}, {},
        [this, generation, fallback](bool ok) {
            if (generation != m_startGeneration || m_stopping) return;
            m_startupProbe = nullptr;
            if (ok) {
                startUdpProbe();
            } else if (!fallback) {
                startTcpProbe(true);
            } else {
                qWarning() << "Mieru: TCP startup probe could not reach either destination through SOCKS";
                stop();
                setLastError(ErrorCode::InternalError);
            }
    });
}

void MieruProtocol::startUdpProbe(bool fallback)
{
    const auto generation = m_startGeneration;
    const QHostAddress resolver(fallback ? QStringLiteral("8.8.8.8") : QStringLiteral("1.1.1.1"));
    m_udpProbe = new AsyncSocksUdpProbe(this, quint16(m_socksPort),
        [this, generation, fallback](bool ok) {
            if (generation != m_startGeneration || m_stopping) return;
            m_udpProbe = nullptr;
            if (!ok && !fallback) {
                startUdpProbe(true);
                return;
            }
            if (!ok) {
                emit networkPolicyWarning(tr("Mieru: проверка UDP через VPN не получила ответа. Приложения, использующие UDP, могут работать с перебоями."));
            }
            startTun2Socks();
        }, resolver, 53, 3000);
}

ErrorCode MieruProtocol::startMieruProcess()
{
    m_configPath = writeConfigToTempFile();
    if (m_configPath.isEmpty()) {
        return ErrorCode::InternalError;
    }

    m_mieruProcess = new QProcess(this);
    m_mieruProcess->setProgram(Utils::mieruPath());
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.remove("MIERU_CONFIG_FILE");
    environment.insert("MIERU_CONFIG_JSON_FILE", m_configPath);
    const auto debug = environment.value("GODEBUG");
    environment.insert("GODEBUG", debug.isEmpty() ? "multipathtcp=0" : debug + ",multipathtcp=0");
    m_mieruProcess->setProcessEnvironment(environment);
    m_mieruProcess->setArguments({QStringLiteral("run")});
    // Helper logs can contain credentials. Discard them before Qt allocates
    // pipe buffers or posts events; startup is verified by the SOCKS probes.
    m_mieruProcess->setStandardOutputFile(QProcess::nullDevice());
    m_mieruProcess->setStandardErrorFile(QProcess::nullDevice());

    auto *process = m_mieruProcess.data();
    const auto generation = m_startGeneration;
    connect(m_mieruProcess.data(),
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            [this, process, generation](int exitCode, QProcess::ExitStatus exitStatus) {
                if (generation != m_startGeneration || m_mieruProcess.data() != process) return;
                if (m_stopping || connectionState() == Vpn::ConnectionState::Disconnecting
                    || connectionState() == Vpn::ConnectionState::Disconnected) {
                    qDebug() << "Mieru process finished during controlled shutdown, code:" << exitCode
                             << "status:" << exitStatus;
                    return;
                }
                qWarning() << "Mieru process finished, code:" << exitCode << "status:" << exitStatus;
                if (connectionState() == Vpn::ConnectionState::Connected
                    || connectionState() == Vpn::ConnectionState::Connecting) {
                    stop();
                    setLastError(ErrorCode::InternalError);
                }
            });

    connect(process, &QProcess::started, this, [this, process, generation] {
        if (m_stopping || generation != m_startGeneration || m_mieruProcess.data() != process) return;
        startTcpProbe();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, generation](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || m_stopping
            || generation != m_startGeneration || m_mieruProcess.data() != process) return;
        stop();
        setLastError(ErrorCode::InternalError);
    });
    QTimer::singleShot(3000, this, [this, generation] {
        if (m_stopping || generation != m_startGeneration) return;
        if (!m_mieruProcess || m_mieruProcess->state() != QProcess::Running) {
            stop();
            setLastError(ErrorCode::InternalError);
        }
    });
    process->start();
    return ErrorCode::NoError;
}

void MieruProtocol::stop()
{
    if (m_stopping && !cleanupFailed()) return;
    qDebug() << "MieruProtocol::stop()";
    m_stopping = true;
    ++m_startGeneration;
    stopTimeoutTimer();
    if (m_udpProbe) { m_udpProbe->cancel(); m_udpProbe = nullptr; }
    if (m_startupProbe) { m_startupProbe->cancel(); m_startupProbe = nullptr; }
    if (m_processRequest) { m_processRequest->cancel(); m_processRequest = nullptr; }
    if (m_routingSetup) { m_routingSetup->cancel(); m_routingSetup = nullptr; }

    beginAsyncStop();
    new AsyncTunnelStop(this, m_tun2socksProcess, m_mieruProcess.data(),
        IpcClient::InterfaceWithoutWait(), tunName, false, m_completedStopSteps,
        [this](bool success, const QString &step) {
            if (success) {
                m_tun2socksProcess.reset();
                if (m_mieruProcess) { m_mieruProcess->deleteLater(); m_mieruProcess.clear(); }
                if (!m_configPath.isEmpty()) { QFile::remove(m_configPath); m_configPath.clear(); }
            } else {
                qCritical() << "Tunnel cleanup failed at" << step;
                emit networkPolicyWarning(tr("Не удалось полностью очистить VPN-сессию. Новое подключение заблокировано до успешной очистки."));
            }
            finishAsyncStop(success);
        });
}

ErrorCode MieruProtocol::startTun2Socks()
{
    const auto generation = m_startGeneration;
    m_processRequest = new AsyncProcessRequest(this, IpcClient::InterfaceWithoutWait(),
        [](int id) { return QUrl(QString("local:%1").arg(amnezia::getIpcProcessUrl(id))); },
        [this, generation](AsyncProcessRequest::Replica process) {
            if (m_stopping || generation != m_startGeneration) { if (process) process->close(); return; }
            m_processRequest = nullptr;
            if (!process) { stop(); setLastError(ErrorCode::AmneziaServiceConnectionFailed); return; }
            m_tun2socksProcess = std::move(process);
            configureTun2Socks();
        });
    return ErrorCode::NoError;
}

void MieruProtocol::configureTun2Socks()
{
    const QString proxyUrl = LocalSocksUrl::make(quint16(m_socksPort));

    m_tun2socksProcess->setProgram(PermittedProcess::Tun2Socks);
    // v2.7.0 logs to stderr, and the Connected transition depends on seeing the
    // "[STACK] ..." line on stdout -- merge them. See xrayprotocol.cpp for details.
    m_tun2socksProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_tun2socksProcess->setArguments(amnezia::tun2socks::arguments(
        QString("tun://%1").arg(tunName), proxyUrl));

    auto *outputProcess = m_tun2socksProcess.data();
    new Tun2SocksOutputReader(outputProcess, this,
        [this, outputProcess] { return !m_stopping && m_tun2socksProcess.data() == outputProcess; },
        [this] { setupRouting(); });

    new Tun2SocksProcessObserver(outputProcess, this,
        [this, outputProcess] {
            return !m_stopping && m_tun2socksProcess.data() == outputProcess
                && connectionState() != Vpn::ConnectionState::Disconnecting
                && connectionState() != Vpn::ConnectionState::Disconnected;
        },
        [this] { stop(); setLastError(ErrorCode::Tun2SockExecutableCrashed); });

    m_tun2socksProcess->start();
}

void MieruProtocol::setupRouting()
{
    if (m_stopping) return;
    if (m_routingSetup) { m_routingSetup->cancel(); m_routingSetup = nullptr; }
    const auto iface = IpcClient::Interface();
    if (!iface || !iface->isReplicaValid()) {
        stop();
        setLastError(ErrorCode::AmneziaServiceConnectionFailed);
        return;
    }
    SocksRoutingSetup::Parameters p;
    p.device = tunName;
    p.localAddress = amnezia::protocols::mieru::defaultLocalAddr;
    p.vpnAddress = m_vpnLocalAddress;
    p.vpnGateway = NetworkUtilities::checkIPv4Format(m_vpnGateway) ? m_vpnGateway : p.localAddress;
    p.serverAddress = m_remoteAddress;
    p.externalGateway = m_routeGateway;
    p.dns = m_dnsServers;
    p.peerConfig = m_rawConfig;
    p.allSites = m_routeMode == Settings::RouteMode::VpnAllSites
              || m_routeMode == Settings::RouteMode::VpnAllExceptSites;
    p.killSwitch = QVariant(m_rawConfig.value(amnezia::config_key::killSwitchOption).toString()).toBool();
    p.appSplit = isAppSplitTunnelActive(m_rawConfig);
    // Per-app routing supplies its own filtering; a global strict block would
    // also interrupt applications explicitly excluded from this VPN.
    p.peerConfig.insert(amnezia::config_key::killSwitchOption,
                        (p.killSwitch && !p.appSplit) ? "true" : "false");
    m_routingSetup = new AsyncIpcSequence(this, SocksRoutingSetup::steps(iface, p),
        [this](AsyncIpcSequence::Result result, const QString &step) {
            m_routingSetup = nullptr;
            if (m_stopping) return;
            if (result != AsyncIpcSequence::Result::Success) {
                qCritical() << "MieruProtocol: routing setup failed at" << step << "result" << int(result);
                stop();
                setLastError(ErrorCode::InternalError);
                return;
            }
            stopTimeoutTimer();
            setConnectionState(Vpn::ConnectionState::Connected);
        });
}
