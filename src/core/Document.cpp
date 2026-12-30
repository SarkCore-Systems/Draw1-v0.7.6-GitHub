// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "Document.h"
#include "MeshTransform.h"
#include "Surfaces.h"

#include <QBuffer>
#include <QDataStream>
#include <QIODevice>
#include <QPainter>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace draw1 {

namespace {
int nextLayerId();
int nextRevision();

quint64 imageAllocationBytes(const QImage &image)
{
    if (image.isNull())
        return 0;
    const qsizetype bytes = image.sizeInBytes();
    return bytes > 0 ? static_cast<quint64>(bytes) : 0;
}

void addSaturated(quint64 &target, quint64 value)
{
    if (value > std::numeric_limits<quint64>::max() - target)
        target = std::numeric_limits<quint64>::max();
    else
        target += value;
}

bool validPixelUndoPayload(const PixelUndoPayload &payload)
{
    if (payload.layerId <= 0 || !payload.rect.isValid() || payload.rect.width() <= 0 || payload.rect.height() <= 0
        || payload.before.isNull() || payload.after.isNull() || payload.before.size() != payload.rect.size()
        || payload.after.size() != payload.rect.size())
        return false;
    if (payload.onMask)
        return payload.before.format() == QImage::Format_Grayscale8 && payload.after.format() == QImage::Format_Grayscale8;
    const auto supported = [](QImage::Format format) {
        return format == QImage::Format_ARGB32_Premultiplied || format == QImage::Format_ARGB32;
    };
    return supported(payload.before.format()) && supported(payload.after.format());
}
}

QByteArray encodePixelUndoPayload(const PixelUndoPayload &payload)
{
    if (!validPixelUndoPayload(payload))
        return {};
    QBuffer buffer;
    if (!buffer.open(QIODevice::WriteOnly))
        return {};
    QDataStream stream(&buffer);
    stream.setVersion(QDataStream::Qt_6_0);
    stream.setByteOrder(QDataStream::BigEndian);
    stream << quint32(0x44503150) << qint32(payload.layerId) << payload.rect << payload.onMask
           << qint32(payload.before.format()) << qint32(payload.after.format())
           << payload.before << payload.after;
    if (stream.status() != QDataStream::Ok || quint64(buffer.data().size()) > quint64(1024) * 1024 * 1024)
        return {};
    return buffer.data();
}

bool decodePixelUndoPayload(const QByteArray &bytes, PixelUndoPayload *payload, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!payload || bytes.isEmpty() || quint64(bytes.size()) > quint64(1024) * 1024 * 1024)
        return fail(QStringLiteral("The undo payload is empty or too large."));
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("The undo payload could not be opened."));
    QDataStream stream(&buffer);
    stream.setVersion(QDataStream::Qt_6_0);
    stream.setByteOrder(QDataStream::BigEndian);
    quint32 magic = 0;
    qint32 layerId = 0;
    qint32 beforeFormat = -1;
    qint32 afterFormat = -1;
    PixelUndoPayload restored;
    stream >> magic >> layerId >> restored.rect >> restored.onMask >> beforeFormat >> afterFormat
           >> restored.before >> restored.after;
    restored.layerId = layerId;
    if (stream.status() != QDataStream::Ok)
        return fail(QStringLiteral("The undo payload stream is incomplete."));
    if (!stream.atEnd())
        return fail(QStringLiteral("The undo payload contains trailing data."));
    if (magic != quint32(0x44503150))
        return fail(QStringLiteral("The undo payload signature is invalid."));
    if (beforeFormat < 0 || beforeFormat >= QImage::NImageFormats || afterFormat < 0 || afterFormat >= QImage::NImageFormats)
        return fail(QStringLiteral("The undo payload image format is unsupported."));
    restored.before = restored.before.convertToFormat(QImage::Format(beforeFormat));
    restored.after = restored.after.convertToFormat(QImage::Format(afterFormat));
    if (!validPixelUndoPayload(restored))
        return fail(QStringLiteral("The undo payload image data is invalid."));
    *payload = std::move(restored);
    return true;
}

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------

QString blendModeName(BlendMode mode)
{
    switch (mode) {
    case BlendMode::Normal: return QStringLiteral("Normal");
    case BlendMode::Multiply: return QStringLiteral("Multiply");
    case BlendMode::Screen: return QStringLiteral("Screen");
    case BlendMode::Overlay: return QStringLiteral("Overlay");
    case BlendMode::Darken: return QStringLiteral("Darken");
    case BlendMode::Lighten: return QStringLiteral("Lighten");
    case BlendMode::ColorDodge: return QStringLiteral("Color Dodge");
    case BlendMode::ColorBurn: return QStringLiteral("Color Burn");
    case BlendMode::HardLight: return QStringLiteral("Hard Light");
    case BlendMode::SoftLight: return QStringLiteral("Soft Light");
    case BlendMode::Add: return QStringLiteral("Add");
    case BlendMode::Difference: return QStringLiteral("Difference");
    case BlendMode::Count: break;
    }
    return QStringLiteral("Normal");
}

QPainter::CompositionMode toComposition(BlendMode mode)
{
    switch (mode) {
    case BlendMode::Normal: return QPainter::CompositionMode_SourceOver;
    case BlendMode::Multiply: return QPainter::CompositionMode_Multiply;
    case BlendMode::Screen: return QPainter::CompositionMode_Screen;
    case BlendMode::Overlay: return QPainter::CompositionMode_Overlay;
    case BlendMode::Darken: return QPainter::CompositionMode_Darken;
    case BlendMode::Lighten: return QPainter::CompositionMode_Lighten;
    case BlendMode::ColorDodge: return QPainter::CompositionMode_ColorDodge;
    case BlendMode::ColorBurn: return QPainter::CompositionMode_ColorBurn;
    case BlendMode::HardLight: return QPainter::CompositionMode_HardLight;
    case BlendMode::SoftLight: return QPainter::CompositionMode_SoftLight;
    case BlendMode::Add: return QPainter::CompositionMode_Plus;
    case BlendMode::Difference: return QPainter::CompositionMode_Difference;
    case BlendMode::Count: break;
    }
    return QPainter::CompositionMode_SourceOver;
}

