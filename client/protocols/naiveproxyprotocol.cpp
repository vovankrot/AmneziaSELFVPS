#include "naiveproxyprotocol.h"
#include "core/naiveProxyConfig.h"
#include "core/asyncSocksUdpProbe.h"
#include <QCryptographicHash>
#include <QUrl>
#include "core/tun2socksOutputReader.h"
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
#include <QTcpServer>
#include <QUdpSocket>
#include <QRandomGenerator>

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

NaiveProxyProtocol::NaiveProxyProtocol(const QJsonObject &configuration, QObject *parent)
    : VpnProtocol(configuration, parent)
{
    m_vpnGateway = amnezia::protocols::naiveproxy::defaultLocalAddr;
    m_vpnLocalAddress = amnezia::protocols::naiveproxy::defaultLocalAddr;
    m_routeGateway = NetworkUtilities::getGatewayAndIface().first;

    m_routeMode = static_cast<Settings::RouteMode>(configuration.value(amnezia::config_key::splitTunnelType).toInt());
    m_remoteAddress = NetworkUtilities::getIPAddress(m_rawConfig.value(amnezia::config_key::hostName).toString());

    const QString primaryDns = configuration.value(amnezia::config_key::dns1).toString();
    m_dnsServers.push_back(QHostAddress(primaryDns));
    if (primaryDns != amnezia::protocols::dns::amneziaDnsIp) {
        const QString secondaryDns = configuration.value(amnezia::config_key::dns2).toString();
        if (!secondaryDns.isEmpty() && secondaryDns != primaryDns) m_dnsServers.push_back(QHostAddress(secondaryDns));
    }

    const auto profile = configuration.value(ProtocolProps::key_proto_config_data(Proto::NaiveProxy)).toObject();
    m_clientConfig = profile;
    m_udpConfig = profile.value("udp_hysteria").toObject();
    m_clientConfig.remove("udp_hysteria");
    if (NaiveProxyConfig::validProfile(profile)) {
        m_socksPort = QUrl(profile.value("listen").toString()).port();
    }
    m_masqueradeHost = QStringLiteral("www.microsoft.com");
    m_xrayRouterConfig = NaiveProxyConfig::router(m_socksPort);

}

NaiveProxyProtocol::~NaiveProxyProtocol()
{
    qDebug() << "NaiveProxyProtocol::~NaiveProxyProtocol()";
    NaiveProxyProtocol::stop();
}

quint16 NaiveProxyProtocol::remotePort() const
{
    return quint16(QUrl(m_clientConfig.value("proxy").toString()).port());
}

QString NaiveProxyProtocol::writeConfigToTempFile()
{
    const QString tmpDir = QDir::tempPath();
    QDir().mkpath(tmpDir);

    QTemporaryFile f(QDir(tmpDir).absoluteFilePath("naiveproxy_XXXXXX.json"));
    if (!f.open()) {
        qWarning() << "NaiveProxyProtocol: failed to create private configuration file";
        return {};
    }
    auto config = m_clientConfig;
    const auto domain = QUrl(config.value("proxy").toString()).host();
    // Preserve TLS SNI/hostname verification, freeze only this proxy's dial address.
    if (NaiveProxyConfig::validDomain(domain))
        config.insert("host-resolver-rules", QString("MAP %1 %2").arg(domain, m_remoteAddress));
    const QByteArray bytes = QJsonDocument(config).toJson(QJsonDocument::Compact);
    if (!f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || f.write(bytes) != bytes.size() || !f.flush()) return {};
    const QString path = f.fileName();
    f.setAutoRemove(false); // Removed by stop() after the helper exits.
    f.close();
    return path;
}

