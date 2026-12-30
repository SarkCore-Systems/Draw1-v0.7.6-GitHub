// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QByteArray>
#include <QMutex>
#include <QString>
#include <QStringList>

#include <QtGlobal>

#include "core/ScratchBlobRef.h"

namespace draw1 {

struct ScratchDiskConfig {
    QStringList roots;
    quint64 quotaBytes = quint64(2) * 1024 * 1024 * 1024;
    quint64 minimumFreeBytes = quint64(256) * 1024 * 1024;
    quint64 maximumBlobBytes = quint64(512) * 1024 * 1024;
};

class ScratchDiskManager final
{
public:
    ScratchDiskManager() = default;
    ~ScratchDiskManager();
    ScratchDiskManager(const ScratchDiskManager &) = delete;
    ScratchDiskManager &operator=(const ScratchDiskManager &) = delete;

    static ScratchDiskConfig defaultConfig();
    bool configure(const ScratchDiskConfig &config, QString *error = nullptr);
    bool createSession(QString *error = nullptr);
    bool writeBlob(const QByteArray &payload, ScratchBlobRef *out, QString *error = nullptr);
    bool readBlob(const ScratchBlobRef &ref, QByteArray *out, QString *error = nullptr) const;
    bool removeBlob(const ScratchBlobRef &ref, QString *error = nullptr);
    void cleanupSession();

    QString sessionId() const { return m_sessionId; }
    QStringList configuredRoots() const;
    QString sessionDirectory(int rootIndex) const;
    quint64 scratchBytes() const noexcept;

private:
    bool validRef(const ScratchBlobRef &ref, QString *path, QString *error) const;
    ScratchDiskConfig m_config;
    QStringList m_roots;
    QString m_sessionId;
    quint64 m_scratchBytes = 0;
    mutable QMutex m_mutex;
};

} // namespace draw1
