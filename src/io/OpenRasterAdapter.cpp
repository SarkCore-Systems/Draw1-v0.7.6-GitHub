// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "OpenRasterAdapter.h"

#include "ZipArchive.h"
#include "ZipWriter.h"

#include <QBuffer>
#include <QImageReader>
#include <QPainter>
#include <QSet>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <cmath>
#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace draw1 {
namespace {

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

bool parsePositiveBoundedInt(QStringView value, int maximum, int *result)
{
    bool ok = false;
    const qlonglong number = value.toLongLong(&ok, 10);
    if (!ok || number < 1 || number > maximum)
        return false;
    *result = int(number);
    return true;
}

bool parseOpacity(QStringView value, double *result)
{
    bool ok = false;
    const double number = value.toDouble(&ok);
    if (!ok || !std::isfinite(number) || number < 0.0 || number > 1.0)
        return false;
    *result = number;
    return true;
}

quint32 readBigEndian32(const char *data)
{
    const auto *bytes = reinterpret_cast<const uchar *>(data);
    return (quint32(bytes[0]) << 24) | (quint32(bytes[1]) << 16)
           | (quint32(bytes[2]) << 8) | quint32(bytes[3]);
}

bool parseLayer(const QXmlStreamAttributes &attributes, const QSet<QString> &members,
                OraLayerMetadata *layer, QStringList *warnings, QString *error)
{
    static const QSet<QString> known{
        QStringLiteral("name"), QStringLiteral("src"), QStringLiteral("opacity"),
        QStringLiteral("visibility"), QStringLiteral("composite-op"),
        QStringLiteral("x"), QStringLiteral("y")
    };
    for (const QXmlStreamAttribute &attribute : attributes) {
        if (!known.contains(attribute.name().toString()))
            warnings->append(QStringLiteral("Layer metadata '%1' is not represented in Draw1.")
                                 .arg(attribute.name().toString()));
    }

    layer->name = attributes.value(QStringLiteral("name")).toString();
    if (layer->name.isEmpty())
        layer->name = QStringLiteral("Layer");
    if (layer->name.size() > 256)
        return fail(error, QStringLiteral("A layer name is longer than 256 characters."));

    layer->source = attributes.value(QStringLiteral("src")).toString();
    if (layer->source.isEmpty() || !ZipArchive::isSafeMemberName(layer->source)
        || !layer->source.startsWith(QStringLiteral("data/"), Qt::CaseSensitive)
        || !layer->source.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)
        || !members.contains(layer->source)) {
        return fail(error, QStringLiteral("A layer image path is unsafe, missing, or not a PNG member."));
    }

    if (attributes.hasAttribute(QStringLiteral("opacity"))
        && !parseOpacity(attributes.value(QStringLiteral("opacity")), &layer->opacity))
        return fail(error, QStringLiteral("A layer opacity must be a finite number from 0 to 1."));

    const QString visibility = attributes.value(QStringLiteral("visibility")).toString();
    if (!visibility.isEmpty() && visibility != QStringLiteral("visible")
        && visibility != QStringLiteral("hidden"))
        return fail(error, QStringLiteral("A layer visibility value is invalid."));
    layer->visible = visibility != QStringLiteral("hidden");

    for (const QString axis : {QStringLiteral("x"), QStringLiteral("y")}) {
        if (attributes.hasAttribute(axis)) {
            bool ok = false;
            const int offset = attributes.value(axis).toInt(&ok, 10);
            if (!ok || offset != 0)
                return fail(error, QStringLiteral("Layer offsets are not supported; the image was not imported."));
        }
    }

