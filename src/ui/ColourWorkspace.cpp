// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

#include "ColourWorkspace.h"
#include "Prefs.h"

#include <QColorSpace>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <array>

namespace {
constexpr int MaxPalettes = 24;
constexpr int MaxSwatches = 24;
constexpr int MaxNameLength = 48;
constexpr int ReferenceSwatches = 8;
constexpr qint64 MaxImagePixels = 24'000'000;
constexpr qint64 MaxImageBytes = 128 * 1024 * 1024;
constexpr int SampleSize = 160;

const QStringList DefaultTools{QStringLiteral("wheel"), QStringLiteral("picker"),
                               QStringLiteral("recent"), QStringLiteral("main"), QStringLiteral("palettes"), QStringLiteral("cmyk")};

struct Bucket {
    int count = 0;
    int red = 0;
    int green = 0;
    int blue = 0;
};

QString cleanName(const QString &name)
{
    return name.simplified().left(MaxNameLength);
}

QStringList representativeColours(const QImage &image, const draw1::CancellationToken &cancel)
{
    // Sixteen bins per channel combine nearby tones. Return each bin's average colour.
    std::array<Bucket, 4096> histogram{};
    for (int y = 0; y < image.height(); ++y) {
        if (cancel.isCancellationRequested())
            return {};
        const auto *row = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = row[x];
            if (qAlpha(pixel) < 128)
                continue;
            const int r = qRed(pixel), g = qGreen(pixel), b = qBlue(pixel);
            auto &bucket = histogram[(r >> 4) * 256 + (g >> 4) * 16 + (b >> 4)];
            ++bucket.count;
            bucket.red += r;
            bucket.green += g;
            bucket.blue += b;
        }
    }

    std::stable_sort(histogram.begin(), histogram.end(), [](const Bucket &a, const Bucket &b) {
        return a.count > b.count;
    });
    QList<QColor> colours;
    for (const auto &bucket : histogram) {
        if (!bucket.count || colours.size() == ReferenceSwatches)
            break;
        const QColor colour(bucket.red / bucket.count, bucket.green / bucket.count, bucket.blue / bucket.count);
        const bool similar = std::any_of(colours.cbegin(), colours.cend(), [&colour](const QColor &other) {
            const int r = colour.red() - other.red();
            const int g = colour.green() - other.green();
            const int b = colour.blue() - other.blue();
            return r * r + g * g + b * b <= 36 * 36;
        });
        if (!similar)
            colours.append(colour);
    }
    QStringList swatches;
    for (const auto &colour : colours)
        swatches.append(colour.name());
    return swatches;
}

draw1::TaskResult readReference(const QString &path, const draw1::CancellationToken &cancel)
{
    draw1::TaskResult result;
    const QFileInfo file(path);
    if (!file.isFile() || file.size() > MaxImageBytes) {
        result.error = ColourWorkspace::tr("Choose a readable image up to 128 MB.");
        return result;
    }
    QImageReader reader(path);
    const QByteArray format = reader.format();
    if (format != "png" && format != "jpeg" && format != "bmp" && format != "webp") {
        result.error = ColourWorkspace::tr("Choose a PNG, JPEG, BMP or WebP image.");
        return result;
    }
    const QSize size = reader.size();
    if (!size.isValid() || size.isEmpty()) {
        result.error = ColourWorkspace::tr("Could not read the reference image.");
        return result;
    }
    if (qint64(size.width()) * size.height() > MaxImagePixels || size.width() > 16384 || size.height() > 16384) {
        result.error = ColourWorkspace::tr("Choose a reference image no larger than 24 megapixels or 16,384 pixels on a side.");
        return result;
    }
    if (cancel.isCancellationRequested())
        return result;

    QSize sample = size;
    if (sample.width() > SampleSize || sample.height() > SampleSize) {
        sample.scale(SampleSize, SampleSize, Qt::KeepAspectRatio);
        sample = sample.expandedTo(QSize(1, 1));
        reader.setScaledSize(sample);
    }
    QImage image = reader.read();
    if (image.isNull()) {
        result.error = ColourWorkspace::tr("Could not read the reference image.");
        return result;
    }
    if (image.size() != sample)
        image = image.scaled(sample, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace(QColorSpace::SRgb))
        image.convertToColorSpace(QColorSpace::SRgb);
    const auto colours = representativeColours(image.convertToFormat(QImage::Format_ARGB32), cancel);
    if (colours.isEmpty()) {
        result.error = ColourWorkspace::tr("The reference image has no visible colours.");
        return result;
    }
    result.payload = colours;
    result.succeeded = true;
    return result;
}
}

