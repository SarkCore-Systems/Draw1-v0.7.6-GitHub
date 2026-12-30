// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QIODevice>
#include <QPointer>
#include <QString>
#include <QVector>

namespace draw1 {

class ZipArchive final
{
public:
    struct Limits {
        quint64 maxArchiveBytes = 536870912;
        quint64 maxExpandedBytes = 1073741824;
        quint64 maxSingleEntryBytes = 536870912;
        quint32 maxEntries = 1024;
    };

    struct Entry {
        QString name;
        quint64 compressedBytes = 0;
        quint64 expandedBytes = 0;
        bool directory = false;
        quint16 compressionMethod = 0;
        quint64 localHeaderOffset = 0;
    };

    ZipArchive() = default;
    ZipArchive(const ZipArchive &) = delete;
    ZipArchive &operator=(const ZipArchive &) = delete;

    // Archive members are never extracted to disk. Still reject names that
    // could become traversal paths if a caller later adds filesystem staging.
    static bool isSafeMemberName(const QString &name);

    // Reads from a seekable source without copying the compressed archive into
    // RAM or writing member paths to disk. Keep the source open and unchanged;
    // use it only from its owning thread, and keep it alive through this object.
    bool open(QIODevice *source, const Limits &limits, QString *error = nullptr);
    const QVector<Entry> &entries() const noexcept { return m_entries; }
    bool readMember(const QString &name, QByteArray *output, QString *error = nullptr) const;

private:
    QPointer<QIODevice> m_source;
    qint64 m_sourceStart = 0;
    qint64 m_sourceSize = 0;
    QVector<Entry> m_entries;
    Limits m_limits;
};

} // namespace draw1
