#pragma once

#include <QString>
#include <QStringList>

namespace amnezia {
enum class PackageManagerProbe { Free, Busy, Unknown };

// Only a complete protocol line is a result. SSH banners, warnings and quoted
// markers are not evidence that a package manager is running (or is free).
inline PackageManagerProbe parsePackageManagerProbe(const QString &output)
{
    int free = 0;
    int busy = 0;
    int unknown = 0;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        const QString value = line.trimmed();
        free += value == QLatin1String("SERVER_FREE");
        busy += value == QLatin1String("SERVER_BUSY");
        unknown += value == QLatin1String("SERVER_PROBE_UNKNOWN");
    }
    if (unknown || free + busy != 1) return PackageManagerProbe::Unknown;
    return busy ? PackageManagerProbe::Busy : PackageManagerProbe::Free;
}
}