    const QString composite = attributes.value(QStringLiteral("composite-op")).toString();
    if (composite.isEmpty() || composite == QStringLiteral("svg:src-over"))
        layer->blend = BlendMode::Normal;
    else if (composite == QStringLiteral("svg:multiply"))
        layer->blend = BlendMode::Multiply;
    else if (composite == QStringLiteral("svg:screen"))
        layer->blend = BlendMode::Screen;
    else if (composite == QStringLiteral("svg:overlay"))
        layer->blend = BlendMode::Overlay;
    else if (composite == QStringLiteral("svg:darken"))
        layer->blend = BlendMode::Darken;
    else if (composite == QStringLiteral("svg:lighten"))
        layer->blend = BlendMode::Lighten;
    else if (composite == QStringLiteral("svg:color-dodge"))
        layer->blend = BlendMode::ColorDodge;
    else if (composite == QStringLiteral("svg:color-burn"))
        layer->blend = BlendMode::ColorBurn;
    else if (composite == QStringLiteral("svg:hard-light"))
        layer->blend = BlendMode::HardLight;
    else if (composite == QStringLiteral("svg:soft-light"))
        layer->blend = BlendMode::SoftLight;
    else if (composite == QStringLiteral("svg:plus"))
        layer->blend = BlendMode::Add;
    else if (composite == QStringLiteral("svg:difference"))
        layer->blend = BlendMode::Difference;
    else {
        layer->blend = BlendMode::Normal;
        warnings->append(QStringLiteral("Unsupported layer blend '%1' will be imported as Normal.")
                             .arg(composite));
    }
    return true;
}

} // namespace