ErrorCode NaiveProxyProtocol::start()
{
    if (cleanupInProgress() || cleanupFailed()) return ErrorCode::AmneziaServiceConnectionFailed;
    if (!m_stopping && (connectionState() == Vpn::Connecting || connectionState() == Vpn::Connected)) {
        qWarning() << "Ignoring duplicate protocol start";
        return ErrorCode::NoError;
    }
    qDebug() << "NaiveProxyProtocol::start()";
    m_stopping = false;
    m_completedStopSteps.clear();
    m_udpSocksPort = 0;

    if (!NaiveProxyConfig::validProfile(m_clientConfig)
        || !NetworkUtilities::checkIPv4Format(m_remoteAddress)
        || (NaiveProxyConfig::publicIPv4(QUrl(m_clientConfig.value("proxy").toString()).host())
            && QUrl(m_clientConfig.value("proxy").toString()).host() != m_remoteAddress)) {
        qCritical() << "NaiveProxy: invalid profile or missing IPv4 server endpoint";
        return ErrorCode::InternalError;
    }
    QFile binary(Utils::naiveproxyPath());
    if (!binary.open(QIODevice::ReadOnly)
        || QCryptographicHash::hash(binary.readAll(), QCryptographicHash::Sha256).toHex()
            != "ecf6f56a834a3e945e703ddb766b32c8c474e9767d472bb0b45177c33300aa79") {
        qCritical() << "NaiveProxy: bundled executable missing or checksum mismatch";
        return ErrorCode::InternalError;
    }
    binary.close();
    QTcpServer reservation;
    if (!reservation.listen(QHostAddress::LocalHost, 0)) return ErrorCode::InternalError;
    m_socksPort = reservation.serverPort();
    reservation.close();
    m_clientConfig.insert("listen", QString("socks://127.0.0.1:%1").arg(m_socksPort));
    m_xrayRouterConfig = NaiveProxyConfig::router(m_socksPort);
    if (!NaiveProxyConfig::validUdpConfig(m_udpConfig, m_remoteAddress) || !QFileInfo::exists(Utils::hysteriaPath())) {
        qCritical() << "Hybrid requires verified same-server Hysteria2; regenerate the profile";
        return ErrorCode::TlsCertificateTrustMissing;
    }
    // SOCKS UDP uses the same port for its TCP control and UDP socket.
    for (int attempt = 0; attempt < 100 && !m_udpSocksPort; ++attempt) {
        const quint16 candidate = quint16(QRandomGenerator::system()->bounded(20000, 60000));
        QTcpServer tcp; QUdpSocket udp;
        if (candidate != m_socksPort && tcp.listen(QHostAddress::LocalHost, candidate)
            && udp.bind(QHostAddress::LocalHost, candidate, QUdpSocket::DontShareAddress)) m_udpSocksPort = candidate;
    }
    if (!m_udpSocksPort) return ErrorCode::InternalError;
    m_xrayRouterConfig = NaiveProxyConfig::router(m_socksPort, m_udpSocksPort);
    emit networkPolicyWarning(tr("Гибрид: TCP и DNS через NaïveProxy, UDP через Hysteria2. Оба канала проходят через VPN."));

    ++m_startGeneration;
    setConnectionState(Vpn::ConnectionState::Connecting);
    startTimeoutTimer();
    return startNaiveProcess();
}

void NaiveProxyProtocol::afterHelperStarted()
{
    if (m_stopping) return;
    const auto generation = m_startGeneration;
    const QString host = m_masqueradeHost;
    m_startupProbe = new AsyncSocksProbe(this, host, 443, 4500, quint16(m_socksPort), {}, {},
        [this, generation](bool ok) {
            if (generation != m_startGeneration || m_stopping) return;
            m_startupProbe = nullptr;
            if (!ok) {
                stop();
                setLastError(ErrorCode::InternalError);
                return;
            }
            startUdpHelper();
        });
}

void NaiveProxyProtocol::startUdpHelper()
{
    if (m_stopping) return;
    QTemporaryFile file(QDir(QDir::tempPath()).absoluteFilePath("naive_udp_XXXXXX.json"));
    if (!file.open() || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        stop(); setLastError(ErrorCode::InternalError); return;
    }
    auto config = m_udpConfig;
    config.insert("socks5", QJsonObject {{"listen", QString("127.0.0.1:%1").arg(m_udpSocksPort)}});
    config.insert("log", QJsonObject {{"level", "warn"}});
    const auto bytes = QJsonDocument(config).toJson(QJsonDocument::Compact);
    if (file.write(bytes) != bytes.size() || !file.flush()) { stop(); setLastError(ErrorCode::InternalError); return; }
    m_udpConfigPath = file.fileName(); file.setAutoRemove(false); file.close();
    auto *process = new QProcess(this); m_udpProcess = process;
    process->setProgram(Utils::hysteriaPath());
    process->setArguments({"client", "--disable-update-check", "-c", m_udpConfigPath});
    process->setProcessChannelMode(QProcess::MergedChannels);
    connect(process, &QProcess::readyReadStandardOutput, this, [process] { process->readAllStandardOutput(); });
    const auto generation = m_startGeneration;
    connect(process, &QProcess::started, this, [this, generation] {
        if (m_stopping || generation != m_startGeneration) return;
        m_startupProbe = new AsyncSocksProbe(this, m_masqueradeHost, 443, 6000, quint16(m_udpSocksPort), {}, {},
            [this, generation](bool ok) {
                if (m_stopping || generation != m_startGeneration) return;
                m_startupProbe = nullptr;
                if (!ok) { stop(); setLastError(ErrorCode::InternalError); return; }
                m_udpProbe = new AsyncSocksUdpProbe(this, quint16(m_udpSocksPort), [this, generation](bool udpOk) {
                    if (m_stopping || generation != m_startGeneration) return;
                    m_udpProbe = nullptr;
                    if (!udpOk) { stop(); setLastError(ErrorCode::InternalError); return; }
                    startXrayRouter();
                });
            });
    });
    connect(process, &QProcess::errorOccurred, this, [this, generation](QProcess::ProcessError error) {
        if (m_stopping || generation != m_startGeneration || error != QProcess::FailedToStart) return;
        stop(); setLastError(ErrorCode::InternalError);
    });
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
        [this, generation](int, QProcess::ExitStatus) {
            if (m_stopping || generation != m_startGeneration) return;
            qWarning() << "Hybrid UDP helper exited; stopping the whole connection";
            stop(); setLastError(ErrorCode::InternalError);
        });
    process->start();
}

