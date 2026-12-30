// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
#include "PaperCanvas.h"
#include <QDataStream>
#include <QFile>
#include <QPageLayout>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#ifdef DRAW1_NATIVE_PRINT
#include <QPrintDialog>
#include <QPrinter>
#include <QPrinterInfo>
#endif
#include <cmath>
#include <memory>

namespace {
constexpr int tileSize = 512;
constexpr quint32 signatureV1 = 0x44315031; // D1P1, portrait only
constexpr quint32 signatureV2 = 0x44315032; // D1P2, explicit orientation
constexpr int maxStrokes = 250000;
constexpr int maxPoints = 16000000;
bool valid(const QString& sheet, int dpi)
{
    return (sheet == "A3" || sheet == "A2") && (dpi == 300 || dpi == 600 || dpi == 1200 || dpi == 2400);
}
QSize dimensions(const QString& sheet, int dpi, bool horizontal)
{
    QSize mm = sheet == "A3" ? QSize(297, 420) : QSize(420, 594);
    if (horizontal) mm.transpose();
    return { qRound(mm.width() * dpi / 25.4), qRound(mm.height() * dpi / 25.4) };
}
void segment(QPainter& p, QPointF a, QPointF b, QColor ink, qreal width)
{
    if (a == b) {
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawEllipse(a, width / 2, width / 2);
    } else {
        p.setPen(QPen(ink, width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
    }
}
struct Mark {
    int stroke;
    int point;
};
bool renderPage(QPagedPaintDevice& device, const QString& sheet, int dpi, bool horizontal, const QList<PaperCanvas::Stroke>& strokes)
{
    const QSize size = dimensions(sheet, dpi, horizontal);
    // One ordered list per touched tile. Split long diagonals for indexing only.
    QHash<QPoint, QList<Mark>> index;
    for (int s = 0; s < strokes.size(); ++s) {
        const auto& stroke = strokes[s];
        const int pad = (stroke.width + 1) / 2 + 1;
        for (int i = 0; i < stroke.points.size(); ++i) {
            const QPoint a = stroke.points[qMax(0, i - 1)], b = stroke.points[i];
            const int steps = 1 + qMax(qAbs(b.x() - a.x()), qAbs(b.y() - a.y())) / tileSize;
            QPoint last = a;
            for (int j = 1; j <= steps; ++j) {
                const QPoint next = a + ((b - a) * (double(j) / steps));
                const QRect area = QRect(last, next)
                                       .normalized()
                                       .adjusted(-pad, -pad, pad, pad)
                                       .intersected(QRect(QPoint(), size));
                for (int y = area.top() / tileSize; y <= area.bottom() / tileSize; ++y)
                    for (int x = area.left() / tileSize; x <= area.right() / tileSize; ++x) {
                        auto& marks = index[QPoint(x, y)];
                        if (marks.isEmpty() || marks.last().stroke != s || marks.last().point != i)
                            marks.append({ s, i });
                    }
                last = next;
            }
        }
    }
    {
        QPainter page;
        if (!page.begin(&device))
            return false;
        page.setRenderHint(QPainter::LosslessImageRendering);
        // Standard PDF page boxes may round the sheet size to whole points.
        // Preserve the native pixel pitch even on those pages.
        page.scale(qreal(device.logicalDpiX()) / dpi, qreal(device.logicalDpiY()) / dpi);
        for (auto it = index.cbegin(); it != index.cend(); ++it) {
            const QPoint corner = it.key() * tileSize;
            const QSize extent(
                qMin(tileSize, size.width() - corner.x()), qMin(tileSize, size.height() - corner.y()));
            QImage tile(extent, QImage::Format_RGB32);
            if (tile.isNull())
                return false;
            tile.fill(Qt::white);
            QPainter raster(&tile);
            raster.setRenderHint(QPainter::Antialiasing);
            for (const auto& mark : it.value()) {
                const auto& s = strokes[mark.stroke];
                QPointF a = s.points[qMax(0, mark.point - 1)] - corner;
                QPointF b = s.points[mark.point] - corner;
                // Raster engines have a limited coordinate range. Clip the centre line
                // outside a full pen width so its artificial caps remain off the tile.
                QPointF delta = b - a;
                double lo = 0, hi = 1;
                auto clip = [&](double pos, double step, double upper) {
                    const double lower = -s.width - 2;
                    upper += s.width + 2;
                    if (step == 0)
                        return pos >= lower && pos <= upper;
                    double first = (lower - pos) / step, last = (upper - pos) / step;
                    if (first > last)
                        std::swap(first, last);
                    lo = qMax(lo, first);
                    hi = qMin(hi, last);
                    return lo <= hi;
                };
                if (clip(a.x(), delta.x(), extent.width()) && clip(a.y(), delta.y(), extent.height()))
                    segment(
                        raster, a + lo * delta + QPointF(.5, .5), a + hi * delta + QPointF(.5, .5), s.ink, s.width);
            }
            raster.end();
            page.drawImage(QRect(corner, extent), tile);
        }
        if (!page.end())
            return false;
    }
    return true;
}
bool writePdf(const QString& path, const QString& sheet, int dpi, bool horizontal, const QList<PaperCanvas::Stroke>& strokes)
{
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    {
        QPdfWriter pdf(&out);
        pdf.setResolution(dpi);
        pdf.setCreator(QStringLiteral("Draw1 v" DRAW1_VERSION));
        pdf.setPageLayout(QPageLayout(QPageSize(sheet == "A3" ? QPageSize::A3 : QPageSize::A2),
            horizontal ? QPageLayout::Landscape : QPageLayout::Portrait, QMarginsF(), QPageLayout::Millimeter));
        if (!renderPage(pdf, sheet, dpi, horizontal, strokes))
            return false;
    }
    return out.commit();
}
}

PaperCanvas::~PaperCanvas()
{
    if (m_worker) {
        m_worker->wait();
        delete m_worker;
    }
}
QSize PaperCanvas::pixels() const { return dimensions(m_sheet, m_dpi, m_horizontal); }
qreal PaperCanvas::scale() const
{
    return qMax(0.00001, m_zoom * qMin(width() / pixels().width(), height() / pixels().height()));
}
QPointF PaperCanvas::origin() const
{
    return QPointF((width() - pixels().width() * scale()) / 2, (height() - pixels().height() * scale()) / 2)
        + m_pan;
}
QPoint PaperCanvas::native(QPointF view) const
{
    const QPointF pos = (view - origin()) / scale();
    return { qFloor(pos.x()), qFloor(pos.y()) };
}
bool PaperCanvas::start(const QString& paper, int resolution, bool horizontal)
{
    if (busy() || !valid(paper, resolution))
        return false;
    m_sheet = paper;
    m_dpi = resolution;
    m_horizontal = horizontal;
    m_count = m_saved = 0;
    m_pointCount = 0;
    m_strokes.clear();
    end();
    fit();
    emit changed();
    return true;
}
void PaperCanvas::fit()
{
    m_zoom = 1;
    m_pan = {};
    m_rebuildPreview = true;
    update();
}
void PaperCanvas::pan(QPointF delta)
{
    m_pan += delta;
    m_rebuildPreview = true;
    update();
}
void PaperCanvas::zoomAt(QPointF view, double factor)
{
    const QPointF anchor = (view - origin()) / scale();
    m_zoom = qBound(0.5, m_zoom * factor, 1024.);
    m_pan += view - (origin() + anchor * scale());
    m_rebuildPreview = true;
    update();
}
void PaperCanvas::begin(QPointF view, QColor ink, int penWidth)
{
    end();
    const QPoint pos = native(view);
    if (!QRect(QPoint(), pixels()).contains(pos) || !ink.isValid())
        return;
    if (m_count >= maxStrokes || m_pointCount >= maxPoints) {
        emit result(
            tr("This paper picture has reached its stroke storage limit. Save before starting another sheet."));
        return;
    }
    if (m_count < m_saved)
        m_saved = -1;
    m_strokes.resize(m_count);
    ink.setAlpha(255);
    m_strokes.append({ ink, qBound(1, penWidth, 512), { pos } });
    ++m_pointCount;
    ++m_count;
    m_drawing = true;
    update();
    emit changed();
}
void PaperCanvas::extend(QPointF view)
{
    if (!m_drawing)
        return;
    const QPoint pos = native(view);
    if (!QRect(QPoint(), pixels()).contains(pos)) {
        end();
        return;
    }
    if (m_pointCount >= maxPoints) {
        end();
        emit result(tr("The stroke storage limit has been reached. You can save the picture."));
        return;
    }
    if (pos != m_strokes.last().points.last()) {
        m_strokes.last().points.append(pos);
        ++m_pointCount;
        update();
    }
}
void PaperCanvas::undo()
{
    end();
    if (canUndo()) {
        m_pointCount -= m_strokes.at(--m_count).points.size();
        m_rebuildPreview = true;
        update();
        emit changed();
    }
}
void PaperCanvas::redo()
{
    end();
    if (canRedo()) {
        m_pointCount += m_strokes.at(m_count++).points.size();
        update();
        emit changed();
    }
}
void PaperCanvas::paint(QPainter* p)
{
    const qreal ratio = scale();
    const QPointF top = origin();
    const QRectF paper(top, QSizeF(pixels()) * ratio);
    const qreal dpr = p->device()->devicePixelRatioF();
    const QSize viewport(qCeil(width() * dpr), qCeil(height() * dpr));
    if (viewport.isEmpty())
        return;
    if (m_preview.size() != viewport || m_preview.devicePixelRatio() != dpr) {
        m_preview = QImage(viewport, QImage::Format_RGB32);
        m_preview.setDevicePixelRatio(dpr);
        m_rebuildPreview = true;
    }
    if (m_preview.isNull())
        return;
    if (m_rebuildPreview) {
        m_preview.fill(QColor("#383a40"));
        QPainter base(&m_preview);
        base.fillRect(paper.intersected(boundingRect()), Qt::white);
        m_cachedStroke = 0;
        m_cachedPoints = 0;
        m_rebuildPreview = false;
    }
    QPainter ink(&m_preview);
    ink.setClipRect(paper.intersected(boundingRect()));
    ink.setRenderHint(QPainter::Antialiasing);
    for (int i = m_cachedStroke; i < m_count; ++i) {
        const auto& s = m_strokes.at(i);
        for (int j = (i == m_cachedStroke ? m_cachedPoints : 0); j < s.points.size(); ++j) {
            const auto at = [&](int n) { return top + (QPointF(s.points[n]) + QPointF(.5, .5)) * ratio; };
            segment(ink, at(qMax(0, j - 1)), at(j), s.ink, s.width * ratio);
        }
        m_cachedStroke = i;
        m_cachedPoints = int(s.points.size());
    }
    ink.end();
    p->drawImage(QPointF(), m_preview);
}
bool PaperCanvas::save(const QUrl& url)
{
    QSaveFile out(url.toLocalFile());
    if (!out.open(QIODevice::WriteOnly))
        return false;
    QDataStream ds(&out);
    ds << signatureV2 << quint16(m_sheet == "A2" ? 2 : 3) << quint16(m_dpi)
       << quint8(m_horizontal ? 1 : 0) << quint32(m_count);
    qint64 total = 0;
    for (int i = 0; i < m_count; ++i) {
        const auto& s = m_strokes.at(i);
        total += s.points.size();
        if (total > maxPoints)
            return false;
        ds << quint32(s.ink.rgb()) << quint16(s.width) << quint32(s.points.size());
        for (QPoint pt : s.points)
            ds << quint16(pt.x()) << quint16(pt.y());
    }
    if (ds.status() != QDataStream::Ok || !out.commit())
        return false;
    m_saved = m_count;
    emit changed();
    return true;
}
bool PaperCanvas::load(const QUrl& url)
{
    if (busy())
        return false;
    QFile in(url.toLocalFile());
    if (!in.open(QIODevice::ReadOnly) || in.size() > 256LL * 1024 * 1024)
        return false;
    QDataStream ds(&in);
    quint32 magic, count;
    quint16 paper, dpi;
    quint8 horizontal = 0;
    ds >> magic >> paper >> dpi;
    if (magic == signatureV2) ds >> horizontal;
    ds >> count;
    const QString sheet = paper == 2 ? "A2" : "A3";
    if ((magic != signatureV1 && magic != signatureV2) || horizontal > 1
        || (paper != 2 && paper != 3) || !valid(sheet, dpi) || count > maxStrokes
        || qint64(count) * 14 > in.bytesAvailable())
        return false;
    const QRect bounds(QPoint(), dimensions(sheet, dpi, horizontal != 0));
    QList<Stroke> loaded;
    qint64 total = 0;
    for (quint32 i = 0; i < count; ++i) {
        quint32 rgb, n;
        quint16 width;
        ds >> rgb >> width >> n;
        total += n;
        if (!width || width > 512 || !n || total > maxPoints || qint64(n) * 4 > in.bytesAvailable())
            return false;
        Stroke s { QColor::fromRgb(rgb), width, {} };
        s.points.reserve(n);
        for (quint32 j = 0; j < n; ++j) {
            quint16 x, y;
            ds >> x >> y;
            if (!bounds.contains(x, y))
                return false;
            s.points.append({ x, y });
        }
        loaded.append(std::move(s));
    }
    if (!in.atEnd() || ds.status() != QDataStream::Ok)
        return false;
    start(sheet, dpi, horizontal != 0);
    m_strokes = std::move(loaded);
    m_count = m_saved = int(m_strokes.size());
    m_pointCount = total;
    update();
    emit changed();
    return true;
}
bool PaperCanvas::nativePrintAvailable() const
{
#ifdef DRAW1_NATIVE_PRINT
    return true;
#else
    return false;
#endif
}
void PaperCanvas::printSheet()
{
#ifdef DRAW1_NATIVE_PRINT
    if (busy())
        return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setFullPage(true);
    const auto paper = m_sheet == "A3" ? QPageSize::A3 : QPageSize::A2;
    printer.setPageSize(QPageSize(paper));
    printer.setPageOrientation(m_horizontal ? QPageLayout::Landscape : QPageLayout::Portrait);
    printer.setResolution(m_dpi);
    QPrintDialog dialog(&printer);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const auto supported = QPrinterInfo(printer).supportedResolutions();
    if (printer.pageLayout().pageSize().id() != paper
        || printer.pageLayout().orientation() != (m_horizontal ? QPageLayout::Landscape : QPageLayout::Portrait)
        || (!supported.isEmpty() && !supported.contains(m_dpi))) {
        emit result(tr(
            "The printer settings do not support this sheet at %1 DPI. Choose a matching printer or use Print PDF.")
                .arg(m_dpi));
        return;
    }
    printer.setFullPage(true);
    printer.setResolution(m_dpi);
    if (printer.resolution() != m_dpi) {
        emit result(tr("The selected driver could not use %1 DPI.").arg(m_dpi));
        return;
    }
    try {
        emit result(renderPage(printer, m_sheet, m_dpi, m_horizontal, m_strokes.mid(0, m_count)) ? tr("Page sent to printer.")
                                                                                   : tr("Printing failed."));
    } catch (const std::bad_alloc&) {
        emit result(tr("Insufficient memory to print."));
    }
#endif
}
bool PaperCanvas::printPdf(const QUrl& url)
{
    if (busy() || !url.isLocalFile())
        return false;
    auto ok = std::make_shared<bool>(false);
    m_worker = QThread::create(
        [ok, path = url.toLocalFile(), sheet = m_sheet, dpi = m_dpi, horizontal = m_horizontal, strokes = m_strokes.mid(0, m_count)] {
            try {
                *ok = writePdf(path, sheet, dpi, horizontal, strokes);
            } catch (const std::bad_alloc&) {
                *ok = false;
            }
        });
    connect(m_worker, &QThread::finished, this, [this, ok] {
        m_worker->deleteLater();
        m_worker = nullptr;
        emit changed();
        emit result(*ok ? tr("Print PDF saved.") : tr("Print PDF failed. Check available disk space and memory."));
    });
    m_worker->start();
    emit changed();
    return true;
}
