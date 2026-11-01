#pragma once
#include <QObject>
#include <QPointer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QTimer>
#include <QRandomGenerator>
#include <QDebug>
#include <functional>

// Validate UDP relay, not just a TCP connection to the Hysteria SOCKS listener.
class AsyncSocksUdpProbe : public QObject {
public:
    using Completed = std::function<void(bool)>;
    AsyncSocksUdpProbe(QObject *parent, quint16 socksPort, Completed completed,
                       QHostAddress destination = QHostAddress("1.1.1.1"), quint16 destinationPort = 53,
                       int timeoutMs = 6000)
        : QObject(parent), m_completed(std::move(completed)), m_destination(destination), m_destinationPort(destinationPort)
    {
        m_timer.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, [this] { finish(false); });
        connect(&m_tcp, &QTcpSocket::errorOccurred, this, [this] { finish(false); });
        connect(&m_tcp, &QTcpSocket::disconnected, this, [this] { finish(false); });
        connect(&m_tcp, &QTcpSocket::connected, this, [this] { m_tcp.write(QByteArray::fromHex("050100")); });
        connect(&m_tcp, &QTcpSocket::readyRead, this, [this] { readTcp(); });
        connect(&m_udp, &QUdpSocket::readyRead, this, [this] { readUdp(); });
        m_timer.start(timeoutMs);
        if (!m_udp.bind(QHostAddress::LocalHost, 0, QUdpSocket::DontShareAddress)) {
            QTimer::singleShot(0, this, [this] { finish(false); }); return;
        }
        m_tcp.connectToHost(QHostAddress::LocalHost, socksPort);
    }
    void cancel() { m_completed = {}; finish(false); }
private:
    void readTcp() {
        m_buffer += m_tcp.readAll();
        if (m_state == 0) {
            if (m_buffer.size() < 2) return;
            if (m_buffer.left(2) != QByteArray::fromHex("0500")) { finish(false); return; }
            m_buffer.remove(0, 2); m_state = 1;
            // Unspecified source is portable across remote SOCKS implementations;
            // Mieru applies destination policy to this field before UDP setup.
            m_tcp.write(QByteArray::fromHex("05030001000000000000"));
        }
        if (m_state != 1 || m_buffer.size() < 10) return;
        if (m_buffer.left(4) != QByteArray::fromHex("05000001")) { finish(false); return; }
        const auto byte = [this](int i) { return quint8(m_buffer[i]); };
        m_relay = QHostAddress((quint32(byte(4)) << 24) | (quint32(byte(5)) << 16) | (quint32(byte(6)) << 8) | byte(7));
        m_relayPort = quint16((quint16(byte(8)) << 8) | byte(9));
        // Some compliant SOCKS proxies (including Mieru) return an unspecified
        // BND.ADDR. The relay then uses the TCP control connection's peer IP.
        if (m_relay == QHostAddress(QHostAddress::AnyIPv4) && m_tcp.peerAddress().isLoopback())
            m_relay = m_tcp.peerAddress();
        if (!m_relay.isLoopback() || !m_relayPort) { finish(false); return; }
        m_state = 2;
        m_token = quint16(QRandomGenerator::system()->generate());
        auto query = QByteArray::fromHex("000001000001000000000000076578616d706c6503636f6d0000010001");
        query[0] = char(m_token >> 8); query[1] = char(m_token);
        auto packet = QByteArray::fromHex("00000001");
        const auto ip = m_destination.toIPv4Address();
        for (int shift : {24, 16, 8, 0}) packet += char(ip >> shift);
        packet += char(m_destinationPort >> 8); packet += char(m_destinationPort); packet += query;
        if (m_udp.writeDatagram(packet, m_relay, m_relayPort) != packet.size()) finish(false);
    }
    void readUdp() {
        while (!m_done && m_udp.hasPendingDatagrams()) {
            QByteArray data(int(m_udp.pendingDatagramSize()), Qt::Uninitialized);
            QHostAddress sender; quint16 port = 0;
            m_udp.readDatagram(data.data(), data.size(), &sender, &port);
            if (sender != m_relay || port != m_relayPort || data.size() < 22
                || data.left(4) != QByteArray::fromHex("00000001")) continue;
            const auto dns = data.mid(10);
            if (quint8(dns[0]) != quint8(m_token >> 8) || quint8(dns[1]) != quint8(m_token)
                || !(quint8(dns[2]) & 0x80)) continue;
            finish((quint8(dns[3]) & 15) == 0); return;
        }
    }
    void finish(bool success) {
        if (m_done) return;
        if (!success && m_completed) qWarning() << "SOCKS UDP startup probe failed at stage" << m_state
            << "tcp" << m_tcp.error() << "udp" << m_udp.error();
        m_done = true; m_timer.stop(); m_tcp.abort(); m_udp.close();
        const auto callback = std::move(m_completed);
        deleteLater(); if (callback) callback(success);
    }
    QTcpSocket m_tcp; QUdpSocket m_udp; QTimer m_timer;
    QByteArray m_buffer; int m_state = 0; bool m_done = false;
    QHostAddress m_destination, m_relay; quint16 m_destinationPort, m_relayPort = 0, m_token = 0;
    Completed m_completed;
};