void NaiveProxyProtocol::startXrayRouter()
{
    try {
        const auto creds = amnezia::serialization::inbounds::EnsureInboundAuth(m_xrayRouterConfig);
        m_xrayRouterUser = creds.username;
        m_xrayRouterPassword = creds.password;
        m_xrayRouterSocksPort = creds.port;
    } catch (const std::exception &) {
        stop();
        setLastError(ErrorCode::InternalError);
        return;
    }
    const auto iface = IpcClient::InterfaceWithoutWait();
    const auto generation = m_startGeneration;
    m_startupReady = new AsyncReplicaReady(this, iface.data(), 10000,
        [this, iface, generation](bool ready) {
            if (generation != m_startGeneration || m_stopping) return;
            m_startupReady = nullptr;
            if (!ready) { stop(); setLastError(ErrorCode::AmneziaServiceConnectionFailed); return; }
            const auto config = QJsonDocument(m_xrayRouterConfig).toJson();
            m_startupSequence = new AsyncIpcSequence(this,
                {{"xrayStart", [iface, config] { return iface->xrayStart(config); }}},
                [this, generation](AsyncIpcSequence::Result result, const QString &) {
                    if (generation != m_startGeneration || m_stopping) return;
                    m_startupSequence = nullptr;
                    if (result != AsyncIpcSequence::Result::Success) {
                        stop(); setLastError(ErrorCode::XrayExecutableCrashed); return;
                    }
                    const QString host = m_masqueradeHost;
                    m_startupProbe = new AsyncSocksProbe(this, host, 443, 4500,
                        quint16(m_xrayRouterSocksPort), m_xrayRouterUser, m_xrayRouterPassword,
                        [this, generation](bool ok) {
                            if (generation != m_startGeneration || m_stopping) return;
                            m_startupProbe = nullptr;
                            if (!ok) { stop(); setLastError(ErrorCode::XrayExecutableCrashed); return; }
                            startTun2Socks();
                        });
                });
        });
}

ErrorCode NaiveProxyProtocol::startNaiveProcess()
{
    m_configPath = writeConfigToTempFile();
    if (m_configPath.isEmpty()) {
        return ErrorCode::InternalError;
    }

    m_naiveProcess = new QProcess(this);
    m_naiveProcess->setProgram(Utils::naiveproxyPath());
    m_naiveProcess->setArguments({ m_configPath });
    m_naiveProcess->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_naiveProcess.data(), &QProcess::readyReadStandardOutput, this, [this]() {
        if (!m_naiveProcess)
            return;
        // Naive errors can contain the authenticated proxy URL; never log raw output.
        const auto output = QString::fromUtf8(m_naiveProcess->readAllStandardOutput());
        static const QRegularExpression errorCode(QStringLiteral("\\bERR_[A-Z0-9_]+\\b"));
        auto matches = errorCode.globalMatch(output);
        while (matches.hasNext()) qWarning().noquote() << "[naive]" << matches.next().captured();
    });

    connect(m_naiveProcess.data(),
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                if (m_stopping || connectionState() == Vpn::ConnectionState::Disconnecting
                    || connectionState() == Vpn::ConnectionState::Disconnected) {
                    qDebug() << "NaiveProxy process finished during controlled shutdown, code:" << exitCode
                             << "status:" << exitStatus;
                    return;
                }
                qWarning() << "NaiveProxy process finished, code:" << exitCode << "status:" << exitStatus;
                if (connectionState() == Vpn::ConnectionState::Connected
                    || connectionState() == Vpn::ConnectionState::Connecting) {
                    stop();
                    setLastError(ErrorCode::InternalError);
                }
            });

    auto *process = m_naiveProcess.data();
    const auto generation = m_startGeneration;
    connect(process, &QProcess::started, this, [this, process, generation] {
        if (m_stopping || generation != m_startGeneration || m_naiveProcess.data() != process) return;
        afterHelperStarted();
    });
    connect(process, &QProcess::errorOccurred, this, [this, process, generation](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || m_stopping
            || generation != m_startGeneration || m_naiveProcess.data() != process) return;
        stop();
        setLastError(ErrorCode::InternalError);
    });
    QTimer::singleShot(3000, this, [this, generation] {
        if (m_stopping || generation != m_startGeneration) return;
        if (!m_naiveProcess || m_naiveProcess->state() != QProcess::Running) {
            stop();
            setLastError(ErrorCode::InternalError);
        }
    });
    process->start();
    return ErrorCode::NoError;
}