namespace {

inline double paperAt(const float *tex, double x, double y)
{
    const double fx = std::floor(x), fy = std::floor(y);
    const int x0 = int(fx) & kTextureMask, y0 = int(fy) & kTextureMask;
    const int x1 = (x0 + 1) & kTextureMask, y1 = (y0 + 1) & kTextureMask;
    const double tx = x - fx, ty = y - fy;
    const double top = tex[y0 * kTextureSize + x0] + (tex[y0 * kTextureSize + x1] - tex[y0 * kTextureSize + x0]) * tx;
    const double bottom = tex[y1 * kTextureSize + x0] + (tex[y1 * kTextureSize + x1] - tex[y1 * kTextureSize + x0]) * tx;
    return top + (bottom - top) * ty;
}

inline double smoothStep(double e0, double e1, double v)
{
    const double t = std::clamp((v - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

inline double dabCoverage(double d, double radius, double inner, double soft)
{
    if (soft < 1.0) // hard brush: one-pixel antialiased rim
        return std::clamp(radius + 0.5 - d, 0.0, 1.0);
    if (d <= inner)
        return 1.0;
    const double t = std::clamp((radius - d) / soft, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

void fillChecker(QPainter &p, const QRect &r)
{
    const int cell = 16;
    p.fillRect(r, QColor(0xff, 0xff, 0xff));
    const QColor dark(0xd4, 0xd4, 0xd4);
    const int x0 = (r.left() / cell) * cell;
    const int y0 = (r.top() / cell) * cell;
    for (int y = y0; y <= r.bottom(); y += cell) {
        for (int x = x0; x <= r.right(); x += cell) {
            if (((x / cell) + (y / cell)) & 1)
                p.fillRect(QRect(x, y, cell, cell) & r, dark);
        }
    }
}

} // namespace

// ---------------------------------------------------------------------------
// undo commands
// ---------------------------------------------------------------------------

// Copies `src` into `dst` at `at`, row by row (same pixel format; works for masks too).
static void blit(QImage &dst, const QPoint &at, const QImage &src)
{
    const QRect r = QRect(at, src.size()) & dst.rect();
    if (r.isEmpty() || dst.format() != src.format())
        return;
    const int bpp = dst.depth() / 8;
    for (int y = r.top(); y <= r.bottom(); ++y)
        std::memcpy(dst.scanLine(y) + r.left() * bpp, src.constScanLine(y - at.y()) + (r.left() - at.x()) * bpp,
                    size_t(r.width()) * bpp);
}

// Multiplies premultiplied pixels by a Grayscale8 mask of the same size (255 = keep).
static void multiplyByMask(QImage &img, const QImage &mask)
{
    for (int y = 0; y < img.height() && y < mask.height(); ++y) {
        QRgb *d = reinterpret_cast<QRgb *>(img.scanLine(y));
        const uchar *m = mask.constScanLine(y);
        for (int x = 0; x < img.width() && x < mask.width(); ++x) {
            const uint k = m[x];
            if (k == 255)
                continue;
            const QRgb px = d[x];
            d[x] = qRgba(int(qRed(px) * k + 127) / 255, int(qGreen(px) * k + 127) / 255, int(qBlue(px) * k + 127) / 255,
                         int(qAlpha(px) * k + 127) / 255);
        }
    }
}

class PixelsCommand : public UndoCommand
{
public:
    PixelsCommand(int layerId, const QRect &rect, const QImage &before, const QImage &after, bool onMask = false)
        : m_layerId(layerId), m_rect(rect), m_before(before), m_after(after), m_onMask(onMask)
    {
    }
    void undo(Document &doc) override { apply(doc, m_before); }
    void redo(Document &doc) override { apply(doc, m_after); }
    qint64 bytes() const override
    {
        return m_diskBacked ? 256 : qint64(m_before.sizeInBytes()) + qint64(m_after.sizeInBytes()) + 256;
    }
    bool spillPayload(PixelUndoPayload *out) const override
    {
        if (!out || m_diskBacked || m_before.isNull() || m_after.isNull())
            return false;
        out->layerId = m_layerId;
        out->rect = m_rect;
        out->before = m_before;
        out->after = m_after;
        out->onMask = m_onMask;
        return true;
    }
    bool setSpilled(const ScratchBlobRef &ref) override
    {
        if (m_diskBacked || m_before.isNull() || m_after.isNull())
            return false;
        m_spilledRef = ref;
        m_before = QImage();
        m_after = QImage();
        m_diskBacked = true;
        return true;
    }
    const ScratchBlobRef *spilledRef() const override { return m_diskBacked ? &m_spilledRef : nullptr; }
    bool restorePayload(const PixelUndoPayload &payload) override
    {
        if (!m_diskBacked || payload.layerId != m_layerId || payload.rect != m_rect || payload.onMask != m_onMask
            || !validPixelUndoPayload(payload))
            return false;
        m_before = payload.before;
        m_after = payload.after;
        m_spilledRef = {};
        m_diskBacked = false;
        return true;
    }

private:
    void apply(Document &doc, const QImage &pixels)
    {
        const int index = doc.indexOfId(m_layerId);
        if (index < 0)
            return;
        Layer &l = doc.m_layers[size_t(index)];
        QImage &target = m_onMask ? l.mask : l.image;
        if (target.isNull())
            return;
        blit(target, m_rect.topLeft(), pixels);
        doc.touch(index);
        doc.recomposite(m_rect);
        emit doc.layersChanged();
    }
    int m_layerId;
    QRect m_rect;
    QImage m_before;
    QImage m_after;
    bool m_onMask;
    ScratchBlobRef m_spilledRef;
    bool m_diskBacked = false;
};

// Snapshot of the whole layer list. QImage is implicitly shared, so layers
// that did not change cost nothing extra.
class LayerListCommand : public UndoCommand
{
public:
    LayerListCommand(std::vector<Layer> before, int activeBefore, std::vector<Layer> after, int activeAfter,
                     qint64 cost)
        : m_before(std::move(before)), m_after(std::move(after)), m_activeBefore(activeBefore),
          m_activeAfter(activeAfter), m_cost(cost)
    {
    }
    void undo(Document &doc) override { apply(doc, m_before, m_activeBefore); }
    void redo(Document &doc) override { apply(doc, m_after, m_activeAfter); }
    qint64 bytes() const override { return m_cost + 256; }

private:
    void apply(Document &doc, const std::vector<Layer> &layers, int active)
    {
        doc.m_layers = layers;
        doc.m_active = active;
        doc.structureChanged();
    }
    std::vector<Layer> m_before;
    std::vector<Layer> m_after;
    int m_activeBefore;
    int m_activeAfter;
    qint64 m_cost;
};

class SelectionCommand final : public UndoCommand
{
public:
    explicit SelectionCommand(const SelectionResult &result)
        : m_before(result.beforeMask), m_after(result.afterMask), m_beforeActive(result.beforeActive),
          m_afterActive(result.afterActive)
    {
    }

    void undo(Document &doc) override { doc.restoreSelectionState(m_before, m_beforeActive); }
    void redo(Document &doc) override { doc.restoreSelectionState(m_after, m_afterActive); }
    qint64 bytes() const override
    {
        const quint64 bytes = static_cast<quint64>(std::max<qsizetype>(0, m_before.sizeInBytes()))
            + static_cast<quint64>(std::max<qsizetype>(0, m_after.sizeInBytes())) + 256;
        return bytes > static_cast<quint64>(std::numeric_limits<qint64>::max())
            ? std::numeric_limits<qint64>::max() : static_cast<qint64>(bytes);
    }
    bool affectsSavedDocument() const override { return false; }

private:
    QImage m_before;
    QImage m_after;
    bool m_beforeActive = false;
    bool m_afterActive = false;
};

struct DocumentState
{
    QSize size;
    QColor background = Qt::white;
    bool backgroundVisible = true;
    std::vector<Layer> layers;
    int active = -1;
    int layerCounter = 0;
    QImage composite;
    SelectionModel selection;
    std::vector<quint16> maskScratch;
    bool editingMask = false;
};

class DocumentStateCommand final : public UndoCommand
{
public:
    DocumentStateCommand(DocumentState other, qint64 cost) : m_other(std::move(other)), m_cost(cost) {}

    void undo(Document &doc) override { swapState(doc); }
    void redo(Document &doc) override { swapState(doc); }
    qint64 bytes() const override { return m_cost; }

    void swapState(Document &doc)
    {
        const bool wasTransitioning = doc.m_snapshotTransition;
        doc.m_snapshotTransition = true;
        doc.settle();
        std::swap(doc.m_size, m_other.size);
        std::swap(doc.m_background, m_other.background);
        std::swap(doc.m_backgroundVisible, m_other.backgroundVisible);
        doc.m_layers.swap(m_other.layers);
        std::swap(doc.m_active, m_other.active);
        std::swap(doc.m_layerCounter, m_other.layerCounter);
        std::swap(doc.m_composite, m_other.composite);
        std::swap(doc.m_selection, m_other.selection);
        doc.m_mask.swap(m_other.maskScratch);
        std::swap(doc.m_editMask, m_other.editingMask);

        doc.m_strokeActive = false;
        doc.m_strokeOnMask = false;
        doc.m_before = QImage();
        doc.m_beforeMask = QImage();
        doc.m_cloneSource = QImage();
        doc.m_strokeBounds = {};
        doc.m_pending.clear();
        doc.m_settleAsked = false;
        doc.m_moving = false;
        doc.m_movePending = false;
        doc.m_moveStarted = false;
        doc.m_placing = false;
        doc.m_meshTransforming = false;
        doc.m_meshPoints.clear();
        doc.m_placePending = false;
        doc.m_placeSource = QImage();
        doc.m_placeLevels.clear();
        doc.m_placeBeforeLayers.clear();
        for (Document::Carry &carry : doc.m_carry)
            carry = {};
        if (doc.m_compositeCount < std::numeric_limits<int>::max())
            ++doc.m_compositeCount;

        emit doc.dirty(doc.rect());
        emit doc.sizeChanged();
        emit doc.layersChanged();
        emit doc.activeChanged();
        emit doc.backgroundChanged();
        emit doc.selectionChanged();
        emit doc.placementChanged();
        emit doc.editMaskChanged();
        doc.m_snapshotTransition = wasTransitioning;
    }

private:
    DocumentState m_other;
    qint64 m_cost = 0;
};

// ---------------------------------------------------------------------------
// Document
// ---------------------------------------------------------------------------

Document::Document(QObject *parent) : QObject(parent)
{
    reset(QSize(1920, 1080), Qt::white);
}

Document::Document(const QSize &size, const QColor &background, QObject *parent) : QObject(parent)
{
    reset(size, background);
}

Document::~Document() = default;

MemoryFootprint Document::memoryFootprint() const
{
    MemoryFootprint footprint;
    for (const Layer &layer : m_layers) {
        addSaturated(footprint.layerBytes, imageAllocationBytes(layer.image));
        addSaturated(footprint.maskBytes, imageAllocationBytes(layer.mask));
    }
    addSaturated(footprint.compositeBytes, imageAllocationBytes(m_composite));
    addSaturated(footprint.selectionBytes, imageAllocationBytes(m_selection.maskSnapshot()));
    if (m_mask.size() <= std::numeric_limits<quint64>::max() / sizeof(quint16))
        addSaturated(footprint.maskBytes, static_cast<quint64>(m_mask.size()) * sizeof(quint16));
    else
        footprint.maskBytes = std::numeric_limits<quint64>::max();
    addSaturated(footprint.undoBytes, imageAllocationBytes(m_before));
    addSaturated(footprint.maskBytes, imageAllocationBytes(m_beforeMask));
    for (const auto &command : m_undo) {
        if (command && command->bytes() > 0)
            addSaturated(footprint.undoBytes, static_cast<quint64>(command->bytes()));
    }
    addSaturated(footprint.placementBytes, imageAllocationBytes(m_placeSource));
    addSaturated(footprint.stagingBytes, imageAllocationBytes(m_cloneSource));
    for (const QImage &level : m_placeLevels)
        addSaturated(footprint.placementBytes, imageAllocationBytes(level));
    for (const Layer &layer : m_placeBeforeLayers) {
        addSaturated(footprint.placementBytes, imageAllocationBytes(layer.image));
        addSaturated(footprint.placementBytes, imageAllocationBytes(layer.mask));
    }
    return footprint;
}

bool Document::snapshot(DocumentSnapshot *out, QString *error) const
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!out)
        return fail(QStringLiteral("A snapshot output destination is required."));
    if (QThread::currentThread() != thread())
        return fail(QStringLiteral("Document snapshots must be taken on the document thread."));
    if (busy() || m_selection.mode() != SelectionMode::None)
        return fail(QStringLiteral("Finish the current edit before taking a document snapshot."));

    try {
        settle();
        DocumentSnapshot result;
        result.size = m_size;
        result.background = m_background;
        result.backgroundVisible = m_backgroundVisible;
        result.activeLayer = m_active;
        result.layers.reserve(m_layers.size());
        for (const Layer &layer : m_layers) {
            LayerSnapshot saved;
            saved.id = layer.id;
            saved.name = layer.name;
            saved.image = layer.image;
            saved.mask = layer.mask;
            saved.opacity = layer.opacity;
            saved.visible = layer.visible;
            saved.lockAlpha = layer.lockAlpha;
            saved.blend = layer.blend;
            saved.clipped = layer.clipped;
            result.layers.push_back(std::move(saved));
        }
        *out = std::move(result);
        if (error)
            error->clear();
        return true;
    } catch (const std::bad_alloc &) {
        return fail(QStringLiteral("There is not enough memory to take a document snapshot."));
    }
}

bool Document::replaceWithSnapshot(const DocumentSnapshot &snapshot, QString *error, quint64 maxUndoBytes)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (QThread::currentThread() != thread())
        return fail(QStringLiteral("Document replacement must run on the document thread."));
    if (busy() || m_selection.mode() != SelectionMode::None)
        return fail(QStringLiteral("Finish the current edit before replacing the document."));
    if (snapshot.size.width() < 1 || snapshot.size.height() < 1
        || snapshot.size.width() > kMaxDimension || snapshot.size.height() > kMaxDimension)
        return fail(QStringLiteral("The imported canvas dimensions are outside the supported range."));
    if (snapshot.layers.empty() || snapshot.layers.size() > 64)
        return fail(QStringLiteral("A document must contain between 1 and 64 layers."));
    if (snapshot.activeLayer < 0 || snapshot.activeLayer >= int(snapshot.layers.size()))
        return fail(QStringLiteral("The imported active layer index is invalid."));
    if (!snapshot.background.isValid())
        return fail(QStringLiteral("The imported background colour is invalid."));
    constexpr quint64 maxUndo = 512ULL * 1024 * 1024;
    const quint64 allowedUndo = std::min(maxUndoBytes, maxUndo);
    if (allowedUndo == 0)
        return fail(QStringLiteral("The undo memory allowance is zero."));

    for (size_t i = 0; i < snapshot.layers.size(); ++i) {
        const LayerSnapshot &layer = snapshot.layers[i];
        if (layer.name.isEmpty() || layer.name.size() > 256)
            return fail(QStringLiteral("An imported layer has an invalid name."));
        if (layer.image.size() != snapshot.size || layer.image.format() != QImage::Format_ARGB32_Premultiplied)
            return fail(QStringLiteral("An imported layer image does not match the canvas size and pixel format."));
        if (!layer.mask.isNull()
            && (layer.mask.size() != snapshot.size || layer.mask.format() != QImage::Format_Grayscale8))
            return fail(QStringLiteral("An imported layer mask does not match the canvas size and pixel format."));
        if (!std::isfinite(layer.opacity) || layer.opacity < 0.0 || layer.opacity > 1.0)
            return fail(QStringLiteral("An imported layer opacity is outside the supported range."));
        if (layer.blend < BlendMode::Normal || layer.blend >= BlendMode::Count)
            return fail(QStringLiteral("An imported layer uses an unsupported blend mode."));
        if (i == 0 && layer.clipped)
            return fail(QStringLiteral("The bottom imported layer cannot be clipped."));
    }

    auto addBytes = [](quint64 &total, quint64 value) {
        if (value > std::numeric_limits<quint64>::max() - total)
            return false;
        total += value;
        return true;
    };
    auto imageBytes = [](const QImage &image) -> quint64 {
        return image.isNull() ? 0 : static_cast<quint64>(image.sizeInBytes());
    };

    try {
        settle();
        DocumentState replacement;
        replacement.size = snapshot.size;
        replacement.background = snapshot.background.toRgb();
        replacement.backgroundVisible = snapshot.backgroundVisible;
        replacement.active = snapshot.activeLayer;
        replacement.layerCounter = int(snapshot.layers.size());
        replacement.selection = SelectionModel(snapshot.size);
        replacement.editingMask = false;
        replacement.maskScratch.assign(size_t(snapshot.size.width()) * size_t(snapshot.size.height()), 0);
        replacement.layers.reserve(snapshot.layers.size());
        for (const LayerSnapshot &saved : snapshot.layers) {
            Layer layer;
            layer.id = nextLayerId();
            layer.name = saved.name;
            layer.image = saved.image;
            layer.mask = saved.mask;
            layer.opacity = saved.opacity;
            layer.visible = saved.visible;
            layer.lockAlpha = saved.lockAlpha;
            layer.blend = saved.blend;
            layer.revision = nextRevision();
            layer.clipped = saved.clipped;
            replacement.layers.push_back(std::move(layer));
        }

        Document staging(QSize(16, 16), Qt::white);
        staging.m_size = replacement.size;
        staging.m_background = replacement.background;
        staging.m_backgroundVisible = replacement.backgroundVisible;
        staging.m_layers = replacement.layers;
        staging.m_active = replacement.active;
        staging.m_layerCounter = replacement.layerCounter;
        staging.m_selection = replacement.selection;
        staging.m_editMask = false;
        staging.m_composite = QImage(replacement.size, QImage::Format_ARGB32_Premultiplied);
        if (staging.m_composite.isNull())
            return fail(QStringLiteral("There is not enough memory to prepare the imported canvas."));
        staging.compositeNow(staging.rect());
        replacement.composite = staging.m_composite;

        DocumentState previous;
        previous.size = m_size;
        previous.background = m_background;
        previous.backgroundVisible = m_backgroundVisible;
        previous.layers = m_layers;
        previous.active = m_active;
        previous.layerCounter = m_layerCounter;
        previous.composite = m_composite;
        previous.selection = m_selection;
        previous.maskScratch = m_mask;
        previous.editingMask = m_editMask;

        quint64 undoCost = sizeof(DocumentStateCommand) + 1024;
        auto countState = [&](const DocumentState &state) {
            if (!addBytes(undoCost, imageBytes(state.composite)))
                return false;
            if (state.maskScratch.size() > std::numeric_limits<quint64>::max() / sizeof(quint16)
                || !addBytes(undoCost, static_cast<quint64>(state.maskScratch.size()) * sizeof(quint16)))
                return false;
            const QImage selectionMask = state.selection.maskSnapshot();
            if (!addBytes(undoCost, imageBytes(selectionMask)))
                return false;
            for (const Layer &layer : state.layers) {
                if (!addBytes(undoCost, imageBytes(layer.image)) || !addBytes(undoCost, imageBytes(layer.mask))
                    || !addBytes(undoCost, static_cast<quint64>(layer.name.size()) * sizeof(QChar) + 256))
                    return false;
            }
            return true;
        };
        if (!countState(previous) || !countState(replacement) || undoCost > allowedUndo
            || undoCost > static_cast<quint64>(std::numeric_limits<qint64>::max()))
            return fail(QStringLiteral("The replacement and undo state exceed the memory allowance."));

        auto command = std::make_unique<DocumentStateCommand>(std::move(replacement), qint64(undoCost));
        m_undo.reserve(size_t(m_undoPos) + 1);
        m_undo.resize(size_t(m_undoPos));
        m_undo.push_back(std::move(command));
        m_undoPos = int(m_undo.size());

        static_cast<DocumentStateCommand &>(*m_undo.back()).swapState(*this);
        setModified(true);
        while (m_undo.size() > 1 && (m_undo.size() > 200 || [&]() {
            quint64 total = 0;
            for (const auto &entry : m_undo) {
                if (entry->bytes() > 0 && !addBytes(total, static_cast<quint64>(entry->bytes())))
                    return true;
            }
            return total > maxUndo;
        }())) {
            m_undo.erase(m_undo.begin());
            --m_undoPos;
        }
        emit undoChanged();
        if (error)
            error->clear();
        return true;
    } catch (const std::bad_alloc &) {
        m_snapshotTransition = false;
        return fail(QStringLiteral("There is not enough memory to replace the document safely."));
    }
}

SelectionResult Document::finishSelection()
{
    return commitSelection(m_selection.finish());
}

SelectionResult Document::selectAllSelection()
{
    return commitSelection(m_selection.selectAll());
}

SelectionResult Document::invertSelection()
{
    return commitSelection(m_selection.invert());
}

SelectionResult Document::clearSelection()
{
    return commitSelection(m_selection.clear());
}

SelectionResult Document::deselectSelection()
{
    return commitSelection(m_selection.deselect());
}

bool Document::restoreSelectionState(const QImage &mask, bool active)
{
    if (!m_selection.restoreState(mask, active))
        return false;
    emit selectionChanged();
    return true;
}

bool Document::applySelectionMask(const QImage &mask)
{
    if (QThread::currentThread() != thread() || busy() || m_selection.mode() != SelectionMode::None
        || mask.isNull() || mask.size() != m_size || mask.format() != QImage::Format_Grayscale8)
        return false;
    try {
        SelectionResult result;
        result.accepted = true;
        result.beforeActive = m_selection.active();
        result.beforeMask = m_selection.maskSnapshot();
        result.afterActive = true;
        result.afterMask = mask;
        auto command = std::make_unique<SelectionCommand>(result);
        m_undo.reserve(std::max(m_undo.size(), size_t(m_undoPos) + 1));
        if (!m_selection.restoreState(mask, true)) return false;
        push(std::move(command));
        emit selectionChanged();
        return true;
    } catch (const std::bad_alloc &) { return false; }
}
SelectionResult Document::commitSelection(SelectionResult result)
{
    if (!result.accepted)
        return result;
    push(std::make_unique<SelectionCommand>(result));
    emit selectionChanged();
    return result;
}

void Document::reset(const QSize &requested, const QColor &background, bool withFirstLayer)
{
    const QSize size(std::clamp(requested.width(), 16, kMaxDimension),
                     std::clamp(requested.height(), 16, kMaxDimension));
    m_strokeActive = false;
    m_strokeOnMask = false;
    m_beforeMask = QImage();
    if (m_editMask) {
        m_editMask = false;
        emit editMaskChanged();
    }
    m_moving = false;
    m_movePending = false;
    m_moveStarted = false;
    m_placing = false;
    m_meshTransforming = false;
    m_meshPoints.clear();
    m_placePending = false;
    m_placeSource = QImage();
    m_placeLevels.clear();
    m_placeBeforeLayers.clear();
    m_pending.clear(); // the whole new picture is drawn below anyway
    m_size = size;
    m_selection.resize(size);
    m_background = background.isValid() ? background.toRgb() : QColor(Qt::white);
    m_background.setAlpha(255);
    m_backgroundVisible = true;
    m_layers.clear();
    m_layerCounter = 0;
    m_active = -1;
    m_mask.assign(size_t(size.width()) * size_t(size.height()), 0);
    m_strokeBounds = QRect();
    m_before = QImage();
    m_composite = QImage(size, QImage::Format_ARGB32_Premultiplied);
    constexpr int defaultDotsPerMetre = 11811; // 300 DPI, the default Draw1 print pitch
    m_composite.setDotsPerMeterX(defaultDotsPerMetre);
    m_composite.setDotsPerMeterY(defaultDotsPerMetre);
    m_undo.clear();
    m_undoPos = 0;
    if (withFirstLayer) {
        m_layers.push_back(makeLayer(QString()));
        m_active = 0;
    }
    recomposite(rect());
    m_modified = false;
    emit sizeChanged();
    emit selectionChanged();
    emit layersChanged();
    emit activeChanged();
    emit undoChanged();
    emit modifiedChanged();
    emit backgroundChanged();
    emit placementChanged();
}

namespace {
// Layer ids and revisions are used as cache keys for thumbnails, so they must
// never repeat within one run of the app - not even across documents.
// (atomic: the gallery reads pictures on another thread)
int nextLayerId()
{
    static std::atomic<int> id{ 0 };
    return ++id;
}
int nextRevision()
{
    static std::atomic<int> revision{ 0 };
    return ++revision;
}
} // namespace

Layer Document::makeLayer(const QString &name)
{
    Layer l;
    l.id = nextLayerId();
    l.revision = nextRevision();
    ++m_layerCounter;
    l.name = name.isEmpty() ? QStringLiteral("Layer %1").arg(m_layerCounter) : name;
    l.image = QImage(m_size, QImage::Format_ARGB32_Premultiplied);
    l.image.fill(Qt::transparent);
    return l;
}

void Document::touch(int index)
{
    if (index >= 0 && index < layerCount())
        m_layers[size_t(index)].revision = nextRevision();
}

void Document::structureChanged()
{
    if (m_editMask && (m_active < 0 || m_active >= layerCount() || m_layers[size_t(m_active)].mask.isNull())) {
        m_editMask = false;
        emit editMaskChanged();
    }
    recomposite(rect());
    emit layersChanged();
    emit activeChanged();
}

void Document::setModified(bool m)
{
    if (m_modified == m)
        return;
    m_modified = m;
    emit modifiedChanged();
}

void Document::setActiveIndex(int index)
{
    if (index < 0 || index >= layerCount() || index == m_active || busy())
        return;
    m_active = index;
    if (m_editMask && m_layers[size_t(index)].mask.isNull()) {
        m_editMask = false;
        emit editMaskChanged();
    }
    emit activeChanged();
}

int Document::indexOfId(int id) const
{
    for (int i = 0; i < layerCount(); ++i) {
        if (m_layers[size_t(i)].id == id)
            return i;
    }
    return -1;
}

// --- undo stack --------------------------------------------------------------

void Document::push(std::unique_ptr<UndoCommand> cmd)
{
    if (!cmd)
        return;
    quint64 commandId = m_nextUndoCommandId++;
    if (commandId == 0)
        commandId = m_nextUndoCommandId++;
    cmd->setCommandId(commandId);
    const bool changesSavedArtwork = cmd->affectsSavedDocument();
    m_undo.resize(size_t(m_undoPos)); // drop redo branch
    m_undo.push_back(std::move(cmd));
    m_undoPos = int(m_undo.size());

    const qint64 budget = qint64(512) * 1024 * 1024;
    const size_t maxSteps = 200;
    qint64 total = 0;
    for (const auto &c : m_undo)
        total += c->bytes();
    while (m_undo.size() > 1 && (total > budget || m_undo.size() > maxSteps)) {
        total -= m_undo.front()->bytes();
        m_undo.erase(m_undo.begin());
        --m_undoPos;
    }
    if (changesSavedArtwork)
        setModified(true);
    emit undoChanged();
}

void Document::undo()
{
    if (!canUndo() || busy())
        return;
    UndoCommand &command = *m_undo[size_t(m_undoPos - 1)];
    if (const ScratchBlobRef *ref = command.spilledRef()) {
        emit undoPayloadLoadRequested(command.commandId(), *ref, false);
        return;
    }
    --m_undoPos;
    const bool changesSavedArtwork = command.affectsSavedDocument();
    const bool wasModified = m_modified;
    command.undo(*this);
    setModified(changesSavedArtwork ? true : wasModified);
    emit undoChanged();
}

void Document::redo()
{
    if (!canRedo() || busy())
        return;
    UndoCommand &command = *m_undo[size_t(m_undoPos)];
    if (const ScratchBlobRef *ref = command.spilledRef()) {
        emit undoPayloadLoadRequested(command.commandId(), *ref, true);
        return;
    }
    const bool changesSavedArtwork = command.affectsSavedDocument();
    const bool wasModified = m_modified;
    command.redo(*this);
    ++m_undoPos;
    setModified(changesSavedArtwork ? true : wasModified);
    emit undoChanged();
}

void Document::clearUndo()
{
    m_undo.clear();
    m_undoPos = 0;
    emit undoChanged();
}

quint64 Document::residentUndoBytes() const
{
    quint64 total = 0;
    for (const auto &command : m_undo) {
        if (command && command->bytes() > 0)
            addSaturated(total, static_cast<quint64>(command->bytes()));
    }
    return total;
}

bool Document::nextUndoSpillCandidate(UndoSpillCandidate *candidate) const
{
    if (!candidate || busy())
        return false;
    for (const auto &command : m_undo) {
        if (!command)
            continue;
        PixelUndoPayload payload;
        if (!command->spillPayload(&payload))
            continue;
        candidate->commandId = command->commandId();
        candidate->residentBytes = static_cast<quint64>(std::max<qint64>(0, command->bytes()));
        candidate->payload = std::move(payload);
        return true;
    }
    return false;
}

bool Document::commitUndoSpill(quint64 commandId, const ScratchBlobRef &ref)
{
    for (const auto &command : m_undo) {
        if (command && command->commandId() == commandId) {
            if (!command->setSpilled(ref))
                return false;
            emit undoChanged();
            return true;
        }
    }
    return false;
}

bool Document::undoPayloadForHistory(bool redoDirection, quint64 *commandId, ScratchBlobRef *ref) const
{
    if (!commandId || !ref || busy())
        return false;
    const int index = redoDirection ? m_undoPos : m_undoPos - 1;
    if (index < 0 || index >= int(m_undo.size()))
        return false;
    const auto &command = m_undo[size_t(index)];
    const ScratchBlobRef *spilled = command ? command->spilledRef() : nullptr;
    if (!spilled)
        return false;
    *commandId = command->commandId();
    *ref = *spilled;
    return true;
}

bool Document::restoreUndoPayload(quint64 commandId, const PixelUndoPayload &payload)
{
    for (const auto &command : m_undo) {
        if (command && command->commandId() == commandId) {
            if (!command->restorePayload(payload))
                return false;
            emit undoChanged();
            return true;
        }
    }
    return false;
}

void Document::setHistoryLoadPending(bool pending)
{
    if (m_historyLoadPending == pending)
        return;
    m_historyLoadPending = pending;
    emit undoChanged();
}

// --- layer operations ----------------------------------------------------------

bool Document::addLayer()
{
    if (busy() || layerCount() >= kMaxLayers)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    const int at = std::clamp(m_active + 1, 0, layerCount());
    m_layers.insert(m_layers.begin() + at, makeLayer(QString()));
    m_active = at;
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 4));
    structureChanged();
    return true;
}

