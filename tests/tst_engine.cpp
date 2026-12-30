// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
// Automated checks for the painting engine (no window needed).
#include "core/BrushEngine.h"
#include "core/Document.h"
#include "core/DocumentBudget.h"
#include "core/MeshTransform.h"
#include "core/Greyscale.h"
#include "core/PenTilt.h"
#include "core/CheckerStencil.h"
#include "core/AdjustableGrid.h"
#include "core/GridPatch.h"
#include "core/StrokeShaper.h"
#include "core/Surfaces.h"

#include <QBuffer>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QSet>
#include <QtTest>

#include <functional>
#include <limits>

#include <cmath>

using namespace draw1;

static BrushPreset brush(const QString &id)
{
    for (const BrushPreset &b : defaultBrushes()) {
        if (b.id == id)
            return b;
    }
    return BrushPreset();
}

static void drawLine(Document &doc, const BrushPreset &b, QPointF a, QPointF c, const QColor &col = Qt::black,
                     StrokeOptions opt = StrokeOptions(), double pressure = 1.0)
{
    BrushEngine e;
    QVERIFY(e.begin(&doc, b, col, opt));
    for (int i = 0; i <= 20; ++i)
        e.addPoint(a + (c - a) * (i / 20.0), pressure);
    e.end();
}

