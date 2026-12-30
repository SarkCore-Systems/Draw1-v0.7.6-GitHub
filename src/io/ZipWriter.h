// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QIODevice>
#include <QPointer>
#include <QSet>
#include <QString>

namespace draw1 {

class ZipWriter final
{
public:
    enum class Compression { Store, Deflate };

    ZipWriter() = default;
    ~ZipWriter();
    ZipWriter(const ZipWriter &) = delete;
    ZipWriter &operator=(const ZipWriter &) = delete;

    // Writes into an already-open, empty, seekable device. The caller owns the
    // device and decides whether to commit its durable output (for example via QSaveFile).
    bool open(QIODevice *target, QString *error = nullptr);
    bool addMember(const QString &name, const QByteArray &data, Compression compression,
                   QString *error = nullptr);
    bool close(QString *error = nullptr);
    bool isOpen() const noexcept { return m_writer != nullptr; }

private:
    void release() noexcept;

    QPointer<QIODevice> m_target;
    void *m_stream = nullptr;
    void *m_writer = nullptr;
    qint64 m_start = 0;
    QSet<QString> m_names;
    bool m_streamError = false;
    bool m_failed = false;
};

} // namespace draw1