bool Document::removeLayer(int index)
{
    if (busy() || index < 0 || index >= layerCount() || layerCount() <= 1)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    m_layers.erase(m_layers.begin() + index);
    if (m_active >= index)
        m_active = std::max(0, m_active - 1);
    m_active = std::clamp(m_active, 0, layerCount() - 1);
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 4));
    structureChanged();
    return true;
}

bool Document::duplicateLayer(int index)
{
    if (busy() || index < 0 || index >= layerCount() || layerCount() >= kMaxLayers)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    Layer copy = m_layers[size_t(index)];
    copy.id = nextLayerId();
    copy.revision = nextRevision();
    copy.name = copy.name + QStringLiteral(" copy");
    m_layers.insert(m_layers.begin() + index + 1, copy);
    m_active = index + 1;
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 4));
    structureChanged();
    return true;
}

bool Document::mergeDown(int index)
{
    if (busy() || index <= 0 || index >= layerCount() || m_layers[size_t(index - 1)].vector)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    // what each layer looks like now, masks and clipping included
    const QImage up = layerRegion(index, rect());
    const Layer &upper = m_layers[size_t(index)];
    const double upOpacity = upper.opacity;
    const BlendMode upBlend = upper.blend;
    const bool upClipped = upper.clipped;
    Layer &lower = m_layers[size_t(index - 1)];
    QImage low;
    if (lower.clipped && !upClipped) {
        low = layerRegion(index - 1, rect()); // the result is not clipped: bake the clipping in
    } else {
        low = lower.image.copy();
        if (!lower.mask.isNull())
            multiplyByMask(low, lower.mask);
    }
    {
        QPainter p(&low);
        p.setOpacity(upOpacity);
        p.setCompositionMode(toComposition(upBlend));
        p.drawImage(0, 0, up);
    }
    lower.image = low;
    lower.mask = QImage();
    lower.clipped = lower.clipped && upClipped;
    lower.revision = nextRevision();
    m_layers.erase(m_layers.begin() + index);
    m_active = index - 1;
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 8));
    structureChanged();
    return true;
}

bool Document::moveLayer(int from, int to)
{
    if (busy() || from < 0 || from >= layerCount() || to < 0 || to >= layerCount()
        || from == to)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    const int activeId = m_active >= 0 ? m_layers[size_t(m_active)].id : -1;
    Layer moving = m_layers[size_t(from)];
    m_layers.erase(m_layers.begin() + from);
    m_layers.insert(m_layers.begin() + to, moving);
    m_active = indexOfId(activeId);
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active, 0));
    structureChanged();
    return true;
}