class EngineTest : public QObject
{
    Q_OBJECT
private slots:
    void legacyVectorLayerOpensAsRaster()
    {
        QByteArray bytes;
        QBuffer output(&bytes); QVERIFY(output.open(QIODevice::WriteOnly));
        QDataStream out(&output); out.setVersion(QDataStream::Qt_6_0);
        QImage pixels(128, 128, QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        QByteArray png;
        QBuffer pngBuffer(&png); QVERIFY(pngBuffer.open(QIODevice::WriteOnly));
        QVERIFY(pixels.save(&pngBuffer, "PNG"));
        out << quint32(0x44525731) << quint32(3) << qint32(128) << qint32(128)
            << QColor(Qt::white) << true << qint32(0) << qint32(1)
            << QStringLiteral("Legacy vector") << 1.0 << true << false << qint32(0) << QByteArray()
            << false << false << QByteArray()
            << true << qint32(1)
            << QColor(Qt::red) << 6.0 << qint32(2) << QPointF(10, 10) << QPointF(100, 10);
        output.close();
        Document restored;
        QBuffer input(&bytes); QVERIFY(input.open(QIODevice::ReadOnly));
        QString error;
        QVERIFY2(restored.load(&input, &error), qPrintable(error));
        QVERIFY(!restored.layer(0).vector);
        QVERIFY(restored.layer(0).paths.isEmpty());
        QVERIFY(restored.modified());
        QVERIFY(restored.composite().pixelColor(50, 10).red() > 200);
        QByteArray converted;
        QBuffer convertedOut(&converted); QVERIFY(convertedOut.open(QIODevice::WriteOnly));
        QVERIFY(restored.save(&convertedOut));
        Document reopened;
        QBuffer convertedIn(&converted); QVERIFY(convertedIn.open(QIODevice::ReadOnly));
        QVERIFY2(reopened.load(&convertedIn, &error), qPrintable(error));
        QVERIFY(!reopened.layer(0).vector);
        QVERIFY(reopened.composite().pixelColor(50, 10).red() > 200);
    }
    void adjustableGridFillStaysInsideWavedRotatedCell()
    {
        Document doc(QSize(128,128), Qt::white); QVERIFY(doc.addLayer());
        const int index = doc.activeIndex(); const QImage before = doc.layer(index).image;
        AdjustableGridOptions o; o.cellWidth = 24; o.cellHeight = 24; o.lineWidth = 1;
        o.angleDegrees = 25; o.waveAmplitude = 6; o.wavePeriod = 96;
        QImage grid; QCOMPARE(renderAdjustableGrid(before, QImage(), o, grid), AdjustableGridStatus::Succeeded);
        QVERIFY(doc.applyPatternResult(doc.layer(index).id, before.cacheKey(), grid));
        QPoint seed(-1,-1);
        for (int y=60; y<68 && seed.x()<0; ++y) for (int x=60; x<68; ++x)
            if (grid.pixelColor(x,y).alpha() == 0) { seed = QPoint(x,y); break; }
        QVERIFY(seed.x() >= 0);
        QVERIFY(!doc.floodFill(seed, Qt::red, 0, false).isEmpty());
        const QImage filled = doc.layer(index).image; int red = 0;
        for (int y=0; y<128; ++y) for (int x=0; x<128; ++x) {
            const QColor c = filled.pixelColor(x,y);
            if (c.red() > 220 && c.green() < 20 && c.blue() < 20 && c.alpha() == 255) ++red;
        }
        QVERIFY2(red > 50 && red < 1200, qPrintable(QString("Unexpected filled area: %1 pixels").arg(red)));
        doc.undo(); QCOMPARE(doc.layer(index).image, grid);
    }
    void adjustableGridGeometryAndSafety()
    {
        QImage source(64, 64, QImage::Format_ARGB32_Premultiplied); source.fill(Qt::transparent);
        AdjustableGridOptions o; o.cellWidth = 16; o.cellHeight = 16; o.lineWidth = 1; o.color = Qt::black;
        QImage straight, waved, rotated;
        QCOMPARE(renderAdjustableGrid(source, QImage(), o, straight), AdjustableGridStatus::Succeeded);
        QCOMPARE(straight.pixelColor(24,24).alpha(), 0);
        o.waveAmplitude = 8; o.wavePeriod = 64;
        QCOMPARE(renderAdjustableGrid(source, QImage(), o, waved), AdjustableGridStatus::Succeeded);
        QVERIFY(waved != straight);
        o.angleDegrees = 35;
        QCOMPARE(renderAdjustableGrid(source, QImage(), o, rotated), AdjustableGridStatus::Succeeded);
        QVERIFY(rotated != waved);
        QImage mask(source.size(), QImage::Format_Grayscale8); mask.fill(0);
        for (int y = 0; y < 64; ++y) for (int x = 0; x < 32; ++x) mask.scanLine(y)[x] = 255;
        QImage limited;
        QCOMPARE(renderAdjustableGrid(source, mask, o, limited), AdjustableGridStatus::Succeeded);
        for (int y = 0; y < 64; ++y) for (int x = 32; x < 64; ++x) QCOMPARE(limited.pixelColor(x,y).alpha(), 0);
        const QImage saved = limited;
        QCOMPARE(renderAdjustableGrid(source, mask, o, limited, [] { return true; }), AdjustableGridStatus::Cancelled);
        QCOMPARE(limited, saved);
        QVERIFY(adjustableGridWithinWorkLimit(QSize(64,64), o));
        AdjustableGridOptions dense = o; dense.cellWidth = 4; dense.cellHeight = 4; dense.wavePeriod = 32;
        QVERIFY(!adjustableGridWithinWorkLimit(QSize(4096,4096), dense));
        o.wavePeriod = 0;
        QCOMPARE(renderAdjustableGrid(source, mask, o, limited), AdjustableGridStatus::Invalid);
        QCOMPARE(limited, saved);
    }
    void gridFillUnderLineLayerKeepsFeathering()
    {
        Document doc(QSize(32, 32), Qt::white);
        QVERIFY(doc.addLayer());
        const int lineIndex = doc.activeIndex();
        const QImage before = doc.layer(lineIndex).image;
        GridPatchOptions options; options.style = GridPatchStyle::Grid;
        options.cellWidth = 8; options.cellHeight = 8; options.lineWidth = 1; options.lineColor = Qt::black;
        QImage grid;
        QCOMPARE(renderGridPatch(before, QImage(), options, grid), GridPatchStatus::Succeeded);
        QVERIFY(doc.applyPatternResult(doc.layer(lineIndex).id, before.cacheKey(), grid));
        doc.setActiveIndex(lineIndex - 1);
        QVERIFY(!doc.floodFill(QPoint(4,4), QColor(Qt::red), 0, true).isEmpty());
        QCOMPARE(doc.layer(lineIndex - 1).image.pixelColor(4,4), QColor(Qt::red));
        QCOMPARE(doc.layer(lineIndex - 1).image.pixelColor(8,4).alpha(), 128);
        QCOMPARE(doc.composite().pixelColor(8,4), QColor(Qt::black));
        QCOMPARE(doc.layer(lineIndex - 1).image.pixelColor(12,4).alpha(), 0);
    }
    void plainGridCanFillOneCellWithoutFillingNeighbours()
    {
        Document doc(QSize(32, 32), Qt::white);
        QVERIFY(doc.addLayer());
        const int index = doc.activeIndex();
        const QImage before = doc.layer(index).image;
        GridPatchOptions options; options.style = GridPatchStyle::Grid;
        options.cellWidth = 8; options.cellHeight = 8; options.lineWidth = 1; options.lineColor = Qt::black;
        QImage grid;
        QCOMPARE(renderGridPatch(before, QImage(), options, grid), GridPatchStatus::Succeeded);
        QVERIFY(doc.applyPatternResult(doc.layer(index).id, before.cacheKey(), grid));
        QVERIFY(!doc.floodFill(QPoint(4,4), QColor(Qt::red), 0, false).isEmpty());
        QCOMPARE(doc.layer(index).image.pixelColor(4,4), QColor(Qt::red));
        QCOMPARE(doc.layer(index).image.pixelColor(12,4).alpha(), 0);
        QCOMPARE(doc.layer(index).image.pixelColor(8,4), QColor(Qt::black));
        doc.undo();
        QCOMPARE(doc.layer(index).image, grid);
    }
    void checkerStencilConfinesBrushAndUndoRestoresSelection()
    {
        Document doc(QSize(32, 32), Qt::white);
        QVERIFY(doc.addLayer());
        const QImage before = doc.layer(doc.activeIndex()).image;
        QImage mask;
        QCOMPARE(makeCheckerStencil(QSize(32,32), QSize(8,8), QPoint(), false, QImage(), mask), CheckerStatus::Succeeded);
        QVERIFY(doc.applySelectionMask(mask));
        QVERIFY(doc.selectionModel().active());
        drawLine(doc, brush(QStringLiteral("inkpen")), QPointF(2, 4), QPointF(29, 4), Qt::black);
        const QImage painted = doc.layer(doc.activeIndex()).image;
        QVERIFY(painted.pixelColor(4, 4).alpha() > 0);
        QCOMPARE(painted.pixelColor(12, 4).alpha(), 0);
        QVERIFY(painted.pixelColor(20, 4).alpha() > 0);
        doc.undo(); QCOMPARE(doc.layer(doc.activeIndex()).image, before);
        doc.undo(); QVERIFY(!doc.selectionModel().active());
        doc.redo(); QVERIFY(doc.selectionModel().active());
        QCOMPARE(doc.selectionModel().maskSnapshot(), mask);
    }
    void checkerStencilAlternatesIntersectsAndCancels()
    {
        QImage limit(16, 16, QImage::Format_Grayscale8); limit.fill(0);
        for (int y = 0; y < 16; ++y) for (int x = 0; x < 12; ++x) limit.scanLine(y)[x] = 255;
        limit.scanLine(2)[2] = 128;
        QImage mask;
        QCOMPARE(makeCheckerStencil(QSize(16, 16), QSize(4, 4), QPoint(0, 0), false, limit, mask), CheckerStatus::Succeeded);
        QCOMPARE(int(mask.constScanLine(2)[2]), 128);
        QCOMPARE(int(mask.constScanLine(2)[6]), 0);
        QCOMPARE(int(mask.constScanLine(6)[6]), 255);
        QCOMPARE(int(mask.constScanLine(2)[14]), 0);
        const QImage before = mask;
        QCOMPARE(makeCheckerStencil(QSize(16, 16), QSize(4, 4), QPoint(0, 0), false, limit, mask, [] { return true; }), CheckerStatus::Cancelled);
        QCOMPARE(mask, before);
        QCOMPARE(makeCheckerStencil(QSize(16, 16), QSize(0, 4), QPoint(), false, limit, mask), CheckerStatus::Invalid);
        QCOMPARE(mask, before);
    }
    void penTiltMappingHandlesRotationAndMissingInput()
    {
        PenTilt mapped;
        QVERIFY(mapPenTilt(false, 30.0, 0.0, QTransform(), mapped));
        QVERIFY(!mapped.available);
        QVERIFY(mapPenTilt(true, 0.0, 0.0, QTransform(), mapped));
        QVERIFY(mapped.available); QCOMPARE(mapped.strength, 0.0);
        QVERIFY(mapPenTilt(true, 30.0, 0.0, QTransform(), mapped));
        QVERIFY(qAbs(mapped.strength - 0.5) < 1e-9);
        QVERIFY(qAbs(mapped.direction.x() - 1.0) < 1e-9);
        QTransform rotate; rotate.rotate(90);
        QVERIFY(mapPenTilt(true, 30.0, 0.0, rotate, mapped));
        QVERIFY(qAbs(mapped.direction.x()) < 1e-9);
        QVERIFY(qAbs(mapped.direction.y() + 1.0) < 1e-9);
        const PenTilt unchanged = mapped;
        QVERIFY(!mapPenTilt(true, std::numeric_limits<double>::quiet_NaN(), 0.0, QTransform(), mapped));
        QCOMPARE(mapped.direction, unchanged.direction);
        QTransform singular; singular.scale(0, 0);
        QVERIFY(!mapPenTilt(true, 10.0, 0.0, singular, mapped));
    }
    void gridPatchPolygonSideCountsAndGaps()
    {
        QImage source(96, 96, QImage::Format_ARGB32_Premultiplied); source.fill(Qt::transparent);
        GridPatchOptions o; o.cellWidth = 24; o.cellHeight = 24; o.lineWidth = 0;
        o.palette = {QColor(Qt::red), QColor(Qt::blue)};
        QImage image;
        o.style = GridPatchStyle::Hexagons;
        QCOMPARE(renderGridPatch(source, QImage(), o, image), GridPatchStatus::Succeeded);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                QCOMPARE(image.pixelColor(x, y).alpha(), 255);
        o.style = GridPatchStyle::Polygons; o.sides = 5; o.gap = 4;
        QCOMPARE(renderGridPatch(source, QImage(), o, image), GridPatchStatus::Succeeded);
        QCOMPARE(image.pixelColor(12, 12).alpha(), 255);
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        for (int n = 3; n <= 12; ++n) {
            o.sides = n;
            QCOMPARE(renderGridPatch(source, QImage(), o, image), GridPatchStatus::Succeeded);
            QCOMPARE(image.pixelColor(12, 12).alpha(), 255);
            QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        }
        const QImage saved = image;
        o.sides = 13;
        QCOMPARE(renderGridPatch(source, QImage(), o, image), GridPatchStatus::Invalid);
        QCOMPARE(image, saved);
    }
    void gridPatchCommitUndoAndStaleSafety()
    {
        Document doc(QSize(16, 16), Qt::white);
        QVERIFY(doc.addLayer());
        const int id = doc.layer(doc.activeIndex()).id;
        const QImage before = doc.layer(doc.activeIndex()).image;
        GridPatchOptions o; o.cellWidth = 8; o.cellHeight = 8;
        QImage result;
        QCOMPARE(renderGridPatch(before, QImage(), o, result), GridPatchStatus::Succeeded);
        QVERIFY(doc.applyPatternResult(id, before.cacheKey(), result));
        QCOMPARE(doc.layer(doc.activeIndex()).image, result);
        doc.undo(); QCOMPARE(doc.layer(doc.activeIndex()).image, before);
        doc.redo(); QCOMPARE(doc.layer(doc.activeIndex()).image, result);
        QVERIFY(!doc.applyPatternResult(id, before.cacheKey(), result));
    }
    void gridPatchRasterAndCancellation()
    {
        QImage source(16, 16, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        GridPatchOptions options;
        options.cellWidth = 8; options.cellHeight = 8;
        options.palette = { QColor(Qt::red), QColor(Qt::blue) };
        options.lineColor = QColor(Qt::black); options.lineWidth = 1;
        QImage result;
        options.style = GridPatchStyle::Grid;
        QCOMPARE(renderGridPatch(source, QImage(), options, result), GridPatchStatus::Succeeded);
        QCOMPARE(result.pixelColor(0, 4), QColor(Qt::black));
        QCOMPARE(result.pixelColor(4, 4).alpha(), 0);
        options.style = GridPatchStyle::Rectangles;
        QCOMPARE(renderGridPatch(source, QImage(), options, result), GridPatchStatus::Succeeded);
        QCOMPARE(result.pixelColor(4, 4), QColor(Qt::red));
        QCOMPARE(result.pixelColor(12, 4), QColor(Qt::blue));
        options.style = GridPatchStyle::Triangles;
        QCOMPARE(renderGridPatch(source, QImage(), options, result), GridPatchStatus::Succeeded);
        QVERIFY(result.pixelColor(2, 2) != result.pixelColor(6, 6));
        QCOMPARE(result.pixelColor(4, 4), QColor(Qt::black));
        QImage mask(source.size(), QImage::Format_Grayscale8); mask.fill(0);
        for (int y = 0; y < mask.height(); ++y) for (int x = 0; x < 8; ++x) mask.scanLine(y)[x] = 255;
        QCOMPARE(renderGridPatch(source, mask, options, result), GridPatchStatus::Succeeded);
        QCOMPARE(result.pixelColor(12, 4).alpha(), 0);
        const QImage preserved = result;
        QCOMPARE(renderGridPatch(source, mask, options, result, [] { return true; }), GridPatchStatus::Cancelled);
        QCOMPARE(result, preserved);
        options.cellWidth = 0;
        QCOMPARE(renderGridPatch(source, mask, options, result), GridPatchStatus::Invalid);
        QCOMPARE(result, preserved);
    }
    void greyscaleLayerCommitIsUndoableAndRejectsStaleResults()
    {
        Document doc(QSize(32, 32), Qt::white);
        QVERIFY(doc.addLayer());
        drawLine(doc, brush(QStringLiteral("inkpen")), QPointF(4, 12), QPointF(27, 12), QColor(220, 20, 50));
        const int index = doc.activeIndex();
        const int id = doc.layer(index).id;
        const QImage before = doc.layer(index).image;
        QImage grey;
        bool changed = false;
        QCOMPARE(convertLayerToGreyscale(before, grey, changed), GreyscaleStatus::Succeeded);
        QVERIFY(changed);
        QVERIFY(doc.applyGreyscaleResult(id, before.cacheKey(), grey));
        QCOMPARE(doc.layer(index).image, grey);
        doc.undo();
        QCOMPARE(doc.layer(index).image, before);
        doc.redo();
        QCOMPARE(doc.layer(index).image, grey);
        drawLine(doc, brush(QStringLiteral("inkpen")), QPointF(4, 20), QPointF(27, 20), QColor(0, 100, 220));
        const QImage edited = doc.layer(index).image;
        QVERIFY(!doc.applyGreyscaleResult(id, before.cacheKey(), grey));
        QCOMPARE(doc.layer(index).image, edited);
    }
    void greyscaleConversionPreservesAlphaAndCancellationIsAtomic()
    {
        QImage source(2, 2, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        source.setPixelColor(0, 0, QColor(240, 20, 40, 128));
        source.setPixelColor(1, 0, QColor(20, 200, 30, 255));
        QImage result;
        bool changed = false;
        QCOMPARE(convertLayerToGreyscale(source, result, changed), GreyscaleStatus::Succeeded);
        QVERIFY(changed);
        QCOMPARE(result.pixelColor(0, 0).alpha(), 128);
        QCOMPARE(result.pixelColor(0, 0).red(), result.pixelColor(0, 0).green());
        QCOMPARE(result.pixelColor(0, 0).red(), result.pixelColor(0, 0).blue());
        QCOMPARE(result.pixelColor(1, 1).alpha(), 0);
        const QImage before = result;
        changed = false;
        QCOMPARE(convertLayerToGreyscale(source, result, changed, [] { return true; }), GreyscaleStatus::Cancelled);
        QCOMPARE(result, before);
        QVERIFY(!changed);
        const QImage invalid(2, 2, QImage::Format_Grayscale8);
        QCOMPARE(convertLayerToGreyscale(invalid, result, changed), GreyscaleStatus::Invalid);
        QCOMPARE(result, before);
        QImage invalidPixel(1, 1, QImage::Format_ARGB32_Premultiplied);
        invalidPixel.setPixel(0, 0, qRgba(255, 0, 0, 1));
        QCOMPARE(convertLayerToGreyscale(invalidPixel, result, changed), GreyscaleStatus::Invalid);
        QCOMPARE(result, before);
    }
    void meshSupportsDenseGridAndRejectsInvalidSizes()
    {
        Document doc(QSize(90, 90), Qt::white);
        drawLine(doc, brush(QStringLiteral("inkpen")), QPointF(10, 45), QPointF(80, 45));
        const QImage before = doc.layer(0).image.copy();
        QVERIFY(!doc.beginMeshTransform(2));
        QVERIFY(!doc.beginMeshTransform(32));
        QVERIFY(doc.beginMeshTransform(31));
        QCOMPARE(doc.meshPoints().size(), 961);
        QVERIFY(doc.setMeshPoint(480, QPointF(46, 46)));
        QVERIFY(doc.layer(0).image != before);
        doc.endPlacement(true);
        doc.undo();
        QCOMPARE(doc.layer(0).image, before);
    }

    void meshDenseTimingSample()
    {
        QImage image(1920, 1080, QImage::Format_ARGB32_Premultiplied);
        QVERIFY(!image.isNull());
        image.fill(QColor(80, 100, 140));
        QVector<QPointF> points = meshRegularGrid(QRectF(0, 0, 1920, 1080), 30, 30);
        points[480] += QPointF(3, 3);
        QImage result;
        QElapsedTimer timer;
        timer.start();
        QVERIFY(renderMesh(image, image.size(), 30, 30, points, &result));
        qInfo() << "mesh 961-point render elapsed milliseconds:" << timer.elapsed();
    }
    void meshIdentityAndInvalidGeometry()
    {
        QImage source(12, 12, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        source.setPixelColor(5, 6, QColor(240, 20, 30, 255));
        const QVector<QPointF> points = meshRegularGrid(QRectF(0, 0, 12, 12), 3, 3);
        QImage result;
        QVERIFY(renderMesh(source, QSize(12, 12), 3, 3, points, &result));
        QCOMPARE(result, source);
        QVector<QPointF> bad = points;
        bad[5] = QPointF(std::numeric_limits<double>::quiet_NaN(), 1.0);
        const QImage before = result;
        QVERIFY(!renderMesh(source, QSize(12, 12), 3, 3, bad, &result));
        QCOMPARE(result, before);
        bad = points;
        bad[5] = QPointF(30, 30);
        QVERIFY(!renderMesh(source, QSize(12, 12), 3, 3, bad, &result));
        QCOMPARE(result, before);
    }

    void meshDeformsWithoutInteriorTransparentSeams()
    {
        QImage source(60, 60, QImage::Format_ARGB32_Premultiplied);
        source.fill(QColor(220, 40, 20));
        source.setPixelColor(30, 30, QColor(20, 40, 220));
        QVector<QPointF> points = meshRegularGrid(QRectF(0, 0, 60, 60), 3, 3);
        points[5] += QPointF(5, 4);
        QImage result;
        QVERIFY(renderMesh(source, source.size(), 3, 3, points, &result));
        QVERIFY(result != source);
        for (int y = 1; y < 59; ++y)
            for (int x = 1; x < 59; ++x)
                QCOMPARE(qAlpha(result.pixel(x, y)), 255);
    }

    void meshTransactionCancelsAndUndoRestoresPixels()
    {
        Document doc(QSize(60, 60), Qt::white);
        drawLine(doc, brush(QStringLiteral("inkpen")), QPointF(10, 25), QPointF(50, 25));
        const QImage before = doc.layer(0).image.copy();
        QVERIFY(doc.beginMeshTransform());
        QVERIFY(!doc.setMeshPoint(5, QPointF(1000, 1000)));
        QCOMPARE(doc.layer(0).image, before);
        QVERIFY(doc.setMeshPoint(5, QPointF(25, 25)));
        QVERIFY(doc.layer(0).image != before);
        doc.endPlacement(false);
        QCOMPARE(doc.layer(0).image, before);
        QVERIFY(doc.beginMeshTransform());
        QVERIFY(doc.setMeshPoint(5, QPointF(25, 25)));
        const QImage after = doc.layer(0).image.copy();
        doc.endPlacement(true);
        doc.undo();
        QCOMPARE(doc.layer(0).image, before);
        doc.redo();
        QCOMPARE(doc.layer(0).image, after);
        doc.selectionModel().beginRect(QPoint(5, 5));
        doc.selectionModel().updateRect(QPoint(20, 20));
        QVERIFY(doc.finishSelection().accepted);
        QVERIFY(!doc.beginMeshTransform());
        QCOMPARE(doc.layer(0).image, after);
    }
    void documentMemoryFootprintCountsRasterPlanes()
    {
        Document doc(QSize(16, 16), Qt::white);
        const MemoryFootprint footprint = doc.memoryFootprint();
        QCOMPARE(footprint.layerBytes, quint64(16 * 16 * 4));
        QCOMPARE(footprint.compositeBytes, quint64(16 * 16 * 4));
        QCOMPARE(footprint.maskBytes, quint64(16 * 16 * sizeof(quint16)));
    }

    void documentSnapshotReplacementIsValidatedAndUndoable()
    {
        Document doc(QSize(32, 24), QColor(20, 30, 40));
        QVERIFY(doc.addLayer());
        doc.setLayerName(1, QStringLiteral("Before import"));
        doc.setLayerOpacity(1, 0.65);
        doc.selectionModel().beginRect(QPoint(4, 5));
        doc.selectionModel().updateRect(QPoint(10, 12));
        QVERIFY(doc.finishSelection().accepted);
        doc.setModified(false);

        DocumentSnapshot before;
        QVERIFY(doc.snapshot(&before));
        DocumentSnapshot imported;
        imported.size = QSize(24, 18);
        imported.background = Qt::transparent;
        imported.backgroundVisible = true;
        LayerSnapshot bottom;
        bottom.name = QStringLiteral("Bottom");
        bottom.image = QImage(imported.size, QImage::Format_ARGB32_Premultiplied);
        QVERIFY(!bottom.image.isNull());
        bottom.image.fill(Qt::transparent);
        bottom.image.setPixelColor(3, 4, QColor(220, 30, 10, 255));
        bottom.opacity = 0.8;
        LayerSnapshot top;
        top.name = QStringLiteral("Top");
        top.image = QImage(imported.size, QImage::Format_ARGB32_Premultiplied);
        QVERIFY(!top.image.isNull());
        top.image.fill(Qt::transparent);
        top.mask = QImage(imported.size, QImage::Format_Grayscale8);
        QVERIFY(!top.mask.isNull());
        top.mask.fill(255);
        top.visible = false;
        top.clipped = true;
        imported.layers = {bottom, top};

        QString error;
        QVERIFY2(doc.replaceWithSnapshot(imported, &error), qPrintable(error));
        QCOMPARE(doc.size(), QSize(24, 18));
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.layer(0).name, QStringLiteral("Bottom"));
        QCOMPARE(doc.layer(0).image.pixelColor(3, 4), QColor(220, 30, 10, 255));
        QCOMPARE(doc.layer(0).opacity, 0.8);
        QCOMPARE(doc.layer(1).name, QStringLiteral("Top"));
        QVERIFY(!doc.layer(1).visible);
        QVERIFY(doc.layer(1).clipped);
        QVERIFY(!doc.layer(1).mask.isNull());
        QVERIFY(doc.modified());
        QVERIFY(!doc.selectionModel().active());
        QVERIFY(doc.canUndo());

        doc.undo();
        QCOMPARE(doc.size(), before.size);
        QCOMPARE(doc.layerCount(), int(before.layers.size()));
        QCOMPARE(doc.layer(1).name, QStringLiteral("Before import"));
        QCOMPARE(doc.layer(1).opacity, 0.65);
        QVERIFY(doc.selectionModel().active());
        QVERIFY(doc.selectionModel().contains(QPoint(5, 6)));

        doc.redo();
        QCOMPARE(doc.size(), QSize(24, 18));
        QCOMPARE(doc.layer(0).name, QStringLiteral("Bottom"));
        QVERIFY(!doc.selectionModel().active());
    }

    void documentSnapshotReplacementRejectsInvalidOrOverBudgetStateWithoutMutation()
    {
        Document doc(QSize(32, 24), Qt::white);
        QVERIFY(doc.addLayer());
        doc.setLayerName(1, QStringLiteral("Keep me"));
        DocumentSnapshot before;
        QVERIFY(doc.snapshot(&before));
        const bool undoBefore = doc.canUndo();
        const bool modifiedBefore = doc.modified();

        DocumentSnapshot invalid;
        invalid.size = QSize(20, 20);
        invalid.background = Qt::white;
        LayerSnapshot wrongSize;
        wrongSize.name = QStringLiteral("Wrong pixels");
        wrongSize.image = QImage(QSize(19, 20), QImage::Format_ARGB32_Premultiplied);
        wrongSize.image.fill(Qt::black);
        invalid.layers.push_back(wrongSize);

        QString error;
        QVERIFY(!doc.replaceWithSnapshot(invalid, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.size(), before.size);
        QCOMPARE(doc.layerCount(), int(before.layers.size()));
        QCOMPARE(doc.layer(1).name, QStringLiteral("Keep me"));
        QCOMPARE(doc.canUndo(), undoBefore);
        QCOMPARE(doc.modified(), modifiedBefore);

        DocumentSnapshot valid;
        valid.size = QSize(20, 20);
        valid.background = Qt::transparent;
        LayerSnapshot layer;
        layer.name = QStringLiteral("Too costly for this operation");
        layer.image = QImage(valid.size, QImage::Format_ARGB32_Premultiplied);
        layer.image.fill(Qt::transparent);
        valid.layers.push_back(layer);
        QVERIFY(!doc.replaceWithSnapshot(valid, &error, 1));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.size(), before.size);
        QCOMPARE(doc.layer(1).name, QStringLiteral("Keep me"));
        QCOMPARE(doc.canUndo(), undoBefore);
        QCOMPARE(doc.modified(), modifiedBefore);
    }

    void selectionUndoDoesNotDirtyOrSerializeArtwork()
    {
        Document doc(QSize(16, 16), Qt::white);
        const SelectionResult selected = doc.selectAllSelection();
        QVERIFY(selected.accepted);
        QVERIFY(doc.selectionModel().active());
        QVERIFY(doc.canUndo());
        QVERIFY(!doc.modified());
        doc.undo();
        QVERIFY(!doc.selectionModel().active());
        QVERIFY(!doc.modified());
        doc.redo();
        QVERIFY(doc.selectionModel().active());
        QVERIFY(!doc.modified());

        QByteArray bytes;
        QBuffer buffer(&bytes);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(doc.save(&buffer));
        buffer.close();
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        Document reopened;
        QVERIFY(reopened.load(&buffer));
        QVERIFY(!reopened.selectionModel().active());
    }

    void brushStrokeIsClippedBySelection()
    {
        Document doc(QSize(32, 32), Qt::white);
        doc.selectionModel().beginRect(QPoint(14, 14));
        doc.selectionModel().updateRect(QPoint(18, 18));
        QVERIFY(doc.finishSelection().accepted);
        QVERIFY(doc.beginStroke(StrokeKind::Paint, Qt::black, 1.0));
        Dab dab;
        dab.x = 16;
        dab.y = 16;
        dab.radius = 8;
        QVERIFY(!doc.stampDab(dab).isEmpty());
        doc.endStroke(true);
        const QImage &pixels = doc.layer(0).image;
        QCOMPARE(qAlpha(pixels.pixel(13, 16)), 0);
        QVERIFY(qAlpha(pixels.pixel(15, 16)) > 0);
        QCOMPARE(qAlpha(pixels.pixel(19, 16)), 0);
    }

    void cloneStrokeUsesImmutableSourceAndIsUndoable()
    {
        Document doc(QSize(8, 3), Qt::transparent);
        QImage sourceImage(doc.size(), QImage::Format_ARGB32_Premultiplied);
        sourceImage.fill(Qt::transparent);
        sourceImage.setPixelColor(2, 1, QColor(Qt::red));
        doc.loadFlatImage(sourceImage);

        CloneSettings settings;
        QVERIFY(settings.isValid());
        QVERIFY(doc.beginCloneStroke(QPointF(2.5, 1.5), QPointF(3.5, 1.5), settings, 1.0));
        Dab destinationDab;
        destinationDab.y = 1.5;
        destinationDab.radius = 0.8;
        destinationDab.hardness = 1.0;
        destinationDab.x = 3.5;
        QVERIFY(!doc.stampCloneDab(destinationDab).isEmpty());
        destinationDab.x = 4.5;
        QVERIFY(!doc.stampCloneDab(destinationDab).isEmpty());
        doc.endStroke(true);

        const QImage cloned = doc.layer(0).image;
        QCOMPARE(cloned.pixelColor(3, 1), QColor(Qt::red));
        QCOMPARE(cloned.pixelColor(4, 1), QColor(Qt::transparent));
        QVERIFY(doc.canUndo());
        doc.undo();
        QCOMPARE(doc.layer(0).image.pixelColor(3, 1), QColor(Qt::transparent));
        doc.redo();
        QCOMPARE(doc.layer(0).image.pixelColor(3, 1), QColor(Qt::red));

        doc.undo();
        QVERIFY(doc.beginCloneStroke(QPointF(2.5, 1.5), QPointF(3.5, 1.5), settings, 1.0));
        destinationDab.x = 3.5;
        QVERIFY(!doc.stampCloneDab(destinationDab).isEmpty());
        doc.endStroke(false);
        QCOMPARE(doc.layer(0).image.pixelColor(3, 1), QColor(Qt::transparent));
    }

    void brushEngineRoutesCloneDabsThroughDocument()
    {
        Document doc(QSize(12, 4), Qt::transparent);
        QImage sourceImage(doc.size(), QImage::Format_ARGB32_Premultiplied);
        sourceImage.fill(Qt::transparent);
        sourceImage.setPixelColor(2, 1, QColor(Qt::red));
        doc.loadFlatImage(sourceImage);

        CloneSettings settings;
        QVERIFY(doc.beginCloneStroke(QPointF(2.5, 1.5), QPointF(7.5, 1.5), settings, 1.0));
        BrushPreset clone = brush("clone");
        clone.size = 1.4;
        clone.minSize = 0.5;
        clone.maxSize = 8.0;
        clone.hardness = 1.0;
        clone.spacing = 0.08;
        BrushEngine engine;
        QVERIFY(engine.beginClone(&doc, clone, {}));
        engine.addPoint(QPointF(7.5, 1.5), 1.0);
        engine.end(true);

        QCOMPARE(doc.layer(0).image.pixelColor(7, 1), QColor(Qt::red));
        QCOMPARE(doc.layer(0).image.pixelColor(8, 1), QColor(Qt::transparent));
        QVERIFY(doc.canUndo());
    }

    void cloneSettingsAreBounded()
    {
        CloneSettings settings;
        QVERIFY(settings.isValid());
        settings.scale = 0.09;
        QVERIFY(!settings.isValid());
        settings.scale = 1.0;
        settings.rotationDegrees = std::numeric_limits<double>::infinity();
        QVERIFY(!settings.isValid());
        settings.rotationDegrees = 0.0;
        settings.edgeMode = static_cast<CloneEdgeMode>(99);
        QVERIFY(!settings.isValid());
    }

    void cloneSourceBudgetRefusesOverLimitSnapshots()
    {
        MemoryFootprint footprint;
        footprint.layerBytes = 1000;
        QVERIFY(DocumentBudget::fitsWithStaging(footprint, 24, 1024));
        QVERIFY(!DocumentBudget::fitsWithStaging(footprint, 25, 1024));
        footprint.stagingBytes = std::numeric_limits<quint64>::max() - 3;
        QVERIFY(!DocumentBudget::fitsWithStaging(footprint, 4, std::numeric_limits<quint64>::max()));
    }

    void cloneHonoursSelectionAndCanvasEdgeMode()
    {
        Document doc(QSize(5, 3), Qt::transparent);
        QImage sourceImage(doc.size(), QImage::Format_ARGB32_Premultiplied);
        sourceImage.fill(Qt::transparent);
        sourceImage.setPixelColor(0, 1, QColor(Qt::red));
        doc.loadFlatImage(sourceImage);
        Dab dab;
        dab.y = 1.5;
        dab.radius = 0.8;
        dab.hardness = 1.0;

        doc.selectionModel().beginRect(QPoint(2, 1));
        doc.selectionModel().updateRect(QPoint(2, 1));
        QVERIFY(doc.finishSelection().accepted);
        CloneSettings settings;
        settings.edgeMode = CloneEdgeMode::Transparent;
        QVERIFY(doc.beginCloneStroke(QPointF(-0.5, 1.5), QPointF(2.5, 1.5), settings, 1.0));
        dab.x = 2.5;
        QVERIFY(!doc.stampCloneDab(dab).isEmpty());
        doc.endStroke(true);
        QCOMPARE(doc.layer(0).image.pixelColor(2, 1), QColor(Qt::transparent));
        QCOMPARE(doc.layer(0).image.pixelColor(1, 1), QColor(Qt::transparent));

        settings.edgeMode = CloneEdgeMode::Clamp;
        QVERIFY(doc.beginCloneStroke(QPointF(-0.5, 1.5), QPointF(2.5, 1.5), settings, 1.0));
        QVERIFY(!doc.stampCloneDab(dab).isEmpty());
        doc.endStroke(true);
        QCOMPARE(doc.layer(0).image.pixelColor(2, 1), QColor(Qt::red));
        QCOMPARE(doc.layer(0).image.pixelColor(1, 1), QColor(Qt::transparent));
    }

    void strokePaintsAndUndoes()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        const QImage blank = doc.composite().copy();
        drawLine(doc, brush("inkpen"), QPointF(50, 150), QPointF(350, 150));
        QCOMPARE(doc.composite().pixelColor(200, 150), QColor(Qt::black));
        QCOMPARE(doc.composite().pixelColor(200, 40), QColor(Qt::white));
        QVERIFY(doc.canUndo());
        QVERIFY(doc.modified());
        const QImage painted = doc.composite().copy();
        doc.undo();
        QCOMPARE(doc.composite(), blank);
        QVERIFY(doc.canRedo());
        doc.redo();
        QCOMPARE(doc.composite(), painted);
    }

    void spilledPixelUndoRestoresExactImageAndKeepsHistoryPosition()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        const QImage blank = doc.composite().copy();
        drawLine(doc, brush("inkpen"), QPointF(50, 150), QPointF(350, 150));
        const QImage painted = doc.composite().copy();
        UndoSpillCandidate candidate;
        QVERIFY(doc.nextUndoSpillCandidate(&candidate));
        const QByteArray encoded = encodePixelUndoPayload(candidate.payload);
        QVERIFY(!encoded.isEmpty());
        PixelUndoPayload decoded;
        QString error;
        QVERIFY2(decodePixelUndoPayload(encoded, &decoded, &error), qPrintable(error));

        ScratchBlobRef ref;
        ref.sessionId = QStringLiteral("test-session");
        ref.fileName = QStringLiteral("blob-test.bin");
        ref.rootIndex = 0;
        ref.payloadBytes = quint64(encoded.size());
        ref.sha256 = QByteArray(32, 'x');
        const quint64 beforeBytes = doc.residentUndoBytes();
        QVERIFY(doc.commitUndoSpill(candidate.commandId, ref));
        QVERIFY(doc.residentUndoBytes() < beforeBytes);

        QSignalSpy loadRequested(&doc, &Document::undoPayloadLoadRequested);
        doc.undo();
        QCOMPARE(loadRequested.size(), 1);
        QCOMPARE(doc.composite(), painted);
        QVERIFY(doc.canUndo());
        QVERIFY(doc.restoreUndoPayload(candidate.commandId, decoded));
        doc.undo();
        QCOMPARE(doc.composite(), blank);
        doc.redo();
        QCOMPARE(doc.composite(), painted);
    }

    void rejectsInvalidSerializedPixelUndoPayload()
    {
        PixelUndoPayload payload;
        payload.layerId = 1;
        payload.rect = QRect(0, 0, 4, 4);
        payload.before = QImage(4, 4, QImage::Format_ARGB32_Premultiplied);
        payload.after = QImage(4, 4, QImage::Format_ARGB32_Premultiplied);
        payload.before.fill(Qt::transparent);
        payload.after.fill(Qt::black);
        QByteArray encoded = encodePixelUndoPayload(payload);
        QVERIFY(!encoded.isEmpty());
        encoded[0] = char(0);
        PixelUndoPayload restored;
        QVERIFY(!decodePixelUndoPayload(encoded, &restored));
    }

    void strokeOpacityIsCappedPerStroke()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        BrushPreset marker = brush("marker");
        // scribble back and forth over the same spot in ONE stroke
        BrushEngine e;
        QVERIFY(e.begin(&doc, marker, Qt::black, StrokeOptions()));
        for (int pass = 0; pass < 6; ++pass) {
            for (int i = 0; i <= 20; ++i)
                e.addPoint(QPointF(pass % 2 ? 300 - i * 10 : 100 + i * 10, 150), 1.0);
        }
        e.end();
        const int once = doc.composite().pixelColor(200, 150).red();
        const int expected = int(std::round(255 * (1.0 - marker.opacity)));
        QVERIFY2(std::abs(once - expected) <= 3, qPrintable(QString("got %1 want %2").arg(once).arg(expected)));
        // a second stroke on top must darken further
        drawLine(doc, marker, QPointF(100, 150), QPointF(300, 150));
        QVERIFY(doc.composite().pixelColor(200, 150).red() < once - 20);
    }