ColourWorkspace::ColourWorkspace(Prefs *prefs, QObject *parent) : QObject(parent), m_prefs(prefs)
{
    load();
}

void ColourWorkspace::load()
{
    m_enabled = m_prefs->flag(QStringLiteral("colourWorkspace/enabled"), true);
    const auto savedOrder = m_prefs->value(QStringLiteral("colourWorkspace/order")).toStringList();
    for (const auto &tool : savedOrder) {
        if (DefaultTools.contains(tool) && !m_order.contains(tool))
            m_order.append(tool);
    }
    for (const auto &tool : DefaultTools) {
        if (!m_order.contains(tool))
            m_order.append(tool);
    }
    const auto savedHidden = m_prefs->value(QStringLiteral("colourWorkspace/hidden")).toStringList();
    for (const auto &tool : DefaultTools) {
        if (savedHidden.contains(tool))
            m_hidden.append(tool);
    }

    const auto json = m_prefs->value(QStringLiteral("colourWorkspace/palettes")).toByteArray();
    if (json.size() <= 64 * 1024) {
        const auto entries = QJsonDocument::fromJson(json).array();
        for (const auto &item : entries) {
            const auto entry = item.toObject();
            const auto name = cleanName(entry.value(QStringLiteral("name")).toString());
            if (name.isEmpty())
                continue;
            Palette palette{name, {}};
            for (const auto &raw : entry.value(QStringLiteral("swatches")).toArray()) {
                const QColor colour(raw.toString());
                if (colour.isValid() && !palette.swatches.contains(colour.name()))
                    palette.swatches.append(colour.name());
                if (palette.swatches.size() == MaxSwatches)
                    break;
            }
            m_palettes.append(std::move(palette));
            if (m_palettes.size() == MaxPalettes)
                break;
        }
    }
    if (!m_palettes.isEmpty())
        m_active = std::clamp(m_prefs->value(QStringLiteral("colourWorkspace/active"), 0).toInt(),
                              0, int(m_palettes.size()) - 1);
}

void ColourWorkspace::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    m_prefs->setValue(QStringLiteral("colourWorkspace/enabled"), m_enabled);
    if (!m_enabled && importing())
        m_worker.cancel(m_importId);
    emit enabledChanged();
}

void ColourWorkspace::saveTools()
{
    m_prefs->setValue(QStringLiteral("colourWorkspace/order"), m_order);
    m_prefs->setValue(QStringLiteral("colourWorkspace/hidden"), m_hidden);
    emit layoutChanged();
}

void ColourWorkspace::setToolShown(const QString &tool, bool shown)
{
    const bool currentlyShown = !m_hidden.contains(tool);
    if (!m_enabled || !DefaultTools.contains(tool) || shown == currentlyShown)
        return;
    if (shown)
        m_hidden.removeAll(tool);
    else
        m_hidden.append(tool);
    saveTools();
}

void ColourWorkspace::moveTool(const QString &tool, int to, bool showOnDrop)
{
    const int from = m_order.indexOf(tool);
    if (!m_enabled || from < 0 || to < 0 || to >= m_order.size())
        return;
    const bool shown = showOnDrop && m_hidden.removeAll(tool) > 0;
    if (from == to && !shown)
        return;
    m_order.move(from, to);
    saveTools();
}

void ColourWorkspace::resetTools()
{
    if (!m_enabled)
        return;
    m_order = DefaultTools;
    m_hidden.clear();
    saveTools();
}

QVariantList ColourWorkspace::palettes() const
{
    QVariantList palettes;
    for (const auto &palette : m_palettes)
        palettes.append(QVariantMap{{QStringLiteral("name"), palette.name},
                                    {QStringLiteral("swatches"), palette.swatches}});
    return palettes;
}