void Document::clearLayer(int index)
{
    if (busy() || index < 0 || index >= layerCount())
        return;
    Layer &l = m_layers[size_t(index)];
    if (l.vector) {
        if (l.paths.isEmpty()) return;
        auto before = m_layers;
        l.paths.clear();
        touch(index);
        push(std::make_unique<LayerListCommand>(std::move(before), m_active, m_layers, m_active, 1024));
        recomposite(rect());
        emit layersChanged();
        return;
    }
    const QImage before = l.image;
    l.image = QImage(m_size, QImage::Format_ARGB32_Premultiplied);
    l.image.fill(Qt::transparent);
    touch(index);
    push(std::make_unique<PixelsCommand>(l.id, rect(), before, l.image));
    recomposite(rect());
    emit layersChanged();
}

void Document::setLayerVisible(int index, bool visible)
{
    if (index < 0 || index >= layerCount() || m_layers[size_t(index)].visible == visible)
        return;
    m_layers[size_t(index)].visible = visible;
    setModified(true);
    recomposite(rect());
    emit layersChanged();
}

void Document::setAllLayersVisible(bool visible)
{
    bool changed = false;
    for (Layer &layer : m_layers) {
        if (layer.visible != visible) {
            layer.visible = visible;
            changed = true;
        }
    }
    if (!changed)
        return;
    setModified(true);
    recomposite(rect());
    emit layersChanged();
}

void Document::setLayerOpacity(int index, double opacity)
{
    if (index < 0 || index >= layerCount())
        return;
    opacity = std::clamp(opacity, 0.0, 1.0);
    if (qFuzzyCompare(m_layers[size_t(index)].opacity + 1.0, opacity + 1.0))
        return;
    m_layers[size_t(index)].opacity = opacity;
    setModified(true);
    recomposite(rect());
    emit layersChanged();
}

void Document::setLayerBlend(int index, BlendMode mode)
{
    if (index < 0 || index >= layerCount() || int(mode) < 0 || int(mode) >= int(BlendMode::Count)
        || m_layers[size_t(index)].blend == mode)
        return;
    m_layers[size_t(index)].blend = mode;
    setModified(true);
    recomposite(rect());
    emit layersChanged();
}

void Document::setLayerLockAlpha(int index, bool lock)
{
    if (index < 0 || index >= layerCount() || m_layers[size_t(index)].lockAlpha == lock)
        return;
    m_layers[size_t(index)].lockAlpha = lock;
    setModified(true);
    emit layersChanged();
}

void Document::setLayerName(int index, const QString &name)
{
    const QString trimmed = name.trimmed().left(64);
    if (index < 0 || index >= layerCount() || trimmed.isEmpty() || m_layers[size_t(index)].name == trimmed)
        return;
    m_layers[size_t(index)].name = trimmed;
    setModified(true);
    emit layersChanged();
}

// --- clipping and layer masks -------------------------------------------------------

void Document::pushLayerList(std::vector<Layer> before, int activeBefore)
{
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height()));
    structureChanged();
}

int Document::clipBase(int index) const
{
    if (index < 0 || index >= layerCount() || !m_layers[size_t(index)].clipped)
        return -1;
    int j = index - 1;
    while (j >= 0 && m_layers[size_t(j)].clipped)
        --j;
    return j;
}

bool Document::setLayerClipped(int index, bool clipped)
{
    if (busy() || index < 0 || index >= layerCount() || m_layers[size_t(index)].vector || m_layers[size_t(index)].clipped == clipped)
        return false;
    auto before = m_layers;
    m_layers[size_t(index)].clipped = clipped;
    touch(index);
    pushLayerList(std::move(before), m_active);
    return true;
}

bool Document::addLayerMask(int index)
{
    if (busy() || index < 0 || index >= layerCount() || m_layers[size_t(index)].vector || !m_layers[size_t(index)].mask.isNull())
        return false;
    auto before = m_layers;
    QImage mask(m_size, QImage::Format_Grayscale8);
    mask.fill(255);
    m_layers[size_t(index)].mask = mask;
    touch(index);
    pushLayerList(std::move(before), m_active);
    if (index == m_active)
        setEditingMask(true);
    return true;
}

bool Document::removeLayerMask(int index, bool apply)
{
    if (busy() || index < 0 || index >= layerCount() || m_layers[size_t(index)].mask.isNull())
        return false;
    auto before = m_layers;
    Layer &l = m_layers[size_t(index)];
    if (apply) {
        QImage baked = l.image.copy();
        multiplyByMask(baked, l.mask);
        l.image = baked;
    }
    l.mask = QImage();
    touch(index);
    pushLayerList(std::move(before), m_active);
    return true;
}

bool Document::invertLayerMask(int index)
{
    if (busy() || index < 0 || index >= layerCount() || m_layers[size_t(index)].mask.isNull())
        return false;
    auto before = m_layers;
    QImage m = m_layers[size_t(index)].mask.copy();
    m.invertPixels();
    m_layers[size_t(index)].mask = m;
    touch(index);
    pushLayerList(std::move(before), m_active);
    return true;
}

void Document::setEditingMask(bool on)
{
    if (busy())
        return;
    if (on && (m_active < 0 || m_layers[size_t(m_active)].mask.isNull()))
        on = false;
    if (on == m_editMask)
        return;
    m_editMask = on;
    emit editMaskChanged();
}

QImage Document::maskRegion(int index, const QRect &area) const
{
    const Layer &l = m_layers[size_t(index)];
    if (l.mask.isNull())
        return QImage();
    QImage m = l.mask.copy(area);
    if (m_strokeActive && m_strokeOnMask && index == m_active && m_strokeBounds.intersects(area))
        applyStrokeToLayerMask(m, area.topLeft(), area & m_strokeBounds);
    return m;
}

QImage Document::layerRegion(int index, const QRect &area) const
{
    const Layer &l = m_layers[size_t(index)];
    QImage tmp = l.image.copy(area);
    const bool live = m_strokeActive && !m_strokeOnMask && index == m_active && m_strokeKind != StrokeKind::Smudge
                      && m_strokeBounds.intersects(area);
    if (live) {
        if (m_strokeKind == StrokeKind::Clone)
            applyCloneMask(tmp, area.topLeft(), area & m_strokeBounds, l.lockAlpha);
        else
            applyMask(tmp, area.topLeft(), area & m_strokeBounds, l.lockAlpha);
    }
    if (!l.mask.isNull())
        multiplyByMask(tmp, maskRegion(index, area));
    const int base = clipBase(index);
    if (base >= 0) {
        const QImage below = layerRegion(base, area);
        QPainter p(&tmp);
        p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        p.drawImage(0, 0, below);
    }
    return tmp;
}

void Document::setBackground(const QColor &c)
{
    if (!c.isValid())
        return;
    QColor opaque = c.toRgb();
    opaque.setAlpha(255);
    if (opaque == m_background)
        return;
    m_background = opaque;
    setModified(true);
    recomposite(rect());
    emit backgroundChanged();
}

void Document::setBackgroundVisible(bool v)
{
    if (m_backgroundVisible == v)
        return;
    m_backgroundVisible = v;
    setModified(true);
    recomposite(rect());
    emit backgroundChanged();
}

// --- what needs redrawing -----------------------------------------------------

void DirtyRects::add(const QRect &input)
{
    QRect r = input;
    if (r.isEmpty())
        return;
    // join rectangles that touch or nearly touch, so neighbouring dabs share one redraw
    for (int i = 0; i < m_rects.size();) {
        if (m_rects[i].adjusted(-16, -16, 16, 16).intersects(r)) {
            r |= m_rects[i];
            m_rects.removeAt(i);
            i = 0;
        } else {
            ++i;
        }
    }
    m_rects.push_back(r);
    if (m_rects.size() > 32) { // very many scattered places: one redraw is cheaper
        const QRect all = bounds();
        m_rects = { all };
    }
}

void DirtyRects::add(const DirtyRects &other)
{
    for (const QRect &r : other.m_rects)
        add(r);
}

QRect DirtyRects::bounds() const
{
    QRect b;
    for (const QRect &r : m_rects)
        b |= r;
    return b;
}

void Document::setDeferredCompositing(bool on)
{
    if (on == m_defer)
        return;
    m_defer = on;
    if (!on)
        doSettle();
}

void Document::requestSettle()
{
    if (!m_defer) {
        doSettle();
        return;
    }
    if (!m_settleAsked) {
        m_settleAsked = true;
        emit settleRequested();
    }
}

void Document::settle() const
{
    if (m_settling || (!m_placePending && !m_movePending && m_pending.isEmpty()))
        return;
    const_cast<Document *>(this)->doSettle();
}

void Document::doSettle()
{
    if (m_settling)
        return;
    m_settling = true;
    m_settleAsked = false;
    if (m_placePending && m_placing) {
        m_placePending = false;
        renderPlacement(); // adds what it changed to m_pending
    }
    m_placePending = false;
    if (m_movePending && m_moving) {
        m_movePending = false;
        applyMove();
    }
    m_movePending = false;
    const DirtyRects todo = m_pending;
    m_pending.clear();
    for (const QRect &r : todo.rects())
        compositeNow(r);
    m_settling = false;
}

// --- compositing -----------------------------------------------------------------

void Document::recomposite(const QRect &area)
{
    const QRect r = area & rect();
    if (r.isEmpty())
        return;
    m_pending.add(r);
    if (!m_settling)
        requestSettle();
}

void Document::compositeNow(const QRect &area)
{
    const QRect r = area & rect();
    if (r.isEmpty())
        return;
    ++m_compositeCount;
    {
        QPainter p(&m_composite);
        p.setClipRect(r);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        if (m_backgroundVisible)
            p.fillRect(r, m_background);
        else
            fillChecker(p, r);

        drawLayers(p, r);
    }
    emit dirty(r);
}

void Document::drawLayers(QPainter &p, const QRect &r) const
{
    for (int i = 0; i < layerCount(); ++i) {
        const Layer &l = m_layers[size_t(i)];
        if (!l.visible || l.opacity <= 0.0)
            continue;
        const int base = clipBase(i);
        if (base >= 0 && !m_layers[size_t(base)].visible)
            continue; // a clipped layer disappears with the layer it is clipped to
        p.setOpacity(l.opacity);
        p.setCompositionMode(toComposition(l.blend));
        const bool live = m_strokeActive && i == m_active && m_strokeKind != StrokeKind::Smudge
                          && m_strokeBounds.intersects(r);
        if (l.vector || live || base >= 0 || !l.mask.isNull())
            p.drawImage(r.topLeft(), layerRegion(i, r));
        else
            p.drawImage(r.topLeft(), l.image, r);
    }
}

QImage Document::flattened(bool withBackground) const
{
    settle();
    QImage out(m_size, QImage::Format_ARGB32_Premultiplied);
    out.setDotsPerMeterX(m_composite.dotsPerMeterX());
    out.setDotsPerMeterY(m_composite.dotsPerMeterY());
    out.fill(withBackground && m_backgroundVisible ? m_background : QColor(Qt::transparent));
    QPainter p(&out);
    drawLayers(p, rect());
    return out;
}

// --- strokes -----------------------------------------------------------------------

bool Document::beginStroke(StrokeKind kind, const QColor &color, double opacity)
{
    if (busy() || m_active < 0 || m_active >= layerCount())
        return false;
    const Layer &l = m_layers[size_t(m_active)];
    if (!l.visible || l.vector)
        return false;
    const bool onMask = m_editMask && !l.mask.isNull();
    if (onMask && (kind == StrokeKind::Smudge || kind == StrokeKind::Clone))
        return false; // smudge/clone sample colour pixels, not a grayscale layer mask
    m_strokeOnMask = onMask;
    m_beforeMask = onMask ? l.mask : QImage();
    m_strokeActive = true;
    m_strokeKind = kind;
    m_strokeColor = color.toRgb();
    m_strokeColor.setAlpha(255);
    m_strokeOpacity = std::clamp(opacity, 0.0, 1.0);
    m_strokeBounds = QRect();
    m_before = l.image; // shared copy; detaches on first write
    for (Carry &c : m_carry)
        c = Carry();
    return true;
}

bool Document::beginCloneStroke(const QPointF &sourceAnchor, const QPointF &destinationAnchor,
                                const CloneSettings &settings, double opacity)
{
    if (busy() || m_active < 0 || m_active >= layerCount() || !settings.isValid()
        || !std::isfinite(sourceAnchor.x()) || !std::isfinite(sourceAnchor.y())
        || !std::isfinite(destinationAnchor.x()) || !std::isfinite(destinationAnchor.y()))
        return false;

    const Layer &layer = m_layers[size_t(m_active)];
    if (!layer.visible || (m_editMask && !layer.mask.isNull()))
        return false;

    quint64 sourceBytes = 0;
    if (!DocumentBudget::planeBytes(m_size, 4, &sourceBytes))
        return false;
    const MemoryFootprint footprint = memoryFootprint();
    // Count both the immutable sample plane and destination backup, even though the
    // QImage backup may initially share storage with the layer.
    if (sourceBytes > std::numeric_limits<quint64>::max() / 2
        || !DocumentBudget::fitsWithStaging(footprint, sourceBytes * 2, quint64(1024) * 1024 * 1024))
        return false;

    QImage source = settings.sampleAllLayers ? flattened(true) : layerRegion(m_active, rect());
    if (source.isNull() || source.size() != m_size)
        return false;
    if (!beginStroke(StrokeKind::Clone, Qt::transparent, opacity))
        return false;

    m_cloneSource = std::move(source);
    m_cloneSourceAnchor = sourceAnchor;
    m_cloneDestinationAnchor = destinationAnchor;
    m_cloneSettings = settings;
    return true;
}

