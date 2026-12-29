#pragma once

#include <QByteArray>
#include <QList>

namespace nfx6 {
inline bool isP365(const QByteArray &product, const QByteArray &version)
{
    if (product.isEmpty() || product.toLower().contains("tolino") || version.contains('\0'))
        return false;
    const auto fields = version.trimmed().split(',');
    return fields.size() >= 6 && fields.at(5) == "00000000-0000-0000-0000-000000000395";
}

// The release (4.9.77) is shared with kernels that index the table correctly.
inline bool affectedKernel(const QByteArray &version)
{
    return version == "#1 SMP PREEMPT 1a9262a-20260430T082446-B0612074623"
        || version == "#1 SMP PREEMPT f2bdeab-20260707T105829-B0924165712"
        || version == "#1 SMP PREEMPT f2bdeab-20260707T105829-B1015214820"
        || version == "#1 SMP PREEMPT f2bdeab-20260707T105829-B1031115124";
}
}

bool nfx_initialize_frontlight();
