// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "core/Types.h"
#include "core/DocumentBudget.h"

#include <QIODevice>
#include <QSize>
#include <QImage>

#include <functional>
#include <QStringList>
#include <QVector>

namespace draw1 {

struct OraImportLimits {
    quint64 maxArchiveBytes = 512ULL * 1024 * 1024;
    quint64 maxExpandedBytes = 1024ULL * 1024 * 1024;
    quint64 maxSingleEntryBytes = 512ULL * 1024 * 1024;
    quint32 maxEntries = 1024;
    quint64 maxStackXmlBytes = 4 * 1024 * 1024;
    quint64 maxDecodedWorkingBytes = 512ULL * 1024 * 1024;
    quint32 maxLayers = 64;
    QSize maxCanvas = QSize(8192, 8192);
};

struct OraLayerMetadata {
    QString name;
    QString source;
    double opacity = 1.0;
    bool visible = true;
    BlendMode blend = BlendMode::Normal;
};

struct OraStackMetadata {
    QSize canvasSize;
    QString name;
    QVector<OraLayerMetadata> layers; // Draw1 order: bottom to top.
    QStringList warnings;
};

struct OraImportResult {
    DocumentSnapshot document;
    QStringList warnings;
    QString error;
    bool cancelled = false;
};

struct OraExportResult {
    QByteArray archive;
    QStringList warnings;
    QString error;
    bool cancelled = false;
};

using OraCancelCheck = std::function<bool()>;
using OraProgressSink = std::function<void(int, QString)>;

// Parses only the bounded stack metadata. Archive and image validation are
// separate stages; this function never mutates a Document or extracts files.
class OpenRasterAdapter final
{
public:
    // Opens no files and never mutates a Document. The caller owns the source
    // device for the full call and must use it only on its owning thread.
    // The returned snapshot is ready for a later, separately validated commit.
    static OraImportResult readArchive(QIODevice *source, const OraImportLimits &limits = {},
                                       const OraCancelCheck &isCancelled = {},
                                       const OraProgressSink &progress = {});
    // Produces a bounded OpenRaster archive in memory. Callers must explicitly
    // allow fidelity losses before masks, clipping and alpha lock are omitted.
    static OraExportResult writeArchive(const DocumentSnapshot &document, const QImage &mergedImage,
                                        bool allowLossy, const OraImportLimits &limits = {},
                                        const OraCancelCheck &isCancelled = {},
                                        const OraProgressSink &progress = {});
    static bool parseStackXml(const QByteArray &xml, const QStringList &archiveMembers,
                              const OraImportLimits &limits, OraStackMetadata *result,
                              QString *error = nullptr);
    // `maxWorkingBytes` accounts for high-depth decode plus any conversion to the
    // application pixel format, so callers can pass the remaining reservation.
    static bool decodePngLayer(const QByteArray &png, const QSize &maxSize,
                               quint64 maxWorkingBytes, QImage *result,
                               QString *error = nullptr,
                               quint64 maxEncodedBytes = 512ULL * 1024 * 1024);
};

} // namespace draw1