QRect Document::stampCloneDab(const Dab &dab)
{
    if (!m_strokeActive || m_strokeKind != StrokeKind::Clone || m_cloneSource.isNull())
        return QRect();
    return stampDab(dab);
}

QRect Document::stampDab(double cx, double cy, double radius, double hardness, double alpha, double grain)
{
    Dab d;
    d.x = cx;
    d.y = cy;
    d.radius = radius;
    d.hardness = hardness;
    d.alpha = alpha;
    d.grain = grain;
    return stampDab(d);
}

// Adds one dab to the stroke's coverage mask.
//
// Each pixel moves towards a ceiling, by "alpha x edge falloff" of the remaining distance:
//     mask += max(0, ceiling - mask) * rate
// The ceiling is where realism comes from. Paper tooth and bristle gaps lower it, so the
// texture stays visible however many dabs overlap (a plain build-up would fill it in), and
// a light touch of the pen lowers it too, so soft pencil lines stay pale.
QRect Document::stampDab(const Dab &dab)
{
    if (!m_strokeActive || m_strokeKind == StrokeKind::Smudge || dab.alpha <= 0.0 || dab.ceiling <= 0.0
        || !std::isfinite(dab.x) || !std::isfinite(dab.y) || !std::isfinite(dab.radius))
        return QRect();

    const double cx = dab.x, cy = dab.y;
    double r = dab.radius;
    double scale = 1.0;
    const double rho = std::clamp(dab.roundness, 0.05, 1.0);
    const double minHalf = 0.6 / rho; // keep the thin side at least a pixel or so wide
    if (r < minHalf) {                // smaller than that: keep the footprint, fade instead
        scale = std::max(0.08, r / minHalf);
        r = minHalf;
    }
    const int w = m_size.width();
    const int h = m_size.height();
    const int x0 = std::max(0, int(std::floor(cx - r - 1.0)));
    const int x1 = std::min(w - 1, int(std::ceil(cx + r + 1.0)));
    const int y0 = std::max(0, int(std::floor(cy - r - 1.0)));
    const int y1 = std::min(h - 1, int(std::ceil(cy + r + 1.0)));
    if (x0 > x1 || y0 > y1)
        return QRect();

    const double hard = std::clamp(dab.hardness, 0.0, 1.0);
    const double inner = r * hard;
    const double soft = r - inner;
    const bool hardEdge = soft * rho < 1.0;
    const double a = std::clamp(dab.alpha, 0.0, 1.0) * scale;
    const double ceiling = std::clamp(dab.ceiling, 0.0, 1.0);
    const double limit2 = (r + 1.0) * (r + 1.0);
    const bool round = rho > 0.995 && dab.tip == 0;
    const double ca = std::cos(dab.angle), sa = std::sin(dab.angle);
    const double invRho = 1.0 / rho;
    const double invRho4 = invRho * invRho * invRho * invRho;

    // paper tooth, or a pattern (hatching, scales, dots ...)
    const double g = std::clamp(dab.grain, 0.0, 1.0);
    const Texture texture = g > 0.001 ? surfaceTexture(dab.texture) : Texture();
    const float *paper = texture.data;
    const double gMix = std::min(1.0, g * 1.5);
    const double gEdge = 0.10 + 0.60 * g;
    const double gLow = texture.crisp ? gEdge - 0.07 : gEdge - 0.25;
    const double gHigh = texture.crisp ? gEdge + 0.07 : gEdge + 0.35;
    const double gScale = 1.0 / std::clamp(dab.grainScale, 0.25, 8.0);

    // a picture tip (star, splatter, snowflake ...) instead of the round one
    const TipImage *tip = tipImage(dab.tip, dab.variant);
    const double flipU = dab.flip ? -1.0 : 1.0; // a mirrored version of the tip
    const int tipLevel = tip ? tipLevelFor(*tip, 2.0 * r) : 0;
    const double tipU = 0.5 / r, tipV = 0.5 / (r * rho);

    // bristles
    const bool bristly = dab.bristles && dab.bristleCount > 1 && dab.bristleDepth > 0.001;
    const double bDepth = std::clamp(dab.bristleDepth, 0.0, 1.0);
    const double laneScale = bristly ? 0.5 * (dab.bristleCount - 1) / r : 0.0;

    for (int y = y0; y <= y1; ++y) {
        quint16 *row = m_mask.data() + size_t(y) * size_t(w);
        const double dy = y + 0.5 - cy;
        for (int x = x0; x <= x1; ++x) {
            if (!m_selection.contains(QPoint(x, y)))
                continue;
            const double dx = x + 0.5 - cx;
            if (dx * dx + dy * dy >= limit2)
                continue;
            double c;
            if (tip) {
                const double u = dx * ca + dy * sa;
                const double v = -dx * sa + dy * ca;
                c = sampleTip(*tip, tipLevel, 0.5 + flipU * u * tipU, 0.5 + v * tipV);
            } else if (round) {
                c = dabCoverage(std::sqrt(dx * dx + dy * dy), r, inner, soft);
            } else {
                const double u = dx * ca + dy * sa;   // along the long side
                const double v = -dx * sa + dy * ca;  // along the short side
                const double d = std::sqrt(u * u + v * v * invRho * invRho);
                if (hardEdge) {
                    // distance to the edge in real pixels, for an even one-pixel rim all the way round
                    const double grad = d > 1e-6 ? std::sqrt(u * u + v * v * invRho4) / d : 1.0;
                    c = std::clamp(0.5 + (r - d) / grad, 0.0, 1.0);
                } else if (d <= inner) {
                    c = 1.0;
                } else {
                    c = smoothStep(0.0, 1.0, (r - d) / soft);
                }
            }
            if (c <= 0.0)
                continue;
            double top = ceiling;
            if (paper) {
                const double t = paperAt(paper, (x + 0.5) * gScale, (y + 0.5) * gScale);
                top *= 1.0 - gMix * (1.0 - smoothStep(gLow, gHigh, t));
            }
            if (bristly) {
                const double across = -dx * dab.dirY + dy * dab.dirX; // sideways from the direction of travel
                const double f = std::clamp((across + r) * laneScale, 0.0, double(dab.bristleCount - 1));
                const int i0 = int(f);
                const int i1 = std::min(i0 + 1, dab.bristleCount - 1);
                const double lane = dab.bristles[i0] + (dab.bristles[i1] - dab.bristles[i0]) * (f - i0);
                top *= 1.0 - bDepth * (1.0 - lane);
            }
            const quint32 m = row[x];
            const quint32 target = quint32(top * 65535.0 + 0.5);
            if (target <= m)
                continue;
            row[x] = quint16(std::min<quint32>(65535u, m + quint32((target - m) * (c * a) + 0.5)));
        }
    }
    const QRect touched(QPoint(x0, y0), QPoint(x1, y1));
    m_strokeBounds |= touched;
    return touched;
}

QRect Document::smudgeDab(int slot, double cx, double cy, double radius, double hardness, double strength,
                          double length)
{
    if (!m_strokeActive || m_strokeKind != StrokeKind::Smudge || !std::isfinite(cx) || !std::isfinite(cy))
        return QRect();
    Layer &l = m_layers[size_t(m_active)];
    const int w = m_size.width();
    const int h = m_size.height();
    const double r = std::max(1.0, radius);

    // 1. sample what is under the centre of the dab
    const double sr = std::max(1.0, r * 0.45);
    const int sx0 = std::max(0, int(std::floor(cx - sr)));
    const int sx1 = std::min(w - 1, int(std::ceil(cx + sr)));
    const int sy0 = std::max(0, int(std::floor(cy - sr)));
    const int sy1 = std::min(h - 1, int(std::ceil(cy + sr)));
    double sum[4] = { 0, 0, 0, 0 };
    double count = 0;
    const int step = std::max(1, int(sr / 6.0));
    for (int y = sy0; y <= sy1; y += step) {
        const QRgb *row = reinterpret_cast<const QRgb *>(l.image.constScanLine(y));
        for (int x = sx0; x <= sx1; x += step) {
            if (!m_selection.contains(QPoint(x, y)))
                continue;
            const QRgb px = row[x];
            sum[0] += qRed(px);
            sum[1] += qGreen(px);
            sum[2] += qBlue(px);
            sum[3] += qAlpha(px);
            count += 1;
        }
    }
    Carry &c = m_carry[slot & (kCarrySlots - 1)];
    if (count > 0) {
        const double keep = c.valid ? std::clamp(length, 0.0, 0.98) : 0.0;
        c.r = c.r * keep + (sum[0] / count) * (1.0 - keep);
        c.g = c.g * keep + (sum[1] / count) * (1.0 - keep);
        c.b = c.b * keep + (sum[2] / count) * (1.0 - keep);
        c.a = c.a * keep + (sum[3] / count) * (1.0 - keep);
        c.valid = true;
    }
    if (!c.valid)
        return QRect();

    // 2. push the carried colour back through the dab
    const int x0 = std::max(0, int(std::floor(cx - r - 1.0)));
    const int x1 = std::min(w - 1, int(std::ceil(cx + r + 1.0)));
    const int y0 = std::max(0, int(std::floor(cy - r - 1.0)));
    const int y1 = std::min(h - 1, int(std::ceil(cy + r + 1.0)));
    if (x0 > x1 || y0 > y1)
        return QRect();
    const double hard = std::clamp(hardness, 0.0, 1.0);
    const double inner = r * hard;
    const double soft = r - inner;
    const double s = std::clamp(strength, 0.0, 1.0);
    const double limit2 = (r + 0.5) * (r + 0.5);
    const bool lock = l.lockAlpha;

    for (int y = y0; y <= y1; ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(l.image.scanLine(y));
        const double dy = y + 0.5 - cy;
        for (int x = x0; x <= x1; ++x) {
            if (!m_selection.contains(QPoint(x, y)))
                continue;
            const double dx = x + 0.5 - cx;
            const double d2 = dx * dx + dy * dy;
            if (d2 >= limit2)
                continue;
            const double m = dabCoverage(std::sqrt(d2), r, inner, soft) * s;
            if (m <= 0.0)
                continue;
            const QRgb px = row[x];
            const double pa = qAlpha(px);
            if (lock) {
                // keep alpha; pull colour only (scaled to the pixel's own alpha)
                const double k = c.a > 0.5 ? pa / c.a : 0.0;
                const double nr = qRed(px) + (std::min(pa, c.r * k) - qRed(px)) * m;
                const double ng = qGreen(px) + (std::min(pa, c.g * k) - qGreen(px)) * m;
                const double nb = qBlue(px) + (std::min(pa, c.b * k) - qBlue(px)) * m;
                row[x] = qRgba(int(nr + 0.5), int(ng + 0.5), int(nb + 0.5), int(pa));
            } else {
                const double na = pa + (c.a - pa) * m;
                const double nr = std::min(na, qRed(px) + (c.r - qRed(px)) * m);
                const double ng = std::min(na, qGreen(px) + (c.g - qGreen(px)) * m);
                const double nb = std::min(na, qBlue(px) + (c.b - qBlue(px)) * m);
                row[x] = qRgba(int(nr + 0.5), int(ng + 0.5), int(nb + 0.5), int(na + 0.5));
            }
        }
    }
    const QRect touched(QPoint(x0, y0), QPoint(x1, y1));
    m_strokeBounds |= touched;
    return touched;
}

QRect Document::resetStroke()
{
    if (!m_strokeActive)
        return QRect();
    const QRect old = m_strokeBounds & rect();
    if (m_strokeKind == StrokeKind::Smudge) {
        if (!old.isEmpty())
            m_layers[size_t(m_active)].image = m_before;
    } else if (!old.isEmpty()) {
        const int w = m_size.width();
        for (int y = old.top(); y <= old.bottom(); ++y)
            std::memset(m_mask.data() + size_t(y) * size_t(w) + old.left(), 0, size_t(old.width()) * 2);
    }
    m_strokeBounds = QRect();
    for (Carry &c : m_carry)
        c = Carry();
    return old;
}