void ColourWorkspace::savePalettes()
{
    m_prefs->setValue(QStringLiteral("colourWorkspace/palettes"), QJsonDocument(QJsonArray::fromVariantList(palettes())).toJson(QJsonDocument::Compact));
    m_prefs->setValue(QStringLiteral("colourWorkspace/active"), m_active);
    emit palettesChanged();
}

void ColourWorkspace::setActiveIndex(int index)
{
    if (!m_enabled || index < 0 || index >= m_palettes.size() || index == m_active)
        return;
    m_active = index;
    m_prefs->setValue(QStringLiteral("colourWorkspace/active"), m_active);
    emit activeIndexChanged();
}

void ColourWorkspace::appendPalette(const QString &name, const QStringList &swatches)
{
    if (m_palettes.size() >= MaxPalettes) {
        emit message(tr("You can have up to %1 palettes.").arg(MaxPalettes));
        return;
    }
    m_palettes.append(Palette{name, swatches});
    m_active = int(m_palettes.size()) - 1;
    savePalettes();
    emit activeIndexChanged();
}

void ColourWorkspace::addPalette()
{
    if (!m_enabled)
        return;
    int number = 1;
    QString name;
    do {
        name = tr("Palette %1").arg(number++);
    } while (std::any_of(m_palettes.cbegin(), m_palettes.cend(), [&name](const Palette &palette) {
        return palette.name == name;
    }));
    appendPalette(name);
}

void ColourWorkspace::renamePalette(const QString &name)
{
    const auto cleaned = cleanName(name);
    if (!m_enabled || m_active < 0 || cleaned.isEmpty() || m_palettes[m_active].name == cleaned)
        return;
    m_palettes[m_active].name = cleaned;
    savePalettes();
}

void ColourWorkspace::removePalette()
{
    if (!m_enabled || m_active < 0)
        return;
    m_palettes.removeAt(m_active);
    m_active = std::min(m_active, int(m_palettes.size()) - 1);
    savePalettes();
    emit activeIndexChanged();
}

void ColourWorkspace::addSwatch(const QColor &colour)
{
    if (!m_enabled || m_active < 0 || !colour.isValid())
        return;
    auto &swatches = m_palettes[m_active].swatches;
    if (swatches.contains(colour.name()))
        return;
    if (swatches.size() >= MaxSwatches) {
        emit message(tr("This palette already has %1 swatches.").arg(MaxSwatches));
        return;
    }
    swatches.append(colour.name());
    savePalettes();
}

void ColourWorkspace::removeSwatch(int index)
{
    if (!m_enabled || m_active < 0 || index < 0 || index >= m_palettes[m_active].swatches.size())
        return;
    m_palettes[m_active].swatches.removeAt(index);
    savePalettes();
}

void ColourWorkspace::importReference(const QUrl &url)
{
    if (!m_enabled || importing() || !url.isLocalFile())
        return;
    if (m_palettes.size() >= MaxPalettes) {
        emit message(tr("You can have up to %1 palettes.").arg(MaxPalettes));
        return;
    }
    const QString path = url.toLocalFile();
    const QString name = cleanName(QFileInfo(path).completeBaseName());
    draw1::TaskSpec task;
    task.run = [path](const draw1::TaskContext &context, const draw1::ProgressCallback &) {
        return readReference(path, context.cancel);
    };
    task.completed = [this, name](draw1::TaskResult result) {
        m_importId = 0;
        emit importingChanged();
        if (!m_enabled || result.cancelled)
            return;
        if (const auto *swatches = std::any_cast<QStringList>(&result.payload); result.succeeded && swatches)
            appendPalette(name.isEmpty() ? tr("Reference image") : name, *swatches);
        else
            emit message(result.error.isEmpty() ? tr("Could not make swatches from the reference image.") : result.error);
    };
    m_importId = m_worker.submit(std::move(task));
    if (importing())
        emit importingChanged();
    else
        emit message(tr("Could not start making reference swatches."));
}
