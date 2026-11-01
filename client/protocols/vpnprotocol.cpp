#include <QDebug>
#include <QTimer>

#include "core/errorstrings.h"
#include "vpnprotocol.h"

#ifdef AMNEZIA_DESKTOP
    #include "openvpnovercloakprotocol.h"
    #include "openvpnprotocol.h"
    #include "shadowsocksvpnprotocol.h"
    #include "wireguardprotocol.h"
    #include "xrayprotocol.h"
    #include "hysteria2protocol.h"
    #include "anytlsprotocol.h"
    #include "naiveproxyprotocol.h"
    #include "mieruprotocol.h"
#endif



VpnProtocol::VpnProtocol(const QJsonObject &configuration, QObject *parent)
    : QObject(parent),
      m_connectionState(Vpn::ConnectionState::Unknown),
      m_rawConfig(configuration),
      m_timeoutTimer(new QTimer(this)),
      m_lastError(ErrorCode::NoError),
      m_receivedBytes(0),
      m_sentBytes(0)
{
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, &VpnProtocol::onTimeout);
}

void VpnProtocol::setLastError(ErrorCode lastError)
{
    m_lastError = lastError;
    if (lastError) {
        setConnectionState(Vpn::ConnectionState::Error);
    }
    qCritical().noquote() << "VpnProtocol error, code" << m_lastError << errorString(m_lastError);
}

ErrorCode VpnProtocol::lastError() const
{
    return m_lastError;
}

void VpnProtocol::onTimeout()
{
    qDebug() << "Timeout";

    emit timeoutTimerEvent();
    stop();
}

void VpnProtocol::startTimeoutTimer()
{
    m_timeoutTimer->start(30000);
}

void VpnProtocol::stopTimeoutTimer()
{
    m_timeoutTimer->stop();
}

Vpn::ConnectionState VpnProtocol::connectionState() const
{
    return m_connectionState;
}

void VpnProtocol::setBytesChanged(quint64 receivedBytes, quint64 sentBytes)
{
    quint64 rxDiff = receivedBytes - m_receivedBytes;
    quint64 txDiff = sentBytes - m_sentBytes;

    emit bytesChanged(rxDiff, txDiff);

    m_receivedBytes = receivedBytes;
    m_sentBytes = sentBytes;
    m_bytesEverReported = true;
}

void VpnProtocol::setConnectionState(Vpn::ConnectionState state)
{
    qDebug() << "VpnProtocol::setConnectionState" << textConnectionState(state);

    if (m_connectionState == state) {
        return;
    }
    if (m_connectionState == Vpn::ConnectionState::Disconnected && state == Vpn::ConnectionState::Disconnecting) {
        return;
    }

    m_connectionState = state;
    if (m_connectionState == Vpn::ConnectionState::Disconnected) {
        m_receivedBytes = 0;
        m_sentBytes = 0;
    }

    if (m_connectionState == Vpn::ConnectionState::Connected) {
        startSilenceWatchdog();
    } else {
        stopSilenceWatchdog();
    }

    qDebug().noquote() << QString("Connection state: '%1'").arg(textConnectionState());

    emit connectionStateChanged(m_connectionState);
}

void VpnProtocol::startSilenceWatchdog()
{
    // Long enough that a genuinely idle-but-healthy tunnel is not accused: even with
    // no user activity, DNS and keepalives normally bring something back well inside
    // this window. by vovankrot
    constexpr int kSilenceGraceMs = 25000;

    m_bytesAtConnect = m_receivedBytes;
    m_silenceReported = false;
    m_bytesEverReported = false;

    if (!m_silenceTimer) {
        m_silenceTimer = new QTimer(this);
        m_silenceTimer->setSingleShot(true);
        connect(m_silenceTimer, &QTimer::timeout, this, [this]() {
            if (m_connectionState != Vpn::ConnectionState::Connected || m_silenceReported) {
                return;
            }
            // Not every protocol feeds byte counters back. The desktop XRay path never
            // calls setBytesChanged at all, so its counter sits at zero on a perfectly
            // healthy tunnel -- which is exactly how this watchdog first accused a
            // connection whose own SOCKS probe was succeeding every 30 seconds. Only
            // judge protocols that actually report; for the rest there is nothing to
            // measure and silence proves nothing. by vovankrot
            if (!m_bytesEverReported) {
                qDebug() << "Silence watchdog: this protocol reports no byte counters, skipping";
                return;
            }
            if (m_receivedBytes > m_bytesAtConnect) {
                return;
            }
            m_silenceReported = true;
            qWarning() << "Tunnel reported Connected but received no data at all --"
                       << "the client config likely no longer matches the server";
            emit tunnelCarriesNoTraffic();
        });
    }
    m_silenceTimer->start(kSilenceGraceMs);
}

void VpnProtocol::stopSilenceWatchdog()
{
    if (m_silenceTimer) {
        m_silenceTimer->stop();
    }
    m_silenceReported = false;
}

QString VpnProtocol::vpnGateway() const
{
    return m_vpnGateway;
}

QString VpnProtocol::vpnLocalAddress() const
{
    return m_vpnLocalAddress;
}

VpnProtocol *VpnProtocol::factory(DockerContainer container, const QJsonObject &configuration)
{
    switch (container) {
#ifdef AMNEZIA_DESKTOP
    case DockerContainer::OpenVpn: return new OpenVpnProtocol(configuration);
    case DockerContainer::Cloak: return new OpenVpnOverCloakProtocol(configuration);
    case DockerContainer::ShadowSocks: return new ShadowSocksVpnProtocol(configuration);
    case DockerContainer::WireGuard: return new WireguardProtocol(configuration);
    case DockerContainer::Awg2: return new WireguardProtocol(configuration);
    case DockerContainer::Awg: return new WireguardProtocol(configuration);
    case DockerContainer::Xray: return new XrayProtocol(configuration);
    case DockerContainer::XrayReality: return new XrayProtocol(configuration);
    case DockerContainer::SSXray: return new XrayProtocol(configuration);
    case DockerContainer::Hysteria2: return new Hysteria2Protocol(configuration);
    case DockerContainer::AnyTls: return new AnyTlsProtocol(configuration);
    case DockerContainer::NaiveProxy: return new NaiveProxyProtocol(configuration);
    case DockerContainer::Mieru: return new MieruProtocol(configuration);
#endif
    default: return nullptr;
    }
}

QString VpnProtocol::routeGateway() const
{
    return m_routeGateway;
}

QString VpnProtocol::textConnectionState(Vpn::ConnectionState connectionState)
{
    switch (connectionState) {
    case Vpn::ConnectionState::Unknown: return tr("Unknown");
    case Vpn::ConnectionState::Disconnected: return tr("Disconnected");
    case Vpn::ConnectionState::Preparing: return tr("Preparing");
    case Vpn::ConnectionState::Connecting: return tr("Connecting...");
    case Vpn::ConnectionState::Connected: return tr("Connected");
    case Vpn::ConnectionState::Disconnecting: return tr("Disconnecting...");
    case Vpn::ConnectionState::Reconnecting: return tr("Reconnecting...");
    case Vpn::ConnectionState::Error: return tr("Error");
    default:;
    }

    return QString();
}

QString VpnProtocol::textConnectionState() const
{
    return textConnectionState(m_connectionState);
}

bool VpnProtocol::isConnected() const
{
    return m_connectionState == Vpn::ConnectionState::Connected;
}

bool VpnProtocol::isDisconnected() const
{
    return m_connectionState == Vpn::ConnectionState::Disconnected;
}