void Document::applyMask(QImage &img, const QPoint &origin, const QRect &area0, bool lockAlpha) const
{
    const QRect area = area0 & rect() & QRect(origin, img.size());
    if (area.isEmpty())
        return;
    const quint32 op = quint32(m_strokeOpacity * 65535.0 + 0.5);
    const quint32 sr = quint32(m_strokeColor.red());
    const quint32 sg = quint32(m_strokeColor.green());
    const quint32 sb = quint32(m_strokeColor.blue());
    const bool erase = m_strokeKind == StrokeKind::Erase;
    if (erase && lockAlpha)
        return; // transparency is locked: nothing may be removed
    const int w = m_size.width();

    for (int y = area.top(); y <= area.bottom(); ++y) {
        const quint16 *m = m_mask.data() + size_t(y) * size_t(w) + area.left();
        QRgb *d = reinterpret_cast<QRgb *>(img.scanLine(y - origin.y())) + (area.left() - origin.x());
        for (int x = 0; x < area.width(); ++x) {
            const quint32 mv = m[x];
            if (!mv)
                continue;
            const quint64 a = (quint64(mv) * op + 32767u) / 65535u; // 0..65535
            const quint64 ia = 65535u - a;
            const QRgb px = d[x];
            const quint64 da = quint64(qAlpha(px));
            if (erase) {
                d[x] = qRgba(int((qRed(px) * ia + 32767u) / 65535u), int((qGreen(px) * ia + 32767u) / 65535u),
                             int((qBlue(px) * ia + 32767u) / 65535u), int((da * ia + 32767u) / 65535u));
            } else if (lockAlpha) {
                if (!da)
                    continue;
                // source colour premultiplied by the destination's alpha
                const quint64 r = (sr * da * a / 255u + qRed(px) * ia + 32767u) / 65535u;
                const quint64 g = (sg * da * a / 255u + qGreen(px) * ia + 32767u) / 65535u;
                const quint64 b = (sb * da * a / 255u + qBlue(px) * ia + 32767u) / 65535u;
                d[x] = qRgba(int(std::min(r, da)), int(std::min(g, da)), int(std::min(b, da)), int(da));
            } else {
                d[x] = qRgba(int((sr * a + qRed(px) * ia + 32767u) / 65535u),
                             int((sg * a + qGreen(px) * ia + 32767u) / 65535u),
                             int((sb * a + qBlue(px) * ia + 32767u) / 65535u),
                             int((255u * a + da * ia + 32767u) / 65535u));
            }
        }
    }
}

void Document::applyCloneMask(QImage &img, const QPoint &origin, const QRect &area0, bool lockAlpha) const
{
    const QRect area = area0 & rect() & QRect(origin, img.size());
    if (area.isEmpty() || m_cloneSource.isNull())
        return;

    const int sourceWidth = m_cloneSource.width();
    const int sourceHeight = m_cloneSource.height();
    const double radians = m_cloneSettings.rotationDegrees * 3.14159265358979323846 / 180.0;
    const double cs = std::cos(radians);
    const double sn = std::sin(radians);
    const int documentWidth = m_size.width();

    for (int y = area.top(); y <= area.bottom(); ++y) {
        const quint16 *coverageRow = m_mask.data() + size_t(y) * size_t(documentWidth) + area.left();
        QRgb *destinationRow = reinterpret_cast<QRgb *>(img.scanLine(y - origin.y())) + (area.left() - origin.x());
        for (int x = 0; x < area.width(); ++x) {
            const double coverage = (double(coverageRow[x]) / 65535.0) * m_strokeOpacity;
            if (coverage <= 0.0)
                continue;

            const double dx = (area.left() + x + 0.5) - m_cloneDestinationAnchor.x();
            const double dy = (y + 0.5) - m_cloneDestinationAnchor.y();
            const double sx = m_cloneSourceAnchor.x() + (cs * dx + sn * dy) / m_cloneSettings.scale;
            const double sy = m_cloneSourceAnchor.y() + (-sn * dx + cs * dy) / m_cloneSettings.scale;

            int sourceX = int(std::floor(sx));
            int sourceY = int(std::floor(sy));
            if (m_cloneSettings.edgeMode == CloneEdgeMode::Clamp) {
                sourceX = std::clamp(sourceX, 0, sourceWidth - 1);
                sourceY = std::clamp(sourceY, 0, sourceHeight - 1);
            } else if (sourceX < 0 || sourceY < 0 || sourceX >= sourceWidth || sourceY >= sourceHeight) {
                continue; // outside the source canvas is transparent
            }

            const QRgb source = reinterpret_cast<const QRgb *>(m_cloneSource.constScanLine(sourceY))[sourceX];
            const QRgb destination = destinationRow[x];
            const double sourceAlpha = double(qAlpha(source)) / 255.0;
            const double destinationAlpha = double(qAlpha(destination)) / 255.0;
            if (sourceAlpha <= 0.0)
                continue;

            if (lockAlpha) {
                if (destinationAlpha <= 0.0)
                    continue;
                const double colourWeight = coverage * sourceAlpha;
                const auto mixChannel = [colourWeight, destinationAlpha, sourceAlpha](int sourcePremultiplied, int destinationPremultiplied) {
                    const double sourceStraight = std::clamp(double(sourcePremultiplied) / (sourceAlpha), 0.0, 255.0);
                    const double destinationStraight = double(destinationPremultiplied) / destinationAlpha;
                    const double straight = destinationStraight + (sourceStraight - destinationStraight) * colourWeight;
                    return int(std::clamp(straight * destinationAlpha + 0.5, 0.0, 255.0));
                };
                destinationRow[x] = qRgba(mixChannel(qRed(source), qRed(destination)),
                                          mixChannel(qGreen(source), qGreen(destination)),
                                          mixChannel(qBlue(source), qBlue(destination)), qAlpha(destination));
                continue;
            }

            const double inverse = 1.0 - coverage * sourceAlpha;
            const int outAlpha = int(std::clamp(255.0 * (coverage * sourceAlpha + destinationAlpha * inverse) + 0.5,
                                                0.0, 255.0));
            const auto mixPremultiplied = [coverage, inverse, outAlpha](int sourceChannel, int destinationChannel) {
                return int(std::clamp(double(sourceChannel) * coverage + double(destinationChannel) * inverse + 0.5,
                                      0.0, double(outAlpha)));
            };
            destinationRow[x] = qRgba(mixPremultiplied(qRed(source), qRed(destination)),
                                      mixPremultiplied(qGreen(source), qGreen(destination)),
                                      mixPremultiplied(qBlue(source), qBlue(destination)), outAlpha);
        }
    }
}

// Painting on a mask: the brush hides (towards 0), the eraser shows (towards 255).
void Document::applyStrokeToLayerMask(QImage &maskImg, const QPoint &origin, const QRect &area0) const
{
    const QRect area = area0 & rect() & QRect(origin, maskImg.size());
    if (area.isEmpty())
        return;
    const quint32 op = quint32(m_strokeOpacity * 65535.0 + 0.5);
    const bool reveal = m_strokeKind == StrokeKind::Erase;
    const int w = m_size.width();
    for (int y = area.top(); y <= area.bottom(); ++y) {
        const quint16 *m = m_mask.data() + size_t(y) * size_t(w) + area.left();
        uchar *d = maskImg.scanLine(y - origin.y()) + (area.left() - origin.x());
        for (int x = 0; x < area.width(); ++x) {
            const quint32 mv = m[x];
            if (!mv)
                continue;
            const quint64 a = (quint64(mv) * op + 32767u) / 65535u; // 0..65535
            const quint64 v = d[x];
            d[x] = uchar(reveal ? (v * 65535u + (255u - v) * a + 32767u) / 65535u
                                : (v * (65535u - a) + 32767u) / 65535u);
        }
    }
}

void Document::endStroke(bool commit)
{
    if (!m_strokeActive)
        return;
    const QRect bounds = m_strokeBounds & rect();
    Layer &l = m_layers[size_t(m_active)];
    const bool smudge = m_strokeKind == StrokeKind::Smudge;
    const bool clone = m_strokeKind == StrokeKind::Clone;

    if (m_strokeOnMask) {
        if (!bounds.isEmpty()) {
            if (commit) {
                QImage after = l.mask.copy(); // write a new copy so the "before" picture stays intact
                applyStrokeToLayerMask(after, QPoint(0, 0), bounds);
                l.mask = after;
                const QImage b = m_beforeMask.copy(bounds), a = l.mask.copy(bounds);
                if (b != a) {
                    touch(m_active);
                    push(std::make_unique<PixelsCommand>(l.id, bounds, b, a, true));
                }
            }
            const int w = m_size.width();
            for (int y = bounds.top(); y <= bounds.bottom(); ++y)
                std::memset(m_mask.data() + size_t(y) * size_t(w) + bounds.left(), 0, size_t(bounds.width()) * 2);
        }
        m_strokeActive = false;
        m_strokeOnMask = false;
        m_strokeBounds = QRect();
        m_before = QImage();
        m_beforeMask = QImage();
        if (!bounds.isEmpty()) {
            recomposite(bounds);
            if (commit)
                emit layersChanged();
        }
        return;
    }

    if (!bounds.isEmpty()) {
        if (commit) {
            if (clone)
                applyCloneMask(l.image, QPoint(0, 0), bounds, l.lockAlpha);
            else if (!smudge)
                applyMask(l.image, QPoint(0, 0), bounds, l.lockAlpha);
            const QImage before = m_before.copy(bounds);
            const QImage after = l.image.copy(bounds);
            if (before != after) {
                touch(m_active);
                push(std::make_unique<PixelsCommand>(l.id, bounds, before, after));
            }
        } else if (smudge) {
            l.image = m_before;
        }
        if (!smudge) {
            const int w = m_size.width();
            for (int y = bounds.top(); y <= bounds.bottom(); ++y)
                std::memset(m_mask.data() + size_t(y) * size_t(w) + bounds.left(), 0, size_t(bounds.width()) * 2);
        }
    }
    m_strokeActive = false;
    m_strokeBounds = QRect();
    m_before = QImage();
    m_cloneSource = QImage();
    if (!bounds.isEmpty()) {
        recomposite(bounds);
        if (commit)
            emit layersChanged();
    }
}

// --- flood fill ------------------------------------------------------------------

QRect Document::floodFill(const QPoint &seed, const QColor &color, int tolerance, bool sampleAllLayers)
{
    if (busy() || m_active < 0 || !rect().contains(seed) || !m_selection.contains(seed))
        return QRect();
    Layer &l = m_layers[size_t(m_active)];
    if (!l.visible || l.vector)
        return QRect();
    const int w = m_size.width();
    const int h = m_size.height();
    const QImage sample = sampleAllLayers ? flattened(true) : l.image;
    const int tol = std::clamp(tolerance, 0, 255);
    const QRgb target = reinterpret_cast<const QRgb *>(sample.constScanLine(seed.y()))[seed.x()];

    auto similar = [tol, target](QRgb px) {
        return std::abs(qRed(px) - qRed(target)) <= tol && std::abs(qGreen(px) - qGreen(target)) <= tol
               && std::abs(qBlue(px) - qBlue(target)) <= tol && std::abs(qAlpha(px) - qAlpha(target)) <= tol;
    };

    // scanline fill; 0 = untouched, 2 = filled, 1 = feathered rim
    std::vector<quint8> mark(size_t(w) * size_t(h), 0);
    std::vector<QPoint> stack;
    stack.push_back(seed);
    int minX = seed.x(), maxX = seed.x(), minY = seed.y(), maxY = seed.y();
    while (!stack.empty()) {
        const QPoint pt = stack.back();
        stack.pop_back();
        const int y = pt.y();
        const QRgb *row = reinterpret_cast<const QRgb *>(sample.constScanLine(y));
        quint8 *mrow = mark.data() + size_t(y) * size_t(w);
        int x = pt.x();
        if (mrow[x] || !similar(row[x]))
            continue;
        int xl = x;
        while (xl > 0 && !mrow[xl - 1] && m_selection.contains(QPoint(xl - 1, y)) && similar(row[xl - 1]))
            --xl;
        int xr = x;
        while (xr < w - 1 && !mrow[xr + 1] && m_selection.contains(QPoint(xr + 1, y)) && similar(row[xr + 1]))
            ++xr;
        std::memset(mrow + xl, 2, size_t(xr - xl + 1));
        minX = std::min(minX, xl);
        maxX = std::max(maxX, xr);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
        for (int dir = -1; dir <= 1; dir += 2) {
            const int ny = y + dir;
            if (ny < 0 || ny >= h)
                continue;
            const QRgb *nrow = reinterpret_cast<const QRgb *>(sample.constScanLine(ny));
            const quint8 *nm = mark.data() + size_t(ny) * size_t(w);
            bool inRun = false;
            for (int i = xl; i <= xr; ++i) {
                const bool ok = !nm[i] && m_selection.contains(QPoint(i, ny)) && similar(nrow[i]);
                if (ok && !inRun)
                    stack.push_back(QPoint(i, ny));
                inRun = ok;
            }
        }
    }

    // one-pixel feathered rim so the fill tucks under antialiased line edges
    QRect bounds(QPoint(minX, minY), QPoint(maxX, maxY));
    bounds = bounds.adjusted(-1, -1, 1, 1) & rect();
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
        quint8 *mrow = mark.data() + size_t(y) * size_t(w);
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            if (mrow[x] || !m_selection.contains(QPoint(x, y)))
                continue;
            const bool touching = (x > 0 && mrow[x - 1] == 2) || (x < w - 1 && mrow[x + 1] == 2)
                              || (y > 0 && mrow[x - w] == 2) || (y < h - 1 && mrow[x + w] == 2);
            if (touching)
                mrow[x] = 1;
        }
    }

    const QImage before = l.image.copy(bounds);
    const quint32 sr = quint32(color.red()), sg = quint32(color.green()), sb = quint32(color.blue());
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
        const quint8 *mrow = mark.data() + size_t(y) * size_t(w);
        QRgb *row = reinterpret_cast<QRgb *>(l.image.scanLine(y));
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            const quint8 mv = mrow[x];
            if (!mv)
                continue;
            const quint32 a = mv == 2 ? 255u : 128u;
            const quint32 ia = 255u - a;
            const QRgb px = row[x];
            const quint32 da = quint32(qAlpha(px));
            // Keep fully opaque line art intact; feather only into transparent edges.
            if (mv == 1 && da == 255u)
                continue;
            if (l.lockAlpha) {
                if (!da)
                    continue;
                row[x] = qRgba(int((sr * da / 255u * a + qRed(px) * ia + 127u) / 255u),
                               int((sg * da / 255u * a + qGreen(px) * ia + 127u) / 255u),
                               int((sb * da / 255u * a + qBlue(px) * ia + 127u) / 255u), int(da));
            } else {
                row[x] = qRgba(int((sr * a + qRed(px) * ia + 127u) / 255u), int((sg * a + qGreen(px) * ia + 127u) / 255u),
                               int((sb * a + qBlue(px) * ia + 127u) / 255u), int((255u * a + da * ia + 127u) / 255u));
            }
        }
    }
    const QImage after = l.image.copy(bounds);
    if (before == after)
        return QRect();
    touch(m_active);
    push(std::make_unique<PixelsCommand>(l.id, bounds, before, after));
    recomposite(bounds);
    emit layersChanged();
    return bounds;
}