OraExportResult OpenRasterAdapter::writeArchive(const DocumentSnapshot &document, const QImage &mergedImage,
                                                bool allowLossy, const OraImportLimits &limits,
                                                const OraCancelCheck &isCancelled,
                                                const OraProgressSink &progress)
{
    OraExportResult result;
    const auto report = [&progress](int percent, const QString &message) {
        if (progress)
            progress(percent, message);
    };
    const auto cancelled = [&]() {
        if (isCancelled && isCancelled()) {
            result.cancelled = true;
            result.error = QStringLiteral("OpenRaster export cancelled.");
            return true;
        }
        return false;
    };
    if (document.size.isEmpty() || document.size.width() > limits.maxCanvas.width()
        || document.size.height() > limits.maxCanvas.height() || document.layers.empty()
        || document.layers.size() > limits.maxLayers || limits.maxArchiveBytes == 0
        || limits.maxExpandedBytes == 0 || limits.maxSingleEntryBytes == 0) {
        result.error = QStringLiteral("The document is outside the OpenRaster export limits.");
        return result;
    }
    if (mergedImage.size() != document.size || mergedImage.isNull()) {
        result.error = QStringLiteral("The flattened image does not match the document canvas.");
        return result;
    }
    // Draw1 keeps its background outside the layer list. OpenRaster readers
    // rebuild the image from the stack, so include it as a real bottom layer.
    if (document.backgroundVisible && document.background.alpha() > 0) {
        quint64 bytes = 0;
        if (!document.background.isValid() || document.layers.size() >= limits.maxLayers
            || !DocumentBudget::planeBytes(document.size, 4, &bytes)
            || bytes > limits.maxDecodedWorkingBytes / 2) {
            result.error = QStringLiteral("The background cannot be included within the OpenRaster export limits.");
            return result;
        }
        try {
            DocumentSnapshot withBackground = document;
            QImage background(document.size, QImage::Format_ARGB32_Premultiplied);
            if (background.isNull()) {
                result.error = QStringLiteral("There is not enough memory to export the background.");
                return result;
            }
            background.fill(document.background);
            LayerSnapshot layer;
            layer.name = QStringLiteral("Background");
            layer.image = std::move(background);
            withBackground.layers.insert(withBackground.layers.begin(), std::move(layer));
            withBackground.backgroundVisible = false;
            return writeArchive(withBackground, mergedImage, allowLossy, limits, isCancelled, progress);
        } catch (const std::bad_alloc &) {
            result.error = QStringLiteral("There is not enough memory to export the background.");
            return result;
        }
    }
    bool fidelityLoss = false;
    for (const LayerSnapshot &layer : document.layers)
        fidelityLoss = fidelityLoss || !layer.mask.isNull() || layer.clipped || layer.lockAlpha;
    if (fidelityLoss && !allowLossy) {
        result.error = QStringLiteral("Export would omit layer masks, clipping, or alpha-lock data. Confirm lossy export to continue.");
        return result;
    }
    if (fidelityLoss)
        result.warnings.append(QStringLiteral("OpenRaster does not retain Draw1 layer masks, clipping, or alpha-lock settings."));
    quint64 canvasPixels = 0;
    if (!DocumentBudget::planeBytes(document.size, 4, &canvasPixels)
        || canvasPixels > limits.maxDecodedWorkingBytes) {
        result.error = QStringLiteral("The document exceeds the OpenRaster export memory limit.");
        return result;
    }

    const auto pngBytes = [](const QImage &image, QByteArray *bytes) {
        QBuffer buffer(bytes);
        if (!buffer.open(QIODevice::WriteOnly))
            return false;
        return image.save(&buffer, "PNG");
    };
    const auto blendName = [](BlendMode blend) -> QString {
        switch (blend) {
        case BlendMode::Normal: return QStringLiteral("svg:src-over");
        case BlendMode::Multiply: return QStringLiteral("svg:multiply");
        case BlendMode::Screen: return QStringLiteral("svg:screen");
        case BlendMode::Overlay: return QStringLiteral("svg:overlay");
        case BlendMode::Darken: return QStringLiteral("svg:darken");
        case BlendMode::Lighten: return QStringLiteral("svg:lighten");
        case BlendMode::ColorDodge: return QStringLiteral("svg:color-dodge");
        case BlendMode::ColorBurn: return QStringLiteral("svg:color-burn");
        case BlendMode::HardLight: return QStringLiteral("svg:hard-light");
        case BlendMode::SoftLight: return QStringLiteral("svg:soft-light");
        case BlendMode::Add: return QStringLiteral("svg:plus");
        case BlendMode::Difference: return QStringLiteral("svg:difference");
        case BlendMode::Count: break;
        }
        return QStringLiteral("svg:src-over");
    };

    QByteArray stackXml;
    QXmlStreamWriter xml(&stackXml);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement(QStringLiteral("image"));
    xml.writeAttribute(QStringLiteral("version"), QStringLiteral("0.0.1"));
    xml.writeAttribute(QStringLiteral("w"), QString::number(document.size.width()));
    xml.writeAttribute(QStringLiteral("h"), QString::number(document.size.height()));
    xml.writeAttribute(QStringLiteral("name"), QStringLiteral("Draw1 picture"));
    xml.writeStartElement(QStringLiteral("stack"));
    for (auto it = document.layers.crbegin(); it != document.layers.crend(); ++it) {
        if (cancelled()) return result;
        xml.writeEmptyElement(QStringLiteral("layer"));
        xml.writeAttribute(QStringLiteral("name"), it->name.left(256));
        const auto topDownIndex = std::distance(document.layers.crbegin(), it);
        xml.writeAttribute(QStringLiteral("src"), QStringLiteral("data/layer%1.png")
                                                   .arg(document.layers.size() - 1 - topDownIndex));
        xml.writeAttribute(QStringLiteral("opacity"), QString::number(std::clamp(it->opacity, 0.0, 1.0), 'g', 8));
        xml.writeAttribute(QStringLiteral("visibility"), it->visible ? QStringLiteral("visible") : QStringLiteral("hidden"));
        xml.writeAttribute(QStringLiteral("composite-op"), blendName(it->blend));
    }
    xml.writeEndElement();
    xml.writeEndElement();
    xml.writeEndDocument();
    if (xml.hasError()) {
        result.error = QStringLiteral("The OpenRaster stack description could not be generated.");
        return result;
    }
    if (quint64(stackXml.size()) > limits.maxExpandedBytes) {
        result.error = QStringLiteral("The OpenRaster export exceeds its expanded file size limit.");
        return result;
    }

    QBuffer archiveBuffer(&result.archive);
    if (!archiveBuffer.open(QIODevice::WriteOnly)) {
        result.error = QStringLiteral("The OpenRaster archive could not be created.");
        return result;
    }
    ZipWriter writer;
    if (!writer.open(&archiveBuffer, &result.error)) return result;
    const auto add = [&](const QString &name, const QByteArray &bytes, ZipWriter::Compression compression) {
        if (quint64(bytes.size()) > limits.maxSingleEntryBytes
            || quint64(result.archive.size()) + quint64(bytes.size()) > limits.maxArchiveBytes) {
            result.error = QStringLiteral("The OpenRaster export exceeds its file size limit.");
            return false;
        }
        return writer.addMember(name, bytes, compression, &result.error);
    };
    if (!add(QStringLiteral("mimetype"), QByteArrayLiteral("image/openraster"), ZipWriter::Compression::Store)
        || !add(QStringLiteral("stack.xml"), stackXml, ZipWriter::Compression::Deflate))
        return result;
    quint64 expandedBytes = quint64(stackXml.size());
    for (size_t index = 0; index < document.layers.size(); ++index) {
        if (cancelled()) return result;
        const LayerSnapshot &layer = document.layers[index];
        if (layer.image.size() != document.size || layer.image.isNull()
            || quint64(layer.image.sizeInBytes()) > limits.maxDecodedWorkingBytes) {
            result.error = QStringLiteral("A layer image is invalid or exceeds the export memory limit.");
            return result;
        }
        QByteArray png;
        if (!pngBytes(layer.image.convertToFormat(QImage::Format_ARGB32), &png)
            || quint64(png.size()) > limits.maxSingleEntryBytes
            || quint64(png.size()) > limits.maxExpandedBytes
            || expandedBytes > limits.maxExpandedBytes - quint64(png.size())) {
            result.error = QStringLiteral("A layer image could not be encoded within the export limits.");
            return result;
        }
        expandedBytes += quint64(png.size());
        if (!add(QStringLiteral("data/layer%1.png").arg(index), png, ZipWriter::Compression::Deflate))
            return result;
        report(10 + int((index + 1) * 65 / document.layers.size()), QStringLiteral("Writing OpenRaster layers"));
    }
    if (cancelled()) return result;
    QImage thumb = mergedImage;
    thumb = thumb.scaled(QSize(256, 256), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray thumbPng;
    QByteArray mergedPng;
    if (!pngBytes(thumb, &thumbPng) || !pngBytes(mergedImage.convertToFormat(QImage::Format_ARGB32), &mergedPng)
        || !add(QStringLiteral("Thumbnails/thumbnail.png"), thumbPng, ZipWriter::Compression::Deflate)
        || !add(QStringLiteral("mergedimage.png"), mergedPng, ZipWriter::Compression::Deflate))
        return result;
    if (quint64(thumbPng.size()) > limits.maxExpandedBytes || quint64(mergedPng.size()) > limits.maxExpandedBytes
        || expandedBytes > limits.maxExpandedBytes - quint64(thumbPng.size())
        || expandedBytes + quint64(thumbPng.size()) > limits.maxExpandedBytes - quint64(mergedPng.size())) {
        result.error = QStringLiteral("The OpenRaster export exceeds its expanded file size limit.");
        return result;
    }
    if (!writer.close(&result.error)) return result;
    if (quint64(result.archive.size()) > limits.maxArchiveBytes) {
        result.error = QStringLiteral("The OpenRaster export exceeds its file size limit.");
        result.archive.clear();
        return result;
    }
    report(100, QStringLiteral("OpenRaster export ready"));
    return result;
}

OraImportResult OpenRasterAdapter::readArchive(QIODevice *source, const OraImportLimits &limits,
                                               const OraCancelCheck &isCancelled,
                                               const OraProgressSink &progress)
{
    OraImportResult result;
    const auto report = [&progress](int percent, const QString &message) {
        if (progress)
            progress(percent, message);
    };
    const auto wasCancelled = [&isCancelled]() { return isCancelled && isCancelled(); };
    if (!source || !source->isOpen() || !source->isReadable()) {
        result.error = QStringLiteral("The OpenRaster source is not open for reading.");
        return result;
    }
    if (limits.maxArchiveBytes == 0 || limits.maxExpandedBytes == 0
        || limits.maxSingleEntryBytes == 0 || limits.maxEntries == 0
        || limits.maxStackXmlBytes == 0 || limits.maxDecodedWorkingBytes == 0
        || limits.maxLayers == 0 || limits.maxCanvas.width() < 1 || limits.maxCanvas.height() < 1) {
        result.error = QStringLiteral("The OpenRaster import limits are invalid.");
        return result;
    }
    if (wasCancelled()) {
        result.cancelled = true;
        return result;
    }

    try {
        ZipArchive archive;
        ZipArchive::Limits zipLimits;
        zipLimits.maxArchiveBytes = limits.maxArchiveBytes;
        zipLimits.maxExpandedBytes = limits.maxExpandedBytes;
        zipLimits.maxSingleEntryBytes = limits.maxSingleEntryBytes;
        zipLimits.maxEntries = limits.maxEntries;
        if (!archive.open(source, zipLimits, &result.error))
            return result;
        const auto &entries = archive.entries();
        const auto mimeEntry = std::find_if(entries.cbegin(), entries.cend(), [](const ZipArchive::Entry &entry) {
            return entry.name == QStringLiteral("mimetype");
        });
        const auto firstLocalEntry = std::min_element(entries.cbegin(), entries.cend(),
            [](const ZipArchive::Entry &left, const ZipArchive::Entry &right) {
                return left.localHeaderOffset < right.localHeaderOffset;
            });
        if (entries.isEmpty() || mimeEntry == entries.cend() || firstLocalEntry == entries.cend()
            || mimeEntry != firstLocalEntry || mimeEntry->directory || mimeEntry->compressionMethod != 0
            || mimeEntry->expandedBytes != 16 || mimeEntry->compressedBytes != 16) {
            result.error = QStringLiteral("The OpenRaster archive must begin with a stored mimetype entry.");
            return result;
        }
        QByteArray mimeType;
        if (!archive.readMember(QStringLiteral("mimetype"), &mimeType, &result.error))
            return result;
        if (mimeType != QByteArrayLiteral("image/openraster")) {
            result.error = QStringLiteral("The archive does not declare the OpenRaster media type.");
            return result;
        }
        if (wasCancelled()) {
            result.cancelled = true;
            return result;
        }

        QStringList memberNames;
        memberNames.reserve(entries.size());
        for (const ZipArchive::Entry &entry : entries) {
            if (!entry.directory)
                memberNames.append(entry.name);
        }
        const auto stackEntry = std::find_if(entries.cbegin(), entries.cend(), [](const ZipArchive::Entry &entry) {
            return entry.name == QStringLiteral("stack.xml") && !entry.directory;
        });
        if (stackEntry == entries.cend() || stackEntry->expandedBytes > limits.maxStackXmlBytes) {
            result.error = QStringLiteral("stack.xml is missing or exceeds the XML memory limit.");
            return result;
        }
        QByteArray stackXml;
        if (!archive.readMember(QStringLiteral("stack.xml"), &stackXml, &result.error))
            return result;
        OraStackMetadata metadata;
        OraImportLimits xmlLimits = limits;
        xmlLimits.maxCanvas.setWidth(std::min(xmlLimits.maxCanvas.width(), 8192));
        xmlLimits.maxCanvas.setHeight(std::min(xmlLimits.maxCanvas.height(), 8192));
        if (!parseStackXml(stackXml, memberNames, xmlLimits, &metadata, &result.error))
            return result;
        result.warnings = metadata.warnings;

        quint64 canvasBytes = 0;
        if (!DocumentBudget::planeBytes(metadata.canvasSize, 4, &canvasBytes)) {
            result.error = QStringLiteral("The imported canvas size overflows the memory estimate.");
            return result;
        }
        quint64 destinationBytes = 0;
        result.document.size = metadata.canvasSize;
        result.document.background = QColor(Qt::white);
        result.document.backgroundVisible = false;
        result.document.layers.reserve(size_t(metadata.layers.size()));
        report(5, QStringLiteral("Reading OpenRaster layers"));
        for (int index = 0; index < metadata.layers.size(); ++index) {
            if (wasCancelled()) {
                result.document = {};
                result.cancelled = true;
                return result;
            }
            if (destinationBytes > limits.maxDecodedWorkingBytes
                || canvasBytes > limits.maxDecodedWorkingBytes - destinationBytes) {
                result.document = {};
                result.error = QStringLiteral("The OpenRaster canvas and layers exceed the decode memory limit.");
                return result;
            }

            const OraLayerMetadata &metadataLayer = metadata.layers[index];
            const auto imageEntry = std::find_if(entries.cbegin(), entries.cend(), [&metadataLayer](const ZipArchive::Entry &entry) {
                return entry.name == metadataLayer.source && !entry.directory;
            });
            if (imageEntry == entries.cend()) {
                result.document = {};
                result.error = QStringLiteral("A referenced layer image is missing from the archive.");
                return result;
            }
            const quint64 available = limits.maxDecodedWorkingBytes - destinationBytes - canvasBytes;
            if (imageEntry->expandedBytes > available) {
                result.document = {};
                result.error = QStringLiteral("A layer's encoded image exceeds the available memory reservation.");
                return result;
            }
            QByteArray png;
            if (!archive.readMember(metadataLayer.source, &png, &result.error)) {
                result.document = {};
                return result;
            }
            if (quint64(png.size()) > available) {
                result.document = {};
                result.error = QStringLiteral("A layer's encoded image exceeds the available memory reservation.");
                return result;
            }
            QImage decoded;
            if (!decodePngLayer(png, metadata.canvasSize, available - quint64(png.size()),
                                &decoded, &result.error, limits.maxSingleEntryBytes)) {
                result.document = {};
                return result;
            }
            QImage layerImage(metadata.canvasSize, QImage::Format_ARGB32_Premultiplied);
            if (layerImage.isNull()) {
                result.document = {};
                result.error = QStringLiteral("There is not enough memory to create an OpenRaster layer.");
                return result;
            }
            layerImage.fill(Qt::transparent);
            QPainter painter(&layerImage);
            if (!painter.isActive()) {
                result.document = {};
                result.error = QStringLiteral("The OpenRaster layer could not be prepared.");
                return result;
            }
            painter.drawImage(QPoint(0, 0), decoded);
            painter.end();
            decoded = {};
            png.clear();

            LayerSnapshot layer;
            layer.id = index + 1;
            layer.name = metadataLayer.name;
            layer.image = std::move(layerImage);
            layer.opacity = metadataLayer.opacity;
            layer.visible = metadataLayer.visible;
            layer.blend = metadataLayer.blend;
            result.document.layers.push_back(std::move(layer));
            destinationBytes += canvasBytes;
            report(10 + int((index + 1) * 85 / std::max<qsizetype>(1, metadata.layers.size())),
                   QStringLiteral("Read layer %1 of %2").arg(index + 1).arg(metadata.layers.size()));
        }
        if (!result.document.layers.empty())
            result.document.activeLayer = int(result.document.layers.size()) - 1;
        if (wasCancelled()) {
            result.document = {};
            result.cancelled = true;
            return result;
        }
        report(100, QStringLiteral("OpenRaster layers are ready"));
        return result;
    } catch (const std::bad_alloc &) {
        result.document = {};
        result.error = QStringLiteral("There is not enough memory to stage the OpenRaster document.");
        return result;
    }
}

bool OpenRasterAdapter::parseStackXml(const QByteArray &xml, const QStringList &archiveMembers,
                                      const OraImportLimits &limits, OraStackMetadata *result,
                                      QString *error)
{
    if (error)
        error->clear();
    if (!result)
        return fail(error, QStringLiteral("No metadata result was provided."));
    *result = {};
    if (xml.isEmpty() || quint64(xml.size()) > limits.maxStackXmlBytes)
        return fail(error, QStringLiteral("The OpenRaster stack description is empty or too large."));
    if (limits.maxLayers == 0 || limits.maxCanvas.width() < 1 || limits.maxCanvas.height() < 1)
        return fail(error, QStringLiteral("The OpenRaster import limits are invalid."));

    QSet<QString> members;
    for (const QString &member : archiveMembers) {
        if (!ZipArchive::isSafeMemberName(member) || members.contains(member))
            return fail(error, QStringLiteral("The archive contains an unsafe or duplicate member name."));
        members.insert(member);
    }
    if (!members.contains(QStringLiteral("stack.xml")))
        return fail(error, QStringLiteral("The OpenRaster archive is missing stack.xml."));

    QXmlStreamReader reader(xml);
    reader.setEntityExpansionLimit(1024);
    bool sawRoot = false;
    bool sawStack = false;
    int depth = 0;
    int width = 0;
    int height = 0;
    QVector<OraLayerMetadata> oraOrder;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::DTD || token == QXmlStreamReader::EntityReference)
            return fail(error, QStringLiteral("DTD and entity declarations are not allowed in stack.xml."));
        if (token == QXmlStreamReader::StartElement) {
            const QString element = reader.name().toString();
            if (depth == 0) {
                if (sawRoot || element != QStringLiteral("image"))
                    return fail(error, QStringLiteral("The stack description must have one image root."));
                sawRoot = true;
                const auto attributes = reader.attributes();
                static const QSet<QString> imageAttributes{
                    QStringLiteral("version"), QStringLiteral("w"), QStringLiteral("h"),
                    QStringLiteral("name"), QStringLiteral("xres"), QStringLiteral("yres")
                };
                for (const QXmlStreamAttribute &attribute : attributes) {
                    if (!imageAttributes.contains(attribute.name().toString()))
                        result->warnings.append(QStringLiteral("Document metadata '%1' is not represented in Draw1.")
                                                    .arg(attribute.name().toString()));
                }
                if (!parsePositiveBoundedInt(attributes.value(QStringLiteral("w")), limits.maxCanvas.width(), &width)
                    || !parsePositiveBoundedInt(attributes.value(QStringLiteral("h")), limits.maxCanvas.height(), &height))
                    return fail(error, QStringLiteral("Canvas dimensions are missing, invalid, or exceed the import limit."));
                result->name = attributes.value(QStringLiteral("name")).toString();
                if (result->name.size() > 256)
                    return fail(error, QStringLiteral("The document name is longer than 256 characters."));
                const QString version = attributes.value(QStringLiteral("version")).toString();
                if (version != QStringLiteral("0.0.1"))
                    return fail(error, QStringLiteral("This OpenRaster stack version is not supported."));
                ++depth;
                continue;
            }
            if (depth == 1 && element == QStringLiteral("stack") && !sawStack) {
                const auto attributes = reader.attributes();
                static const QSet<QString> stackAttributes{
                    QStringLiteral("name"), QStringLiteral("isolation"), QStringLiteral("composite-op"),
                    QStringLiteral("opacity"), QStringLiteral("visibility")
                };
                for (const QXmlStreamAttribute &attribute : attributes) {
                    if (!stackAttributes.contains(attribute.name().toString()))
                        result->warnings.append(QStringLiteral("Stack metadata '%1' is not represented in Draw1.")
                                                    .arg(attribute.name().toString()));
                }
                const QString stackOpacity = attributes.value(QStringLiteral("opacity")).toString();
                double opacity = 1.0;
                if (!stackOpacity.isEmpty() && (!parseOpacity(stackOpacity, &opacity) || opacity != 1.0))
                    return fail(error, QStringLiteral("A stack with non-default opacity is not supported."));
                const QString stackVisibility = attributes.value(QStringLiteral("visibility")).toString();
                if (stackVisibility == QStringLiteral("hidden"))
                    return fail(error, QStringLiteral("A hidden top-level stack is not supported."));
                else if (!stackVisibility.isEmpty() && stackVisibility != QStringLiteral("visible"))
                    return fail(error, QStringLiteral("The top-level stack visibility value is invalid."));
                const QString stackBlend = attributes.value(QStringLiteral("composite-op")).toString();
                if (!stackBlend.isEmpty() && stackBlend != QStringLiteral("svg:src-over"))
                    return fail(error, QStringLiteral("A top-level stack blend mode is not supported."));
                sawStack = true;
                ++depth;
                continue;
            }
            if (depth == 2 && element == QStringLiteral("layer") && sawStack) {
                if (quint32(oraOrder.size()) >= limits.maxLayers)
                    return fail(error, QStringLiteral("The OpenRaster document has too many layers."));
                OraLayerMetadata layer;
                if (!parseLayer(reader.attributes(), members, &layer, &result->warnings, error))
                    return false;
                oraOrder.append(std::move(layer));
                ++depth;
                continue;
            }
            return fail(error, QStringLiteral("Grouped layers or unexpected stack elements are not supported."));
        }
        if (token == QXmlStreamReader::EndElement) {
            if (depth <= 0)
                return fail(error, QStringLiteral("The stack description has an invalid element structure."));
            --depth;
        }
    }
    if (reader.hasError())
        return fail(error, QStringLiteral("Malformed stack.xml: %1").arg(reader.errorString()));
    if (!sawRoot || !sawStack || depth != 0)
        return fail(error, QStringLiteral("stack.xml must contain an image root and one layer stack."));

    result->canvasSize = QSize(width, height);
    result->layers.reserve(oraOrder.size());
    for (auto it = oraOrder.crbegin(); it != oraOrder.crend(); ++it)
        result->layers.append(*it);
    return true;
}

