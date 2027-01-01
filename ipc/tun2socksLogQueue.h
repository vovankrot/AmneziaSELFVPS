#pragma once

#include "../client/core/tun2socksOutput.h"
#include <utility>

// Drain the helper in the service even while the GUI is busy. Only complete,
// redacted diagnostics and the startup signal need to cross Qt Remote Objects.
class Tun2SocksLogQueue
{
public:
    static constexpr qsizetype Limit = 64 * 1024;

    bool append(const QByteArray &chunk)
    {
        const bool wasEmpty = m_pending.isEmpty();
        const auto batch = m_parser.feed(chunk);
        if (batch.ready) {
            // Readiness must survive both the parser's diagnostics quota and
            // a full IPC queue. Keep the existing client's line protocol.
            const auto marker = batch.readyLine.toUtf8() + '\n';
            if (m_pending.size() + marker.size() > Limit) m_pending.clear();
            m_pending.prepend(marker);
        }
        for (const auto &line : batch.diagnostics) {
            if (line.contains("[STACK] tun://") && line.contains("<-> socks5://")) continue;
            if (m_pending.size() >= Limit) break;
            const auto bytes = line.toUtf8();
            if (m_pending.size() + bytes.size() + 1 <= Limit)
                m_pending.append(bytes).append('\n');
        }
        return batch.ready || (wasEmpty && !m_pending.isEmpty());
    }

    QByteArray take() { return std::exchange(m_pending, QByteArray{}); }

private:
    Tun2SocksOutput m_parser;
    QByteArray m_pending;
};