// --- move layer contents ------------------------------------------------------------

bool Document::applyGreyscaleResult(int layerId, qint64 expectedImageKey, const QImage &result)
{
    if (QThread::currentThread() != thread() || busy() || m_editMask || m_selection.active()
        || m_selection.mode() != SelectionMode::None || m_active < 0 || m_active >= layerCount())
        return false;
    Layer &layer = m_layers[size_t(m_active)];
    if (!layer.visible || layer.id != layerId || layer.image.cacheKey() != expectedImageKey
        || result.isNull() || result.size() != m_size || result.format() != QImage::Format_ARGB32_Premultiplied)
        return false;
    if (result.cacheKey() == expectedImageKey) return true;
    try {
        auto command = std::make_unique<PixelsCommand>(layer.id, rect(), layer.image, result);
        m_undo.reserve(std::max(m_undo.size(), size_t(m_undoPos) + 1));
        layer.image = result;
        touch(m_active);
        push(std::move(command));
        recomposite(rect());
        emit layersChanged();
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool Document::applyPatternResult(int layerId, qint64 expectedImageKey, const QImage &result)
{
    if (QThread::currentThread() != thread() || busy() || m_editMask
        || m_selection.mode() != SelectionMode::None || m_active < 0 || m_active >= layerCount())
        return false;
    Layer &layer = m_layers[size_t(m_active)];
    if (!layer.visible || layer.lockAlpha || layer.id != layerId || layer.image.cacheKey() != expectedImageKey
        || result.isNull() || result.size() != m_size || result.format() != QImage::Format_ARGB32_Premultiplied)
        return false;
    try {
        auto command = std::make_unique<PixelsCommand>(layer.id, rect(), layer.image, result);
        m_undo.reserve(std::max(m_undo.size(), size_t(m_undoPos) + 1));
        layer.image = result;
        touch(m_active);
        push(std::move(command));
        recomposite(rect());
        emit layersChanged();
        return true;
    } catch (const std::bad_alloc &) { return false; }
}
bool Document::beginMove()
{
    if (busy() || m_active < 0)
        return false;
    const Layer &l = m_layers[size_t(m_active)];
    if (!l.visible || l.vector)
        return false;
    m_before = l.image;
    // only the painted part of the layer has to be redrawn while it moves
    int x0 = m_size.width(), y0 = m_size.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < m_size.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(m_before.constScanLine(y));
        int first = -1, last = -1;
        for (int x = 0; x < m_size.width(); ++x) {
            if (qAlpha(row[x])) {
                if (first < 0)
                    first = x;
                last = x;
            }
        }
        if (first >= 0) {
            x0 = std::min(x0, first);
            x1 = std::max(x1, last);
            y0 = std::min(y0, y);
            y1 = y;
        }
    }
    m_moveContent = x1 >= x0 ? QRect(QPoint(x0, y0), QPoint(x1, y1)) : QRect();
    m_moveLast = m_moveContent;
    m_moveOffset = QPoint();
    m_moveStarted = false;
    m_movePending = false;
    m_moving = true;
    return true;
}

void Document::moveBy(const QPoint &offset)
{
    if (!m_moving)
        return;
    m_moveOffset = offset;
    m_movePending = true;
    requestSettle(); // the layer is redrawn once per frame, at the latest position
}

void Document::applyMove()
{
    Layer &l = m_layers[size_t(m_active)];
    if (m_moveContent.isEmpty())
        return;
    if (!m_moveStarted) { // one empty layer for the whole move, reused at every step
        l.image = QImage(m_size, QImage::Format_ARGB32_Premultiplied);
        l.image.fill(Qt::transparent);
        m_moveStarted = true;
    }
    const QRect now = m_moveContent.translated(m_moveOffset) & rect();
    {
        QPainter p(&l.image);
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        if (!m_moveLast.isEmpty())
            p.fillRect(m_moveLast, Qt::transparent);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(m_moveContent.topLeft() + m_moveOffset, m_before, m_moveContent);
    }
    recomposite(m_moveLast);
    recomposite(now);
    m_moveLast = now;
}

void Document::endMove(bool commit)
{
    if (!m_moving)
        return;
    if (m_movePending) {
        m_movePending = false;
        applyMove();
    }
    Layer &l = m_layers[size_t(m_active)];
    m_moving = false;
    if (!commit) {
        l.image = m_before;
        recomposite(m_moveLast);
        recomposite(m_moveContent);
    } else if (l.image != m_before) {
        touch(m_active);
        push(std::make_unique<PixelsCommand>(l.id, rect(), m_before, l.image));
        emit layersChanged();
    }
    m_before = QImage();
    m_moveStarted = false;
}

QColor Document::pickColor(const QPoint &p, bool *ok) const
{
    settle();
    if (!rect().contains(p)) {
        if (ok)
            *ok = false;
        return QColor();
    }
    if (ok)
        *ok = true;
    // sample the picture itself (never the transparency checkerboard)
    QColor out = m_backgroundVisible ? m_background : QColor(Qt::white);
    QImage px(1, 1, QImage::Format_ARGB32_Premultiplied);
    px.fill(out);
    QPainter painter(&px);
    for (int i = 0; i < layerCount(); ++i) {
        const Layer &l = m_layers[size_t(i)];
        if (!l.visible || l.opacity <= 0.0)
            continue;
        painter.setOpacity(l.opacity);
        painter.setCompositionMode(toComposition(l.blend));
        painter.drawImage(QPoint(0, 0), l.image, QRect(p, QSize(1, 1)));
    }
    painter.end();
    out = px.pixelColor(0, 0);
    out.setAlpha(255);
    return out;
}

bool Document::pasteImageAsLayer(const QImage &image, const QString &name)
{
    if (image.isNull() || busy() || layerCount() >= kMaxLayers)
        return false;
    auto before = m_layers;
    const int activeBefore = m_active;
    Layer l = makeLayer(name);
    QImage src = image;
    if (src.width() > m_size.width() || src.height() > m_size.height())
        src = src.scaled(m_size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    {
        QPainter p(&l.image);
        p.drawImage(QPoint((m_size.width() - src.width()) / 2, (m_size.height() - src.height()) / 2), src);
    }
    const int at = std::clamp(m_active + 1, 0, layerCount());
    m_layers.insert(m_layers.begin() + at, l);
    m_active = at;
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 4));
    structureChanged();
    return true;
}

bool Document::addImageLayer(const QImage &image, const QPointF &centre, double scale, double rotationDegrees,
                             double opacity, const QString &name)
{
    if (image.isNull() || busy() || layerCount() >= kMaxLayers)
        return false;
    if (!std::isfinite(scale) || !std::isfinite(rotationDegrees) || !std::isfinite(centre.x())
        || !std::isfinite(centre.y()) || scale <= 0.0)
        return false;

    // Shrinking a lot with a plain transform looks gritty, so reduce the image
    // properly first and let the painter only rotate (and enlarge).
    QImage src = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    double paintScale = scale;
    if (scale < 1.0) {
        const QSize target(std::max(1, int(std::lround(src.width() * scale))),
                           std::max(1, int(std::lround(src.height() * scale))));
        src = src.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        paintScale = 1.0;
    }

    auto before = m_layers;
    const int activeBefore = m_active;
    Layer l = makeLayer(name);
    l.opacity = std::clamp(opacity, 0.0, 1.0);
    {
        QPainter p(&l.image);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.translate(centre);
        p.rotate(rotationDegrees);
        p.scale(paintScale, paintScale);
        p.drawImage(QPointF(-src.width() / 2.0, -src.height() / 2.0), src);
    }
    const int at = std::clamp(m_active + 1, 0, layerCount());
    m_layers.insert(m_layers.begin() + at, l);
    m_active = at;
    push(std::make_unique<LayerListCommand>(std::move(before), activeBefore, m_layers, m_active,
                                            qint64(m_size.width()) * m_size.height() * 4));
    structureChanged();
    return true;
}

// --- placing an image / transforming a layer -----------------------------------------

// The source image, or a smaller copy of it when the image is shown much smaller: drawing a
// big photo shrunk to a quarter is slow and grainy, drawing its quarter-size copy is neither.
QImage Document::placementLevel(double scale, double *levelScale) const
{
    size_t k = 0;
    double f = 1.0;
    while (k + 1 < m_placeLevels.size() && scale * f * 2.0 <= 1.0) {
        ++k;
        f *= 2.0;
    }
    *levelScale = f;
    return k == 0 ? m_placeSource : m_placeLevels[k];
}

void Document::renderPlacement()
{
    Layer &l = m_layers[size_t(m_active)];
    QTransform t;
    t.translate(m_placeCenter.x(), m_placeCenter.y());
    t.rotate(m_placeRotation);
    t.scale(m_placeScale * (m_placeFlipH ? -1.0 : 1.0), m_placeScale * (m_placeFlipV ? -1.0 : 1.0));
    t.translate(-m_placeSource.width() / 2.0, -m_placeSource.height() / 2.0);
    const QRect now = t.mapRect(QRectF(QPointF(0, 0), QSizeF(m_placeSource.size()))).toAlignedRect().adjusted(-2, -2, 2, 2)
                      & rect();
    double f = 1.0;
    const QImage src = placementLevel(m_placeScale, &f);
    {
        QPainter p(&l.image);
        if (!m_placeLastRect.isEmpty()) { // wipe where the image was drawn last time
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.fillRect(m_placeLastRect, Qt::transparent);
        }
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setClipRect(now);
        p.setTransform(t);
        if (f > 1.0)
            p.scale(f, f);
        p.drawImage(0, 0, src);
    }
    recomposite(m_placeLastRect);
    recomposite(now);
    m_placeLastRect = now;
}

static std::vector<QImage> makeLevels(const QImage &source)
{
    std::vector<QImage> levels{ QImage() }; // level 0 is the source itself
    QImage cur = source;
    while (cur.width() > 96 && cur.height() > 96) {
        cur = cur.scaled(std::max(1, cur.width() / 2), std::max(1, cur.height() / 2), Qt::IgnoreAspectRatio,
                         Qt::SmoothTransformation);
        levels.push_back(cur);
    }
    return levels;
}