void NaiveProxyProtocol::stop()
{
    if (m_stopping && !cleanupFailed()) return;
    qDebug() << "NaiveProxyProtocol::stop()";
    m_stopping = true;
    ++m_startGeneration;
    stopTimeoutTimer();
    if (m_udpProbe) { m_udpProbe->cancel(); m_udpProbe = nullptr; }
    if (m_startupProbe) { m_startupProbe->cancel(); m_startupProbe = nullptr; }
    if (m_startupReady) { m_startupReady->cancel(); m_startupReady = nullptr; }
    if (m_processRequest) { m_processRequest->cancel(); m_processRequest = nullptr; }
    if (m_startupSequence) { m_startupSequence->cancel(); m_startupSequence = nullptr; }
    if (m_routingSetup) { m_routingSetup->cancel(); m_routingSetup = nullptr; }

    beginAsyncStop();
    new AsyncTunnelStop(this, m_tun2socksProcess, m_naiveProcess.data(),
        IpcClient::InterfaceWithoutWait(), tunName, !m_xrayRouterConfig.isEmpty(), m_completedStopSteps,
        [this](bool success, const QString &step) {
            if (success) {
                m_tun2socksProcess.reset();
                if (m_udpProcess) { m_udpProcess->deleteLater(); m_udpProcess.clear(); }
                if (!m_udpConfigPath.isEmpty()) { QFile::remove(m_udpConfigPath); m_udpConfigPath.clear(); }
                if (m_naiveProcess) { m_naiveProcess->deleteLater(); m_naiveProcess.clear(); }
                if (!m_configPath.isEmpty()) { QFile::remove(m_configPath); m_configPath.clear(); }
            } else {
                qCritical() << "Tunnel cleanup failed at" << step;
                emit networkPolicyWarning(tr("Не удалось полностью очистить VPN-сессию. Новое подключение заблокировано до успешной очистки."));
            }
            finishAsyncStop(success);
        }, 5000, {m_udpProcess});
}

ErrorCode NaiveProxyProtocol::startTun2Socks()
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

void NaiveProxyProtocol::configureTun2Socks()
{
    const bool router = !m_xrayRouterConfig.isEmpty() && m_xrayRouterSocksPort > 0;
    const QString proxyUrl = router
        ? LocalSocksUrl::make(quint16(m_xrayRouterSocksPort), m_xrayRouterUser, m_xrayRouterPassword)
        : LocalSocksUrl::make(quint16(m_socksPort));

    m_tun2socksProcess->setProgram(PermittedProcess::Tun2Socks);
    // v2.7.0 logs to stderr, and the Connected transition depends on seeing the
    // "[STACK] ..." line on stdout -- merge them. See xrayprotocol.cpp for details.
    m_tun2socksProcess->setProcessChannelMode(QProcess::MergedChannels);
    m_tun2socksProcess->setArguments({
        "--device", QString("tun://%1").arg(tunName),
        "--proxy", proxyUrl,
        // tun2socks upgraded to v2.7.0 (2026-08-05) needs double-dash long flags
        // (cobra/pflag parser) -- see xrayprotocol.cpp::startTun2Socks() for the
        // full note. Same binary, same caveats apply here.
    });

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

void NaiveProxyProtocol::setupRouting()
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
    p.localAddress = amnezia::protocols::naiveproxy::defaultLocalAddr;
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
                qCritical() << "NaiveProxyProtocol: routing setup failed at" << step << "result" << int(result);
                stop();
                setLastError(ErrorCode::InternalError);
                return;
            }
            stopTimeoutTimer();
            setConnectionState(Vpn::ConnectionState::Connected);
        });
}