bool OpenRasterAdapter::decodePngLayer(const QByteArray &png, const QSize &maxSize,
                                       quint64 maxWorkingBytes, QImage *result, QString *error,
                                       quint64 maxEncodedBytes)
{
    if (error)
        error->clear();
    if (!result)
        return fail(error, QStringLiteral("No image result was provided."));
    *result = {};
    if (png.isEmpty() || quint64(png.size()) > maxEncodedBytes)
        return fail(error, QStringLiteral("The encoded PNG layer is empty or exceeds its byte limit."));

    static constexpr uchar signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (png.size() < 33 || std::memcmp(png.constData(), signature, sizeof(signature)) != 0
        || readBigEndian32(png.constData() + 8) != 13
        || std::memcmp(png.constData() + 12, "IHDR", 4) != 0) {
        return fail(error, QStringLiteral("A layer image is not a valid PNG with a leading IHDR chunk."));
    }
    const quint32 width = readBigEndian32(png.constData() + 16);
    const quint32 height = readBigEndian32(png.constData() + 20);
    if (maxSize.width() < 1 || maxSize.height() < 1 || width == 0 || height == 0
        || width > quint32(maxSize.width()) || height > quint32(maxSize.height()))
        return fail(error, QStringLiteral("A layer image is empty or larger than the allowed canvas."));

    const auto *header = reinterpret_cast<const uchar *>(png.constData());
    const uchar bitDepth = header[24];
    const uchar colourType = header[25];
    const bool validDepth = (colourType == 0 && (bitDepth == 1 || bitDepth == 2 || bitDepth == 4 || bitDepth == 8 || bitDepth == 16))
        || (colourType == 2 && (bitDepth == 8 || bitDepth == 16))
        || (colourType == 3 && (bitDepth == 1 || bitDepth == 2 || bitDepth == 4 || bitDepth == 8))
        || (colourType == 4 && (bitDepth == 8 || bitDepth == 16))
        || (colourType == 6 && (bitDepth == 8 || bitDepth == 16));
    if (!validDepth || header[26] != 0 || header[27] != 0 || header[28] > 1)
        return fail(error, QStringLiteral("The PNG layer uses unsupported encoding parameters."));

    const quint64 pixels = quint64(width) * quint64(height);
    if (pixels > std::numeric_limits<quint64>::max() / 12 || pixels * 12 > maxWorkingBytes)
        return fail(error, QStringLiteral("A layer image exceeds the available decode memory reservation."));

    QBuffer buffer;
    buffer.setData(png);
    if (!buffer.open(QIODevice::ReadOnly))
        return fail(error, QStringLiteral("The PNG layer image could not be opened."));
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    if (reader.format().toLower() != QByteArrayLiteral("png") || reader.size() != QSize(int(width), int(height)))
        return fail(error, QStringLiteral("The PNG layer header is inconsistent."));
    QImage decoded = reader.read();
    if (decoded.isNull())
        return fail(error, QStringLiteral("The PNG layer image is damaged: %1").arg(reader.errorString()));
    if (decoded.size() != QSize(int(width), int(height)))
        return fail(error, QStringLiteral("The decoded PNG dimensions differ from its header."));
    if (decoded.format() != QImage::Format_ARGB32_Premultiplied)
        decoded = decoded.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (decoded.isNull())
        return fail(error, QStringLiteral("The PNG layer image could not be converted to Draw1's pixel format."));
    *result = std::move(decoded);
    return true;
}

} // namespace draw1