    void pressureChangesWidth()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        const BrushPreset pen = brush("inkpen");
        drawLine(doc, pen, QPointF(50, 100), QPointF(350, 100), Qt::black, StrokeOptions(), 1.0);
        drawLine(doc, pen, QPointF(50, 200), QPointF(350, 200), Qt::black, StrokeOptions(), 0.15);
        auto width = [&doc](int y) {
            int n = 0;
            for (int dy = -12; dy <= 12; ++dy)
                n += doc.composite().pixelColor(200, y + dy).red() < 128 ? 1 : 0;
            return n;
        };
        QVERIFY2(width(100) >= width(200) + 3, qPrintable(QString("%1 vs %2").arg(width(100)).arg(width(200))));
        QVERIFY(width(200) >= 1);
    }

    void symmetryMirrors()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        StrokeOptions opt;
        opt.symmetryX = true;
        opt.symmetryY = true;
        drawLine(doc, brush("inkpen"), QPointF(60, 60), QPointF(120, 60), Qt::black, opt);
        QVERIFY(doc.composite().pixelColor(90, 60).red() < 30);
        QVERIFY(doc.composite().pixelColor(310, 60).red() < 30);
        QVERIFY(doc.composite().pixelColor(90, 240).red() < 30);
        QVERIFY(doc.composite().pixelColor(310, 240).red() < 30);
        doc.undo(); // one undo removes all four
        QCOMPARE(doc.composite().pixelColor(310, 240), QColor(Qt::white));
    }

    void eraserAndLockTransparency()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        drawLine(doc, brush("marker"), QPointF(50, 150), QPointF(350, 150), Qt::black);
        drawLine(doc, brush("eraser_hard"), QPointF(200, 100), QPointF(200, 200));
        QCOMPARE(doc.layer(0).image.pixelColor(200, 150).alpha(), 0);
        QVERIFY(doc.layer(0).image.pixelColor(120, 150).alpha() > 100);

        // locked transparency: paint recolours existing pixels only
        doc.setLayerLockAlpha(0, true);
        const int alphaBefore = doc.layer(0).image.pixelColor(120, 150).alpha();
        drawLine(doc, brush("inkpen"), QPointF(120, 60), QPointF(120, 240), Qt::red);
        QCOMPARE(doc.layer(0).image.pixelColor(120, 150).alpha(), alphaBefore);
        QVERIFY(doc.layer(0).image.pixelColor(120, 150).red() > 0);
        QCOMPARE(doc.layer(0).image.pixelColor(120, 70).alpha(), 0);
    }

    void blenderPresetsSmudgeAndUndo()
    {
        QVERIFY(brushSetOrder().contains(QStringLiteral("Blenders")));
        for (const QString &id : {QStringLiteral("blender_finger"), QStringLiteral("blender_painterly")}) {
            const BrushPreset preset = brush(id);
            QCOMPARE(preset.id, id);
            QCOMPARE(preset.kind, StrokeKind::Smudge);
            QCOMPARE(preset.set, QStringLiteral("Blenders"));
            Document doc;
            doc.reset(QSize(400, 300), Qt::white);
            drawLine(doc, brush("marker"), QPointF(100, 100), QPointF(100, 200), Qt::black);
            const QImage before = doc.layer(0).image.copy();
            drawLine(doc, preset, QPointF(95, 150), QPointF(190, 150));
            QVERIFY(doc.layer(0).image != before);
            doc.undo();
            QCOMPARE(doc.layer(0).image, before);
        }
    }

    void smudgeMovesColour()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        drawLine(doc, brush("marker"), QPointF(100, 100), QPointF(100, 200), Qt::black);
        QCOMPARE(doc.layer(0).image.pixelColor(150, 150).alpha(), 0);
        drawLine(doc, brush("smudge"), QPointF(95, 150), QPointF(190, 150));
        QVERIFY(doc.layer(0).image.pixelColor(140, 150).alpha() > 5);
        doc.undo();
        QCOMPARE(doc.layer(0).image.pixelColor(140, 150).alpha(), 0);
    }

    void floodFillRespectsLines()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        BrushEngine e;
        QVERIFY(e.begin(&doc, brush("inkpen"), Qt::black, StrokeOptions()));
        e.setShape({ QPointF(100, 80), QPointF(300, 80), QPointF(300, 220), QPointF(100, 220), QPointF(100, 80) }, 1.0);
        e.end();
        QVERIFY(!doc.floodFill(QPoint(200, 150), Qt::red, 40, true).isEmpty());
        QCOMPARE(doc.composite().pixelColor(200, 150), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(30, 30), QColor(Qt::white)); // did not leak
        doc.undo();
        QCOMPARE(doc.composite().pixelColor(200, 150), QColor(Qt::white));
    }

    void layerOperations()
    {
        Document doc;
        doc.reset(QSize(200, 200), Qt::white);
        drawLine(doc, brush("marker"), QPointF(20, 100), QPointF(180, 100), Qt::blue);
        QVERIFY(doc.addLayer());
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.activeIndex(), 1);
        drawLine(doc, brush("inkpen"), QPointF(100, 20), QPointF(100, 180), Qt::red);
        QCOMPARE(doc.composite().pixelColor(100, 100), QColor(Qt::red));

        doc.setLayerVisible(1, false);
        QVERIFY(doc.composite().pixelColor(100, 100).blue() > doc.composite().pixelColor(100, 100).red());
        doc.setLayerVisible(1, true);

        QVERIFY(doc.moveLayer(1, 0));
        QVERIFY(doc.composite().pixelColor(100, 100).blue() > 100); // blue now on top
        doc.undo();
        QCOMPARE(doc.composite().pixelColor(100, 100), QColor(Qt::red));

        const QImage flatBefore = doc.flattened(true);
        QVERIFY(doc.mergeDown(1));
        QCOMPARE(doc.layerCount(), 1);
        QCOMPARE(doc.flattened(true), flatBefore);
        doc.undo();
        QCOMPARE(doc.layerCount(), 2);

        QVERIFY(doc.duplicateLayer(1));
        QCOMPARE(doc.layerCount(), 3);
        QVERIFY(doc.removeLayer(2));
        QCOMPARE(doc.layerCount(), 2);
        doc.clearLayer(1);
        QCOMPARE(doc.layer(1).image.pixelColor(100, 50).alpha(), 0);
        doc.undo();
        QCOMPARE(doc.layer(1).image.pixelColor(100, 50), QColor(Qt::red));

        doc.setLayerBlend(1, BlendMode::Multiply);
        doc.setLayerOpacity(1, 0.5);
        QVERIFY(doc.composite().pixelColor(100, 50).green() > 100); // half-strength red over white
    }

    void moveLayerContents()
    {
        Document doc;
        doc.reset(QSize(200, 200), Qt::white);
        drawLine(doc, brush("inkpen"), QPointF(50, 50), QPointF(60, 50));
        // something to move: paint on the photo layer's neighbour
        doc.setActiveIndex(1);
        {
            BrushEngine e;
            e.begin(&doc, brush("marker"), Qt::red, StrokeOptions());
            for (int i = 0; i < 50; ++i)
                e.addPoint(QPointF(800 + i * 20, 900), 1.0);
            e.end();
        }
        QVERIFY(doc.beginMove());
        doc.moveBy(QPoint(100, 100));
        doc.endMove(true);
        QVERIFY(doc.composite().pixelColor(155, 150).red() < 40);
        QCOMPARE(doc.composite().pixelColor(55, 50), QColor(Qt::white));
        doc.undo();
        QVERIFY(doc.composite().pixelColor(55, 50).red() < 40);
    }

    void placeImageOnNewLayer()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        QImage photo(100, 50, QImage::Format_ARGB32_Premultiplied);
        photo.fill(Qt::red);
        const QImage blank = doc.composite().copy();

        QVERIFY(doc.beginPlacement(photo, "Photo"));
        QVERIFY(doc.placing());
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.layer(1).name, QString("Photo"));
        // starts centred at its own size
        QCOMPARE(doc.composite().pixelColor(200, 150), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(140, 150), QColor(Qt::white));
        // while it floats nothing else may change the picture
        QVERIFY(!doc.addLayer());
        doc.undo();
        QCOMPARE(doc.layerCount(), 2);

        // move + double size: now covers x 0..200, y 50..150
        doc.setPlacement(QPointF(100, 100), 2.0, 0.0, false, false);
        QCOMPARE(doc.composite().pixelColor(20, 60), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(180, 140), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(200, 150), QColor(Qt::white)); // the old place is clean again
        QCOMPARE(doc.composite().pixelColor(230, 100), QColor(Qt::white));

        // quarter turn: the 200 x 100 image now stands 100 wide, 200 tall
        doc.setPlacement(QPointF(200, 150), 2.0, 90.0, false, false);
        QCOMPARE(doc.composite().pixelColor(200, 60), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(200, 240), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(120, 150), QColor(Qt::white));

        // opacity is the layer's own opacity, so it can still be changed later
        doc.setLayerOpacity(1, 0.5);
        const QColor half = doc.composite().pixelColor(200, 150);
        QVERIFY(half.green() > 100 && half.green() < 150);

        doc.endPlacement(true);
        QVERIFY(!doc.placing());
        QVERIFY(doc.canUndo());
        doc.undo(); // one step removes the whole placed image
        QCOMPARE(doc.layerCount(), 1);
        QCOMPARE(doc.composite(), blank);
        doc.redo();
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.composite().pixelColor(200, 150), half);

        // cancelling leaves no trace at all
        Document other;
        other.reset(QSize(400, 300), Qt::white);
        QVERIFY(other.beginPlacement(photo, "Photo"));
        other.setPlacement(QPointF(50, 50), 3.0, 33.0, true, true);
        other.endPlacement(false);
        QCOMPARE(other.layerCount(), 1);
        QCOMPARE(other.composite(), blank);
        QVERIFY(!other.canUndo());
    }

    void placementLimitsAndFlip()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        // an image far larger than the picture is shrunk to fit when it arrives
        QImage big(4000, 1000, QImage::Format_ARGB32_Premultiplied);
        big.fill(Qt::blue);
        QVERIFY(doc.beginPlacement(big, "Big"));
        QVERIFY(doc.placementSourceSize().width() <= 800);
        QVERIFY(doc.placementSourceSize().width() * doc.placementScale() <= 400.0);
        // silly values are clamped or ignored, never fatal
        doc.setPlacement(QPointF(1e9, -1e9), 1e9, 99999.0, false, false);
        QVERIFY(doc.placementCenter().x() <= 500.0 && doc.placementCenter().y() >= -75.0);
        QVERIFY(doc.placementScale() < 100.0);
        QVERIFY(std::abs(doc.placementRotation()) <= 180.0);
        const QPointF before = doc.placementCenter();
        doc.setPlacement(QPointF(qQNaN(), 10), 1.0, 0.0, false, false);
        QCOMPARE(doc.placementCenter(), before);
        doc.endPlacement(false);

        // flip: left half green, right half black -> after a left/right flip green is on the right
        QImage two(100, 40, QImage::Format_ARGB32_Premultiplied);
        two.fill(Qt::black);
        {
            QPainter p(&two);
            p.fillRect(0, 0, 50, 40, Qt::green);
        }
        QVERIFY(doc.beginPlacement(two, "Two"));
        QCOMPARE(doc.composite().pixelColor(170, 150), QColor(Qt::green));
        doc.setPlacement(doc.placementCenter(), 1.0, 0.0, true, false);
        QCOMPARE(doc.composite().pixelColor(170, 150), QColor(Qt::black));
        QCOMPARE(doc.composite().pixelColor(230, 150), QColor(Qt::green));
        doc.endPlacement(true);
    }

    void transformExistingLayer()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        QVERIFY(!doc.beginLayerTransform()); // empty layer: nothing to pick up
        drawLine(doc, brush("inkpen"), QPointF(50, 50), QPointF(120, 50));
        const QImage drawn = doc.layer(0).image.copy();

        // picking it up and putting it straight down changes nothing, pixel for pixel
        QVERIFY(doc.beginLayerTransform());
        QCOMPARE(doc.layer(0).image, drawn);
        doc.endPlacement(true);
        QCOMPARE(doc.layer(0).image, drawn);
        doc.undo();

        // move it 100 right, 150 down
        QVERIFY(doc.beginLayerTransform());
        const QPointF c = doc.placementCenter();
        doc.setPlacement(c + QPointF(100, 150), 1.0, 0.0, false, false);
        doc.endPlacement(true);
        QVERIFY(doc.composite().pixelColor(185, 200).red() < 40);
        QCOMPARE(doc.composite().pixelColor(85, 50), QColor(Qt::white));
        doc.undo();
        QCOMPARE(doc.layer(0).image, drawn);

        // cancel restores the layer exactly
        QVERIFY(doc.beginLayerTransform());
        doc.setPlacement(QPointF(300, 200), 2.5, 47.0, false, true);
        doc.endPlacement(false);
        QCOMPARE(doc.layer(0).image, drawn);
    }

    void saveLoadRoundTrip()
    {
        Document doc;
        doc.reset(QSize(320, 240), QColor("#fdf6e3"));
        drawLine(doc, brush("pencil"), QPointF(20, 20), QPointF(300, 220));
        doc.addLayer();
        drawLine(doc, brush("airbrush"), QPointF(40, 200), QPointF(280, 40), Qt::darkGreen);
        doc.setLayerBlend(1, BlendMode::Multiply);
        doc.setLayerOpacity(1, 0.7);
        doc.setLayerName(1, "Glaze");

        QByteArray bytes;
        QBuffer out(&bytes);
        QVERIFY(out.open(QIODevice::WriteOnly));
        QVERIFY(doc.save(&out));
        out.close();

        Document other;
        QBuffer in(&bytes);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QString error;
        QVERIFY2(other.load(&in, &error), qPrintable(error));
        QCOMPARE(other.size(), doc.size());
        QCOMPARE(other.layerCount(), 2);
        QCOMPARE(other.layer(1).name, QString("Glaze"));
        QCOMPARE(other.layer(1).blend, BlendMode::Multiply);
        QCOMPARE(other.composite(), doc.composite());
        QVERIFY(!other.modified());
    }

    void rejectsDamagedFiles()
    {
        Document doc;
        QByteArray junk("this is not a drawing at all, sorry");
        QBuffer in(&junk);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QString error;
        QVERIFY(!doc.load(&in, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.size(), QSize(1920, 1080)); // untouched
    }

    void cancelledStrokeLeavesNoTrace()
    {
        Document doc;
        doc.reset(QSize(200, 200), Qt::white);
        const QImage blank = doc.composite().copy();
        BrushEngine e;
        QVERIFY(e.begin(&doc, brush("marker"), Qt::black, StrokeOptions()));
        e.addPoint(QPointF(20, 20), 1);
        e.addPoint(QPointF(180, 180), 1);
        e.end(false);
        QCOMPARE(doc.composite(), blank);
        QVERIFY(!doc.canUndo());
    }

    // ---- v0.4: realistic brushes -----------------------------------------------------
    // One long wavy stroke per brush, light at the ends and firm in the middle,
    // like a hand would make it.
    static void wave(Document &doc, const BrushPreset &b, double y, const QColor &col, double x0 = 60, double x1 = 840)
    {
        BrushEngine e;
        if (!e.begin(&doc, b, col, StrokeOptions()))
            return;
        const int steps = 90;
        for (int i = 0; i <= steps; ++i) {
            const double t = double(i) / steps;
            e.addPoint(QPointF(x0 + (x1 - x0) * t, y - 26 * std::sin(t * 6.2831853)), 0.12 + 0.88 * std::sin(t * 3.14159265));
        }
        e.end();
    }

    void everyBrushLeavesItsOwnMark()
    {
        const QVector<BrushPreset> all = defaultBrushes();
        QVERIFY(all.size() >= 90);
        // ids are unique, every brush belongs to a known set, the panel's starting kit exists
        QSet<QString> ids;
        const QStringList sets = brushSetOrder();
        for (const BrushPreset &b : all) {
            QVERIFY2(!ids.contains(b.id), qPrintable(b.id));
            ids.insert(b.id);
            QVERIFY2(sets.contains(b.set), qPrintable(b.id + " in " + b.set));
            QVERIFY(!b.name.isEmpty());
        }
        const QStringList kit = defaultKit();
        QCOMPARE(kit.size(), 12);
        for (int i = 0; i < kit.size(); ++i) {
            QVERIFY(ids.contains(kit[i]));
            QCOMPARE(all[i].id, kit[i]); // the first twelve are the starting panel
        }
        // one sheet of test strokes per set (saved as pictures when DRAW1_SHOT_DIR is set)
        for (const QString &set : sets) {
            QVector<BrushPreset> members;
            for (const BrushPreset &b : all)
                if (b.set == set)
                    members << b;
            if (members.isEmpty())
                continue;
            Document doc;
            doc.reset(QSize(900, 90 * int(members.size()) + 20), QColor("#f7f4ec"));
            for (int i = 0; i < members.size(); ++i) {
                const BrushPreset &b = members[i];
                if (b.kind == StrokeKind::Clone)
                    continue; // Clone uses the document's immutable sample transaction, not BrushEngine.
                const double y = 55 + i * 90;
                if (b.kind != StrokeKind::Paint) { // erasers and smudge need paint to work on
                    BrushPreset base = brush("marker");
                    base.size = 46;
                    base.opacity = 1.0;
                    drawLine(doc, base, QPointF(60, y), QPointF(840, y), QColor("#3a5a8c"));
                }
                const QImage before = doc.composite().copy(0, int(y) - 45, 900, 90);
                wave(doc, b, y, QColor("#1a1c20"));
                const QImage after = doc.composite().copy(0, int(y) - 45, 900, 90);
                QVERIFY2(before != after, qPrintable(b.id + " left no mark"));
            }
            if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
                QString file = set.toLower();
                file.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
                doc.composite().save(qEnvironmentVariable("DRAW1_SHOT_DIR") + QStringLiteral("/brushset-") + file + QStringLiteral(".png"));
            }
        }
    }

    void radialSymmetry()
    {
        Document doc;
        doc.reset(QSize(400, 400), Qt::white);
        StrokeOptions opt;
        opt.radial = 6;
        BrushPreset pen = brush("inkpen");
        pen.size = 8;
        pen.taperIn = 0;
        drawLine(doc, pen, QPointF(200, 60), QPointF(200, 120), Qt::black, opt);
        // six copies, 60 degrees apart, at the same distance from the centre
        for (int k = 0; k < 6; ++k) {
            const double a = -3.14159265 / 2 + k * 3.14159265 / 3;
            const QPoint p(int(std::lround(200 + 110 * std::cos(a))), int(std::lround(200 + 110 * std::sin(a))));
            QVERIFY2(doc.composite().pixelColor(p).red() < 100, qPrintable(QString("copy %1 missing").arg(k)));
        }
        // nothing in between
        QVERIFY(doc.composite().pixelColor(200 + 110 * std::cos(-3.14159265 / 2 + 3.14159265 / 6),
                                           200 + 110 * std::sin(-3.14159265 / 2 + 3.14159265 / 6)).red() > 240);
        // with mirror there are twelve: a stroke off the spoke line gets its reflection too
        Document m;
        m.reset(QSize(400, 400), Qt::white);
        opt.radialMirror = true;
        drawLine(m, pen, QPointF(220, 60), QPointF(220, 100), Qt::black, opt);
        QVERIFY(m.composite().pixelColor(220, 80).red() < 100);
        QVERIFY(m.composite().pixelColor(180, 80).red() < 100);   // the mirror image
        // up to 16 copies; more is limited, never a crash
        opt.radial = 999;
        drawLine(m, pen, QPointF(250, 40), QPointF(260, 50), Qt::black, opt);
    }

    // Tester 01: the centre of radial symmetry can be anywhere on the picture.
    void radialAroundAMovedCentre()
    {
        Document doc;
        doc.reset(QSize(600, 400), Qt::white);
        StrokeOptions opt;
        opt.radial = 4;
        opt.center = QPointF(150, 150);
        BrushPreset pen = brush("inkpen");
        pen.size = 8;
        pen.taperIn = pen.taperOut = 0;
        drawLine(doc, pen, QPointF(150, 60), QPointF(150, 90), Qt::black, opt); // 60-90 above the centre
        const QPoint copies[4] = { QPoint(150, 75), QPoint(225, 150), QPoint(150, 225), QPoint(75, 150) };
        for (const QPoint &c : copies)
            QVERIFY2(doc.composite().pixelColor(c).red() < 100, qPrintable(QString("%1,%2").arg(c.x()).arg(c.y())));
        // and not round the middle of the picture
        QVERIFY(doc.composite().pixelColor(375, 200).red() > 240);
    }

    // Tester 01: a pointed finish to go with the pointed start.
    void pointedFinish()
    {
        auto widthAt = [](const Document &doc, int x) {
            int n = 0;
            for (int y = 0; y < doc.size().height(); ++y)
                n += doc.composite().pixelColor(x, y).red() < 128;
            return n;
        };
        BrushPreset pen = brush("inkpen");
        QVERIFY2(pen.taperOut > 0.0, "pens that start with a point end with one too");
        pen.size = 20;
        pen.taperIn = 0;
        pen.speedThin = 0;
        pen.taperOut = 3.0;
        Document pointed;
        pointed.reset(QSize(400, 100), Qt::white);
        drawLine(pointed, pen, QPointF(20, 50), QPointF(380, 50));
        pen.taperOut = 0;
        Document blunt;
        blunt.reset(QSize(400, 100), Qt::white);
        drawLine(blunt, pen, QPointF(20, 50), QPointF(380, 50));
        const int middle = widthAt(pointed, 200);
        QVERIFY2(std::abs(middle - widthAt(blunt, 200)) <= 1, "the stroke is the same until the finish");
        QVERIFY2(widthAt(pointed, 372) < middle / 2, qPrintable(QString("%1 vs %2").arg(widthAt(pointed, 372)).arg(middle)));
        QVERIFY(widthAt(blunt, 372) >= middle - 2);
        QVERIFY(widthAt(pointed, 330) >= middle - 2); // only the last stretch narrows
        // a tap still leaves a dot, and an unfinished (cancelled) stroke leaves nothing
        pen.taperOut = 3.0;
        Document tap;
        tap.reset(QSize(100, 100), Qt::white);
        {
            BrushEngine e;
            QVERIFY(e.begin(&tap, pen, Qt::black, StrokeOptions()));
            e.addPoint(QPointF(50, 50), 1.0);
            e.end();
        }
        QVERIFY(tap.composite().pixelColor(50, 50).red() < 128);
        {
            BrushEngine e;
            QVERIFY(e.begin(&tap, pen, Qt::black, StrokeOptions()));
            for (int i = 0; i < 20; ++i)
                e.addPoint(QPointF(10 + i * 4, 20), 1.0);
            e.end(false);
        }
        QVERIFY(tap.composite().pixelColor(50, 20).red() > 240);
    }

    // Tester 01: water drops (and splashes, flakes ...) should not all look the same.
    void everyDropDifferent()
    {
        BrushPreset drops = brush("waterdrops");
        QVERIFY(drops.tipVariety > 0.3);
        QVERIFY(brush("shape_star").tipVariety == 0.0); // the crisp vector shapes stay exact
        drops.size = 60;
        drops.spacing = 1.6;     // well apart, so each drop can be looked at on its own
        drops.scatter = 0;
        drops.sizeJitter = 0;
        drops.sizeMinRatio = 1;
        auto dropsOf = [&](const BrushPreset &b) {
            Document doc;
            doc.reset(QSize(1100, 120), Qt::white);
            BrushEngine e;
            e.begin(&doc, b, Qt::black, StrokeOptions());
            for (int i = 0; i <= 40; ++i)
                e.addPoint(QPointF(60 + i * 25, 60), 1.0);
            e.end();
            // the ink of each drop, as a signature
            QVector<QVector<int>> sig;
            for (int x0 = 30; x0 + 100 < 1100; x0 += 96) {
                QVector<int> col;
                for (int x = x0; x < x0 + 96; x += 4) {
                    int n = 0;
                    for (int y = 0; y < 120; ++y)
                        n += doc.composite().pixelColor(x, y).red() < 160;
                    col << n;
                }
                sig << col;
            }
            return sig;
        };
        const auto varied = dropsOf(drops);
        int distinct = 0;
        for (int i = 1; i < varied.size(); ++i)
            distinct += varied[i] != varied[i - 1];
        QVERIFY2(distinct >= varied.size() - 2, qPrintable(QString("%1 of %2").arg(distinct).arg(varied.size() - 1)));
        // the same stroke twice is the same picture (so a replayed stroke never changes)
        QCOMPARE(dropsOf(drops), varied);
        // every version of every tip exists and is a different shape from the first
        for (int t = TipSplatter; t < TipCount; ++t) {
            const TipImage *first = tipImage(t, 0);
            QVERIFY(first);
            for (int v = 1; v < kTipVariants; ++v) {
                const TipImage *other = tipImage(t, v);
                QVERIFY(other && other != first);
                double diff = 0;
                for (int i = 0; i < other->size[2] * other->size[2]; ++i)
                    diff += std::abs(other->level[2][i] - first->level[2][i]);
                QVERIFY2(diff > 1.0, qPrintable(tipName(t)));
            }
        }
    }

    void pictureTipsAndPatterns()
    {
        // a star stamp has points: some pixels inside its circle stay empty
        Document doc;
        doc.reset(QSize(300, 300), Qt::white);
        BrushPreset star = brush("shape_star");
        star.size = 200;
        star.sizeJitter = 0;
        BrushEngine e;
        QVERIFY(e.begin(&doc, star, Qt::black, StrokeOptions()));
        e.addPoint(QPointF(150, 150), 1.0);
        e.end();
        QVERIFY(doc.composite().pixelColor(150, 150).red() < 60);        // the middle
        QVERIFY(doc.composite().pixelColor(150, 62).red() < 120);        // the top point
        QVERIFY(doc.composite().pixelColor(205, 75).red() > 200);        // between two points
        // a turning arrow points the way the stroke goes
        Document arrows;
        arrows.reset(QSize(400, 200), Qt::white);
        BrushPreset arrow = brush("shape_arrow");
        arrow.size = 80;
        arrow.spacing = 4; // one arrow only
        drawLine(arrows, arrow, QPointF(100, 100), QPointF(120, 100));
        int leftInk = 0, rightInk = 0; // the head (wide) should be on the right
        for (int y = 60; y < 140; ++y) {
            leftInk += arrows.composite().pixelColor(88, y).red() < 128;   // the shaft
            rightInk += arrows.composite().pixelColor(112, y).red() < 128; // the head
        }
        QVERIFY2(rightInk > leftInk, qPrintable(QString("left %1 right %2").arg(leftInk).arg(rightInk)));
        // a tapped turning stamp is still stamped (upright)
        Document tap;
        tap.reset(QSize(200, 200), Qt::white);
        BrushEngine t;
        QVERIFY(t.begin(&tap, arrow, Qt::black, StrokeOptions()));
        t.addPoint(QPointF(100, 100), 1.0);
        t.end();
        QVERIFY(tap.composite().pixelColor(100, 100).red() < 128);

        // crosshatch: a light touch draws one direction of lines, a firm press more of them
        auto inked = [](const BrushPreset &b, double pressure) {
            Document d;
            d.reset(QSize(300, 200), Qt::white);
            drawLine(d, b, QPointF(40, 100), QPointF(260, 100), Qt::black, StrokeOptions(), pressure);
            int n = 0;
            for (int y = 80; y < 120; ++y)
                for (int x = 100; x < 200; ++x)
                    n += d.composite().pixelColor(x, y).red() < 128;
            return n;
        };
        BrushPreset hatch = brush("hatch_medium");
        const int light = inked(hatch, 0.1), firm = inked(hatch, 1.0);
        QVERIFY2(light > 200, qPrintable(QString::number(light)));
        QVERIFY2(firm > light * 1.5, qPrintable(QString("light %1 firm %2").arg(light).arg(firm)));
        QVERIFY2(light < 2200, "lines, not a solid band");
        // halftone dots grow with pressure
        BrushPreset dots = brush("halftone");
        QVERIFY(inked(dots, 1.0) > inked(dots, 0.1) * 1.3);
        // every tip and texture can be built and sampled
        for (int id = 1; id < TipCount; ++id) {
            const TipImage *tip = tipImage(id);
            QVERIFY(tip);
            double sum = 0;
            for (int i = 0; i < 64 * 64; ++i)
                sum += sampleTip(*tip, 0, (i % 64 + 0.5) / 64, (i / 64 + 0.5) / 64);
            QVERIFY2(sum > 20, qPrintable(tipName(id)));
            QCOMPARE(sampleTip(*tip, 0, -0.5, 0.5), 0.0);
        }
        QVERIFY(!tipImage(0) && !tipImage(999));
        for (int id = 0; id < TexCount; ++id) {
            const Texture texture = surfaceTexture(id);
            QVERIFY(texture.data);
            double lo = 1, hi = 0;
            for (int i = 0; i < kTextureSize * kTextureSize; i += 97) {
                lo = std::min(lo, double(texture.data[i]));
                hi = std::max(hi, double(texture.data[i]));
            }
            QVERIFY2(hi - lo > 0.4, qPrintable(textureName(id)));
        }
        QCOMPARE(surfaceTexture(-3).data, surfaceTexture(0).data);
    }

    void clippingMask()
    {
        Document doc;
        doc.reset(QSize(200, 100), Qt::white);
        BrushPreset marker = brush("marker");
        marker.opacity = 1.0;
        marker.size = 30;
        // base: a red bar on the left half
        drawLine(doc, marker, QPointF(20, 50), QPointF(90, 50), QColor("#ff0000"));
        QVERIFY(doc.addLayer());
        // upper: a blue bar right across
        drawLine(doc, marker, QPointF(20, 50), QPointF(180, 50), QColor("#0000ff"));
        QCOMPARE(doc.composite().pixelColor(150, 50), QColor("#0000ff"));
        QVERIFY(doc.setLayerClipped(1, true));
        QCOMPARE(doc.clipBase(1), 0);
        QCOMPARE(doc.composite().pixelColor(50, 50), QColor("#0000ff"));  // over the red: shown
        QCOMPARE(doc.composite().pixelColor(150, 50), QColor(Qt::white)); // nothing below: hidden
        doc.undo();
        QCOMPARE(doc.composite().pixelColor(150, 50), QColor("#0000ff"));
        doc.redo();
        QCOMPARE(doc.composite().pixelColor(150, 50), QColor(Qt::white));
        // hiding the base hides what is clipped to it
        doc.setLayerVisible(0, false);
        QCOMPARE(doc.composite().pixelColor(50, 50), QColor(Qt::white));
        doc.setLayerVisible(0, true);
        // merging keeps the look
        const QImage look = doc.composite().copy();
        QVERIFY(doc.mergeDown(1));
        QCOMPARE(doc.layerCount(), 1);
        QVERIFY(!doc.layer(0).clipped);
        QCOMPARE(doc.composite(), look);
        // the flat picture is the same as the screen
        QCOMPARE(doc.flattened(true).convertToFormat(QImage::Format_RGB32), look.convertToFormat(QImage::Format_RGB32));
    }

    void layerMask()
    {
        Document doc;
        doc.reset(QSize(200, 100), Qt::white);
        BrushPreset marker = brush("marker");
        marker.opacity = 1.0;
        marker.size = 40;
        drawLine(doc, marker, QPointF(10, 50), QPointF(190, 50), QColor("#008000"));
        const QImage painted = doc.layer(0).image.copy();
        QVERIFY(doc.addLayerMask(0));
        QVERIFY(doc.editingMask());              // a new mask is ready to paint on
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor("#008000"));
        // painting on the mask hides; the layer's own pixels are untouched
        BrushPreset hide = brush("marker");
        hide.opacity = 1.0;
        hide.size = 30;
        drawLine(doc, hide, QPointF(100, 20), QPointF(100, 80));
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor(Qt::white));
        QCOMPARE(doc.composite().pixelColor(40, 50), QColor("#008000"));
        QCOMPARE(doc.layer(0).image, painted);
        // erasing on the mask shows again
        BrushPreset show = brush("eraser_hard");
        show.size = 10;
        drawLine(doc, show, QPointF(100, 40), QPointF(100, 60));
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor("#008000"));
        doc.undo();
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor(Qt::white));
        // smudge does not work on a mask
        BrushEngine e;
        QVERIFY(!e.begin(&doc, brush("smudge"), Qt::black, StrokeOptions()));
        // invert
        QVERIFY(doc.invertLayerMask(0));
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor("#008000"));
        QCOMPARE(doc.composite().pixelColor(40, 50), QColor(Qt::white));
        doc.undo();
        // save and open again: mask and clipping survive (format 2)
        QVERIFY(doc.addLayer());
        drawLine(doc, marker, QPointF(10, 50), QPointF(190, 50), QColor("#ffff00"));
        QVERIFY(doc.setLayerClipped(1, true));
        const QImage before = doc.composite().copy();
        QByteArray bytes;
        {
            QBuffer buf(&bytes);
            buf.open(QIODevice::WriteOnly);
            QVERIFY(doc.save(&buf));
        }
        Document again;
        {
            QBuffer buf(&bytes);
            buf.open(QIODevice::ReadOnly);
            QString err;
            QVERIFY2(again.load(&buf, &err), qPrintable(err));
        }
        QVERIFY(!again.layer(0).mask.isNull());
        QVERIFY(again.layer(1).clipped);
        QCOMPARE(again.composite(), before);
        // apply: baked into the pixels, mask gone, same look
        doc.setActiveIndex(0);
        QVERIFY(doc.removeLayerMask(0, true));
        QVERIFY(doc.layer(0).mask.isNull());
        QVERIFY(!doc.editingMask());
        QCOMPARE(doc.composite(), before);
        // delete without applying: everything shows again
        doc.undo();
        QVERIFY(doc.removeLayerMask(0, false));
        QCOMPARE(doc.composite().pixelColor(100, 50), QColor("#ffff00"));
    }

    void readsVersionOneFiles()
    {
        // a file written by Draw1 0.4 (format 1): no clipping or mask fields
        QByteArray bytes;
        {
            QBuffer buf(&bytes);
            buf.open(QIODevice::WriteOnly);
            QDataStream out(&buf);
            out.setVersion(QDataStream::Qt_6_0);
            QImage px(64, 32, QImage::Format_ARGB32_Premultiplied);
            px.fill(QColor("#336699"));
            QByteArray png;
            QBuffer pb(&png);
            pb.open(QIODevice::WriteOnly);
            px.save(&pb, "PNG");
            out << quint32(0x44525731) << quint32(1) << qint32(64) << qint32(32) << QColor(Qt::white) << true << qint32(0)
                << qint32(1) << QStringLiteral("Old layer") << 1.0 << true << false << qint32(0) << png;
        }
        Document doc;
        QBuffer buf(&bytes);
        buf.open(QIODevice::ReadOnly);
        QString err;
        QVERIFY2(doc.load(&buf, &err), qPrintable(err));
        QCOMPARE(doc.layer(0).name, QStringLiteral("Old layer"));
        QVERIFY(doc.layer(0).mask.isNull() && !doc.layer(0).clipped);
        QCOMPARE(doc.composite().pixelColor(10, 10), QColor("#336699"));
        // a newer version than this one is refused politely
        QByteArray newer = bytes;
        newer[7] = char(9);
        QBuffer nb(&newer);
        nb.open(QIODevice::ReadOnly);
        QVERIFY(!doc.load(&nb, &err));
        QVERIFY(err.contains(QStringLiteral("newer")));
    }

    void readsVersionTwoFiles()
    {
        QByteArray bytes;
        QBuffer output(&bytes); QVERIFY(output.open(QIODevice::WriteOnly));
        QDataStream out(&output); out.setVersion(QDataStream::Qt_6_0);
        QImage pixels(64, 32, QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::green);
        QByteArray png;
        QBuffer pngBuffer(&png); QVERIFY(pngBuffer.open(QIODevice::WriteOnly));
        QVERIFY(pixels.save(&pngBuffer, "PNG"));
        out << quint32(0x44525731) << quint32(2) << qint32(64) << qint32(32)
            << QColor(Qt::white) << true << qint32(0) << qint32(1)
            << QStringLiteral("v2 raster") << 1.0 << true << false << qint32(0) << png
            << false << false << QByteArray();
        output.close();
        Document restored;
        QBuffer input(&bytes); QVERIFY(input.open(QIODevice::ReadOnly));
        QString error;
        QVERIFY2(restored.load(&input, &error), qPrintable(error));
        QVERIFY(!restored.layer(0).vector);
        QCOMPARE(restored.composite().pixelColor(10, 10), QColor(Qt::green));
    }

    void predictiveStroke()
    {
        auto wobbly = [](std::function<QPointF(double)> f, int n, double wobble) {
            QVector<QPointF> pts;
            for (int i = 0; i <= n; ++i)
                pts << f(double(i) / n) + QPointF(wobble * std::sin(i * 1.7), wobble * std::cos(i * 2.3));
            return pts;
        };
        const double pi = 3.14159265358979;
        // a shaky straight line
        ShapeResult r = recogniseShape(wobbly([](double t) { return QPointF(50 + 300 * t, 80 + 120 * t); }, 60, 2.0), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Line));
        QVERIFY((r.outline.first() - QPointF(50, 80)).manhattanLength() < 6);
        // a shaky circle
        r = recogniseShape(wobbly([&](double t) { return QPointF(200 + 90 * std::cos(t * 2 * pi), 200 + 90 * std::sin(t * 2 * pi)); }, 90, 3.0), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Circle));
        for (const QPointF &p : r.outline)
            QVERIFY(std::abs(std::hypot(p.x() - 200, p.y() - 200) - 90) < 6);
        // the same circle with only a few samples (a quick stroke, or a pen that reports sparsely),
        // drawn with a 6 px wobble and an end that stops a little short
        r = recogniseShape(wobbly([&](double t) { return QPointF(200 + 90 * std::cos(t * 1.95 * pi), 200 + 90 * std::sin(t * 1.95 * pi)); }, 20, 6.0), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Circle));
        for (const QPointF &p : r.outline)
            QVERIFY(std::abs(std::hypot(p.x() - 200, p.y() - 200) - 90) < 9);
        // samples bunched on one side do not pull the circle off centre
        {
            QVector<QPointF> pts;
            for (int i = 0; i <= 120; ++i) {
                const double u = double(i) / 120, a = 2 * pi * (u < 0.5 ? u * 0.4 : 0.2 + (u - 0.5) * 1.6);
                pts << QPointF(400 + 150 * std::cos(a), 300 + 150 * std::sin(a));
            }
            r = recogniseShape(pts, 2);
            QCOMPARE(int(r.kind), int(ShapeKind::Circle));
            for (const QPointF &p : r.outline)
                QVERIFY2(std::abs(std::hypot(p.x() - 400, p.y() - 300) - 150) < 3, qPrintable(QString::number(std::hypot(p.x() - 400, p.y() - 300))));
        }
        // three quarters of a circle stays an arc
        QCOMPARE(int(recogniseShape(wobbly([&](double t) { return QPointF(200 + 90 * std::cos(t * 1.5 * pi), 200 + 90 * std::sin(t * 1.5 * pi)); }, 60, 1.0), 3).kind), int(ShapeKind::None));
        // an oval, tilted
        r = recogniseShape(wobbly([&](double t) {
            const double a = t * 2 * pi, u = 140 * std::cos(a), v = 60 * std::sin(a);
            return QPointF(250 + u * 0.8 - v * 0.6, 200 + u * 0.6 + v * 0.8); }, 100, 2.5), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Ellipse));
        // a rectangle and a triangle
        auto polygon = [&](const QVector<QPointF> &c) {
            return wobbly([&](double t) {
                const double f = t * c.size();
                const int i = std::min(int(f), int(c.size()) - 1);
                return c[i] + (c[(i + 1) % c.size()] - c[i]) * (f - i);
            }, 120, 2.0);
        };
        r = recogniseShape(polygon({ QPointF(60, 60), QPointF(360, 60), QPointF(360, 260), QPointF(60, 260) }), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Polygon));
        QCOMPARE(r.corners, 4);
        r = recogniseShape(polygon({ QPointF(200, 40), QPointF(360, 300), QPointF(40, 300) }), 2);
        QCOMPARE(int(r.kind), int(ShapeKind::Polygon));
        QCOMPARE(r.corners, 3);
        // a scribble, an S-curve and a tiny mark are left alone
        QCOMPARE(int(recogniseShape(wobbly([&](double t) { return QPointF(50 + 300 * t, 200 + 80 * std::sin(t * 2 * pi)); }, 80, 1.0), 3).kind), int(ShapeKind::None));
        QCOMPARE(int(recogniseShape(wobbly([&](double t) { return QPointF(100 + 200 * t, 100 + 50 * std::sin(t * 31)); }, 80, 6.0), 3).kind), int(ShapeKind::None));
        QCOMPARE(int(recogniseShape({ QPointF(1, 1), QPointF(3, 2), QPointF(5, 4), QPointF(6, 6), QPointF(7, 7), QPointF(8, 8) }, 3).kind), int(ShapeKind::None));
        QCOMPARE(int(recogniseShape({ QPointF(std::nan(""), 1), QPointF(3, 2) }, 2).kind), int(ShapeKind::None));
        // smoothing evens out wobble and keeps the ends
        QVector<QPointF> shaky = wobbly([](double t) { return QPointF(50 + 300 * t, 100); }, 80, 4.0);
        QVector<double> pressure(shaky.size(), 0.5);
        const QVector<QPointF> smooth = smoothPath(shaky, &pressure, 3);
        QCOMPARE(smooth.first(), shaky.first());
        QCOMPARE(smooth.last(), shaky.last());
        double before = 0, after = 0;
        for (int i = 10; i < shaky.size() - 10; ++i) {
            before += std::abs(shaky[i].y() - 100);
            after += std::abs(smooth[i].y() - 100);
        }
        QVERIFY2(after < before * 0.5, qPrintable(QString("%1 -> %2").arg(before).arg(after)));
        // replaying a smoothed path through the engine draws it
        Document doc;
        doc.reset(QSize(400, 200), Qt::white);
        BrushEngine e;
        QVERIFY(e.begin(&doc, brush("inkpen"), Qt::black, StrokeOptions()));
        for (const QPointF &p : shaky)
            e.addPoint(p, 0.5);
        e.replay(smooth, pressure);
        e.end();
        QVERIFY(doc.composite().pixelColor(200, 100).red() < 100);
    }

    void perspectiveSnapping()
    {
        PerspectiveGuides g;
        g.mode = 2;
        g.vp[0] = QPointF(-500, 300);
        g.vp[1] = QPointF(1500, 300);
        QPointF dir;
        // heading roughly towards the right-hand vanishing point
        QVERIFY(snapDirection(g, QPointF(500, 500), QPointF(540, 492), &dir));
        const QPointF toRight = (g.vp[1] - QPointF(500, 500)) / std::hypot(1000.0, 200.0);
        QVERIFY(std::abs(dir.x() * toRight.x() + dir.y() * toRight.y()) > 0.999);
        // heading roughly downwards: the vertical
        QVERIFY(snapDirection(g, QPointF(500, 500), QPointF(503, 540), &dir));
        QCOMPARE(dir, QPointF(0, 1));
        // projection lands on the line
        const QPointF p = projectOnto(QPointF(520, 560), QPointF(500, 500), QPointF(0, 1));
        QCOMPARE(p, QPointF(500, 560));
        // one-point: horizontals too; off: nothing
        g.mode = 1;
        g.vp[0] = QPointF(500, 300);
        QVERIFY(snapDirection(g, QPointF(100, 600), QPointF(160, 603), &dir));
        QCOMPARE(dir, QPointF(1, 0));
        g.mode = 0;
        QVERIFY(!snapDirection(g, QPointF(100, 600), QPointF(160, 603), &dir));
        g.mode = 3;
        QVERIFY(!snapDirection(g, QPointF(100, 600), QPointF(100, 600), &dir)); // not moved yet
    }

    void paperToothSurvivesOverlap()
    {
        // Scribbling over the same spot in one stroke must not fill the paper in:
        // with a pencil the valleys of the paper stay lighter than the peaks.
        Document doc;
        doc.reset(QSize(300, 200), Qt::white);
        BrushPreset pencil = brush("pencil");
        pencil.size = 30;
        BrushEngine e;
        QVERIFY(e.begin(&doc, pencil, Qt::black, StrokeOptions()));
        for (int pass = 0; pass < 8; ++pass) {
            for (int i = 0; i <= 20; ++i)
                e.addPoint(QPointF(pass % 2 ? 250 - i * 10 : 50 + i * 10, 100), 0.35);
        }
        e.end();
        int lightest = 0, darkest = 255;
        double sum = 0;
        for (int y = 92; y < 108; ++y) {
            for (int x = 100; x < 200; ++x) {
                const int v = doc.composite().pixelColor(x, y).red();
                lightest = std::max(lightest, v);
                darkest = std::min(darkest, v);
                sum += v;
            }
        }
        QVERIFY2(lightest - darkest > 60, qPrintable(QString("tooth washed out: %1..%2").arg(darkest).arg(lightest)));
        // and a firm press is clearly darker than a light one
        Document firm;
        firm.reset(QSize(300, 200), Qt::white);
        BrushEngine f;
        QVERIFY(f.begin(&firm, pencil, Qt::black, StrokeOptions()));
        for (int i = 0; i <= 20; ++i)
            f.addPoint(QPointF(50 + i * 10, 100), 1.0);
        f.end();
        double firmSum = 0;
        for (int y = 92; y < 108; ++y)
            for (int x = 100; x < 200; ++x)
                firmSum += firm.composite().pixelColor(x, y).red();
        QVERIFY2(firmSum < sum - 1600 * 30, qPrintable(QString("light %1 firm %2").arg(sum / 1600).arg(firmSum / 1600)));
    }

    void flatTipDependsOnDirection()
    {
        // a calligraphy nib held at 40 degrees: a stroke along the nib is thin, across it is thick
        BrushPreset nib = brush("calligraphy");
        nib.size = 40;
        const double rad = nib.angle * 3.14159265 / 180.0;
        const QPointF along(std::cos(rad), std::sin(rad)), across(-std::sin(rad), std::cos(rad));
        auto inked = [&](const QPointF &dir) {
            Document doc;
            doc.reset(QSize(400, 400), Qt::white);
            drawLine(doc, nib, QPointF(200, 200) - dir * 120, QPointF(200, 200) + dir * 120);
            int n = 0;
            for (int y = 0; y < 400; ++y)
                for (int x = 0; x < 400; ++x)
                    n += doc.composite().pixelColor(x, y).red() < 128;
            return n;
        };
        const int thin = inked(along), thick = inked(across);
        QVERIFY2(thick > thin * 3, qPrintable(QString("thin %1 thick %2").arg(thin).arg(thick)));
    }

    void bristlesStreakAndRunDry()
    {
        Document doc;
        doc.reset(QSize(900, 200), Qt::white);
        BrushPreset dry = brush("drybrush");
        dry.size = 60;
        dry.grain = 0.0; // look at the bristles alone
        drawLine(doc, dry, QPointF(40, 100), QPointF(860, 100));
        auto column = [&](int x) {
            int lightest = 0, darkest = 255;
            double sum = 0;
            for (int y = 75; y <= 125; ++y) {
                const int v = doc.composite().pixelColor(x, y).red();
                lightest = std::max(lightest, v);
                darkest = std::min(darkest, v);
                sum += v;
            }
            return QVector<double>{ double(lightest - darkest), sum / 51.0 };
        };
        const QVector<double> start = column(120), end = column(820);
        QVERIFY2(end[0] > 120, qPrintable(QString("no streaks at the end: contrast %1").arg(end[0])));   // streaks across the stroke
        QVERIFY2(end[1] > start[1] + 25, qPrintable(QString("did not run dry: %1 -> %2").arg(start[1]).arg(end[1])));
        // the streaks run ALONG the stroke: a row of pixels is far more even than a column
        int rowLight = 0, rowDark = 255;
        for (int x = 700; x <= 750; ++x) {
            const int v = doc.composite().pixelColor(x, 100).red();
            rowLight = std::max(rowLight, v);
            rowDark = std::min(rowDark, v);
        }
        QVERIFY2(rowLight - rowDark < end[0] * 0.6, qPrintable(QString("row %1 column %2").arg(rowLight - rowDark).arg(end[0])));
    }

    void symmetryMirrorsAFlatTip()
    {
        Document doc;
        doc.reset(QSize(400, 300), Qt::white);
        StrokeOptions opt;
        opt.symmetryX = true;
        BrushPreset nib = brush("calligraphy");
        nib.size = 30;
        drawLine(doc, nib, QPointF(60, 60), QPointF(150, 240), Qt::black, opt);
        const QImage img = doc.composite();
        int differing = 0;
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 200; ++x)
                differing += std::abs(img.pixelColor(x, y).red() - img.pixelColor(399 - x, y).red()) > 40;
        QVERIFY2(differing < 40, qPrintable(QString("%1 pixels differ between the halves").arg(differing)));
    }

    void brushSettingsByName()
    {
        QVERIFY(findBrushParam(QStringLiteral("grain")));
        QVERIFY(!findBrushParam(QStringLiteral("nonsense")));
        for (const BrushParam &p : brushParams()) {
            QVERIFY(p.min < p.max);
            for (const BrushPreset &b : defaultBrushes()) {
                const double v = b.*(p.field);
                if (QLatin1String(p.key) != QLatin1String("size"))
                    QVERIFY2(v >= p.min - 1e-9 && v <= p.max + 1e-9, qPrintable(b.id + "." + p.key));
            }
        }
    }

    void strokePerformance()
    {
        Document doc;
        doc.reset(QSize(1920, 1080), Qt::white);
        const BrushPreset b = brush("paintbrush");
        QElapsedTimer t;
        t.start();
        BrushEngine e;
        QVERIFY(e.begin(&doc, b, Qt::black, StrokeOptions()));
        for (int i = 0; i < 400; ++i)
            e.addPoint(QPointF(100 + i * 4, 540 + 300 * std::sin(i / 20.0)), 0.8);
        e.end();
        const qint64 ms = t.elapsed();
        qInfo("400 input points with the paintbrush on 1920x1080: %lld ms (%.2f ms/point)", ms, ms / 400.0);
        QVERIFY2(ms < 4000, "brush engine is far too slow");
    }

    // What the tester felt as lag: drawing with symmetry, dragging a placed image and moving
    // a layer on a large picture. Times are per input event, so they are what one pen move costs.
    void interactionPerformance()
    {
        Document doc;
        doc.reset(QSize(3840, 2160), Qt::white);
        doc.addLayer();
        doc.addLayer();
        auto perEvent = [](QElapsedTimer &t, int n) { return double(t.nsecsElapsed()) / 1e6 / n; };
        auto strokeWith = [&](StrokeOptions o) {
            BrushEngine e;
            QElapsedTimer t;
            t.start();
            e.begin(&doc, brush("inkpen"), Qt::black, o);
            for (int i = 0; i < 200; ++i)
                e.addPoint(QPointF(600 + i * 4, 700 + 200 * std::sin(i / 15.0)), 0.8);
            e.end();
            return perEvent(t, 200);
        };
        const double plain = strokeWith(StrokeOptions());
        StrokeOptions mirror;
        mirror.symmetryX = mirror.symmetryY = true;
        const double mirrored = strokeWith(mirror);
        StrokeOptions radial;
        radial.radial = 8;
        const double radial8 = strokeWith(radial);

        QImage photo(3840, 2160, QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < photo.height(); ++y) {
            QRgb *line = reinterpret_cast<QRgb *>(photo.scanLine(y));
            for (int x = 0; x < photo.width(); ++x)
                line[x] = qRgb((x * 7 + y * 3) & 255, (x ^ y) & 255, (x * y) & 255);
        }
        QVERIFY(doc.beginPlacement(photo, QStringLiteral("Photo")));
        QElapsedTimer t;
        t.start();
        for (int i = 0; i < 40; ++i)
            doc.setPlacement(QPointF(1920 + i * 10, 1080 + i * 5), 0.5, 0.0, false, false);
        (void)doc.composite();
        const double placing = perEvent(t, 40);
        doc.endPlacement(true);

        // something to move: paint on the photo layer's neighbour
        doc.setActiveIndex(1);
        {
            BrushEngine e;
            e.begin(&doc, brush("marker"), Qt::red, StrokeOptions());
            for (int i = 0; i < 50; ++i)
                e.addPoint(QPointF(800 + i * 20, 900), 1.0);
            e.end();
        }
        QVERIFY(doc.beginMove());
        t.restart();
        for (int i = 0; i < 40; ++i)
            doc.moveBy(QPoint(i * 7, i * 3));
        (void)doc.composite();
        const double moving = perEvent(t, 40);
        doc.endMove(true);
        qInfo("per input event on 3840x2160, 3 layers: stroke %.2f ms, mirrored X+Y %.2f ms, radial x8 %.2f ms, "
              "dragging a placed photo %.2f ms, moving a layer %.2f ms",
              plain, mirrored, radial8, placing, moving);
        QVERIFY2(mirrored < 8.0 && radial8 < 12.0, "symmetry is too slow");
        QVERIFY2(placing < 25.0 && moving < 25.0, "placing or moving is too slow");
    }
};

QTEST_GUILESS_MAIN(EngineTest)
#include "tst_engine.moc"
