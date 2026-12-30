// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QByteArray>
#include <QString>

namespace draw1 {

// A validated, session-scoped locator for an immutable scratch blob. The
// reference is data only; callers must resolve it through ScratchDiskManager.
struct ScratchBlobRef {
    QString sessionId;
    QString fileName;
    int rootIndex = -1;
    quint64 payloadBytes = 0;
    QByteArray sha256;
};

} // namespace draw1