bool Document::beginPlacement(const QImage &image, const QString &layerName)
{
    if (image.isNull() || busy() || layerCount() >= kMaxLayers)
        return false;
    QImage src = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    // keep enough pixels to enlarge a little, but not so many that dragging gets slow
    const QSize limit(m_size.width() * 2, m_size.height() * 2);
    if (src.width() > limit.width() || src.height() > limit.height())
        src = src.scaled(limit, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    m_placeBeforeLayers = m_layers;
    m_placeBeforeActive = m_active;
    const int at = std::clamp(m_active + 1, 0, layerCount());
    m_layers.insert(m_layers.begin() + at, makeLayer(layerName.trimmed().left(64)));
    m_active = at;

    m_placeSource = src;
    m_placeLevels = makeLevels(m_placeSource);
    m_placeCenter = QPointF(m_size.width() / 2.0, m_size.height() / 2.0);
    m_placeScale = std::min({ 1.0, 0.9 * m_size.width() / src.width(), 0.9 * m_size.height() / src.height() });
    m_placeRotation = 0.0;
    m_placeFlipH = m_placeFlipV = false;
    m_placeLastRect = QRect();
    m_placing = true;
    renderPlacement();
    emit layersChanged();
    emit activeChanged();
    emit placementChanged();
    return true;
}

bool Document::beginLayerTransform()
{
    if (busy() || m_active < 0)
        return false;
    Layer &l = m_layers[size_t(m_active)];
    if (!l.visible || l.vector)
        return false;
    // the smallest rectangle that holds everything painted on the layer
    int x0 = m_size.width(), y0 = m_size.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < m_size.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(l.image.constScanLine(y));
        for (int x = 0; x < m_size.width(); ++x) {
            if (qAlpha(row[x])) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    }
    if (x1 < x0 || y1 < y0)
        return false; // nothing on this layer
    const QRect box(QPoint(x0, y0), QPoint(x1, y1));

    m_placeBeforeLayers = m_layers;
    m_placeBeforeActive = m_active;
    m_placeSource = l.image.copy(box);
    m_placeLevels = makeLevels(m_placeSource);
    m_placeCenter = QPointF(box.x() + box.width() / 2.0, box.y() + box.height() / 2.0);
    m_placeScale = 1.0;
    m_placeRotation = 0.0;
    m_placeFlipH = m_placeFlipV = false;
    m_placeLastRect = box;
    m_placing = true;
    renderPlacement();
    emit placementChanged();
    return true;
}

bool Document::beginMeshTransform(int pointsPerSide)
{
    if (pointsPerSide < 4 || pointsPerSide > 31 || busy() || m_active < 0 || m_layers[size_t(m_active)].vector || m_selection.active() || m_editMask
        || !m_layers[size_t(m_active)].mask.isNull() || m_layers[size_t(m_active)].lockAlpha
        || quint64(m_size.width()) * quint64(m_size.height()) > 16ull * 1024 * 1024)
        return false;
    quint64 planeBytes = 0;
    if (!DocumentBudget::planeBytes(m_size, 4, &planeBytes)
        || planeBytes > std::numeric_limits<quint64>::max() / 4
        || !DocumentBudget::fitsWithStaging(memoryFootprint(), planeBytes * 4, quint64(1024) * 1024 * 1024))
        return false;
    if (!beginLayerTransform())
        return false;
    // Starting mesh mode must not resample the artwork until the user moves a point.
    m_layers[size_t(m_active)].image = m_placeBeforeLayers[size_t(m_active)].image;
    recomposite(rect());
    m_meshPoints = meshRegularGrid(QRectF(QPointF(0,0), QSizeF(m_size)), pointsPerSide - 1, pointsPerSide - 1);
    if (m_meshPoints.isEmpty()) {
        endPlacement(false);
        return false;
    }
    m_meshPointsPerSide = pointsPerSide;
    m_meshTransforming = true;
    emit placementChanged();
    return true;
}

bool Document::setMeshPoint(int index, const QPointF &position)
{
    if (!m_placing || !m_meshTransforming || index < 0 || index >= m_meshPoints.size())
        return false;
    QVector<QPointF> candidate = m_meshPoints;
    candidate[index] = position;
    QImage result;
    if (!renderMesh(m_placeBeforeLayers[size_t(m_active)].image, m_size, m_meshPointsPerSide - 1, m_meshPointsPerSide - 1, candidate, &result))
        return false;
    m_layers[size_t(m_active)].image = std::move(result);
    m_meshPoints = std::move(candidate);
    recomposite(rect());
    emit placementChanged();
    return true;
}

void Document::setPlacement(const QPointF &center, double scale, double rotationDegrees, bool flipH, bool flipV)
{
    if (!m_placing || m_meshTransforming || !std::isfinite(center.x()) || !std::isfinite(center.y()) || !std::isfinite(scale)
        || !std::isfinite(rotationDegrees))
        return;
    // the centre may leave the picture a little, but the image can never be lost completely
    m_placeCenter = QPointF(std::clamp(center.x(), -0.25 * m_size.width(), 1.25 * m_size.width()),
                            std::clamp(center.y(), -0.25 * m_size.height(), 1.25 * m_size.height()));
    const double longest = std::max(m_placeSource.width(), m_placeSource.height());
    const double maxScale = 4.0 * std::max(m_size.width(), m_size.height()) / longest;
    const double minScale = std::min(1.0, 8.0 / longest);
    m_placeScale = std::clamp(scale, minScale, std::max(minScale, maxScale));
    double r = std::fmod(rotationDegrees, 360.0);
    if (r > 180.0)
        r -= 360.0;
    if (r < -180.0)
        r += 360.0;
    m_placeRotation = r;
    m_placeFlipH = flipH;
    m_placeFlipV = flipV;
    m_placePending = true;
    requestSettle(); // drawn once per frame, at the latest position
    emit placementChanged();
}

void Document::endPlacement(bool commit)
{
    if (!m_placing)
        return;
    if (m_placePending) {
        m_placePending = false;
        renderPlacement();
    }
    m_placing = false;
    m_meshTransforming = false;
    m_meshPoints.clear();
    if (commit) {
        touch(m_active);
        push(std::make_unique<LayerListCommand>(std::move(m_placeBeforeLayers), m_placeBeforeActive, m_layers, m_active,
                                                qint64(m_size.width()) * m_size.height() * 4));
        emit layersChanged();
    } else {
        m_layers = m_placeBeforeLayers;
        m_active = m_placeBeforeActive;
        structureChanged();
    }
    m_placeBeforeLayers.clear();
    m_placeSource = QImage();
    m_placeLevels.clear();
    m_placeLastRect = QRect();
    emit placementChanged();
}

// --- files ---------------------------------------------------------------------------

namespace {
const quint32 kDensityTag = 0x44504d31; // DPM1, optional v2 trailer ignored by older readers
const quint32 kMagic = 0x44525731; // "DRW1"
const quint32 kFormatVersion = 3; // keeps v3 raster compatibility; old vector data is converted on load
} // namespace

bool Document::save(QIODevice *device) const
{
    settle();
    if (!device || !device->isWritable())
        return false;
    QDataStream out(device);
    out.setVersion(QDataStream::Qt_6_0);
    out << kMagic << kFormatVersion;
    out << qint32(m_size.width()) << qint32(m_size.height());
    out << m_background << m_backgroundVisible << qint32(m_active) << qint32(layerCount());
    for (const Layer &l : m_layers) {
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        if (!l.vector && !l.image.save(&buffer, "PNG", 60))
            return false;
        out << l.name << l.opacity << l.visible << l.lockAlpha << qint32(l.blend) << png;
        QByteArray maskPng;
        if (!l.mask.isNull()) {
            QBuffer mb(&maskPng);
            mb.open(QIODevice::WriteOnly);
            if (!l.mask.save(&mb, "PNG", 60))
                return false;
        }
        out << l.clipped << !l.mask.isNull() << maskPng;
        out << false << qint32(0); // v3 compatibility fields; this version saves raster layers only
    }
    out << kDensityTag << qint32(m_composite.dotsPerMeterX()) << qint32(m_composite.dotsPerMeterY());
    return out.status() == QDataStream::Ok;
}

bool Document::load(QIODevice *device, QString *error)
{
    auto fail = [error](const QString &why) {
        if (error)
            *error = why;
        return false;
    };
    if (!device || !device->isReadable())
        return fail(QStringLiteral("The file could not be opened."));
    QDataStream in(device);
    in.setVersion(QDataStream::Qt_6_0);
    quint32 magic = 0, version = 0;
    in >> magic >> version;
    if (in.status() != QDataStream::Ok || magic != kMagic)
        return fail(QStringLiteral("This is not a Draw1 file."));
    if (version < 1 || version > kFormatVersion)
        return fail(QStringLiteral("This file was made by a newer version of Draw1."));
    qint32 w = 0, h = 0, active = 0, count = 0;
    QColor bg;
    bool bgVisible = true;
    in >> w >> h >> bg >> bgVisible >> active >> count;
    if (in.status() != QDataStream::Ok || w < 16 || h < 16 || w > kMaxDimension || h > kMaxDimension || count < 1
        || count > kMaxLayers || !bg.isValid())
        return fail(QStringLiteral("The file is damaged (bad header)."));

    std::vector<Layer> layers;
    bool convertedLegacyVector = false;
    qint64 conversionBytes = 0;
    for (int i = 0; i < count; ++i) {
        Layer l;
        qint32 blend = 0;
        QByteArray png;
        in >> l.name >> l.opacity >> l.visible >> l.lockAlpha >> blend >> png;
        if (in.status() != QDataStream::Ok)
            return fail(QStringLiteral("The file is damaged (layer %1).").arg(i + 1));
        QImage img;
        if (!png.isEmpty()) {
            if (!img.loadFromData(png, "PNG") || img.size() != QSize(w, h))
                return fail(QStringLiteral("The file is damaged (layer %1 pixels).").arg(i + 1));
            l.image = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        } else if (version < 3) {
            return fail(QStringLiteral("The file is damaged (layer %1 pixels).").arg(i + 1));
        }
        if (version >= 2) {
            bool hasMask = false;
            QByteArray maskPng;
            in >> l.clipped >> hasMask >> maskPng;
            if (in.status() != QDataStream::Ok)
                return fail(QStringLiteral("The file is damaged (layer %1).").arg(i + 1));
            if (hasMask) {
                QImage m;
                if (!m.loadFromData(maskPng, "PNG") || m.size() != QSize(w, h))
                    return fail(QStringLiteral("The file is damaged (layer %1 mask).").arg(i + 1));
                l.mask = m.convertToFormat(QImage::Format_Grayscale8);
            }
        }
        if (version >= 3) {
            qint32 countPaths = 0;
            qsizetype totalPoints = 0;
            in >> l.vector >> countPaths;
            if (in.status() != QDataStream::Ok || countPaths < 0 || countPaths > 10000
                || (l.vector && !png.isEmpty()) || (!l.vector && png.isEmpty())
                || (!l.vector && countPaths != 0))
                return fail(QStringLiteral("The file is damaged (layer %1 vector data).").arg(i + 1));
            for (int pathIndex = 0; pathIndex < countPaths; ++pathIndex) {
                VectorPath path;
                qint32 pointCount = 0;
                in >> path.color >> path.width >> pointCount;
                if (in.status() != QDataStream::Ok || !path.color.isValid()
                    || !std::isfinite(path.width) || path.width < 0.1 || path.width > 4096.0
                    || pointCount < 1 || pointCount > 200000 || (totalPoints += pointCount) > 1000000)
                    return fail(QStringLiteral("The file is damaged (layer %1 path).").arg(i + 1));
                path.points.reserve(pointCount);
                for (int pointIndex = 0; pointIndex < pointCount; ++pointIndex) {
                    QPointF point;
                    in >> point;
                    if (in.status() != QDataStream::Ok || !std::isfinite(point.x()) || !std::isfinite(point.y())
                        || std::abs(point.x()) > 32768 || std::abs(point.y()) > 32768)
                        return fail(QStringLiteral("The file is damaged (layer %1 path points).").arg(i + 1));
                    path.points.push_back(point);
                }
                l.paths.push_back(std::move(path));
            }
            if (l.vector) {
                const qint64 bytes = qint64(w) * qint64(h) * 4;
                if (bytes > 512LL * 1024 * 1024 || conversionBytes + bytes > 512LL * 1024 * 1024)
                    return fail(QStringLiteral("This old vector layer is too large to convert safely. Open it in the earlier Draw1 version and export a raster copy."));
                l.image = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
                if (l.image.isNull())
                    return fail(QStringLiteral("There is not enough memory to convert this old vector layer."));
                l.image.fill(Qt::transparent);
                QPainter painter(&l.image);
                painter.setRenderHint(QPainter::Antialiasing);
                for (const VectorPath &path : l.paths) {
                    painter.setPen(QPen(path.color, path.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    if (path.points.size() == 1) painter.drawPoint(path.points.front());
                    else painter.drawPolyline(path.points.constData(), path.points.size());
                }
                painter.end();
                l.paths.clear();
                l.vector = false;
                convertedLegacyVector = true;
                conversionBytes += bytes;
            }
        }
        l.id = nextLayerId();
        l.revision = nextRevision();
        l.name = l.name.left(64);
        l.opacity = std::clamp(l.opacity, 0.0, 1.0);
        l.blend = (blend >= 0 && blend < int(BlendMode::Count)) ? BlendMode(blend) : BlendMode::Normal;
        layers.push_back(l);
    }

    if (!layers.empty())
        layers.front().clipped = false; // nothing to clip to
    // Earlier Draw1 files embedded PNG layers without an explicit document density.
    int densityX = layers.front().image.dotsPerMeterX();
    int densityY = layers.front().image.dotsPerMeterY();
    if (!in.atEnd()) {
        quint32 tag = 0;
        in >> tag;
        if (tag == kDensityTag) {
            qint32 x = 0, y = 0;
            in >> x >> y;
            if (in.status() != QDataStream::Ok || x <= 0 || y <= 0)
                return fail(QStringLiteral("The file contains invalid print resolution."));
            densityX = x;
            densityY = y;
        }
    }
    reset(QSize(w, h), bg, false);
    m_composite.setDotsPerMeterX(densityX);
    m_composite.setDotsPerMeterY(densityY);
    m_layers = std::move(layers);
    m_layerCounter = count;
    m_backgroundVisible = bgVisible;
    m_active = std::clamp(int(active), 0, count - 1);
    structureChanged();
    emit backgroundChanged();
    m_modified = convertedLegacyVector;
    emit modifiedChanged();
    return true;
}

bool Document::loadFlatImage(const QImage &image)
{
    if (image.isNull() || image.width() > kMaxDimension || image.height() > kMaxDimension)
        return false;
    reset(image.size(), Qt::white, true);
    m_composite.setDotsPerMeterX(image.dotsPerMeterX());
    m_composite.setDotsPerMeterY(image.dotsPerMeterY());
    {
        QPainter p(&m_layers[0].image);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(0, 0, image.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    touch(0);
    structureChanged();
    return true;
}

} // namespace draw1
