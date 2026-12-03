#pragma once

#include <QStringList>

namespace amnezia::tun2socks {

inline QStringList arguments(const QString &device, const QString &proxy)
{
    // Keep idle UDP flows from accumulating on Windows during bursty traffic.
    return {
        QStringLiteral("--device"), device,
        QStringLiteral("--proxy"), proxy,
        QStringLiteral("--udp-timeout"), QStringLiteral("60s")
    };
}

} // namespace amnezia::tun2socks
