// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
// Drives the real interface with simulated mouse, pen and touch input.
#include "core/BrushPreset.h"
#include "ui/AppSetup.h"
#include "ui/Gallery.h"
#include "ui/GuideOverlay.h"
#include "ui/CanvasItem.h"
#include "ui/PaperCanvas.h"
#include "ui/ColourWorkspace.h"
#include "ui/ImageProviders.h"
#include "ui/Prefs.h"
#include "ui/Session.h"
#include "OraFixture.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QRegularExpression>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QScreen>
#include <QDir>
#include <QDataStream>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QPainter>
#include <QtTest>

#include <cmath>
#include <algorithm>
#include <functional>

#ifdef DRAW1_HAVE_QPA
#include <qpa/qwindowsysteminterface.h>
#include <qpa/qwindowsysteminterface_p.h>
#endif

using namespace draw1;

static QQuickItem *findItem(QQuickItem *root, const QString &name)
{
    if (!root)
        return nullptr;
    if (root->objectName() == name)
        return root;
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *hit = findItem(child, name))
            return hit;
    }
    return nullptr;
}

class UiTest : public QObject
{
    Q_OBJECT

    Session *m_session = nullptr;
    Prefs *m_prefs = nullptr;
    QTemporaryDir m_prefsDir;
    QQmlApplicationEngine *m_engine = nullptr;
    QQuickWindow *m_window = nullptr;
    CanvasItem *m_canvas = nullptr;

    // Looks in the main window first, then in the windows of panels floating outside it.
    QQuickItem *anywhere(const QString &name)
    {
        if (QQuickItem *hit = findItem(m_window->contentItem(), name))
            return hit;
        for (QWindow *w : QGuiApplication::allWindows()) {
            auto *qw = qobject_cast<QQuickWindow *>(w);
            if (!qw || qw == m_window)
                continue;
            if (QQuickItem *hit = findItem(qw->contentItem(), name))
                return hit;
        }
        return nullptr;
    }
    QQuickWindow *windowNamed(const QString &name)
    {
        for (QWindow *w : QGuiApplication::allWindows()) {
            if (w->objectName() == name)
                return qobject_cast<QQuickWindow *>(w);
        }
        return nullptr;
    }
    QPoint centre(const QString &name)
    {
        QQuickItem *item = anywhere(name);
        if (!item) {
            qWarning() << "item not found:" << name;
            return QPoint(-1, -1);
        }
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    }
    void click(const QString &name)
    {
        QQuickItem *target = anywhere(name);
        QQuickItem *toolbarScroll = anywhere(QStringLiteral("toolbarScroller"));
        if (target && toolbarScroll) {
            const qreal current = toolbarScroll->property("contentX").toReal();
            const qreal contentWidth = toolbarScroll->property("contentWidth").toReal();
            const QPointF viewportPosition = target->mapToItem(toolbarScroll, QPointF(0, 0));
            const qreal contentLeft = viewportPosition.x() + current;
            const qreal contentRight = contentLeft + target->width();
            qreal next = current;
            if (viewportPosition.x() < 0)
                next = contentLeft;
            else if (viewportPosition.x() + target->width() > toolbarScroll->width())
                next = contentRight - toolbarScroll->width();
            next = std::clamp(next, 0.0, std::max(0.0, contentWidth - toolbarScroll->width()));
            if (!qFuzzyCompare(current + 1.0, next + 1.0)) {
                toolbarScroll->setProperty("contentX", next);
                QTest::qWait(40);
            }
        }
        const QPoint p = centre(name);
        QVERIFY2(target && p.x() >= 0, qPrintable(name));
        QTest::mouseClick(target->window(), Qt::LeftButton, Qt::NoModifier, p);
        QTest::qWait(30);
    }
    QPoint onScreen(const QPointF &canvasPoint) { return m_canvas->canvasToItem(canvasPoint).toPoint(); }
    void dragCanvas(const QPointF &a, const QPointF &b, int steps = 24)
    {
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(a));
        for (int i = 1; i <= steps; ++i)
            QTest::mouseMove(m_window, onScreen(a + (b - a) * (double(i) / steps)), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(b));
        QTest::qWait(30);
    }
    QColor pixel(int x, int y) { return m_session->document()->composite().pixelColor(x, y); }
    void shot(const QString &name)
    {
        const QString dir = qEnvironmentVariable("DRAW1_SHOT_DIR");
        if (dir.isEmpty())
            return;
        QTest::qWait(120);
        QVERIFY(m_window->grabWindow().save(dir + QLatin1Char('/') + name + QStringLiteral(".png")));
    }

private slots:
    void referenceViewerZoomsAndPansWithoutEditingCanvas()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ReferenceViewer[.]qml:.*Binding loop")));
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto makeFixture = [&directory](const QString &name, const QSize &size) {
            QImage fixture(size, QImage::Format_ARGB32);
            fixture.fill(QColor("#167d8d"));
            QPainter painter(&fixture);
            painter.fillRect(QRect(QPoint(0, 0), size / 2), QColor("#ee9c48"));
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.fillRect(QRect(QPoint(size.width() * 3 / 4, size.height() * 3 / 4), size / 4), Qt::transparent);
            painter.end();
            return fixture.save(directory.filePath(name));
        };
        QVERIFY(makeFixture(QStringLiteral("wide.png"), QSize(800, 500)));
        QVERIFY(makeFixture(QStringLiteral("tall.png"), QSize(500, 800)));

        const QImage before = m_session->document()->composite();
        const int layerCount = m_session->layerCount();
        const auto canvasZoom = m_canvas->zoom();
        const QColor initialColour = m_session->color();
        const auto restoreColour = qScopeGuard([this, initialColour] { m_session->setColor(initialColour); });
        click(QStringLiteral("referenceButton"));
        auto *fileDialog = m_window->findChild<QObject *>(QStringLiteral("referenceImageDialog"));
        QVERIFY(fileDialog);
        QVERIFY(!fileDialog->property("visible").toBool());
        auto *viewer = anywhere(QStringLiteral("referenceViewer"));
        QTRY_VERIFY(viewer && viewer->isVisible());
        click(QStringLiteral("referenceOpenButton"));
        QTRY_VERIFY(fileDialog->property("visible").toBool());
        const auto wide = QUrl::fromLocalFile(directory.filePath(QStringLiteral("wide.png")));
        QVERIFY(fileDialog->setProperty("selectedFile", wide));
        QVERIFY(QMetaObject::invokeMethod(fileDialog, "accepted"));
        QVERIFY(QMetaObject::invokeMethod(fileDialog, "close"));

        auto *view = anywhere(QStringLiteral("referenceViewport"));
        auto *picture = anywhere(QStringLiteral("displayedReferenceImage"));
        QVERIFY(view && picture && viewer);
        QTRY_VERIFY(viewer->isVisible() && view->property("ready").toBool());
        QCOMPARE(anywhere(QStringLiteral("referenceMouseArea"))->cursor().hotSpot(), QPoint(12, 23));
        QCOMPARE(view->property("zoom").toDouble(), 1.0);
        QVERIFY(std::abs(picture->width() / picture->height() - 1.6) < 0.01);
        QVERIFY(picture->width() <= view->width() + 0.1 && picture->height() <= view->height() + 0.1);

        const auto pick = [this, picture](qreal x, qreal y) {
            const auto at = picture->mapToScene(QPointF(picture->width() * x, picture->height() * y)).toPoint();
            QTest::mouseClick(m_window, Qt::RightButton, Qt::NoModifier, at);
        };
        pick(0.22, 0.23);
        QCOMPARE(m_session->color().name(), QStringLiteral("#ee9c48"));
        pick(0.87, 0.86); // Fully transparent pixel.
        QCOMPARE(m_session->color().name(), QStringLiteral("#ee9c48"));
        const auto margin = view->mapToScene(QPointF(view->width() / 2, 2)).toPoint();
        QTest::mouseClick(m_window, Qt::RightButton, Qt::NoModifier, margin);
        QCOMPARE(m_session->color().name(), QStringLiteral("#ee9c48"));

        const auto point = view->mapToScene(QPointF(view->width() * 0.6, view->height() / 2)).toPoint();
        const auto pointOnImage = [picture, point] {
            const auto local = picture->mapFromScene(point);
            return QPointF(local.x() / picture->width(), local.y() / picture->height());
        };
        const QPointF anchor = pointOnImage();
        QWheelEvent wheel(point, m_window->mapToGlobal(point), QPoint(), QPoint(0, 360), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window, &wheel);
        QTRY_VERIFY(view->property("zoom").toDouble() > 1.5);
        QVERIFY((anchor - pointOnImage()).manhattanLength() < 0.01);
        QCOMPARE(m_canvas->zoom(), canvasZoom);

        const auto panBefore = view->property("panX").toDouble();
        dragBy(QStringLiteral("referenceMouseArea"), QPoint(36, 16));
        QTRY_VERIFY(view->property("panX").toDouble() > panBefore + 30);
        const qreal pannedX = view->property("panX").toReal();
        const qreal zoomed = view->property("zoom").toReal();
        pick(0.61, 0.58);
        QCOMPARE(m_session->color().name(), QStringLiteral("#167d8d"));
        QCOMPARE(view->property("panX").toReal(), pannedX);
        QCOMPARE(view->property("zoom").toReal(), zoomed);
        shot(QStringLiteral("draw1-reference-zoom"));
        click(QStringLiteral("referenceFitButton"));
        QTRY_COMPARE(view->property("zoom").toDouble(), 1.0);
        QCOMPARE(view->property("panX").toDouble(), 0.0);
        QCOMPARE(view->property("panY").toDouble(), 0.0);

        const auto tall = QUrl::fromLocalFile(directory.filePath(QStringLiteral("tall.png")));
        QVERIFY(QMetaObject::invokeMethod(viewer, "loadImage", Q_ARG(QVariant, QVariant(tall))));
        QTRY_VERIFY(view->property("ready").toBool() && picture->height() > picture->width());
        QVERIFY(std::abs(picture->width() / picture->height() - 0.625) < 0.01);
        QCOMPARE(view->property("zoom").toDouble(), 1.0);
        QVERIFY(QMetaObject::invokeMethod(viewer, "closeRequested"));
        QTRY_VERIFY(!viewer->isVisible());
        click(QStringLiteral("referenceButton"));
        QTRY_VERIFY(viewer->isVisible() && view->property("ready").toBool());
        QVERIFY(picture->height() > picture->width());
        click(QStringLiteral("referenceButton"));
        QTRY_VERIFY(!viewer->isVisible());
        QCOMPARE(m_session->layerCount(), layerCount);
        QCOMPARE(m_session->document()->composite(), before);
    }

    void colourWorkspacePersistsAndImports()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString settings = directory.filePath(QStringLiteral("settings.ini"));
        const QString imagePath = directory.filePath(QStringLiteral("Reference colours.png"));
        QImage image(60, 40, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        for (int y = 0; y < 40; ++y) {
            for (int x = 0; x < 40; ++x)
                image.setPixelColor(x, y, x < 20 ? QColor(Qt::red) : QColor(Qt::green));
        }
        QVERIFY(image.save(imagePath));

        {
            Prefs settingsFile(settings);
            ColourWorkspace workspace(&settingsFile);
            QVERIFY(workspace.enabled());
            workspace.setToolShown(QStringLiteral("recent"), false);
            workspace.moveTool(QStringLiteral("main"), 0);
            workspace.moveTool(QStringLiteral("recent"), 1, true);
            QVERIFY(!workspace.hiddenTools().contains(QStringLiteral("recent")));
            workspace.setToolShown(QStringLiteral("wheel"), false);
            workspace.addPalette();
            workspace.renamePalette(QStringLiteral("For clouds"));
            workspace.addSwatch(QColor("#a2c7e5"));
            workspace.addSwatch(QColor("#a2c7e5"));
            QCOMPARE(workspace.palettes().first().toMap()[QStringLiteral("swatches")].toStringList().size(), 1);

            workspace.importReference(QUrl::fromLocalFile(imagePath));
            QVERIFY(workspace.importing());
            QTRY_VERIFY(!workspace.importing());
            QCOMPARE(workspace.activeIndex(), 1);
            const auto imported = workspace.palettes().last().toMap();
            QCOMPARE(imported[QStringLiteral("name")].toString(), QStringLiteral("Reference colours"));
            const auto swatches = imported[QStringLiteral("swatches")].toStringList();
            QCOMPARE(swatches.size(), 2);
            QVERIFY(swatches.contains(QStringLiteral("#ff0000")) && swatches.contains(QStringLiteral("#00ff00")));

            QSignalSpy errors(&workspace, &ColourWorkspace::message);
            workspace.importReference(QUrl::fromLocalFile(directory.filePath(QStringLiteral("missing.png"))));
            QTRY_COMPARE(errors.size(), 1);
            QCOMPARE(workspace.palettes().size(), 2);
            workspace.importReference(QUrl::fromLocalFile(imagePath));
            workspace.setEnabled(false);
            QTRY_VERIFY(!workspace.importing());
            QCOMPARE(workspace.palettes().size(), 2);
        }

        Prefs reopened(settings);
        ColourWorkspace workspace(&reopened);
        QVERIFY(!workspace.enabled());
        QCOMPARE(workspace.toolOrder().first(), QStringLiteral("main"));
        QVERIFY(workspace.hiddenTools().contains(QStringLiteral("wheel")));
        QCOMPARE(workspace.palettes().size(), 2);
        QCOMPARE(workspace.activeIndex(), 1);
        workspace.setEnabled(true);
        workspace.setActiveIndex(0);
        QCOMPARE(workspace.palettes().first().toMap()[QStringLiteral("name")].toString(), QStringLiteral("For clouds"));
        workspace.removeSwatch(0);
        QVERIFY(workspace.palettes().first().toMap()[QStringLiteral("swatches")].toStringList().isEmpty());
    }

    void customColourToolsReorderAndSwitchTabs()
    {
        auto *workspace = qobject_cast<ColourWorkspace *>(m_engine->rootContext()
            ->contextProperty(QStringLiteral("colourWorkspace")).value<QObject *>());
        QVERIFY(workspace);
        const QColor oldColour = m_session->color();
        const auto restore = qScopeGuard([this, workspace, oldColour] {
            if (auto *button = anywhere(QStringLiteral("colourEditLayoutButton")); button &&
                button->property("text").toString() == QStringLiteral("Done")) {
                auto *panel = anywhere(QStringLiteral("colourPanelScroll"));
                if (panel) panel->setProperty("contentY", 0);
                click(QStringLiteral("colourEditLayoutButton"));
            }
            while (!workspace->palettes().isEmpty())
                workspace->removePalette();
            workspace->resetTools();
            m_session->setColor(oldColour);
        });
        click(QStringLiteral("colourEditLayoutButton"));
        QTRY_VERIFY(anywhere(QStringLiteral("colourLayoutEditor")));
        dragBy(QStringLiteral("colourToolGrip_main"), QPoint(0, -102));
        QTRY_COMPARE(workspace->toolOrder().first(), QStringLiteral("main"));
        QQuickItem *grid = anywhere(QStringLiteral("fixedColoursGrid"));
        QQuickItem *wheel = anywhere(QStringLiteral("colorWheel"));
        QVERIFY(grid && wheel);
        QTRY_VERIFY(grid->mapToScene({}).y() < wheel->mapToScene({}).y());
        click(QStringLiteral("colourToolVisible_wheel"));
        QTRY_VERIFY(!wheel->isVisible());
        click(QStringLiteral("colourToolVisible_wheel"));
        QTRY_VERIFY(wheel->isVisible());
        click(QStringLiteral("colourEditLayoutButton"));

        workspace->moveTool(QStringLiteral("palettes"), 0);
        QTRY_VERIFY(anywhere(QStringLiteral("newColourPaletteButton")));
        QTRY_VERIFY(anywhere(QStringLiteral("newColourPaletteButton"))->mapToScene({}).y() < grid->mapToScene({}).y());
        click(QStringLiteral("newColourPaletteButton"));
        m_session->setColor(QColor("#aa1133"));
        click(QStringLiteral("addPaletteSwatchButton"));
        click(QStringLiteral("newColourPaletteButton"));
        m_session->setColor(QColor("#2288cc"));
        click(QStringLiteral("addPaletteSwatchButton"));
        click(QStringLiteral("colourPaletteTab_0"));
        QTRY_COMPARE(workspace->activeIndex(), 0);
        click(QStringLiteral("customColourSwatch_0"));
        QCOMPARE(m_session->color().name(), QStringLiteral("#aa1133"));
        click(QStringLiteral("colourPaletteTab_1"));
        click(QStringLiteral("customColourSwatch_0"));
        QCOMPARE(m_session->color().name(), QStringLiteral("#2288cc"));
        shot(QStringLiteral("draw1-custom-colour-palettes"));
    }

    void quickColourWheelPinsAndTurnsOff()
    {
        auto *workspace = qobject_cast<ColourWorkspace *>(m_engine->rootContext()
            ->contextProperty(QStringLiteral("colourWorkspace")).value<QObject *>());
        QVERIFY(workspace);
        const QColor oldColour = m_session->color();
        const auto restore = qScopeGuard([this, workspace, oldColour] {
            workspace->setEnabled(true);
            workspace->resetTools();
            m_session->setColor(oldColour);
        });
        m_window->requestActivate();
        QTest::mouseMove(m_window, QPoint(500, 420));
        QTest::keyClick(m_window, Qt::Key_C, Qt::ShiftModifier);
        QTRY_VERIFY(anywhere(QStringLiteral("quickColourWheel")) && anywhere(QStringLiteral("quickColourWheel"))->isVisible());
        auto *quickWheel = anywhere(QStringLiteral("quickColourWheel"));
        QVERIFY(std::abs(quickWheel->mapToScene(QPointF(quickWheel->width() / 2, quickWheel->height() / 2)).x() - 500) < 8);
        click(QStringLiteral("quickColourWheel"));
        QTRY_VERIFY(!quickWheel->isVisible());

        QTest::mouseMove(m_window, QPoint(500, 420));
        QTest::keyClick(m_window, Qt::Key_C, Qt::ShiftModifier);
        QTRY_VERIFY(quickWheel->isVisible());
        click(QStringLiteral("quickWheelPin"));
        QTRY_VERIFY(m_prefs->flag(QStringLiteral("colourWorkspace/wheelPinned"), false));
        const int pinnedX = m_prefs->value(QStringLiteral("colourWorkspace/wheelX")).toInt();
        dragBy(QStringLiteral("quickWheelGrip"), QPoint(45, 35));
        QTRY_COMPARE(m_prefs->value(QStringLiteral("colourWorkspace/wheelX")).toInt(), pinnedX + 45);
        click(QStringLiteral("quickColourWheel"));
        QVERIFY(quickWheel->isVisible());
        shot(QStringLiteral("draw1-quick-colour-wheel"));

        click(QStringLiteral("settingsButton"));
        QTRY_VERIFY(anywhere(QStringLiteral("customColourWorkspaceToggle")) &&
                    anywhere(QStringLiteral("customColourWorkspaceToggle"))->isVisible());
        click(QStringLiteral("customColourWorkspaceToggle"));
        QTRY_VERIFY(!workspace->enabled());
        QTRY_VERIFY(!quickWheel->isVisible());
        click(QStringLiteral("settingsCloseButton"));
        QTest::keyClick(m_window, Qt::Key_C, Qt::ShiftModifier);
        QVERIFY(!quickWheel->isVisible());
        QVERIFY(anywhere(QStringLiteral("colorWheel"))->isVisible());
        QVERIFY(!anywhere(QStringLiteral("colourEditLayoutButton"))->isVisible());
        workspace->setEnabled(true);
        QTest::keyClick(m_window, Qt::Key_C, Qt::ShiftModifier);
        QTRY_VERIFY(quickWheel->isVisible());
        click(QStringLiteral("quickWheelPin"));
        click(QStringLiteral("quickWheelClose"));
    }

    void foldingColourPanelDoesNotMoveLayers()
    {
        m_window->resize(1360, 860); QTest::qWait(80);
        QQuickItem *colour = anywhere(QStringLiteral("colorPanel"));
        QQuickItem *layers = anywhere(QStringLiteral("layerPanel"));
        QVERIFY(colour && layers);
        const QPointF position = layers->position();
        QVERIFY(QMetaObject::invokeMethod(colour, "setCollapsed", Q_ARG(QVariant, true)));
        QTest::qWait(80);
        QCOMPARE(layers->position(), position);
        QVERIFY(QMetaObject::invokeMethod(colour, "setCollapsed", Q_ARG(QVariant, false)));
        m_prefs->resetLayout();
    }
    void fixedColoursRemainReachableInSmallWindow()
    {
        const QColor before = m_session->color();
        m_window->resize(640,480); QTRY_COMPARE(m_window->width(), 640); QTRY_COMPARE(m_window->height(), 480);
        QTRY_VERIFY(m_window->property("compact").toBool());
        if (!m_window->property("showColor").toBool())
            QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("color"))));
        QQuickItem *panel = anywhere(QStringLiteral("colorPanel")); QVERIFY(panel);
        QTRY_VERIFY(panel->isVisible());
        QTest::qWait(150);
        QQuickItem *scroll = anywhere(QStringLiteral("colourPanelScroll")); QVERIFY(scroll);
        QTRY_VERIFY(scroll->property("contentHeight").toReal() > scroll->height());
        QQuickItem *last = anywhere(QStringLiteral("fixedColour_17")); QVERIFY(last);
        const qreal bottom = last->mapToItem(scroll, QPointF(0,last->height())).y();
        scroll->setProperty("contentY", std::max(0.0, scroll->property("contentY").toReal() + bottom - scroll->height() + 4));
        QTRY_VERIFY_WITH_TIMEOUT(last->mapToScene(QPointF(last->width(), last->height())).y() <= m_window->height(), 3000);
        shot(QStringLiteral("colour-small"));
        click(QStringLiteral("fixedColour_17"));
        QCOMPARE(m_session->color().rgb(), QColor("#c47a44").rgb());
        m_session->setColor(before);
        scroll->setProperty("contentY", 0);
        m_window->resize(1360,860); QTRY_COMPARE(m_window->width(), 1360); QTRY_COMPARE(m_window->height(),860);
        QTRY_COMPARE(int(m_window->contentItem()->width()), 1360); QTRY_COMPARE(int(m_window->contentItem()->height()), 860);
        QTest::qWait(80);
        m_prefs->resetLayout();
    }
    void fixedColourSwatchesSetColourAndPreserveRecent()
    {
        const QColor before = m_session->color();
        const QVariantList recent = m_session->recentColors();
        QQuickItem *grid = anywhere(QStringLiteral("fixedColoursGrid"));
        QVERIFY(grid);
        for (int i = 0; i < 18; ++i) QVERIFY2(anywhere(QStringLiteral("fixedColour_%1").arg(i)), qPrintable(QString::number(i)));
        QQuickItem *colourPanel = anywhere(QStringLiteral("colorPanel"));
        QQuickItem *layers = anywhere(QStringLiteral("layerPanel"));
        QVERIFY(colourPanel && layers);
        QTRY_VERIFY_WITH_TIMEOUT(colourPanel->isVisible() && colourPanel->x() > 900, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!layers->isVisible() || layers->y() >= colourPanel->y() + colourPanel->height(), 3000);
        shot(QStringLiteral("fixed-colours-initial"));
        click(QStringLiteral("fixedColour_6"));
        QCOMPARE(m_session->color().rgb(), QColor("#ff2d38").rgb());
        QCOMPARE(m_session->recentColors(), recent);
        QQuickItem *last = anywhere(QStringLiteral("fixedColour_17")); QVERIFY(last);
        last->forceActiveFocus(); QTest::keyClick(last->window(), Qt::Key_Space);
        QCOMPARE(m_session->color().rgb(), QColor("#c47a44").rgb());
        QCOMPARE(m_session->recentColors(), recent);
        m_session->setColor(before);
    }
    void detachedBrushResetConfirmationFitsPanel()
    {
        m_window->resize(1360,860); m_prefs->resetLayout(); QTest::qWait(80);
        click(QStringLiteral("brush_pencil"));
        m_session->setBrushSetting(QStringLiteral("roundness"), 0.35);
        QVERIFY(m_session->brushModified());
        click(QStringLiteral("brushes_popout"));
        QTRY_VERIFY(windowNamed(QStringLiteral("brushes_window")));
        QQuickWindow *panelWindow = windowNamed(QStringLiteral("brushes_window"));
        QTRY_VERIFY(panelWindow->isVisible());
        QQuickItem *reset = anywhere(QStringLiteral("brushReset")); QVERIFY(reset);
        QTRY_VERIFY(reset->isVisible());
        click(QStringLiteral("brushReset"));
        QTRY_VERIFY(reset->property("asking").toBool());
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
            QTest::qWait(100);
            QVERIFY(panelWindow->grabWindow().save(qEnvironmentVariable("DRAW1_SHOT_DIR") + QStringLiteral("/detached-brush-reset.png")));
        }
        QQuickItem *cancel = anywhere(QStringLiteral("brushReset_cancel"));
        QQuickItem *confirm = anywhere(QStringLiteral("brushReset_confirm"));
        QVERIFY(cancel && confirm);
        QCOMPARE(confirm->window(), panelWindow);
        const QPointF left = cancel->mapToScene(QPointF(0,0));
        const QPointF right = confirm->mapToScene(QPointF(confirm->width(),confirm->height()));
        QVERIFY2(left.x() >= 0 && left.y() >= 0 && right.x() <= panelWindow->width() && right.y() <= panelWindow->height(),
                 qPrintable(QString("Confirmation exceeds %1x%2: %3,%4 to %5,%6").arg(panelWindow->width()).arg(panelWindow->height()).arg(left.x()).arg(left.y()).arg(right.x()).arg(right.y())));
        click(QStringLiteral("brushReset_cancel"));
        QVERIFY(m_session->brushModified());
        m_session->resetBrush();
        QQuickItem *panel = anywhere(QStringLiteral("brushPalette")); QVERIFY(panel);
        QVERIFY(QMetaObject::invokeMethod(panel, "dock"));
        QTRY_VERIFY(!panel->property("detached").toBool());
        m_window->requestActivate();
        (void)QTest::qWaitForWindowActive(m_window, 2000);
        m_canvas->forceActiveFocus();
    }
    void liveGridPanelFitsAndMovesInSmallWindow()
    {
        m_window->resize(QSize(480,360));
        QTRY_COMPARE(m_window->width(), 480); QTRY_COMPARE(m_window->height(), 360);
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("handgrid"))));
        QTRY_VERIFY(anywhere(QStringLiteral("liveGridControlPanel")));
        QQuickItem *panel = anywhere(QStringLiteral("liveGridControlPanel"));
        QQuickItem *apply = anywhere(QStringLiteral("applyGridPreview"));
        QVERIFY(panel && apply);
        QVERIFY(panel->x() >= 0 && panel->y() >= 0);
        QTRY_VERIFY_WITH_TIMEOUT(apply->mapToScene(QPointF(apply->width(),apply->height())).x() <= m_window->width()
                                 && apply->mapToScene(QPointF(apply->width(),apply->height())).y() <= m_window->height(), 3000);
        shot(QStringLiteral("live-grid-compact"));
        const QPoint at = centre(QStringLiteral("liveGridPanelTitle"));
        const qreal beforeY = panel->y();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
        QTest::mouseMove(m_window, at + QPoint(0,-12), 20);
        QTest::mouseMove(m_window, at + QPoint(0,-35), 20);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at + QPoint(0,-35));
        QVERIFY2(panel->y() < beforeY, qPrintable(QString("panel y %1 -> %2").arg(beforeY).arg(panel->y())));
        click(QStringLiteral("cancelGridPreview"));
        m_window->resize(QSize(1360,860));
        QTRY_COMPARE(m_window->width(),1360); QTRY_COMPARE(m_window->height(),860);
    }
    void liveGridOpensWithAllControlsAndUpdatesSpacing()
    {
        m_session->newDocument(256, 256, Qt::white); m_canvas->fitToView();
        const QImage before = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("handgrid"))));
        QTRY_VERIFY_WITH_TIMEOUT(anywhere(QStringLiteral("liveGridColumns")), 1500);
        QVERIFY(anywhere(QStringLiteral("liveGridRows")));
        QVERIFY(anywhere(QStringLiteral("gridRotateHandle")));
        QVERIFY(anywhere(QStringLiteral("gridWaveSlider")));
        QVERIFY(anywhere(QStringLiteral("applyGridPreview")));
        QVERIFY(anywhere(QStringLiteral("cancelGridPreview")));
        const int oldWidth = m_window->property("gridPreviewWidth").toInt();
        QQuickItem *control = anywhere(QStringLiteral("liveGridColumns"));
        control->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_Up);
        QTRY_VERIFY(m_window->property("gridPreviewWidth").toInt() > oldWidth);
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        click(QStringLiteral("cancelGridPreview"));
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        m_session->newDocument(1920,1080,Qt::white); m_canvas->fitToView();
    }
    void adjustableGridPreviewRejectsChangedDocument()
    {
        m_session->newDocument(128,128,Qt::white); m_canvas->fitToView();
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("handgrid"))));
        QTRY_VERIFY(anywhere(QStringLiteral("applyGridPreview")));
        m_session->newDocument(128,128,Qt::white);
        const QImage fresh = m_session->document()->layer(m_session->document()->activeIndex()).image;
        click(QStringLiteral("applyGridPreview"));
        QVERIFY(!m_window->property("gridPreviewActive").toBool());
        QVERIFY(!m_session->greyscaleBusy());
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, fresh);
        m_session->newDocument(1920,1080,Qt::white); m_canvas->fitToView();
    }
    void adjustableGridPreviewHandleAndCancel()
    {
        m_session->newDocument(256, 256, Qt::white);
        m_canvas->fitToView();
        const QImage before = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("handgrid"))));
        QTRY_VERIFY_WITH_TIMEOUT(anywhere(QStringLiteral("gridRotateHandle")), 2000);
        const QPoint at = centre(QStringLiteral("gridRotateHandle"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, at);
        QTest::mouseMove(m_window, at + QPoint(-30, 60), 20);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, at + QPoint(-30, 60));
        QVERIFY(std::abs(m_window->property("gridPreviewAngle").toDouble()) > 1.0);
        QVERIFY(m_window->setProperty("gridPreviewWave", 20.0));
        shot(QStringLiteral("adjustable-grid-preview"));
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        click(QStringLiteral("cancelGridPreview"));
        QVERIFY(!m_window->property("gridPreviewActive").toBool());
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        m_session->newDocument(1920, 1080, Qt::white); m_canvas->fitToView();
    }
    void adjustableGridWorkerAppliesAndUndoes()
    {
        Session session; session.newDocument(64, 64, Qt::white);
        const QImage before = session.document()->layer(session.document()->activeIndex()).image;
        QVERIFY(session.createAdjustableGrid(16, 16, 1, 30.0, 8.0, 64.0, QColor(Qt::black), false));
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QVERIFY(session.document()->layer(session.document()->activeIndex()).image != before);
        const QImage painted = session.document()->layer(session.document()->activeIndex()).image;
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("wavy-grid.draw1"));
        QVERIFY(session.saveFile(QUrl::fromLocalFile(path)));
        Session reopened; QVERIFY(reopened.openFile(QUrl::fromLocalFile(path)));
        QCOMPARE(reopened.document()->layer(reopened.document()->activeIndex()).image, painted);
        session.undo();
        QCOMPARE(session.document()->layer(session.document()->activeIndex()).image, before);
    }
    void plainGridDialogDrawsLinesWithoutFillingCells()
    {
        m_session->newDocument(64, 64, Qt::white);
        const QColor previousColour = m_session->color();
        m_session->setColor(QColor("#123456"));
        const QImage before = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("handgrid"))));
        QTRY_VERIFY(anywhere(QStringLiteral("applyGridPreview")));
        click(QStringLiteral("applyGridPreview"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_session->greyscaleBusy(), 10000);
        const QImage drawn = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QCOMPARE(drawn.pixelColor(32, 16), QColor("#123456"));
        QCOMPARE(drawn.pixelColor(16, 16), before.pixelColor(16, 16));
        m_session->undo();
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        m_session->setColor(previousColour);
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
    }
    void checkerSelectionDialogWorks()
    {
        m_session->newDocument(64, 64, Qt::white);
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("gridpatch"))));
        QTRY_VERIFY(anywhere(QStringLiteral("selectCheckerCells")));
        click(QStringLiteral("selectCheckerCells"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_session->greyscaleBusy(), 10000);
        QVERIFY(m_session->selectionActive());
        m_session->undo();
        QVERIFY(!m_session->selectionActive());
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
    }
    void checkerSelectionWorkerIsUndoable()
    {
        Session session;
        session.newDocument(64, 64, Qt::white);
        QVERIFY(session.createCheckerSelection(8, 8, false, false));
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QVERIFY(session.document()->selectionModel().active());
        QVERIFY(session.document()->selectionModel().contains(QPoint(4,4)));
        QVERIFY(!session.document()->selectionModel().contains(QPoint(12,4)));
        session.undo();
        QVERIFY(!session.document()->selectionModel().active());
    }
    void gridPatchCancellationPreservesLayer()
    {
        Session session;
        session.newDocument(1024, 1024, Qt::white);
        const QImage before = session.document()->layer(session.document()->activeIndex()).image;
        QVERIFY(session.createGridPatch(3, 64, 64, 1, 6, 4, QColor(Qt::red), QColor(Qt::blue), QColor(Qt::black), false));
        QVERIFY(session.cancelGreyscale());
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 20000);
        QCOMPARE(session.document()->layer(session.document()->activeIndex()).image, before);
    }
    void gridPatchSelectedAreaSavesAndReopens()
    {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        Session session;
        session.newDocument(64, 64, Qt::white);
        auto *doc = session.document();
        doc->selectionModel().beginRect(QPoint(4, 4));
        doc->selectionModel().updateRect(QPoint(30, 30));
        QVERIFY(doc->finishSelection().accepted);
        QVERIFY(session.createGridPatch(4, 16, 16, 1, 5, 4, QColor(Qt::red), QColor(Qt::blue), QColor(Qt::black), true));
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        const QImage painted = doc->layer(doc->activeIndex()).image;
        QVERIFY(painted.pixelColor(8, 8).alpha() > 0);
        QCOMPARE(painted.pixelColor(48, 48).alpha(), 0);
        const QString path = dir.filePath(QStringLiteral("patch.draw1"));
        QVERIFY(session.saveFile(QUrl::fromLocalFile(path)));
        Session reopened; QVERIFY(reopened.openFile(QUrl::fromLocalFile(path)));
        QCOMPARE(reopened.document()->layer(reopened.document()->activeIndex()).image, painted);
    }
    void gridPatchDialogPaintsAndUndoes()
    {
        m_session->newDocument(64, 64, Qt::white);
        const QImage before = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("gridpatch"))));
        QTRY_VERIFY(anywhere(QStringLiteral("applyGridPatch")));
        shot(QStringLiteral("grid-patch-dialog"));
        click(QStringLiteral("applyGridPatch"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_session->greyscaleBusy(), 10000);
        QVERIFY(m_session->document()->layer(m_session->document()->activeIndex()).image != before);
        m_session->undo();
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
    }
    void gridPatchWorkerAppliesAndUndoes()
    {
        m_session->newDocument(64, 64, Qt::white);
        const QImage before = m_session->document()->layer(m_session->document()->activeIndex()).image;
        QVERIFY(m_session->createGridPatch(1, 16, 16, 1, 4, 4, QColor(Qt::red), QColor(Qt::blue), QColor(Qt::black), false));
        QTRY_VERIFY_WITH_TIMEOUT(!m_session->greyscaleBusy(), 10000);
        QVERIFY(m_session->document()->layer(m_session->document()->activeIndex()).image != before);
        m_session->undo();
        QCOMPARE(m_session->document()->layer(m_session->document()->activeIndex()).image, before);
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
    }
    void greyscaleWorkerCommitsUndoAndRejectsStaleEdits()
    {
        Session session;
        session.setAutosaveEnabled(false);
        session.newDocument(64, 64, Qt::white);
        BrushEngine engine;
        QVERIFY(engine.begin(session.document(), session.brushAt(2), QColor(220, 20, 50), StrokeOptions()));
        engine.addPoint(QPointF(8, 20), 1.0);
        engine.addPoint(QPointF(55, 20), 1.0);
        engine.end();
        const QImage original = session.document()->layer(0).image.copy();
        QVERIFY(session.convertActiveLayerToGreyscale());
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        const QImage grey = session.document()->layer(0).image.copy();
        QVERIFY(grey != original);
        session.undo();
        QCOMPARE(session.document()->layer(0).image, original);
        session.redo();
        QCOMPARE(session.document()->layer(0).image, grey);
        session.undo();
        QVERIFY(session.convertActiveLayerToGreyscale());
        QVERIFY(engine.begin(session.document(), session.brushAt(2), QColor(0, 100, 220), StrokeOptions()));
        engine.addPoint(QPointF(8, 40), 1.0);
        engine.addPoint(QPointF(55, 40), 1.0);
        engine.end();
        const QImage edited = session.document()->layer(0).image.copy();
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QCOMPARE(session.document()->layer(0).image, edited);
        QVERIFY(session.greyscaleStatus().contains(QStringLiteral("changed"), Qt::CaseInsensitive));
        session.selectAll();
        QVERIFY(!session.convertActiveLayerToGreyscale());
        QCOMPARE(session.document()->layer(0).image, edited);
        QVERIFY(session.deselectSelection());
        QVERIFY(session.convertActiveLayerToGreyscale());
        QVERIFY(session.cancelGreyscale());
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QCOMPARE(session.document()->layer(0).image, edited);
        QVERIFY(session.greyscaleStatus().contains(QStringLiteral("cancelled"), Qt::CaseInsensitive));
        session.addLayerMask();
        QVERIFY(session.editingMask());
        QVERIFY(!session.convertActiveLayerToGreyscale());
        session.setEditingMask(false);
        session.setActiveLayerLock(true);
        const QImage mask = session.document()->layer(0).mask.copy();
        QVERIFY(session.convertActiveLayerToGreyscale());
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QCOMPARE(session.document()->layer(0).mask, mask);
        QVERIFY(session.activeLayerLock());
        session.undo();
        QCOMPARE(session.document()->layer(0).image, edited);
    }

    void greyscaleBlankLayerDoesNotCreateUndo()
    {
        Session session;
        session.setAutosaveEnabled(false);
        session.newDocument(32, 32, Qt::white);
        QVERIFY(!session.canUndo());
        QVERIFY(session.convertActiveLayerToGreyscale());
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QVERIFY(!session.canUndo());
        QVERIFY(session.greyscaleStatus().contains(QStringLiteral("already"), Qt::CaseInsensitive));
        session.addLayer();
        QVERIFY(session.convertActiveLayerToGreyscale());
        session.selectLayerRow(1); // change the active layer before queued delivery
        QTRY_VERIFY_WITH_TIMEOUT(!session.greyscaleBusy(), 10000);
        QVERIFY(session.greyscaleStatus().contains(QStringLiteral("changed"), Qt::CaseInsensitive));
    }

    void greyscaleMenuActionIsAvailable()
    {
        m_session->newDocument(64, 64, Qt::white);
        BrushEngine engine;
        QVERIFY(engine.begin(m_session->document(), m_session->brushAt(2), QColor(220, 20, 50), StrokeOptions()));
        engine.addPoint(QPointF(5, 20), 1.0); engine.addPoint(QPointF(55, 20), 1.0); engine.end();
        const QImage before = m_session->document()->layer(0).image.copy();
        click(QStringLiteral("menuButton"));
        QTRY_VERIFY(item(QStringLiteral("menu_greyscale")) && item(QStringLiteral("menu_greyscale"))->isVisible());
        shot(QStringLiteral("greyscale-menu"));
        click(QStringLiteral("menu_greyscale"));
        QTRY_VERIFY_WITH_TIMEOUT(!m_session->greyscaleBusy(), 10000);
        QVERIFY(m_session->document()->layer(0).image != before);
        m_session->undo();
        QCOMPARE(m_session->document()->layer(0).image, before);
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
    }
    void openRasterExportIsAsynchronousAndPreservesArtwork()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Session session;
        session.setAutosaveEnabled(false);
        session.newDocument(32, 24, QColor(30, 140, 220));
        session.addLayer();
        QCOMPARE(session.layerCount(), 2);
        const QImage before = session.document()->composite().copy();
        const QString path = dir.filePath(QStringLiteral("layers.ora"));
        QVERIFY(session.exportOpenRaster(QUrl::fromLocalFile(path)));
        QTRY_VERIFY_WITH_TIMEOUT(!session.exportRasterBusy(), 10000);
        QVERIFY2(QFile::exists(path), qPrintable(session.exportRasterStatus()));
        QCOMPARE(session.document()->composite(), before);
        Session reopened;
        reopened.setAutosaveEnabled(false);
        QVERIFY(reopened.openFile(QUrl::fromLocalFile(path)));
        QTRY_VERIFY_WITH_TIMEOUT(!reopened.openRasterLoading(), 10000);
        QCOMPARE(reopened.layerCount(), 3); // background plus both paint layers
        QCOMPARE(reopened.document()->composite(), before);
        const QString refusedPath = dir.filePath(QStringLiteral("refused.ora"));
        QFile protectedFile(refusedPath);
        QVERIFY(protectedFile.open(QIODevice::WriteOnly));
        QCOMPARE(protectedFile.write("keep", 4), qint64(4));
        protectedFile.close();
        session.setActiveLayerLock(true);
        QVERIFY(!session.exportOpenRaster(QUrl::fromLocalFile(refusedPath)));
        QVERIFY(!session.exportRasterBusy());
        QVERIFY(protectedFile.open(QIODevice::ReadOnly));
        QCOMPARE(protectedFile.readAll(), QByteArray("keep"));
        session.setActiveLayerLock(false);
        const QString directoryDestination = dir.filePath(QStringLiteral("directory.ora"));
        QVERIFY(QDir().mkdir(directoryDestination));
        QVERIFY(session.exportOpenRaster(QUrl::fromLocalFile(directoryDestination)));
        QTRY_VERIFY_WITH_TIMEOUT(!session.exportRasterBusy(), 10000);
        QVERIFY(session.exportRasterStatus().contains(QStringLiteral("failed"), Qt::CaseInsensitive));
        QVERIFY(QFileInfo(directoryDestination).isDir());
        QCOMPARE(session.document()->composite(), before);
    }

    void cancelledOpenRasterExportKeepsExistingDestination()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("existing.ora"));
        QFile target(path);
        QVERIFY(target.open(QIODevice::WriteOnly));
        QCOMPARE(target.write("keep", 4), qint64(4));
        target.close();
        Session session;
        session.setAutosaveEnabled(false);
        session.newDocument(2048, 2048, Qt::white);
        QVERIFY(session.exportOpenRaster(QUrl::fromLocalFile(path)));
        QVERIFY(session.cancelOpenRasterExport());
        QTRY_VERIFY_WITH_TIMEOUT(!session.exportRasterBusy(), 10000);
        QVERIFY(session.exportRasterStatus().contains(QStringLiteral("cancelled"), Qt::CaseInsensitive));
        QVERIFY(target.open(QIODevice::ReadOnly));
        QCOMPARE(target.readAll(), QByteArray("keep"));
    }
    void exportFormatMatchesExtensionAndPreservesUnsupportedFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Session session;
        session.setAutosaveEnabled(false);
        session.newDocument(32, 24, Qt::white);
        const QImage before = session.document()->composite().copy();
        const QString bmp = dir.filePath(QStringLiteral("image.BMP"));
        QVERIFY(session.exportImage(QUrl::fromLocalFile(bmp)));
        QFile bmpFile(bmp);
        QVERIFY(bmpFile.open(QIODevice::ReadOnly));
        QCOMPARE(bmpFile.read(2), QByteArray("BM"));
        QCOMPARE(QImage(bmp).size(), QSize(32, 24));
        const QString tiff = dir.filePath(QStringLiteral("image.tiff"));
        QVERIFY(session.exportImage(QUrl::fromLocalFile(tiff)));
        QFile tiffFile(tiff);
        QVERIFY(tiffFile.open(QIODevice::ReadOnly));
        const QByteArray header = tiffFile.read(4);
        QVERIFY(header == QByteArray::fromHex("49492a00") || header == QByteArray::fromHex("4d4d002a"));
        QCOMPARE(QImage(tiff).size(), QSize(32, 24));
        Session imported;
        imported.setAutosaveEnabled(false);
        QVERIFY(imported.openFile(QUrl::fromLocalFile(tiff)));
        QCOMPARE(imported.document()->size(), QSize(32, 24));
        const QString gif = dir.filePath(QStringLiteral("still.gif"));
        QFile gifFile(gif);
        QVERIFY(gifFile.open(QIODevice::WriteOnly));
        const QByteArray gifBytes = QByteArray::fromBase64("R0lGODlhAQABAIAAAAAAAP///ywAAAAAAQABAAACAUwAOw==");
        QCOMPARE(gifFile.write(gifBytes), qint64(gifBytes.size()));
        gifFile.close();
        QVERIFY(imported.openFile(QUrl::fromLocalFile(gif)));
        QCOMPARE(imported.document()->size(), QSize(16, 16)); // Document minimum canvas size.
        const QString unsupported = dir.filePath(QStringLiteral("image.psd"));
        QFile existing(unsupported);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        QCOMPARE(existing.write("original", 8), qint64(8));
        existing.close();
        QVERIFY(!session.exportImage(QUrl::fromLocalFile(unsupported)));
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("original"));
        QVERIFY(!session.exportImage(QUrl::fromLocalFile(dir.filePath(QStringLiteral("image.gif")))));
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("image.gif"))));
        QVERIFY(session.exportImage(QUrl::fromLocalFile(dir.filePath(QStringLiteral("no-extension")))));
        QFile png(dir.filePath(QStringLiteral("no-extension.png")));
        QVERIFY(png.open(QIODevice::ReadOnly));
        QCOMPARE(png.read(8), QByteArray::fromHex("89504e470d0a1a0a"));
        QCOMPARE(session.document()->composite(), before);
    }
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        QStandardPaths::setTestModeEnabled(true);
        qputenv("DRAW1_GALLERY_DIR", (m_prefsDir.path() + QStringLiteral("/Gallery")).toUtf8());
        m_session = new Session(this);
        m_session->setAutosaveEnabled(false);
        m_engine = new QQmlApplicationEngine(this);
        m_prefs = new Prefs(m_prefsDir.path() + QStringLiteral("/settings.ini"), this);
        QVERIFY(setupDraw1(*m_engine, m_session, m_prefs));
        m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().constFirst());
        QVERIFY(m_window);
        m_window->resize(1360, 860);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
        m_window->requestActivate();
        (void)QTest::qWaitForWindowActive(m_window, 2000); // keyboard shortcuts need the active window
        QTest::qWait(200);
        m_canvas = qobject_cast<CanvasItem *>(findItem(m_window->contentItem(), QStringLiteral("canvas")));
        QVERIFY(m_canvas);
    }

    void cleanupTestCase()
    {
        delete m_engine; // the interface goes first, then the session it shows
        m_engine = nullptr;
    }

    void startsWithAFittedBlankCanvas()
    {
        QCOMPARE(m_session->document()->size(), QSize(1920, 1080));
        QVERIFY(m_canvas->zoom() > 0.3 && m_canvas->zoom() < 1.0);
        QCOMPARE(pixel(960, 540), QColor(Qt::white));
        // whole canvas is inside the window
        QVERIFY(QRect(0, 0, 1360, 860).contains(onScreen(QPointF(0, 0))));
        QVERIFY(QRect(0, 0, 1360, 860).contains(onScreen(QPointF(1920, 1080))));
    }

    void workspaceDefaultAndMagneticDocking()
    {
        if (qEnvironmentVariableIsEmpty("DRAW1_WORKSPACE_UI_TEST"))
            QSKIP("Covered by the standalone workspace UI test.");
        m_window->resize(1920, 1080);
        QTest::qWait(80);
        m_prefs->resetLayout();
        QTest::qWait(180);
        auto *brush = anywhere(QStringLiteral("brushPalette"));
        auto *reference = anywhere(QStringLiteral("referenceViewer"));
        auto *layers = anywhere(QStringLiteral("layerPanel"));
        auto *colour = anywhere(QStringLiteral("colorPanel"));
        auto *tools = anywhere(QStringLiteral("toolCluster"));
        auto *bar = anywhere(QStringLiteral("topBar"));
        QVERIFY(brush && reference && layers && colour && tools && bar);
        QVERIFY2(reference->isVisible(), qPrintable(QStringLiteral("window=%1x%2 wide=%3 open=%4")
            .arg(m_window->width()).arg(m_window->height())
            .arg(m_window->property("wideWorkspace").toBool())
            .arg(reference->property("panelOpen").toBool())));
        QVERIFY(brush->x() < reference->x());
        QVERIFY(tools->x() < layers->x());
        QVERIFY(layers->x() < colour->x());
        QVERIFY(bar->y() < brush->y());
        QVERIFY(bar->x() < 24);
        shot(QStringLiteral("draw1-v0.7.6-workspace-default"));

        const qreal targetX = brush->x() + brush->width() + 12;
        QVERIFY(QMetaObject::invokeMethod(reference, "place", Q_ARG(QVariant, targetX), Q_ARG(QVariant, brush->y())));
        reference->setProperty("dragging", true);
        QVERIFY(QMetaObject::invokeMethod(reference, "snapToGroup", Q_ARG(QVariant, false)));
        QVERIFY(reference->property("dockPreviewVisible").toBool());
        QVERIFY(QMetaObject::invokeMethod(reference, "dragEnd"));
        QCOMPARE(qRound(reference->x()), qRound(brush->x() + brush->width() + 8));

        QVERIFY(QMetaObject::invokeMethod(reference, "place", Q_ARG(QVariant, brush->x() + 24), Q_ARG(QVariant, brush->y())));
        reference->setProperty("dragging", true);
        QVERIFY(QMetaObject::invokeMethod(reference, "snapToGroup", Q_ARG(QVariant, false)));
        QVERIFY(reference->property("dockPreviewVisible").toBool());
        QVERIFY(QMetaObject::invokeMethod(reference, "dragEnd"));
        QVERIFY(reference->x() >= brush->x() + brush->width() + 7);

        const QRect screen = QGuiApplication::primaryScreen()->geometry();
        QVERIFY(QMetaObject::invokeMethod(reference, "detachAt", Q_ARG(QVariant, screen.x() + 50),
                                                         Q_ARG(QVariant, screen.y() + 80)));
        reference->setProperty("dragging", true);
        const qreal detachedNearRight = screen.x() + screen.width() - reference->width() - 12;
        reference->setProperty("_wantX", detachedNearRight);
        reference->setProperty("_wantY", screen.y() + 80);
        QVERIFY(QMetaObject::invokeMethod(reference, "applyWindowMove"));
        QCOMPARE(qRound(reference->property("outX").toReal()),
                 qRound(screen.x() + screen.width() - reference->width() - 8));
        reference->setProperty("dragging", false);
        QVERIFY(QMetaObject::invokeMethod(reference, "dock"));

        m_window->resize(800, 600);
        QTest::qWait(120);
        const QList<QQuickItem *> panels = {brush, reference, layers, colour, tools};
        for (auto *panel : panels) {
            if (panel->isVisible() && !panel->property("detached").toBool()) {
                QVERIFY(panel->x() >= 0 && panel->x() + panel->width() <= m_window->width() + 1);
                QVERIFY(panel->y() >= 0 && panel->y() + panel->height() <= m_window->height() + 1);
            }
        }
        for (int i = 0; i < panels.size(); ++i) {
            if (!panels[i]->isVisible() || panels[i]->property("detached").toBool()) continue;
            for (int j = i + 1; j < panels.size(); ++j) {
                if (!panels[j]->isVisible() || panels[j]->property("detached").toBool()) continue;
                const QRectF a(panels[i]->x(), panels[i]->y(), panels[i]->width(), panels[i]->height());
                const QRectF b(panels[j]->x(), panels[j]->y(), panels[j]->width(), panels[j]->height());
                QVERIFY2(!a.intersects(b), qPrintable(QStringLiteral("panels %1 and %2 overlap at 800x600")
                    .arg(panels[i]->objectName(), panels[j]->objectName())));
            }
        }
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(80);
    }

    void workspaceBrushColourAndToolVisibility()
    {
        if (qEnvironmentVariableIsEmpty("DRAW1_WORKSPACE_UI_TEST"))
            QSKIP("Covered by the standalone workspace UI test.");
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(80);
        auto *brushBody = anywhere(QStringLiteral("brushBody"));
        auto *brushGrid = anywhere(QStringLiteral("brush_pencil"));
        auto *status = anywhere(QStringLiteral("statusPanel"));
        auto *colourSurface = anywhere(QStringLiteral("color_surface"));
        auto *currentColour = anywhere(QStringLiteral("currentColourSwatch"));
        QVERIFY(brushBody && brushGrid && status && colourSurface && currentColour);
        brushBody->setProperty("moreOpen", true);
        const double originalSize = m_session->brushSize();
        QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("brushes"))));
        QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("brushes"))));
        QTRY_VERIFY(!brushBody->property("moreOpen").toBool());
        QVERIFY(brushGrid->isVisible());
        QCOMPARE(m_session->brushSize(), originalSize);

        m_session->setTool(Session::Line);
        QTest::qWait(30);
        auto *selected = anywhere(QStringLiteral("lineButton_highlight"));
        auto *unselected = anywhere(QStringLiteral("brushButton_highlight"));
        QVERIFY(selected && unselected);
        QVERIFY(selected->property("color").value<QColor>().alphaF() > 0.20);
        QVERIFY(selected->property("color").value<QColor>() != unselected->property("color").value<QColor>());
        m_session->setTool(Session::Brush);

        m_session->setColor(QColor(QStringLiteral("#0052ff")));
        const QColor exact = m_session->color();
        for (const QString &theme : {QStringLiteral("graphite"), QStringLiteral("charcoal"),
                                      QStringLiteral("slate"), QStringLiteral("paper"),
                                      QStringLiteral("chalk"), QStringLiteral("midnight")}) {
            m_prefs->setTheme(theme);
            QTest::qWait(20);
            QCOMPARE(m_session->color(), exact);
            QCOMPARE(currentColour->property("color").value<QColor>(), exact);
            QCOMPARE(colourSurface->property("color").value<QColor>().alpha(), 255);
            QCOMPARE(status->property("color").value<QColor>().alpha(), 255);
            QVERIFY(!status->property("blurOn").toBool());
            QVERIFY(std::abs(status->x() + status->width() / 2 - m_window->width() / 2) < 2);
        }
        m_prefs->setTheme(QStringLiteral("graphite"));
    }

    void rulersToggleAndTrackCanvasRotation()
    {
        m_canvas->resetRotation();
        QQuickItem *rulers = anywhere(QStringLiteral("rulerOverlay"));
        QVERIFY(rulers);
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("rulers"))));
        QTRY_VERIFY(rulers->isVisible());
        QVERIFY(m_prefs->flag(QStringLiteral("workspace/showRulers"), false));
        QVERIFY(!rulers->isEnabled());
        QCOMPARE(rulers->property("topInset").toDouble(), 0.0);
        QCOMPARE(rulers->property("leftInset").toDouble(), 0.0);
        QTRY_COMPARE(rulers->property("horizontalAxis").toString(), QStringLiteral("X"));
        shot(QStringLiteral("rulers-upright"));
        m_canvas->rotateBy(90.0);
        QTRY_COMPARE(rulers->property("horizontalAxis").toString(), QStringLiteral("Y"));
        shot(QStringLiteral("rulers-rotated"));
        m_canvas->resetRotation();
        QVERIFY(QMetaObject::invokeMethod(m_window, "runMenu", Q_ARG(QVariant, QStringLiteral("rulers"))));
        QTRY_VERIFY(!rulers->isVisible());
        QVERIFY(!m_prefs->flag(QStringLiteral("workspace/showRulers"), true));
    }

    void adjustableRulerConstrainsNearbyBrushStrokes()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        m_session->setColor(QColor("#101214"));
        QVERIFY(QMetaObject::invokeMethod(m_window, "toggleStraightRuler"));
        QVERIFY(m_window->setProperty("straightRulerA", QPointF(400, 500)));
        QVERIFY(m_window->setProperty("straightRulerB", QPointF(1500, 500)));
        QTRY_VERIFY(item(QStringLiteral("straightRuler"))->isVisible());
        QVERIFY(item(QStringLiteral("straightRulerHandle_0")));
        const QPointF beforeHandle = m_window->property("straightRulerA").toPointF();
        const QPoint handle = centre(QStringLiteral("straightRulerHandle_0"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, handle);
        QTest::mouseMove(m_window, handle + QPoint(30, 20), 10);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, handle + QPoint(30, 20));
        QVERIFY(m_window->property("straightRulerA").toPointF() != beforeHandle);
        QVERIFY(m_window->setProperty("straightRulerA", QPointF(400, 500)));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(500, 500)) + QPoint(0, 50));
        for (int i = 1; i <= 30; ++i)
            QTest::mouseMove(m_window, onScreen(QPointF(500 + i * 25, 500 + ((i % 2) ? 15 : -15))), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(1250, 500)));
        QTest::qWait(40);
        int onLine = 0, offLine = 0;
        for (int x = 550; x < 1200; x += 10) {
            onLine += pixel(x, 500).red() < 100;
            offLine += pixel(x, 520).red() < 100 || pixel(x, 480).red() < 100;
        }
        QVERIFY2(onLine > 55 && offLine < 5, qPrintable(QString("on %1 off %2").arg(onLine).arg(offLine)));
        m_session->undo();
        const QPoint distantStart = onScreen(QPointF(500, 500)) + QPoint(0, 90);
        const QPoint distantEnd = onScreen(QPointF(1250, 500)) + QPoint(0, 90);
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, distantStart);
        for (int i = 1; i <= 30; ++i)
            QTest::mouseMove(m_window, distantStart + (distantEnd - distantStart) * i / 30, 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, distantEnd);
        const QPointF distantPoint = m_canvas->itemToCanvas(QPointF((distantStart + distantEnd) / 2));
        QVERIFY(pixel(qRound(distantPoint.x()), qRound(distantPoint.y())).red() < 100);
        QVERIFY(pixel(875, 500).red() > 200);
        m_session->undo();
        QVERIFY(QMetaObject::invokeMethod(m_window, "toggleStraightRuler"));
    }

    void meshControlsShowAndCancel()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        dragCanvas(QPointF(500, 500), QPointF(900, 500));
        const QImage before = m_session->document()->layer(0).image.copy();
        QVERIFY2(m_session->document()->beginMeshTransform(), "Mesh should start on the painted test layer");
        m_session->document()->endPlacement(false);
        m_session->setTool(Session::Move);
        QVERIFY(item(QStringLiteral("meshTransformButton")));
        QTest::qWait(150); // allow the options row to settle after changing tools
        QVERIFY(item(QStringLiteral("meshDensitySelector")));
        QVERIFY(item(QStringLiteral("meshDensitySelector"))->setProperty("value", 8));
        shot(QStringLiteral("mesh-density-controls"));
        click(QStringLiteral("meshTransformButton"));
        QTRY_VERIFY(m_session->property("meshTransforming").toBool());
        QCOMPARE(m_session->document()->meshPoints().size(), 64);
        QVERIFY(item(QStringLiteral("meshHandle_27")));
        QVERIFY(item(QStringLiteral("meshHandle_27"))->isVisible());
        const QPointF originalPoint = m_session->document()->meshPoints().at(27);
        dragBy(QStringLiteral("meshHandle_27"), QPoint(30, 20));
        QVERIFY(m_session->document()->meshPoints().at(27) != originalPoint);
        QVERIFY(m_session->document()->layer(0).image != before);
        click(QStringLiteral("placeCancel"));
        QTRY_VERIFY(!m_session->property("meshTransforming").toBool());
        QCOMPARE(m_session->document()->layer(0).image, before);
        QCOMPARE(m_session->tool(), int(Session::Brush));
        click(QStringLiteral("moveButton"));
        QVERIFY(item(QStringLiteral("meshDensitySelector"))->setProperty("value", 31));
        QTest::qWait(150);
        click(QStringLiteral("meshTransformButton"));
        QTRY_VERIFY(m_session->property("meshTransforming").toBool());
        QCOMPARE(m_session->document()->meshPoints().size(), 961);
        QVERIFY(item(QStringLiteral("meshHandle_480")));
        const QPointF denseBefore = m_session->document()->meshPoints().at(480);
        dragBy(QStringLiteral("meshHandle_480"), QPoint(4, 4));
        QVERIFY(m_session->document()->meshPoints().at(480) != denseBefore);
        click(QStringLiteral("placeCommit"));
        QTRY_VERIFY(!item(QStringLiteral("meshOverlay"))->isVisible());
        QCOMPARE(m_session->tool(), int(Session::Brush));
        QVERIFY(m_session->startMeshTransform(4));
        m_session->newDocument(1920,1080,Qt::white);
        QVERIFY(!m_session->meshTransforming());
        QVERIFY(m_session->meshPoints().isEmpty());
        QVERIFY(!item(QStringLiteral("meshOverlay"))->isVisible());
    }

    void openRasterLoadsInBackgroundAndCanBeUndone()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("sample.ora"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray archive = ora_test::oneLayerArchive();
        QVERIFY(!archive.isEmpty());
        QCOMPARE(file.write(archive), qint64(archive.size()));
        file.close();

        Session staged;
        staged.setAutosaveEnabled(false);
        const QSize originalSize = staged.document()->size();
        QSignalSpy replaced(&staged, &Session::documentReplaced);
        QVERIFY(staged.openFile(QUrl::fromLocalFile(path)));
        QVERIFY(staged.openRasterLoading());
        QTRY_COMPARE_WITH_TIMEOUT(replaced.count(), 1, 5000);
        QCOMPARE(staged.document()->size(), QSize(8, 6));
        QCOMPARE(staged.layerCount(), 1);
        QCOMPARE(staged.activeLayerName(), QStringLiteral("Imported paint"));
        QCOMPARE(staged.document()->layer(0).image.pixelColor(0, 0), QColor(40, 120, 210, 255));
        QVERIFY(staged.modified());
        QVERIFY(!staged.openRasterLoading());
        QVERIFY(staged.openRasterStatus().contains(QStringLiteral("imported"), Qt::CaseInsensitive));
        QVERIFY(staged.canUndo());
        staged.undo();
        QCOMPARE(staged.document()->size(), originalSize);
        QCOMPARE(staged.layerCount(), 1);
    }

    void failedOpenRasterKeepsTheCurrentDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("broken.ora")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray broken = QByteArrayLiteral("not an OpenRaster archive");
        QCOMPARE(file.write(broken), qint64(broken.size()));
        file.close();

        Session staged;
        staged.setAutosaveEnabled(false);
        const QSize originalSize = staged.document()->size();
        QSignalSpy replaced(&staged, &Session::documentReplaced);
        QVERIFY(staged.openFile(QUrl::fromLocalFile(file.fileName())));
        QTRY_VERIFY_WITH_TIMEOUT(!staged.openRasterLoading(), 5000);
        QVERIFY(staged.openRasterStatus().contains(QStringLiteral("failed"), Qt::CaseInsensitive));
        QCOMPARE(staged.document()->size(), originalSize);
        QCOMPARE(staged.layerCount(), 1);
        QCOMPARE(replaced.count(), 0);
    }

    void mouseDrawsAndToolbarUndoes()
    {
        click(QStringLiteral("brush_inkpen"));
        QCOMPARE(m_session->brushName(), QStringLiteral("Ink Pen"));
        dragCanvas(QPointF(700, 400), QPointF(1200, 700));
        QVERIFY(pixel(950, 550).red() < 60);
        QVERIFY(m_session->canUndo());
        click(QStringLiteral("undoButton"));
        QCOMPARE(pixel(950, 550), QColor(Qt::white));
        click(QStringLiteral("redoButton"));
        QVERIFY(pixel(950, 550).red() < 60);
    }

    void symmetryButtonMirrors()
    {
        click(QStringLiteral("mirrorXButton"));
        QVERIFY(m_session->symmetryX());
        dragCanvas(QPointF(700, 800), QPointF(800, 900));
        QVERIFY(pixel(750, 850).red() < 60);
        QVERIFY(pixel(1920 - 750, 850).red() < 60);
        click(QStringLiteral("mirrorXButton"));
        QVERIFY(!m_session->symmetryX());
    }

    void panelsBlockTheCanvas()
    {
        // pressing and dragging inside a panel must not paint on the picture underneath it
        const QImage before = m_session->document()->composite().copy();
        QQuickItem *panel = findItem(m_window->contentItem(), QStringLiteral("brushPalette"));
        QVERIFY(panel);
        const QPoint p = panel->mapToScene(QPointF(panel->width() / 2, panel->height() - 6)).toPoint();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, p);
        QTest::mouseMove(m_window, p + QPoint(3, -4), 5);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, p + QPoint(3, -4));
        QCOMPARE(m_session->document()->composite(), before);
    }

    void fillAndLayers()
    {
        click(QStringLiteral("addLayerButton"));
        QCOMPARE(m_session->layerCount(), 2);
        QVERIFY(!m_session->document()->layer(m_session->activeLayer()).vector);
        QVERIFY(!findItem(m_window->contentItem(), QStringLiteral("addVectorLayerButton")));
        m_session->setColor(QColor("#1b98e0"));
        click(QStringLiteral("fillButton"));
        QCOMPARE(m_session->tool(), int(Session::Fill));
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(300, 200)));
        QTest::qWait(30);
        QCOMPARE(m_session->tool(), int(Session::Brush));
        QCOMPARE(pixel(300, 200), QColor("#1b98e0"));
        m_session->undo();
        QCOMPARE(pixel(300, 200), QColor(Qt::white));
        m_session->setTool(Session::Brush);
    }

    void brushPuckChangesSize()
    {
        const qreal before = m_session->brushSize();
        const QPoint p = centre(QStringLiteral("brushPuck"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, p);
        for (int i = 1; i <= 10; ++i)
            QTest::mouseMove(m_window, p + QPoint(i * 6, 0), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, p + QPoint(60, 0));
        QVERIFY2(m_session->brushSize() > before * 1.5, qPrintable(QString::number(m_session->brushSize())));
        m_session->setBrushSize(before);
    }

    void markingMenuPicksByDirection()
    {
        // press the brush marking menu and flick straight up: entry 0 is at 12 o'clock
        click(QStringLiteral("brush_marker"));
        const QPoint p = centre(QStringLiteral("brushMenu"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, p);
        for (int i = 1; i <= 8; ++i)
            QTest::mouseMove(m_window, p + QPoint(0, -i * 8), 2);
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
            QTest::qWait(120);
            m_window->grabWindow().save(qEnvironmentVariable("DRAW1_SHOT_DIR") + QStringLiteral("/draw1-marking-menu.png"));
        }
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, p + QPoint(0, -64));
        QCOMPARE(m_session->brushName(), QStringLiteral("Pencil"));
        // flick slightly up and right on the 10-entry tool menu to choose entry 2 (Picker)
        const QPoint t = centre(QStringLiteral("toolMenu"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, t);
        for (int i = 1; i <= 8; ++i)
            QTest::mouseMove(m_window, t + QPoint(i * 8, -i * 3), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, t + QPoint(64, -24));
        QCOMPARE(m_session->tool(), int(Session::Picker));
        m_session->setTool(Session::Brush);
        click(QStringLiteral("brush_inkpen"));
    }

    void cmykMixerAndSingleUseTools()
    {
        const QColor before = m_session->color();
        auto restore = qScopeGuard([&] { m_session->setColor(before); m_session->returnToBrush(); });
        QVERIFY(!anywhere(QStringLiteral("quickColourButton")));
        auto *mixer = anywhere(QStringLiteral("cmykMixer"));
        QVERIFY(mixer);
        auto mix = [mixer](int index, int amount) {
            return QMetaObject::invokeMethod(mixer, "mix", Q_ARG(QVariant, index), Q_ARG(QVariant, amount));
        };
        m_session->setColor(Qt::white);
        QVERIFY(mix(0, 100));
        QCOMPARE(m_session->color().name(), QStringLiteral("#00ffff"));
        QVERIFY(mix(3, 100));
        QCOMPARE(m_session->color().name(), QStringLiteral("#000000"));
        QVERIFY(mix(3, 0));
        QCOMPARE(m_session->color().name(), QStringLiteral("#00ffff"));
        m_session->setTool(Session::Picker);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(600,400)));
        QCOMPARE(m_session->tool(), int(Session::Brush));
        m_session->selectEraser();
        dragCanvas(QPointF(650,400), QPointF(670,400));
        QVERIFY(!m_session->brushIsEraser());
        m_session->setTool(Session::Hand);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(600,400)));
        QCOMPARE(m_session->tool(), int(Session::Brush));
        for (int shape : {Session::Line, Session::Rect, Session::Triangle, Session::Ellipse}) {
            m_session->setTool(shape);
            dragCanvas(QPointF(630,400), QPointF(650,420));
            QCOMPARE(m_session->tool(), shape);
            m_session->undo();
        }
    }

    void typingAColourDoesNotTriggerShortcuts()
    {
        // "B" and "E" are tool shortcuts; inside the hex box they must just be letters
        click(QStringLiteral("brush_marker"));
        QQuickItem *hex = findItem(m_window->contentItem(), QStringLiteral("hexInput"));
        QVERIFY(hex);
        const QPoint p = hex->mapToScene(QPointF(hex->width() / 2, hex->height() / 2)).toPoint();
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, p);
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("#BE1E2D"))
            QTest::keyClick(m_window, c);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(m_session->colorHex(), QStringLiteral("#BE1E2D"));
        QCOMPARE(m_session->brushName(), QStringLiteral("Marker"));
        QVERIFY(!m_session->brushIsEraser());
        m_session->setColor(QColor("#14161a"));
        click(QStringLiteral("brush_inkpen"));
    }

    void wheelZoomsAtPointer()
    {
        const qreal before = m_canvas->zoom();
        const QPointF anchorCanvas(600, 300);
        const QPoint anchorScreen = onScreen(anchorCanvas);
        QWheelEvent wheel(anchorScreen, m_window->mapToGlobal(anchorScreen), QPoint(), QPoint(0, 240), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(m_window, &wheel);
        QVERIFY(m_canvas->zoom() > before * 1.2);
        const QPoint after = onScreen(anchorCanvas);
        QVERIFY2((after - anchorScreen).manhattanLength() <= 2, "zoom must keep the point under the pointer");
        m_canvas->fitToView();

        // trackpad pinch and twist, as a MacBook reports them
        const qreal fitted = m_canvas->zoom();
        const QPointF at(700, 450);
        QNativeGestureEvent pinch(Qt::ZoomNativeGesture, QPointingDevice::primaryPointingDevice(), 2, at, at,
                                  m_window->mapToGlobal(at.toPoint()), 0.25, QPointF(), 1);
        QCoreApplication::sendEvent(m_window, &pinch);
        QVERIFY2(std::abs(m_canvas->zoom() / fitted - 1.25) < 0.01, qPrintable(QString::number(m_canvas->zoom() / fitted)));
        QNativeGestureEvent twist(Qt::RotateNativeGesture, QPointingDevice::primaryPointingDevice(), 2, at, at,
                                  m_window->mapToGlobal(at.toPoint()), 10.0, QPointF(), 2);
        QCoreApplication::sendEvent(m_window, &twist);
        QVERIFY(std::abs(m_canvas->viewRotation() - 10.0) < 0.01);
        m_canvas->fitToView();
    }

    void touchGestures()
    {
        QPointingDevice *touch = QTest::createTouchDevice();
        const QImage before = m_session->document()->composite().copy();
        m_session->setFingerDraws(true);

        // one finger draws
        const QPoint a = onScreen(QPointF(500, 300)), b = onScreen(QPointF(900, 300));
        QTest::touchEvent(m_window, touch).press(0, a, m_window);
        for (int i = 1; i <= 12; ++i) {
            QTest::touchEvent(m_window, touch).move(0, a + (b - a) * i / 12, m_window);
            QTest::qWait(25);
        }
        QTest::touchEvent(m_window, touch).release(0, b, m_window);
        QTest::qWait(30);
        QVERIFY(pixel(700, 300).red() < 60);

        // quick two-finger tap = undo
        const QPoint c(600, 400), d(700, 400);
        QTest::touchEvent(m_window, touch).press(0, c, m_window);
        QTest::touchEvent(m_window, touch).move(0, c, m_window).press(1, d, m_window);
        QTest::touchEvent(m_window, touch).release(0, c, m_window).release(1, d, m_window);
        QTest::qWait(30);
        QCOMPARE(m_session->document()->composite(), before);

        // pinch out = zoom in, and it must not leave a mark
        const qreal zoomBefore = m_canvas->zoom();
        QTest::touchEvent(m_window, touch).press(0, c, m_window);
        QTest::touchEvent(m_window, touch).move(0, c, m_window).press(1, d, m_window);
        for (int i = 1; i <= 10; ++i) {
            QTest::touchEvent(m_window, touch).move(0, c - QPoint(i * 10, 0), m_window).move(1, d + QPoint(i * 10, 0), m_window);
            QTest::qWait(40);
        }
        QTest::touchEvent(m_window, touch).release(0, c - QPoint(100, 0), m_window).release(1, d + QPoint(100, 0), m_window);
        QTest::qWait(30);
        QVERIFY2(m_canvas->zoom() > zoomBefore * 2.0, qPrintable(QString::number(m_canvas->zoom() / zoomBefore)));
        QCOMPARE(m_session->document()->composite(), before);
        m_canvas->fitToView();
    }

    void stylusPressureReachesTheBrush()
    {
#ifdef DRAW1_HAVE_QPA
        // Send real tablet events through Qt's platform layer, exactly as a
        // Wacom / Huion / S Pen driver would.
        // Behave like Windows Ink and Android: Qt (not the OS) turns unhandled pen
        // events into mouse events. The headless test platform defaults the other way.
        QWindowSystemInterfacePrivate::TabletEvent::setPlatformSynthesizesMouse(false);
        auto pen = [this](const QPointF &canvasPoint, double pressure, bool down) {
            const QPointF local = m_canvas->canvasToItem(canvasPoint);
            QWindowSystemInterface::handleTabletEvent(m_window, local, m_window->mapToGlobal(local.toPoint()),
                                                      int(QInputDevice::DeviceType::Stylus),
                                                      int(QPointingDevice::PointerType::Pen),
                                                      down ? Qt::LeftButton : Qt::NoButton, pressure, 0, 0, 0, 0, 0,
                                                      qint64(42), Qt::NoModifier);
            QCoreApplication::processEvents();
        };
        click(QStringLiteral("brush_inkpen"));
        m_session->setBrushSize(24);
        m_session->setFingerDraws(true);
        for (int row = 0; row < 2; ++row) {
            const double pressure = row == 0 ? 1.0 : 0.12;
            const double y = row == 0 ? 150 : 250;
            pen(QPointF(1300, y), 0.0, false); // hover in
            pen(QPointF(1300, y), pressure, true);
            for (int i = 1; i <= 20; ++i)
                pen(QPointF(1300 + i * 20, y), pressure, true);
            pen(QPointF(1700, y), 0.0, false);
            QTest::qWait(20);
        }
        auto thickness = [this](int x, int y) {
            int n = 0;
            for (int dy = -20; dy <= 20; ++dy)
                n += pixel(x, y + dy).red() < 128 ? 1 : 0;
            return n;
        };
        const int heavy = thickness(1500, 150);
        const int light = thickness(1500, 250);
        qInfo("pen stroke thickness: full pressure %d px, light pressure %d px", heavy, light);
        QVERIFY2(heavy >= 18, "full pressure should give roughly the full brush size");
        QVERIFY2(light >= 1 && light <= heavy / 2, "light pressure should give a much thinner line");
        QVERIFY(m_canvas->stylusSeen());
        QVERIFY2(!m_session->fingerDraws(), "pen mode should switch on when a stylus is first used");
        m_session->setFingerDraws(true);
        m_session->undo();
        m_session->undo();
#else
        QSKIP("Qt private platform headers are not installed; stylus simulation skipped");
#endif
    }

    void keyboardShortcuts()
    {
        m_canvas->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_G);
        QCOMPARE(m_session->tool(), int(Session::Fill));
        QTest::keyClick(m_window, Qt::Key_B);
        QCOMPARE(m_session->tool(), int(Session::Brush));
        QTest::keyClick(m_window, Qt::Key_E);
        QVERIFY(m_session->brushIsEraser());
        QTest::keyClick(m_window, Qt::Key_B);
        QVERIFY(!m_session->brushIsEraser());
        const qreal size = m_session->brushSize();
        QTest::keyClick(m_window, Qt::Key_BracketRight);
        QVERIFY(m_session->brushSize() > size);
        QTest::keyClick(m_window, Qt::Key_BracketLeft);
        QTest::keyClick(m_window, Qt::Key_X);
        QVERIFY(m_session->symmetryX());
        QTest::keyClick(m_window, Qt::Key_X);
        QVERIFY(!m_session->symmetryX());

        dragCanvas(QPointF(900, 900), QPointF(1100, 950));
        QVERIFY(pixel(1000, 925).red() < 80);
        QTest::keyClick(m_window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(pixel(1000, 925), QColor(Qt::white));
        QTest::keyClick(m_window, Qt::Key_Y, Qt::ControlModifier);
        QVERIFY(pixel(1000, 925).red() < 80);
        QTest::keyClick(m_window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(pixel(1000, 925), QColor(Qt::white));
        QTest::keyClick(m_window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier); // the other redo key
        QVERIFY(pixel(1000, 925).red() < 80);
        QTest::keyClick(m_window, Qt::Key_Z, Qt::ControlModifier);

        // Space + drag pans instead of painting
        const QImage before = m_session->document()->composite().copy();
        const QPoint origin = onScreen(QPointF(0, 0));
        QTest::keyPress(m_window, Qt::Key_Space);
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, QPoint(700, 450));
        QTest::mouseMove(m_window, QPoint(760, 480), 5);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, QPoint(760, 480));
        QTest::keyRelease(m_window, Qt::Key_Space);
        QCOMPARE(onScreen(QPointF(0, 0)), origin + QPoint(60, 30));
        QCOMPARE(m_session->document()->composite(), before);
        m_canvas->fitToView();

        // Tab hides and shows the interface
        QQuickItem *bar = findItem(m_window->contentItem(), QStringLiteral("topBar"));
        QVERIFY(bar && bar->isVisible());
        QTest::keyClick(m_window, Qt::Key_Tab);
        QVERIFY(!bar->isVisible());
        QTest::keyClick(m_window, Qt::Key_Tab);
        QVERIFY(bar->isVisible());
    }

    void importAndSelectionShortcutsAreDistinct()
    {
        QObject *root = m_engine->rootObjects().isEmpty() ? nullptr : m_engine->rootObjects().first();
        QVERIFY(root);
        QObject *importShortcut = root->findChild<QObject *>(QStringLiteral("imageImportShortcut"));
        QObject *invertShortcut = root->findChild<QObject *>(QStringLiteral("selectionInvertShortcut"));
        QVERIFY(importShortcut);
        QVERIFY(invertShortcut);
        QCOMPARE(importShortcut->property("sequence").value<QKeySequence>().toString(QKeySequence::PortableText),
                 QStringLiteral("Ctrl+Shift+I"));
        QCOMPARE(invertShortcut->property("sequence").value<QKeySequence>().toString(QKeySequence::PortableText),
                 QStringLiteral("Ctrl+Alt+I"));
    }

    void selectionControlsHaveOneClearAction()
    {
        QVERIFY(!item(QStringLiteral("selectionClear")));
        QVERIFY(item(QStringLiteral("selectionDeselect")));
    }

    void layerPanelControls()
    {
        m_session->newDocument(800, 600, Qt::white);
        QTest::qWait(60);
        click(QStringLiteral("addLayerButton"));
        QCOMPARE(m_session->layerCount(), 2);

        // blend mode chooser
        click(QStringLiteral("blendButton"));
        QTest::qWait(250);
        QQuickItem *multiply = findItem(m_window->contentItem(), QStringLiteral("blend_1"));
        QVERIFY2(multiply, "blend mode list did not open");
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier,
                          multiply->mapToScene(QPointF(multiply->width() / 2, multiply->height() / 2)).toPoint());
        QTest::qWait(250);
        QCOMPARE(m_session->activeLayerBlend(), 1);
        QCOMPARE(m_session->blendModes().at(1), QStringLiteral("Multiply"));

        // rename by double-click
        QQuickItem *list = findItem(m_window->contentItem(), QStringLiteral("layerList"));
        QVERIFY(list);
        const QPoint namePos = list->mapToScene(QPointF(list->width() - 60, 25)).toPoint();
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, namePos);
        QTest::qWait(60);
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("Ink"))
            QTest::keyClick(m_window, c);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(m_session->activeLayerName(), QStringLiteral("Ink"));

        // background swatch takes the current colour
        m_session->setColor(QColor("#f6f1e7"));
        click(QStringLiteral("backgroundSwatch"));
        QCOMPARE(m_session->backgroundColor(), QColor("#f6f1e7"));
        QCOMPARE(pixel(10, 10), QColor("#f6f1e7"));
        m_session->setColor(QColor("#14161a"));
    }

    void layerVisibilityControlsShowHideAllAndColourEachEye()
    {
        m_session->newDocument(640, 480, Qt::white);
        click(QStringLiteral("addLayerButton"));
        QCOMPARE(m_session->layerCount(), 2);

        QQuickItem *topEye = findItem(m_window->contentItem(), QStringLiteral("layerEye_0"));
        QQuickItem *bottomEye = findItem(m_window->contentItem(), QStringLiteral("layerEye_1"));
        QVERIFY(topEye);
        QVERIFY(bottomEye);
        QQuickItem *allButton = findItem(m_window->contentItem(), QStringLiteral("allLayersVisibilityButton"));
        QQuickItem *clipButton = findItem(m_window->contentItem(), QStringLiteral("clipButton"));
        QVERIFY(allButton);
        QVERIFY(clipButton);
        QCOMPARE(allButton->parentItem(), clipButton->parentItem());
        QCOMPARE(allButton->y(), clipButton->y());
        QVERIFY(allButton->x() >= clipButton->x() + clipButton->width());
        QCOMPARE(topEye->property("iconColor").value<QColor>(), QColor("#43c56e"));
        QCOMPARE(bottomEye->property("iconColor").value<QColor>(), QColor("#43c56e"));

        click(QStringLiteral("layerEye_0"));
        QVERIFY(!m_session->document()->layer(1).visible);
        QCOMPARE(topEye->property("iconColor").value<QColor>(), QColor("#ff7a70"));

        QSignalSpy allButtonClicked(allButton, SIGNAL(clicked()));
        QSignalSpy bulkLayerChanges(m_session->document(), &Document::layersChanged);
        const int compositesBeforeBulkToggle = m_session->document()->compositeCount();
        click(QStringLiteral("allLayersVisibilityButton"));
        QCOMPARE(allButtonClicked.count(), 1);
        QCOMPARE(bulkLayerChanges.count(), 1);
        QCOMPARE(m_session->document()->compositeCount(), compositesBeforeBulkToggle + 1);
        QVERIFY(m_session->document()->layer(0).visible);
        QVERIFY(m_session->document()->layer(1).visible);
        click(QStringLiteral("allLayersVisibilityButton"));
        QVERIFY(!m_session->document()->layer(0).visible);
        QVERIFY(!m_session->document()->layer(1).visible);
        click(QStringLiteral("allLayersVisibilityButton"));
        QVERIFY(m_session->document()->layer(0).visible);
        QVERIFY(m_session->document()->layer(1).visible);
    }

    void paperPicturePresets()
    {
        QTemporaryDir temp;
        const QString output=qEnvironmentVariable("DRAW1_PAPER_TEST_OUTPUT",temp.path());
        QVERIFY(QDir().mkpath(output));
        for (const QString sheet : {QString("A3"),QString("A2")}) {
            for (const int dpi : {300,600,1200,2400}) {
                QTest::keyClick(m_window,Qt::Key_N,Qt::ControlModifier);
                QTRY_VERIFY(anywhere("startPaperButton") && anywhere("startPaperButton")->isVisible());
                QVERIFY(!anywhere("printPaperLayout"));
                anywhere("printPaperSize")->setProperty("currentIndex",sheet=="A3"?0:1);
                anywhere("printPaperDpi")->setProperty("currentIndex",QList<int>{300,600,1200,2400}.indexOf(dpi));
                anywhere("newPictureLayout")->setProperty("currentIndex", 1);
                click("startPaperButton");
                auto *w=windowNamed("paperWindow");
                QTRY_VERIFY(w && w->isVisible());
                auto *page=qobject_cast<PaperCanvas *>(anywhere("paperCanvas"));
                QVERIFY(page);
                QCOMPARE(page->sheet(),sheet);
                QCOMPARE(page->dpi(),dpi);
                const QSize expected(qRound((sheet=="A2"?420:297)*dpi/25.4),
                                     qRound((sheet=="A2"?594:420)*dpi/25.4));
                QCOMPARE(page->pixels(),expected);
                const QString prefix=QDir(output).filePath(sheet+"-"+QString::number(dpi));
                const auto file=QUrl::fromLocalFile(prefix+".d1paper");
                // At 1:1, place a one-pixel mark near the far edge and cross a tile seam.
                const double scale=qMin(page->width()/expected.width(),page->height()/expected.height());
                const QPointF top((page->width()-expected.width()*scale)/2,(page->height()-expected.height()*scale)/2);
                page->begin(top+QPointF(expected.width()-2.5,expected.height()-2.5)*scale,Qt::red,1);
                page->end();
                page->begin(top+QPointF(509.5,512.5)*scale,Qt::blue,4);
                page->extend(top+QPointF(515.5,512.5)*scale);
                page->end();
                QVERIFY(page->modified());
                page->undo(); QVERIFY(page->canRedo());
                page->redo(); QVERIFY(!page->canRedo());
                QVERIFY(page->save(file)); QVERIFY(!page->modified());
                page->undo(); QVERIFY(page->load(file));
                QCOMPARE(page->pixels(),expected);
                QVERIFY(page->canUndo());
                QSignalSpy result(page,&PaperCanvas::result);
                QVERIFY(page->printPdf(QUrl::fromLocalFile(prefix+".pdf")));
                QTRY_COMPARE_WITH_TIMEOUT(result.size(),1,15000);
                QCOMPARE(result.first().first().toString(),QString("Print PDF saved."));
                QVERIFY(w->close());
                m_window->requestActivate();
                QTest::qWait(50);
            }
        }
        QTest::keyClick(m_window, Qt::Key_N, Qt::ControlModifier);
        QTRY_VERIFY(anywhere("newPictureLayout") && anywhere("startPaperButton")->isVisible());
        anywhere("printPaperSize")->setProperty("currentIndex", 0);
        anywhere("printPaperDpi")->setProperty("currentIndex", 0);
        anywhere("newPictureLayout")->setProperty("currentIndex", 0);
        click("startPaperButton");
        auto *landscapeWindow = windowNamed("paperWindow");
        QTRY_VERIFY(landscapeWindow && landscapeWindow->isVisible());
        auto *landscape = qobject_cast<PaperCanvas *>(anywhere("paperCanvas"));
        QVERIFY(landscape && landscape->horizontal());
        QCOMPARE(landscape->pixels(), QSize(qRound(420 * 300 / 25.4), qRound(297 * 300 / 25.4)));
        const QSize horizontalPixels = landscape->pixels();
        const qreal horizontalScale = qMin(landscape->width() / horizontalPixels.width(), landscape->height() / horizontalPixels.height());
        const QPointF horizontalTop((landscape->width() - horizontalPixels.width() * horizontalScale) / 2,
                                    (landscape->height() - horizontalPixels.height() * horizontalScale) / 2);
        landscape->begin(horizontalTop + QPointF(horizontalPixels.width() - 2.5, horizontalPixels.height() - 2.5) * horizontalScale, Qt::red, 1);
        landscape->end();
        landscape->begin(horizontalTop + QPointF(509.5, 512.5) * horizontalScale, Qt::blue, 4);
        landscape->extend(horizontalTop + QPointF(515.5, 512.5) * horizontalScale);
        landscape->end();
        const auto horizontalFile = QUrl::fromLocalFile(QDir(output).filePath("A3-horizontal-300.d1paper"));
        QVERIFY(landscape->save(horizontalFile));
        QVERIFY(landscape->load(horizontalFile));
        QVERIFY(landscape->horizontal());
        QSignalSpy horizontalResult(landscape, &PaperCanvas::result);
        QVERIFY(landscape->printPdf(QUrl::fromLocalFile(QDir(output).filePath("A3-horizontal-300.pdf"))));
        QTRY_COMPARE_WITH_TIMEOUT(horizontalResult.size(), 1, 15000);
        QCOMPARE(horizontalResult.first().first().toString(), QString("Print PDF saved."));
        const QString legacyPath = QDir(output).filePath("legacy-portrait.d1paper");
        QFile legacy(legacyPath);
        QVERIFY(legacy.open(QIODevice::WriteOnly));
        QDataStream legacyStream(&legacy);
        legacyStream << quint32(0x44315031) << quint16(3) << quint16(300) << quint32(0);
        legacy.close();
        QVERIFY(landscape->load(QUrl::fromLocalFile(legacyPath)));
        QVERIFY(!landscape->horizontal());
        QCOMPARE(landscape->pixels(), QSize(qRound(297 * 300 / 25.4), qRound(420 * 300 / 25.4)));
        QVERIFY(landscapeWindow->close());
        m_window->requestActivate();
    }

    void newPictureDialog()
    {
        // Earlier UI cases may leave a dirty canvas. This case exercises the
        // clean New flow; unsaved-work handling has dedicated cases below.
        QTemporaryDir savedPicture;
        QVERIFY(savedPicture.isValid());
        if (m_session->modified())
            QVERIFY(m_session->saveFile(QUrl::fromLocalFile(savedPicture.filePath(QStringLiteral("before-new.draw1")))));
        QTest::keyClick(m_window, Qt::Key_N, Qt::ControlModifier);
        QTest::qWait(300);
        QQuickItem *widthBox = findItem(m_window->contentItem(), QStringLiteral("newWidth"));
        QVERIFY2(widthBox, "New picture dialog did not open");
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier,
                           widthBox->mapToScene(QPointF(widthBox->width() / 2, widthBox->height() / 2)).toPoint());
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("1200"))
            QTest::keyClick(m_window, c);
        click(QStringLiteral("createCanvasButton"));
        QTest::qWait(300);
        QCOMPARE(m_session->document()->size(), QSize(1200, 1080));
        QCOMPARE(m_session->layerCount(), 1);
        QVERIFY(!m_session->canUndo());
        // the new canvas is fitted in the window
        QVERIFY(QRect(0, 0, 1360, 860).contains(onScreen(QPointF(1200, 1080))));
        QTest::keyClick(m_window, Qt::Key_N, Qt::ControlModifier);
        QTRY_VERIFY(anywhere(QStringLiteral("newPictureLayout")) && anywhere(QStringLiteral("createCanvasButton"))->isVisible());
        anywhere(QStringLiteral("newPictureLayout"))->setProperty("currentIndex", 1);
        click(QStringLiteral("createCanvasButton"));
        QTRY_COMPARE(m_session->document()->size(), QSize(1080, 1920));
        m_session->newDocument(1200, 1080, Qt::white);
        m_canvas->fitToView();
    }

    void colourWheelDrag()
    {
        QQuickItem *wheel = findItem(m_window->contentItem(), QStringLiteral("colorWheel"));
        QVERIFY(wheel);
        const QPoint c = wheel->mapToScene(QPointF(wheel->width() / 2, wheel->height() / 2)).toPoint();
        // top-right corner of the inner square = fully saturated, full brightness
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, c);
        QTest::mouseMove(m_window, c + QPoint(30, -30), 5);
        QTest::mouseMove(m_window, c + QPoint(52, -52), 5);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, c + QPoint(52, -52));
        QVERIFY2(m_session->saturation() > 0.9 && m_session->value() > 0.9,
                 qPrintable(QStringLiteral("s=%1 v=%2").arg(m_session->saturation()).arg(m_session->value())));
        // 12 o'clock on the ring = hue 90 degrees (yellow-green)
        const int ring = int(std::min(wheel->width(), wheel->height()) / 2 - 10);
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, c + QPoint(0, -ring));
        QVERIFY2(std::abs(m_session->hue() - 0.25) < 0.03, qPrintable(QString::number(m_session->hue())));
        m_session->setColor(QColor("#14161a"));
    }

    void editableFileKeepsNativePixelsAndPrintDensity()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto url = [&](const QString &name) { return QUrl::fromLocalFile(temp.filePath(name)); };
        QImage source(8192, 256, QImage::Format_RGB32);
        source.setDotsPerMeterX(47244);
        source.setDotsPerMeterY(47244);
        for (int y = 0; y < source.height(); ++y) {
            auto *line = reinterpret_cast<QRgb *>(source.scanLine(y));
            for (int x = 0; x < source.width(); ++x)
                line[x] = (x+y)%2 ? qRgb(0,0,0) : qRgb(255,255,255);
        }
        QVERIFY(source.save(temp.filePath("native.png")));
        Session artist;
        QVERIFY(artist.openFile(url("native.png")));
        artist.document()->floodFill(QPoint(8191,255), Qt::red, 0, false);
        const QImage painted = artist.document()->flattened(true);
        QCOMPARE(painted.pixelColor(8191,255), QColor(Qt::red));
        QVERIFY(artist.saveFile(url("native.draw1")));
        Session reopened;
        QVERIFY(reopened.openFile(url("native.draw1")));
        const QImage restored = reopened.document()->flattened(true);
        QCOMPARE(restored.size(), source.size());
        QCOMPARE(restored, painted);
        QCOMPARE(restored.dotsPerMeterX(), source.dotsPerMeterX());
        QCOMPARE(restored.dotsPerMeterY(), source.dotsPerMeterY());
        QVERIFY(reopened.exportImage(url("export.png")));
        QImage exported(temp.filePath("export.png"));
        QCOMPARE(exported.size(), source.size());
        QCOMPARE(exported.dotsPerMeterX(), source.dotsPerMeterX());
        QCOMPARE(exported.convertToFormat(painted.format()), painted);
        QImage oversized(8193, 16, QImage::Format_RGB32);
        oversized.fill(Qt::blue);
        QVERIFY(oversized.save(temp.filePath("oversize.png")));
        QVERIFY(!reopened.openFile(url("oversize.png")));
        QCOMPARE(reopened.document()->flattened(true), painted);
    }

    void filesAndSessionRestore()
    {
        QStandardPaths::setTestModeEnabled(true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString base = dir.path() + QStringLiteral("/picture with spaces");

        Session a;
        a.newDocument(640, 480, QColor("#f6f1e7"));
        BrushEngine e;
        QVERIFY(e.begin(a.document(), a.brushAt(2), Qt::black, StrokeOptions()));
        e.addPoint(QPointF(50, 50), 1.0);
        e.addPoint(QPointF(600, 400), 1.0);
        e.end();
        a.addLayer();
        a.setActiveLayerBlend(1);
        QVERIFY(a.title().endsWith(QLatin1Char('*')));

        // save adds the .draw1 ending and clears the "modified" star
        QVERIFY(a.saveFile(QUrl::fromLocalFile(base)));
        QVERIFY(QFile::exists(base + QStringLiteral(".draw1")));
        QCOMPARE(a.title(), QStringLiteral("picture with spaces.draw1"));

        Session b;
        b.setAutosaveEnabled(false);
        QVERIFY(b.openFile(QUrl::fromLocalFile(base + QStringLiteral(".draw1"))));
        QCOMPARE(b.document()->composite(), a.document()->composite());
        QCOMPARE(b.layerCount(), 2);
        QCOMPARE(b.activeLayerBlend(), 1);

        // flat exports
        QVERIFY(a.exportImage(QUrl::fromLocalFile(base + QStringLiteral(".png"))));
        QVERIFY(a.exportImage(QUrl::fromLocalFile(base + QStringLiteral(".jpg"))));
        QCOMPARE(QImage(base + QStringLiteral(".png")).size(), QSize(640, 480));
        QCOMPARE(QImage(base + QStringLiteral(".jpg")).size(), QSize(640, 480));
        QCOMPARE(QImage(base + QStringLiteral(".png")).pixelColor(5, 5), QColor("#f6f1e7"));

        // opening an ordinary image makes a one-layer picture; importing adds a layer
        QVERIFY(b.openFile(QUrl::fromLocalFile(base + QStringLiteral(".png"))));
        QCOMPARE(b.layerCount(), 1);
        QCOMPARE(b.document()->size(), QSize(640, 480));
        QVERIFY(b.importLayer(QUrl::fromLocalFile(base + QStringLiteral(".jpg"))));
        QVERIFY(b.placing()); // the image arrives floating, ready to be positioned
        b.commitPlacement();
        QCOMPARE(b.layerCount(), 2);
        QCOMPARE(b.activeLayerName(), QStringLiteral("picture with spaces"));

        // a file that is not a picture is refused and nothing changes
        QFile junk(base + QStringLiteral(".txt"));
        QVERIFY(junk.open(QIODevice::WriteOnly));
        junk.write("not a picture");
        junk.close();
        QVERIFY(!b.openFile(QUrl::fromLocalFile(base + QStringLiteral(".txt"))));
        QCOMPARE(b.layerCount(), 2);

        // a picture opened from outside (double-click in Explorer / Finder) must not
        // silently throw away unsaved work: the open picture is set aside first
        {
            Session d;
            d.newDocument(300, 200, Qt::white);
            BrushEngine stroke;
            QVERIFY(stroke.begin(d.document(), d.brushAt(2), Qt::black, StrokeOptions()));
            stroke.addPoint(QPointF(20, 20), 1.0);
            stroke.addPoint(QPointF(280, 180), 1.0);
            stroke.end();
            const QImage unsaved = d.document()->composite().copy();
            QDir recovered(QDir::fromNativeSeparators(d.recoveredFolder()));
            recovered.removeRecursively();
            QVERIFY(d.openFileFromOutside(QUrl::fromLocalFile(base + QStringLiteral(".draw1"))));
            QCOMPARE(d.document()->size(), QSize(640, 480));
            const QStringList kept = recovered.entryList({ QStringLiteral("Recovered-*.draw1") }, QDir::Files);
            QCOMPARE(kept.size(), 1);
            Session check;
            check.setAutosaveEnabled(false);
            QVERIFY(check.openFile(QUrl::fromLocalFile(recovered.filePath(kept.first()))));
            QCOMPARE(check.document()->composite(), unsaved);
            // nothing unsaved -> nothing is set aside
            QVERIFY(d.openFileFromOutside(QUrl::fromLocalFile(base + QStringLiteral(".png"))) );
            QCOMPARE(recovered.entryList({ QStringLiteral("Recovered-*.draw1") }, QDir::Files).size(), 1);
            recovered.removeRecursively();
        }

        // session backup: what one run saves, the next run gets back
        a.document()->setLayerOpacity(1, 0.5); // any change marks the session as needing a backup
        a.saveAutosave();
        Session c;
        QVERIFY(c.restoreAutosave());
        QCOMPARE(c.document()->composite(), a.document()->composite());
        QCOMPARE(c.layerCount(), 2);
        QCOMPARE(c.title(), a.title());
        QVERIFY(c.discardAutosave());
        Session afterDiscard;
        QVERIFY(!afterDiscard.restoreAutosave());
    }

    // ---- v0.2: movable panels, full screen, settings, themes, about ----------------

    QQuickItem *item(const QString &name) { return anywhere(name); }
    void dragBy(const QString &handle, const QPoint &delta)
    {
        QQuickItem *target = anywhere(handle);
        const QPoint p = centre(handle);
        QVERIFY2(target && p.x() >= 0, qPrintable(handle));
        QWindow *w = target->window();
        QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, p);
        for (int i = 1; i <= 10; ++i)
            QTest::mouseMove(w, p + delta * i / 10, 3);
        QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, p + delta);
        QTest::qWait(40);
    }

    // Drags a panel's own window the way a real mouse does: the pointer moves across the
    // desktop, so its position inside the window is "desktop position - window position".
    // Returns where the pointer ended up inside that window.
    QPoint dragWindowBy(QQuickWindow *w, const QString &handle, const QPoint &delta, bool release = true)
    {
        const QPoint local = centre(handle);
        const QPoint startGlobal = w->position() + local;
        QTest::mousePress(w, Qt::LeftButton, Qt::NoModifier, local);
        QPoint now = local;
        // (the last few steps stay put, as a hand does before letting go: a window that has
        // not caught up yet is brought into place by the next mouse movement)
        for (int i = 1; i <= 14; ++i) {
            now = startGlobal + delta * std::min(i, 10) / 10 - w->position();
            QTest::mouseMove(w, now, 3);
            QTest::qWait(5);
        }
        if (release) {
            QTest::mouseRelease(w, Qt::LeftButton, Qt::NoModifier, now);
            QTest::qWait(60);
        }
        return now;
    }

    void panelsCanBeMovedFoldedAndClosed()
    {
        m_window->resize(1360, 860);
        QTest::qWait(100);
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QVERIFY(layers);
        const QPointF start = layers->position();
        const QImage before = m_session->document()->composite().copy();
        QQuickItem *bar = item(QStringLiteral("topBar"));
        QQuickItem *cluster = item(QStringLiteral("toolCluster"));
        QVERIFY(bar && cluster);
        const QPointF barStart = bar->position();
        const QPointF clusterStart = cluster->position();

        dragBy(QStringLiteral("layers_title"), QPoint(-420, -150));
        QCOMPARE(layers->position(), start + QPointF(-420, -150));
        QCOMPARE(m_session->document()->composite(), before); // dragging a panel never paints

        // the position is written to the settings file ...
        QVERIFY(!m_prefs->value(QStringLiteral("layout/layers")).toString().isEmpty());
        // ... and a panel parked near the right edge follows that edge when the window grows
        QQuickItem *colour = item(QStringLiteral("colorPanel"));
        QVERIFY(colour);
        const qreal gap = m_window->width() - (colour->x() + colour->width());
        m_window->resize(1500, 900);
        QTest::qWait(150);
        QCOMPARE(m_window->width() - (colour->x() + colour->width()), gap);
        m_window->resize(1360, 860);
        QTest::qWait(150);

        // the toolbar and the pucks belong to the picture: they cannot be dragged off the window
        dragBy(QStringLiteral("toolbar_title"), QPoint(-3000, -3000));
        QVERIFY(bar->x() >= 0 && bar->y() >= 0);
        dragBy(QStringLiteral("toolbar_title"), QPoint(3000, 3000));
        QVERIFY(bar->x() + bar->width() <= m_window->width());
        QVERIFY(bar->y() + bar->height() <= m_window->height());
        QVERIFY(bar->window() == m_window);
        dragBy(QStringLiteral("tools_title"), QPoint(3000, -3000));
        QVERIFY(cluster->x() + cluster->width() <= m_window->width() && cluster->y() >= 0);
        QVERIFY(cluster->window() == m_window);
        m_prefs->resetLayout();
        QTest::qWait(60);
        QCOMPARE(bar->position(), barStart);
        dragBy(QStringLiteral("layers_title"), QPoint(-420, -150));

        // the toolbar and the puck cluster move too
        dragBy(QStringLiteral("toolbar_title"), QPoint(0, 300));
        QCOMPARE(bar->position().y(), barStart.y() + 300);
        dragBy(QStringLiteral("tools_title"), QPoint(300, -200));
        QCOMPARE(cluster->position(), clusterStart + QPointF(300, -200));

        // double-click the title bar folds the panel down to its title
        const qreal fullHeight = layers->height();
        const QPoint title = centre(QStringLiteral("layers_title"));
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, title);
        QTest::qWait(60);
        QVERIFY2(layers->height() < 40, qPrintable(QString::number(layers->height())));
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("layers_title")));
        QTest::qWait(60);
        QCOMPARE(layers->height(), fullHeight);

        // toolbar button closes and reopens a panel, and the choice is remembered
        QVERIFY(layers->isVisible());
        click(QStringLiteral("layersToggle"));
        QVERIFY(!layers->isVisible());
        QCOMPARE(m_prefs->flag(QStringLiteral("panels/layers"), true), false);
        click(QStringLiteral("layersToggle"));
        QVERIFY(layers->isVisible());

        // "Reset panel layout" puts everything back
        m_prefs->resetLayout();
        QTest::qWait(60);
        QCOMPARE(layers->position(), start);
        QCOMPARE(bar->position(), barStart);
        QCOMPARE(cluster->position(), clusterStart);
        QVERIFY(m_prefs->value(QStringLiteral("layout/layers")).toString().isEmpty());
    }

    void navigationPanelsMagnetizeWhenNear()
    {
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(100);
        QQuickItem *colour = item(QStringLiteral("colorPanel"));
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QVERIFY(colour && layers);
        QVERIFY(QMetaObject::invokeMethod(colour, "place", Q_ARG(QVariant, 700), Q_ARG(QVariant, 120)));
        QVERIFY(QMetaObject::invokeMethod(layers, "place", Q_ARG(QVariant, 960), Q_ARG(QVariant, 120)));
        QTest::qWait(20);

        // The current gap is 20 px. Moving 8 px closer should attract to the 8 px parking gap.
        dragBy(QStringLiteral("layers_title"), QPoint(-8, 0));
        QVERIFY2(std::abs(layers->x() - (colour->x() + colour->width() + 8)) <= 1,
                 qPrintable(QString("expected x=%1, got %2").arg(colour->x() + colour->width() + 8).arg(layers->x())));
    }

    void navigationPanelsDoNotMagnetBeyondRange()
    {
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(100);
        QQuickItem *colour = item(QStringLiteral("colorPanel"));
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QVERIFY(colour && layers);
        QVERIFY(QMetaObject::invokeMethod(colour, "place", Q_ARG(QVariant, 700), Q_ARG(QVariant, 120)));
        QVERIFY(QMetaObject::invokeMethod(layers, "place", Q_ARG(QVariant, 980), Q_ARG(QVariant, 120)));
        QTest::qWait(20);

        dragBy(QStringLiteral("layers_title"), QPoint(-10, 0));
        QVERIFY2(std::abs((layers->x() - colour->x() - colour->width()) - 30) <= 1,
                 qPrintable(QString("gap changed unexpectedly to %1").arg(layers->x() - colour->x() - colour->width())));
    }

    void puckClusterStacksAboveNavigationPanels()
    {
        QQuickItem *cluster = item(QStringLiteral("toolCluster"));
        QQuickItem *colour = item(QStringLiteral("colorPanel"));
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QQuickItem *gridOverlay = item(QStringLiteral("adjustableGridOverlay"));
        QVERIFY(cluster && colour && layers && gridOverlay);
        QVERIFY(cluster->z() > colour->z());
        QVERIFY(cluster->z() > layers->z());
        QVERIFY(cluster->z() < gridOverlay->z());
    }

    // ---- v0.4: panels can leave the main window -------------------------------------------
    void panelsCanLeaveTheWindow()
    {
        m_window->resize(1360, 860);
        m_window->setPosition(40, 30);
        QTest::qWait(150);
        m_prefs->resetLayout();
        QTest::qWait(60);
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QVERIFY(layers && layers->window() == m_window);
        QVERIFY(layers->property("detachable").toBool());
        const QPointF home = layers->position();
        const QImage before = m_session->document()->composite().copy();
        const int layerCount = m_session->layerCount();

        // drag the title bar past the right edge of the window and let go: the panel floats
        const QPoint grab = centre(QStringLiteral("layers_title"));
        const QPoint drop(m_window->width() + 150, 300);
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, grab);
        for (int i = 1; i <= 10; ++i)
            QTest::mouseMove(m_window, grab + (drop - grab) * i / 10, 3);
        QVERIFY(layers->property("tearing").toBool());          // a hint is shown, nothing has left yet
        QVERIFY(!layers->property("detached").toBool());
        QVERIFY(item(QStringLiteral("layers_dropHint"))->isVisible());
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, drop);
        QTest::qWait(120);
        QVERIFY(layers->property("detached").toBool());
        QVERIFY(!item(QStringLiteral("layers_dropHint"))->isVisible());
        QQuickWindow *own = windowNamed(QStringLiteral("layers_window"));
        QVERIFY(own);
        QTRY_VERIFY(own->isVisible());
        QVERIFY(layers->window() == own);
        QCOMPARE(layers->position(), QPointF(0, 0));
        QCOMPARE(own->width(), int(layers->width()));
        // it landed under the pointer, outside the main window
        const QPoint expected = m_window->position() + drop - (grab - home.toPoint());
        QVERIFY2((own->position() - expected).manhattanLength() <= 4,
                 qPrintable(QStringLiteral("%1,%2").arg(own->x()).arg(own->y())));
        QVERIFY(own->x() >= m_window->x() + m_window->width());
        QCOMPARE(m_session->document()->composite(), before);     // none of this painted
        QVERIFY(!m_prefs->value(QStringLiteral("layout/layers_out")).toString().isEmpty());

        // the panel still works out there
        click(QStringLiteral("addLayerButton"));
        QCOMPARE(m_session->layerCount(), layerCount + 1);
        m_session->undo();
        QCOMPARE(m_session->layerCount(), layerCount);

        // keyboard shortcuts keep working while the panel's window is the one in front
        own->requestActivate();
        QTest::qWait(60);
        QVERIFY(!m_session->brushIsEraser());
        QTest::keyClick(own, Qt::Key_E);
        QTRY_VERIFY(m_session->brushIsEraser());
        QTest::keyClick(own, Qt::Key_B);
        QTRY_VERIFY(!m_session->brushIsEraser());

        // drag it about by its title bar, in its own window
        const QPoint was = own->position();
        dragWindowBy(own, QStringLiteral("layers_title"), QPoint(60, 40));
        QTRY_COMPARE(own->position(), was + QPoint(60, 40));
        QVERIFY(layers->property("detached").toBool());
        QCOMPARE(m_prefs->value(QStringLiteral("layout/layers_out")).toString(),
                 QStringLiteral("%1 %2").arg(own->x()).arg(own->y()));

        // folding and closing work the same, and hiding the interface (Tab) hides it too
        QTest::mouseDClick(own, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("layers_title")));
        QTRY_VERIFY(own->height() < 40);
        QTest::mouseDClick(own, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("layers_title")));
        QTRY_VERIFY(own->height() > 100);
        m_window->setProperty("uiVisible", false);
        QTRY_VERIFY(!own->isVisible());
        m_window->setProperty("uiVisible", true);
        QTRY_VERIFY(own->isVisible());
        click(QStringLiteral("layersToggle"));
        QTRY_VERIFY(!own->isVisible());
        click(QStringLiteral("layersToggle"));
        QTRY_VERIFY(own->isVisible());

        // the dock button puts it back where it was in the main window
        click(QStringLiteral("layers_popout"));
        QTest::qWait(80);
        QVERIFY(!layers->property("detached").toBool());
        QVERIFY(layers->window() == m_window);
        QCOMPARE(layers->position(), home);
        QTRY_VERIFY(!own->isVisible());
        QCOMPARE(m_prefs->value(QStringLiteral("layout/layers_out")).toString(), QString());

        // the pop-out button floats it without moving it on screen
        click(QStringLiteral("layers_popout"));
        QTest::qWait(80);
        QVERIFY(layers->property("detached").toBool());
        QTRY_VERIFY(own->isVisible());
        QCOMPARE(own->position(), m_window->position() + home.toPoint());

        QTRY_VERIFY_WITH_TIMEOUT(m_prefs->value(QStringLiteral("layout/layers_out")).toString()
                                 == QStringLiteral("%1 %2").arg(own->x()).arg(own->y()), 3000);
        click(QStringLiteral("layers_popout"));
        QTest::qWait(80);
        QVERIFY(!layers->property("detached").toBool());
        QCOMPARE(layers->position(), home);

        // what was outside last time goes back out at start-up, but only to a place that still exists
        m_prefs->setValue(QStringLiteral("layout/layers_out"), QStringLiteral("99999 99999")); // a screen that is gone
        QVERIFY(QMetaObject::invokeMethod(layers, "loadDetached"));
        QVERIFY(!layers->property("detached").toBool());
        m_prefs->setValue(QStringLiteral("layout/layers_out"), QStringLiteral("not numbers"));
        QVERIFY(QMetaObject::invokeMethod(layers, "loadDetached"));
        QVERIFY(!layers->property("detached").toBool());
        m_prefs->setValue(QStringLiteral("layout/layers_out"), QStringLiteral("220 140"));
        QVERIFY(QMetaObject::invokeMethod(layers, "loadDetached"));
        QVERIFY(layers->property("detached").toBool());
        QTRY_COMPARE(own->position(), QPoint(220, 140));

        // "Reset panel layout" brings every panel home
        m_prefs->resetLayout();
        QTest::qWait(80);
        QVERIFY(!layers->property("detached").toBool());
        QVERIFY(layers->window() == m_window);
        QCOMPARE(layers->position(), home);
        QCOMPARE(m_session->document()->composite(), before);
        m_window->requestActivate();
        (void)QTest::qWaitForWindowActive(m_window, 2000);
    }

    // ---- v0.4: smooth picture, realistic brushes --------------------------------------------
    void pictureIsShownSmoothly()
    {
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        // hide the panels: this test looks at the picture itself
        m_window->setProperty("uiVisible", false);
        // the hardest possible picture: one-pixel black and white squares
        QImage checks(800, 600, QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < checks.height(); ++y)
            for (int x = 0; x < checks.width(); ++x)
                checks.setPixelColor(x, y, ((x + y) & 1) ? Qt::white : Qt::black);
        m_session->document()->loadFlatImage(checks);
        QTest::qWait(100);
        QVERIFY(!m_canvas->sharpPixels());   // smooth is the default
        QCOMPARE(m_canvas->pixelZoom(), m_canvas->zoom() * m_window->effectiveDevicePixelRatio());

        auto sample = [&](int half) {
            QTest::qWait(150);
            const QImage shot = m_window->grabWindow();
            const QPoint c(shot.width() / 2, shot.height() / 2);
            double sum = 0, sq = 0;
            int n = 0, pure = 0;
            for (int y = c.y() - half; y < c.y() + half; ++y)
                for (int x = c.x() - half; x < c.x() + half; ++x) {
                    const int v = qGray(shot.pixel(x, y));
                    sum += v;
                    sq += double(v) * v;
                    pure += v < 16 || v > 239;
                    ++n;
                }
            const double mean = sum / n;
            return QVector<double>{ mean, std::sqrt(std::max(0.0, sq / n - mean * mean)), double(pure) / n };
        };
        const bool software = qEnvironmentVariable("QT_QUICK_BACKEND") == QLatin1String("software");

        // 1. smaller than life (37%): the squares must melt into an even grey, with no speckle or moire
        m_canvas->fitToView();
        m_canvas->zoomBy(0.37 / m_canvas->zoom());
        const QVector<double> small = sample(60);
        if (!software) { // the fallback renderer has no mip-maps; it is only used without a graphics card
            QVERIFY2(std::abs(small[0] - 128) < 30, qPrintable(QStringLiteral("mean %1").arg(small[0])));
            QVERIFY2(small[1] < 14, qPrintable(QStringLiteral("not smooth when zoomed out: spread %1").arg(small[1])));
        }

        // 2. larger than life (800%): smooth by default - soft edges between the squares ...
        m_canvas->zoomBy(8.0 / m_canvas->zoom());
        const QVector<double> big = sample(40);
        if (!software) // (the fallback renderer always enlarges with square pixels)
            QVERIFY2(big[2] < 0.6, qPrintable(QStringLiteral("square pixels although smoothing is on: %1").arg(big[2])));
        // 3. ... and square pixels only when the user asks for them
        QVERIFY(QMetaObject::invokeMethod(m_window, "setSharpPixels", Q_ARG(QVariant, true)));
        QVERIFY(m_canvas->sharpPixels());
        QCOMPARE(m_prefs->flag(QStringLiteral("canvas/sharpPixels"), false), true);
        const QVector<double> sharp = sample(40);
        QVERIFY2(sharp[2] > 0.9, qPrintable(QStringLiteral("pixels not square in sharp mode: %1").arg(sharp[2])));
        // sharp mode still smooths below 400%
        m_canvas->zoomBy(2.0 / m_canvas->zoom());
        const QVector<double> sharpAtTwo = sample(40);
        if (!software)
            QVERIFY2(sharpAtTwo[2] < 0.9, qPrintable(QString::number(sharpAtTwo[2])));
        QVERIFY(QMetaObject::invokeMethod(m_window, "setSharpPixels", Q_ARG(QVariant, false)));

        // "100%" is one picture pixel on one screen pixel
        m_canvas->actualSize();
        QVERIFY(std::abs(m_canvas->pixelZoom() - 1.0) < 1e-6);

        // the first picture is at least as large as the screen, so it is never stretched to fit
        QCOMPARE(Session::startCanvasFor(QSize(1920, 1080)), QSize(1920, 1080));
        QCOMPARE(Session::startCanvasFor(QSize(1366, 768)), QSize(1920, 1080));
        QCOMPARE(Session::startCanvasFor(QSize(2560, 1440)), QSize(2560, 1440));
        QCOMPARE(Session::startCanvasFor(QSize(2880, 1800)), QSize(3840, 2160));   // a 4K-class or scaled display
        QCOMPARE(Session::startCanvasFor(QSize(1080, 1920)), QSize(1920, 1080));   // a screen turned on its side
        QCOMPARE(Session::startCanvasFor(QSize(7680, 4320)), QSize(3840, 2160));   // never more than 4K to start with

        m_window->setProperty("uiVisible", true);
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        QTest::qWait(60);
    }

    void brushTipAndFeel()
    {
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(60);
        QVERIFY(m_session->brushCount() >= 12);
        for (const char *id : { "pencil", "ballpoint", "inkpen", "calligraphy", "marker", "paintbrush", "drybrush",
                                "airbrush", "charcoal", "smudge", "eraser_hard", "eraser_soft" })
            QVERIFY2(item(QStringLiteral("brush_") + QLatin1String(id)), id);

        click(QStringLiteral("brush_pencil"));
        QCOMPARE(m_session->brushName(), QStringLiteral("Pencil"));
        QVERIFY(!m_session->brushModified());
        QVERIFY(!item(QStringLiteral("brushReset"))->isVisible());
        const int revision = m_session->brushRevision();
        const QString strokeBefore = item(QStringLiteral("brushScrapStroke"))->property("source").toString();

        // "Tip and feel" unfolds the detailed settings
        QQuickItem *more = item(QStringLiteral("brushMore"));
        QVERIFY(more);
        if (!more->isVisible())
            click(QStringLiteral("brushMoreToggle"));
        QVERIFY(more->isVisible());
        QCOMPARE(m_prefs->flag(QStringLiteral("panels/brushMore"), false), true);

        auto setting = [&](const QString &key) { return m_session->brushSettings().value(key).toDouble(); };
        auto drag = [&](const QString &name, qreal fraction) {
            QQuickItem *flick = item(QStringLiteral("brushFlick"));
            QQuickItem *slider = item(name);
            QVERIFY2(flick && slider, qPrintable(name));
            const qreal y = slider->mapToItem(flick->property("contentItem").value<QQuickItem *>(), QPointF(0, 0)).y();
            const qreal maxY = std::max(0.0, flick->property("contentHeight").toReal() - flick->height());
            flick->setProperty("contentY", std::clamp(y - 80.0, 0.0, maxY));
            QTest::qWait(40);
            const QPoint from = slider->mapToScene(QPointF(slider->width() / 2, slider->height() - 10)).toPoint();
            const QPoint to = slider->mapToScene(QPointF(6 + (slider->width() - 12) * fraction, slider->height() - 10)).toPoint();
            QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(m_window, (from + to) / 2, 5);
            QTest::mouseMove(m_window, to, 5);
            QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, to);
            QTest::qWait(40);
        };
        const double grain = setting(QStringLiteral("grain"));
        drag(QStringLiteral("brushSetting_grain"), 1.0);
        QVERIFY(setting(QStringLiteral("grain")) > 0.98);
        QVERIFY(setting(QStringLiteral("grain")) != grain);
        drag(QStringLiteral("brushSetting_roundness"), 0.0);
        QVERIFY(setting(QStringLiteral("roundness")) < 0.1);
        drag(QStringLiteral("brushSetting_angle"), 0.75);       // appears once the tip is flat
        QVERIFY(std::abs(setting(QStringLiteral("angle")) - 45.0) < 4.0);
        drag(QStringLiteral("brushSetting_pressureSize"), 1.0);
        QVERIFY(setting(QStringLiteral("sizeMinRatio")) < 0.05);
        drag(QStringLiteral("brushSetting_bristles"), 0.5);
        QVERIFY(std::abs(setting(QStringLiteral("bristles")) - 0.5) < 0.04);
        drag(QStringLiteral("brushSetting_scatter"), 0.3);
        drag(QStringLiteral("brushSetting_spacing"), 0.5);
        QVERIFY(m_session->brushModified());
        QVERIFY(m_session->brushRevision() > revision);
        // the test stroke on the scrap of paper is redrawn
        QVERIFY(item(QStringLiteral("brushScrapStroke"))->property("source").toString() != strokeBefore);
        QCOMPARE(item(QStringLiteral("brushScrapStroke"))->property("status").toInt(), 1);
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
            QQuickItem *flick = item(QStringLiteral("brushFlick"));
            flick->setProperty("contentY", 0);
        }
        shot(QStringLiteral("draw1-brush-settings"));

        // nonsense is refused
        m_session->setBrushSetting(QStringLiteral("grain"), 55.0);
        QCOMPARE(setting(QStringLiteral("grain")), 1.0);
        m_session->setBrushSetting(QStringLiteral("no such thing"), 0.5);
        m_session->setBrushSetting(QStringLiteral("grain"), std::nan(""));
        QCOMPARE(setting(QStringLiteral("grain")), 1.0);

        // the changed brush really paints differently: a flat tip at 45 degrees leaves a broad
        // mark one way and a thin one the other
        m_session->setBrushSetting(QStringLiteral("grain"), 0.0);
        m_session->setBrushSetting(QStringLiteral("scatter"), 0.0);
        m_session->setBrushSetting(QStringLiteral("bristles"), 0.0);
        m_session->setBrushSetting(QStringLiteral("spacing"), 0.05);
        m_session->setBrushSetting(QStringLiteral("sizeMinRatio"), 1.0);
        m_session->setBrushSetting(QStringLiteral("pressureOpacity"), 0.0);
        m_session->setBrushSize(40);
        m_session->setColor(QColor("#101214"));
        m_canvas->fitToView();
        auto inked = [&](const QPointF &a, const QPointF &b) {
            m_session->newDocument(1920, 1080, Qt::white);
            m_canvas->fitToView();
            dragCanvas(a, b);
            int n = 0;
            const QImage img = m_session->document()->composite();
            for (int y = 300; y < 800; y += 2)
                for (int x = 700; x < 1200; x += 2)
                    n += qGray(img.pixel(x, y)) < 128;
            return n;
        };
        const int along = inked(QPointF(800, 400), QPointF(1100, 700));    // in the direction of the tip
        const int across = inked(QPointF(1100, 400), QPointF(800, 700));   // sideways to it
        QVERIFY2(across > along * 3, qPrintable(QStringLiteral("along %1 across %2").arg(along).arg(across)));

        // what was changed is saved shortly afterwards, and comes back in a new session
        QTRY_VERIFY_WITH_TIMEOUT(m_prefs->value(QStringLiteral("brushes/custom")).toString().contains(QStringLiteral("roundness")), 3000);
        const QString saved = m_prefs->value(QStringLiteral("brushes/custom")).toString();
        QVERIFY(saved.contains(QStringLiteral("pencil")) && !saved.contains(QStringLiteral("marker")));
        {
            Session other;
            other.setAutosaveEnabled(false);
            other.loadBrushSettingsJson(saved);
            QVERIFY(other.brushAt(0).roundness < 0.1);
            QCOMPARE(other.brushAt(0).size, 40.0);
            QCOMPARE(other.brushAt(1).roundness, 1.0);
            // damaged or hostile settings are ignored or clamped
            other.loadBrushSettingsJson(QStringLiteral("{ not json"));
            other.loadBrushSettingsJson(QStringLiteral("{\"pencil\":{\"roundness\":-40,\"size\":1e9,\"grain\":\"lots\"},\"ghost\":{\"size\":3}}"));
            QVERIFY(other.brushAt(0).roundness >= 0.08);
            QVERIFY(other.brushAt(0).size <= other.brushAt(0).maxSize);
            // a larger first picture starts with larger brushes, except ones the user has sized
            Session big;
            big.setAutosaveEnabled(false);
            const double pencil = big.brushAt(0).size, marker = big.brushAt(4).size;
            big.setBrushIndex(4);
            big.setBrushSize(31);
            big.scaleDefaultBrushes(2.0);
            QCOMPARE(big.brushAt(0).size, pencil * 2);
            QCOMPARE(big.brushAt(4).size, 31.0);
            QCOMPARE(big.defaultBrushAt(4).size, marker * 2);
        }

        // the reset button puts the brush back exactly
        click(QStringLiteral("brush_pencil"));
        QVERIFY(item(QStringLiteral("brushReset"))->isVisible());
        item(QStringLiteral("brushFlick"))->setProperty("contentY", 0);
        QTest::qWait(40);
        click(QStringLiteral("brushReset"));
        click(QStringLiteral("brushReset_confirm")); // resets ask first
        QVERIFY(!m_session->brushModified());
        QCOMPARE(setting(QStringLiteral("roundness")), 1.0);
        QCOMPARE(setting(QStringLiteral("grain")), grain);
        QTRY_VERIFY_WITH_TIMEOUT(!m_prefs->value(QStringLiteral("brushes/custom")).toString().contains(QStringLiteral("roundness")), 3000);

        click(QStringLiteral("brushMoreToggle"));
        QVERIFY(!more->isVisible());
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
    }

    void cloneBrushIsInLibrary()
    {
        const int index = m_session->indexOfBrush(QStringLiteral("clone"));
        QVERIFY(index >= 0);
        QCOMPARE(m_session->brushAt(index).kind, draw1::StrokeKind::Clone);
        QCOMPARE(m_session->brushAt(index).name, QStringLiteral("Clone Brush"));
        QVERIFY(m_session->brushSets().contains(QStringLiteral("Clone")));
        m_session->setBrushIndex(index);
        QQuickItem *settings = item(QStringLiteral("cloneBrushSettings"));
        QVERIFY(settings);
        QVERIFY(settings->isVisible());
        m_session->setCloneSource(QPointF(50, 50));
        QQuickItem *marker = item(QStringLiteral("cloneSourceMarker"));
        QVERIFY(marker);
        QVERIFY(marker->isVisible());
    }

    // ---- v0.5 ---------------------------------------------------------------------------
    // the library's list of sets is longer than the window: scroll a set into view first
    void showLibrarySet(const QString &set)
    {
        QQuickItem *list = item(QStringLiteral("librarySets"));
        QVERIFY(list);
        const int index = m_session->brushSets().indexOf(set);
        QVERIFY2(index >= 0, qPrintable(set));
        QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 1 /* ListView.Contain */));
        QTest::qWait(60);
        click(QStringLiteral("librarySet_") + set);
        QTest::qWait(150);
    }

    void betaMarkAndClock()
    {
        QVERIFY(!item(QStringLiteral("versionLabel")));
#ifdef DRAW1_DEMO
        QVERIFY(m_session->demo());
        QVERIFY(m_window->title().contains(QStringLiteral("DEMO")));
#else
        QVERIFY(!m_session->demo());
        QVERIFY(!m_window->title().contains(QStringLiteral("DEMO")));
#endif
        QVERIFY(m_window->title().contains(QStringLiteral("Draw1 v" DRAW1_VERSION)));
        QQuickItem *clock = item(QStringLiteral("clockText"));
        QVERIFY(clock && item(QStringLiteral("clock"))->isVisible());
        QTRY_VERIFY(QRegularExpression(QStringLiteral("^\\d\\d:\\d\\d:\\d\\d (AM|PM|am|pm)$")).match(clock->property("text").toString()).hasMatch());
        const QString first = clock->property("text").toString();
        QTRY_VERIFY_WITH_TIMEOUT(clock->property("text").toString() != first, 2500); // it ticks
        // 24-hour clock, and hiding it, from Settings > General
        click(QStringLiteral("settingsButton"));
        QTest::qWait(300);
        click(QStringLiteral("clock24Toggle"));
        QTRY_VERIFY(QRegularExpression(QStringLiteral("^\\d\\d:\\d\\d:\\d\\d$")).match(clock->property("text").toString()).hasMatch());
        QCOMPARE(m_prefs->flag(QStringLiteral("general/clock24"), false), true);
        click(QStringLiteral("clockToggle"));
        QVERIFY(!item(QStringLiteral("clock"))->isVisible());
        click(QStringLiteral("clockToggle"));
        click(QStringLiteral("clock24Toggle"));
        QVERIFY(item(QStringLiteral("clock"))->isVisible());
        click(QStringLiteral("settingsCloseButton"));
        QTest::qWait(300);
    }

    void toolbarOrderAndTriangleTool()
    {
        m_prefs->resetLayout();
        QTest::qWait(80);
        QQuickItem *bar = item(QStringLiteral("topBar"));
        QVERIFY(bar);
        QQuickItem *scroll = item(QStringLiteral("toolbarScroller"));
        QVERIFY(scroll);
        scroll->setProperty("contentX", 0.0);
        scroll->setProperty("contentY", 0.0);
        QTest::qWait(40);
        QVERIFY(!item(QStringLiteral("versionLabel")));
        QVERIFY(!item(QStringLiteral("betaBadge")));

        const QStringList order = {
            QStringLiteral("menuButton"), QStringLiteral("galleryButton"),
            QStringLiteral("undoButton"), QStringLiteral("redoButton"), QStringLiteral("toolbarDividerHistory"),
            QStringLiteral("pickerButton"), QStringLiteral("eraserButton"), QStringLiteral("fillButton"),
            QStringLiteral("toolbarDividerFill"), QStringLiteral("brushButton"), QStringLiteral("lineButton"), QStringLiteral("rectButton"), QStringLiteral("triangleButton"),
            QStringLiteral("ellipseButton"), QStringLiteral("toolbarDivider1"), QStringLiteral("moveButton"),
            QStringLiteral("panButton"), QStringLiteral("addImageButton"), QStringLiteral("referenceButton"), QStringLiteral("clock"),
            QStringLiteral("mirrorXButton"), QStringLiteral("mirrorZButton"), QStringLiteral("radialButton"),
            QStringLiteral("guidesButton"), QStringLiteral("predictiveButton"), QStringLiteral("steadyButton"),
            QStringLiteral("penModeButton"), QStringLiteral("toolbarDivider2"), QStringLiteral("turnLeftButton"),
            QStringLiteral("turnRightButton"), QStringLiteral("toolbarDivider3"), QStringLiteral("libraryButton"),
            QStringLiteral("brushesToggle"), QStringLiteral("colorToggle"), QStringLiteral("layersToggle"),
            QStringLiteral("toolbarDivider4"), QStringLiteral("settingsButton"), QStringLiteral("minimizeWindowButton"),
            QStringLiteral("fitButton"), QStringLiteral("fullScreenButton"), QStringLiteral("exitWindowButton"),
            QStringLiteral("toolbarDivider5"), QStringLiteral("dualScreenModeButton")
        };
        qreal previous = -1.0;
        for (const QString &name : order) {
            QQuickItem *control = item(name);
            QVERIFY2(control, qPrintable(QStringLiteral("missing toolbar control: %1").arg(name)));
            const qreal position = bar->property("vertical").toBool()
                                      ? control->mapToItem(bar, QPointF(0, 0)).y()
                                      : control->mapToItem(bar, QPointF(0, 0)).x();
            QVERIFY2(position >= previous, qPrintable(QStringLiteral("toolbar order is wrong at %1").arg(name)));
            previous = position;
        }
        QCOMPARE(order.filter(QRegularExpression(QStringLiteral("^toolbarDivider"))).size(), 7);

        click(QStringLiteral("triangleButton"));
        QCOMPARE(m_session->tool(), int(Session::Triangle));
        m_session->newDocument(80, 80, Qt::white);
        m_canvas->fitToView();
        m_session->setTool(Session::Triangle); // new documents restore the default brush tool
        click(QStringLiteral("brush_inkpen")); // shape tools use the selected paint brush
        m_session->setTool(Session::Triangle);
        m_session->setColor(Qt::red);
        QTest::qWait(50);
        m_session->setColor(Qt::red);
        const QImage before = m_session->document()->composite().copy();
        dragCanvas(QPointF(12, 12), QPointF(66, 66));
        const QImage drawn = m_session->document()->composite();
        QVERIFY(drawn != before);
        QVERIFY(drawn.pixelColor(39, 12).red() > 180); // triangle apex
        QCOMPARE(drawn.pixelColor(39, 40), QColor(Qt::white)); // empty centre
        m_session->undo();
        QCOMPARE(m_session->document()->composite(), before);
    }

    // Tester 01: toolbar upright or flat, labels on buttons and pucks, a more obvious clock in
    // a chosen colour, and the panels on a second screen.
    void workspaceChoices()
    {
        m_prefs->resetLayout();
        QTest::qWait(60);
        QQuickItem *bar = item(QStringLiteral("topBar"));
        const QSizeF flat(bar->width(), bar->height());
        QVERIFY(flat.width() > 4 * flat.height());
        { // narrow windows can scroll to the later groups without clipping them
            QQuickItem *scroll = item(QStringLiteral("toolbarScroller"));
            QQuickItem *settings = item(QStringLiteral("settingsButton"));
            QVERIFY(scroll && settings);
            QVERIFY(scroll->property("contentWidth").toReal() > scroll->width());
            scroll->setProperty("contentX", scroll->property("contentWidth").toReal() - scroll->width());
            QTest::qWait(40);
            const QPointF settingsEnd = settings->mapToItem(scroll, QPointF(settings->width(), 0));
            QVERIFY2(settingsEnd.x() <= scroll->width(), "Settings remains reachable inside the toolbar viewport");
            shot(QStringLiteral("draw1-toolbar-right-groups"));
            scroll->setProperty("contentX", 0.0);
        }
        // double-clicking the grip stands it upright, against the left edge
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("toolbar_title")));
        QTRY_VERIFY(bar->height() > 4 * bar->width());
        QTRY_VERIFY(bar->x() < 20);
        QCOMPARE(m_prefs->flag(QStringLiteral("workspace/toolbarVertical"), false), true);
        QQuickItem *brushes = item(QStringLiteral("brushPalette"));
        QVERIFY2(brushes->x() >= bar->x() + bar->width(), "the Brushes panel moved clear of the upright toolbar");
        const qreal brushesFlatX = 8;
        QQuickItem *pucks = item(QStringLiteral("toolCluster"));
        QVERIFY2(pucks->x() >= brushes->x() + brushes->width() - 1, "the pucks moved along with it");
        // every button still works upright
        click(QStringLiteral("fillButton"));
        QCOMPARE(m_session->tool(), int(Session::Fill));
        click(QStringLiteral("brush_inkpen"));
        shot(QStringLiteral("draw1-toolbar-upright"));
        // labels
        QVERIFY(!item(QStringLiteral("brushPuckLabel"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(m_window, "setWorkspace", Q_ARG(QVariant, QStringLiteral("showLabels")), Q_ARG(QVariant, true)));
        QTRY_VERIFY(item(QStringLiteral("brushPuckLabel"))->isVisible());
        QVERIFY(item(QStringLiteral("fillButton"))->height() > 34);
        shot(QStringLiteral("draw1-labels"));
        // and back to a flat toolbar, centred at the top
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("toolbar_title")));
        QTRY_VERIFY(bar->width() > 4 * bar->height());
        QTRY_VERIFY(std::abs(bar->x() + bar->width() / 2 - m_window->width() / 2.0) < 30);
        QVERIFY(bar->y() < 20);
        QTRY_COMPARE(brushes->x(), brushesFlatX); // and the Brushes panel went back
        shot(QStringLiteral("draw1-labels-flat"));
        QVERIFY(QMetaObject::invokeMethod(m_window, "setWorkspace", Q_ARG(QVariant, QStringLiteral("showLabels")), Q_ARG(QVariant, false)));
        QTRY_COMPARE(item(QStringLiteral("fillButton"))->height(), 34.0);
        // the clock: red digits by default, blue on request, bigger than ordinary text
        QQuickItem *digits = item(QStringLiteral("clockText"));
        QCOMPARE(digits->property("color").value<QColor>(), QColor("#ff3b30"));
        QVERIFY(digits->property("font").value<QFont>().pixelSize() >= 16);
        QTest::keyClick(m_window, Qt::Key_Comma, Qt::ControlModifier); // Settings
        QTRY_VERIFY(item(QStringLiteral("clockColour_blue")) && item(QStringLiteral("clockColour_blue"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(m_window, "setWorkspace", Q_ARG(QVariant, QStringLiteral("clockColour")), Q_ARG(QVariant, QStringLiteral("blue"))));
        QTRY_COMPARE(digits->property("color").value<QColor>(), QColor("#36a3ff"));
        QCOMPARE(m_prefs->value(QStringLiteral("workspace/clockColour")).toString(), QStringLiteral("blue"));
        QVERIFY(item(QStringLiteral("glassStillToggle")));
        click(QStringLiteral("settingsCloseButton"));
        QTest::qWait(300);
        QVERIFY(QMetaObject::invokeMethod(m_window, "setWorkspace", Q_ARG(QVariant, QStringLiteral("clockColour")), Q_ARG(QVariant, QStringLiteral("red"))));
        // two screens: the panels go side by side onto the other screen, Layers as tall as it
        const QRectF other(m_window->x() + m_window->width() + 40, m_window->y(), 1280, 1000);
        QVERIFY(QMetaObject::invokeMethod(m_window, "spreadPanels", Q_ARG(QVariant, other)));
        QQuickWindow *layersWin = windowNamed(QStringLiteral("layers_window"));
        QQuickWindow *brushesWin = windowNamed(QStringLiteral("brushes_window"));
        QTRY_VERIFY(layersWin && layersWin->isVisible() && brushesWin && brushesWin->isVisible());
        QVERIFY(brushesWin->x() >= other.x() && layersWin->x() > brushesWin->x() + brushesWin->width());
        QVERIFY2(layersWin->height() > 850, qPrintable(QString::number(layersWin->height())));
        QVERIFY(QMetaObject::invokeMethod(m_window, "gatherPanels"));
        QTRY_VERIFY(!layersWin->isVisible());
        m_prefs->resetLayout();
        QTest::qWait(100);
    }

    // Tester 01: reset buttons are red, warn first, and the warning fades after five seconds.
    void resetsAreRedAndAsk()
    {
        m_prefs->resetLayout();
        QTest::qWait(60);
        QQuickItem *bar = item(QStringLiteral("topBar"));
        const qreal home = bar->y();
        const QPoint grip = centre(QStringLiteral("toolbar_title"));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, grip);
        QTRY_VERIFY2(bar->property("dragging").toBool(), "toolbar grip did not enter drag state");
        for (int i = 1; i <= 10; ++i)
            QTest::mouseMove(m_window, grip + QPoint(0, i * 3), 3);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, grip + QPoint(0, 30));
        QTest::qWait(40);
        const qreal moved = bar->y();
        QVERIFY2(moved > home + 20,
                 qPrintable(QStringLiteral("toolbar y did not move enough: home=%1 moved=%2")
                                .arg(home).arg(moved)));
        QTest::keyClick(m_window, Qt::Key_Comma, Qt::ControlModifier); // open Settings independently of the moved toolbar
        QTest::qWait(300);
        QTRY_VERIFY(item(QStringLiteral("settingsTab_0")));
        click(QStringLiteral("settingsTab_0")); // reset controls live on the General page
        QQuickItem *reset = item(QStringLiteral("resetLayoutButton"));
        QVERIFY(reset);
        const QColor red = reset->childItems().first()->property("color").value<QColor>();
        QVERIFY2(red.red() > 180 && red.green() < 80 && red.blue() < 80, qPrintable(red.name()));
        // the warning, and "Keep it"
        click(QStringLiteral("resetLayoutButton"));
        QTRY_VERIFY(reset->property("asking").toBool());
        QVERIFY(item(QStringLiteral("resetLayoutButton_confirm")));
        shot(QStringLiteral("draw1-reset-warning"));
        click(QStringLiteral("resetLayoutButton_cancel"));
        QTRY_VERIFY(!reset->property("asking").toBool());
        QCOMPARE(bar->y(), moved);
        // left alone, it fades away after five seconds and nothing is reset
        click(QStringLiteral("resetLayoutButton"));
        QTRY_VERIFY(reset->property("asking").toBool());
        QTest::mouseMove(m_window, QPoint(5, m_window->height() - 5));
        QTest::qWait(4500);
        QVERIFY(reset->property("asking").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(!reset->property("asking").toBool(), 3000);
        QCOMPARE(bar->y(), moved);
        // "Reset" does it
        click(QStringLiteral("resetLayoutButton"));
        QTRY_VERIFY(reset->property("asking").toBool());
        click(QStringLiteral("resetLayoutButton_confirm"));
        QTRY_COMPARE(bar->y(), home);
        click(QStringLiteral("settingsCloseButton"));
        QTest::qWait(300);
    }

    void brushLibraryAndPanel()
    {
        m_prefs->resetLayout();
        QTest::qWait(60);
        // the panel shows exactly the twelve chosen brushes
        QCOMPARE(m_session->kit().size(), 12);
        QVERIFY(item(QStringLiteral("brush_pencil")) && item(QStringLiteral("brush_eraser_soft")));
        QVERIFY(!item(QStringLiteral("brush_snow")));
        QVERIFY(m_session->brushes().size() >= 90);
        click(QStringLiteral("libraryButton"));
        QTest::qWait(300);
        QVERIFY(item(QStringLiteral("librarySets")) && item(QStringLiteral("librarySets"))->isVisible());
        showLibrarySet(QStringLiteral("Nature"));
        click(QStringLiteral("lib_snow"));
        QCOMPARE(m_session->currentBrush().id, QStringLiteral("snow"));
        QVERIFY(item(QStringLiteral("libraryHint"))->property("text").toString().contains(QStringLiteral("Snow")));
        shot(QStringLiteral("draw1-brush-library"));
        // put it in the fourth place of the panel
        click(QStringLiteral("kitSlot_3"));
        QCOMPARE(m_session->kit().at(3).toInt(), m_session->indexOfBrush(QStringLiteral("snow")));
        // a paint brush cannot go in an eraser place, and the other way round
        QVERIFY(!m_session->setKitSlot(10, m_session->indexOfBrush(QStringLiteral("snow"))));
        QVERIFY(!m_session->setKitSlot(0, m_session->indexOfBrush(QStringLiteral("eraser_pencil"))));
        QVERIFY(!m_session->setKitSlot(99, 0));
        showLibrarySet(QStringLiteral("Erasers"));
        click(QStringLiteral("lib_eraser_kneaded"));
        click(QStringLiteral("kitSlot_11"));
        QCOMPARE(m_session->kit().at(11).toInt(), m_session->indexOfBrush(QStringLiteral("eraser_kneaded")));
        click(QStringLiteral("libraryClose"));
        QTest::qWait(300);
        QVERIFY(item(QStringLiteral("brush_snow")) && item(QStringLiteral("brush_eraser_kneaded")));
        QVERIFY(!item(QStringLiteral("brush_calligraphy")));       // it was replaced
        // the marking menu offers the same twelve
        QVERIFY(item(QStringLiteral("brushMenu"))->property("entries").toStringList().contains(QStringLiteral("Snow")));
        // E picks the panel's eraser
        m_window->requestActivate();
        (void)QTest::qWaitForWindowActive(m_window, 2000);
        click(QStringLiteral("brush_snow"));
        m_canvas->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_E);
        QCOMPARE(m_session->currentBrush().id, QStringLiteral("eraser_hard"));
        QTest::keyClick(m_window, Qt::Key_B);
        // kept between runs
        QTRY_COMPARE_WITH_TIMEOUT(m_prefs->value(QStringLiteral("state/kit")).toString(), m_session->kitText(), 3000);
        {
            Session other;
            other.setAutosaveEnabled(false);
            other.loadKitText(m_prefs->value(QStringLiteral("state/kit")).toString());
            QCOMPARE(other.kitText(), m_session->kitText());
            other.loadKitText(QStringLiteral("nonsense,1,2"));                 // ignored
            QCOMPARE(other.kitText(), m_session->kitText());
        }
        m_session->resetKit();
        QVERIFY(item(QStringLiteral("brush_calligraphy")));

        // presets
        m_session->setTool(Session::Brush);
        m_session->setBrushIndex(m_session->indexOfBrush(QStringLiteral("inkpen")));
        QCOMPARE(m_session->currentBrush().id, QStringLiteral("inkpen"));
        QVERIFY(!m_session->brushIsEraser());
        m_session->setBrushSetting(QStringLiteral("roundness"), 0.2);
        m_session->setBrushSetting(QStringLiteral("angle"), 30);
        const int before = m_session->brushes().size();
        const int preset = m_session->savePreset(QStringLiteral("My nib"));
        QCOMPARE(m_session->brushes().size(), before + 1);
        QCOMPARE(m_session->brushIndex(), preset);
        QCOMPARE(m_session->brushName(), QStringLiteral("My nib"));
        QVERIFY(m_session->brushIsUser() && !m_session->brushModified());
        QVERIFY(m_session->brushSets().contains(QStringLiteral("My presets")));
        QCOMPARE(m_session->currentBrush().roundness, 0.2);
        QCOMPARE(m_session->brushAt(m_session->indexOfBrush(QStringLiteral("inkpen"))).roundness,
                 draw1::defaultBrushes().at(2).roundness); // the tweaks went into the preset, not the Ink Pen
        QVERIFY(m_session->setKitSlot(2, preset));
        QTRY_VERIFY_WITH_TIMEOUT(m_prefs->value(QStringLiteral("brushes/presets")).toString().contains(QStringLiteral("My nib")), 3000);
        {
            Session other;
            other.setAutosaveEnabled(false);
            other.loadPresetsJson(m_prefs->value(QStringLiteral("brushes/presets")).toString());
            const int i = other.indexOfBrush(m_session->currentBrush().id);
            QVERIFY(i >= 0);
            QCOMPARE(other.brushAt(i).name, QStringLiteral("My nib"));
            QCOMPARE(other.brushAt(i).angle, 30.0);
            // hostile preset files are ignored or clamped
            other.loadPresetsJson(QStringLiteral("[{\"id\":\"pencil\"},{\"id\":\"user_99\",\"settings\":{\"size\":1e12,\"tip\":-4}},7, \"x\"]"));
            const int j = other.indexOfBrush(QStringLiteral("user_99"));
            QVERIFY(j >= 0 && other.brushAt(j).size <= other.brushAt(j).maxSize && other.brushAt(j).tip >= 0);
            QCOMPARE(other.brushAt(other.indexOfBrush(QStringLiteral("pencil"))).user, false);
        }
        // the panel's preset button, and deleting from the library
        if (!item(QStringLiteral("brushMore"))->isVisible())
            click(QStringLiteral("brushMoreToggle"));
        QVERIFY(item(QStringLiteral("deletePresetButton"))->isVisible());
        QVERIFY(!m_session->deletePreset(0));                    // only presets can be deleted
        click(QStringLiteral("libraryButton"));
        QTest::qWait(300);
        showLibrarySet(QStringLiteral("My presets"));
        click(QStringLiteral("deletePreset_") + m_session->currentBrush().id);
        QCOMPARE(m_session->brushes().size(), before);
        QVERIFY(!m_session->brushSets().contains(QStringLiteral("My presets")));
        QCOMPARE(m_session->kit().at(2).toInt(), m_session->indexOfBrush(QStringLiteral("inkpen"))); // its place went back
        click(QStringLiteral("libraryClose"));
        QTest::qWait(300);
        click(QStringLiteral("brushMoreToggle"));
        m_session->resetBrush();
        click(QStringLiteral("brush_inkpen"));
    }

    // A pen sends many more positions than the screen shows frames: the dabs are laid at once,
    // but the picture is redrawn only once per frame, and mirrored copies are redrawn as
    // separate small places, not one strip across the picture.
    void redrawsOncePerFrame()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        m_session->setColor(QColor("#101214"));
        m_session->setSymmetryX(true);
        QTest::qWait(50);
        auto send = [this](QEvent::Type type, const QPointF &canvasPt, Qt::MouseButtons buttons) {
            const QPointF local = onScreen(canvasPt);
            QMouseEvent ev(type, local, local, m_window->mapToGlobal(local), Qt::LeftButton, buttons, Qt::NoModifier);
            QCoreApplication::sendEvent(m_window, &ev);
        };
        Document *doc = m_session->document();
        const int before = doc->compositeCount();
        send(QEvent::MouseButtonPress, QPointF(300, 300), Qt::LeftButton);
        for (int i = 1; i <= 60; ++i)
            send(QEvent::MouseMove, QPointF(300 + i * 5, 300 + i * 2), Qt::LeftButton);
        QCOMPARE(doc->compositeCount(), before); // nothing redrawn yet: no frame has passed
        QTRY_VERIFY(doc->compositeCount() > before);
        QVERIFY2(doc->compositeCount() - before <= 6, qPrintable(QString::number(doc->compositeCount() - before)));
        send(QEvent::MouseButtonRelease, QPointF(600, 420), Qt::NoButton);
        QTest::qWait(50);
        QVERIFY(pixel(450, 360).red() < 100);          // the stroke
        QVERIFY(pixel(1920 - 450, 360).red() < 100);   // its mirror image
        QVERIFY(pixel(960, 360).red() > 200);          // and nothing between them
        m_session->undo();
        m_session->setSymmetryX(false);
    }

    void predictiveStrokeOnCanvas()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        m_session->setColor(QColor("#101214"));
        click(QStringLiteral("predictiveButton"));
        QCOMPARE(m_session->predictive(), 2);
        QVERIFY(item(QStringLiteral("predictiveLevel"))->isVisible());
        // a shaky line becomes straight
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(400, 500)));
        for (int i = 1; i <= 40; ++i)
            QTest::mouseMove(m_window, onScreen(QPointF(400 + i * 25, 500 + ((i % 2) ? 9 : -9))), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(QPointF(1400, 500)));
        QTest::qWait(40);
        int onLine = 0, offLine = 0;
        for (int x = 500; x < 1300; x += 10) {
            onLine += pixel(x, 500).red() < 100;
            offLine += pixel(x, 512).red() < 100 || pixel(x, 488).red() < 100;
        }
        QVERIFY2(onLine > 75 && offLine < 5, qPrintable(QString("on %1 off %2").arg(onLine).arg(offLine)));
        m_session->undo();
        // a rough circle becomes round
        const QPointF c(960, 540);
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(c + QPointF(300, 0)));
        for (int i = 1; i <= 72; ++i) {
            const double a = i * 2 * 3.14159265 / 72, r = 300 + ((i % 3) - 1) * 10;
            QTest::mouseMove(m_window, onScreen(c + QPointF(r * std::cos(a), r * std::sin(a))), 2);
        }
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(c + QPointF(300, 0)));
        QTest::qWait(40);
        int round = 0;
        for (int k = 0; k < 36; ++k) {
            const double a = k * 2 * 3.14159265 / 36;
            round += pixel(int(c.x() + 300 * std::cos(a)), int(c.y() + 300 * std::sin(a))).red() < 100;
        }
        QVERIFY2(round >= 33, qPrintable(QString::number(round)));
        m_session->undo();
        click(QStringLiteral("predictiveButton"));
        QCOMPARE(m_session->predictive(), 0);
    }

    // Tester 01: radial symmetry needs a centre pin that can be moved and locked.
    void radialCentrePin()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        m_session->setColor(QColor("#101214"));
        m_session->setRadialLocked(false);
        m_session->resetRadialCenter();
        click(QStringLiteral("radialButton"));
        QQuickItem *pin = item(QStringLiteral("radialPin"));
        QTRY_VERIFY(pin && pin->isVisible());
        const auto radialLines = GuideOverlay::computeLines(m_canvas, m_session, m_canvas->width(), m_canvas->height());
        QVERIFY(!radialLines.isEmpty());
        QCOMPARE(radialLines.front().colour, QColor(22, 119, 255, 210));
        QCOMPARE(radialLines.front().width, qreal(1.5));
        auto pinAt = [&] { return pin->mapToScene(QPointF(pin->width() / 2, pin->height() / 2)); };
        QVERIFY((pinAt() - QPointF(onScreen(QPointF(960, 540)))).manhattanLength() < 4);
        auto dragPin = [&](const QPointF &toCanvas) {
            const QPoint from = pinAt().toPoint(), to = onScreen(toCanvas);
            QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, from);
            for (int i = 1; i <= 10; ++i)
                QTest::mouseMove(m_window, from + (to - from) * i / 10, 5);
            QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, to);
            QTest::qWait(30);
        };
        dragPin(QPointF(600, 400));
        QVERIFY2((m_session->radialCenter() - QPointF(600, 400)).manhattanLength() < 6, qPrintable(QString("%1,%2").arg(m_session->radialCenter().x()).arg(m_session->radialCenter().y())));
        // strokes now turn about the new centre
        const QPointF c = m_session->radialCenter();
        dragCanvas(c + QPointF(0, -100), c + QPointF(0, -60));
        QVERIFY(pixel(int(c.x()), int(c.y() + 80)).red() < 120);   // the copy opposite
        QVERIFY(pixel(960, 540 - 80).red() > 240);                  // nothing round the middle of the picture
        m_session->undo();
        // locked: it stays where it is
        click(QStringLiteral("radialLockButton"));
        QVERIFY(m_session->radialLocked());
        dragPin(QPointF(1400, 800));
        QVERIFY((m_session->radialCenter() - c).manhattanLength() < 1);
        m_session->resetRadialCenter();
        QVERIFY((m_session->radialCenter() - c).manhattanLength() < 1);
        shot(QStringLiteral("draw1-radial-pin"));
        // kept between runs
        m_session->saveState(m_prefs);
        QVERIFY(m_prefs->value(QStringLiteral("state/radialCenter")).toString().endsWith(QLatin1String(" 1")));
        click(QStringLiteral("radialLockButton"));
        QVERIFY(!m_session->radialLocked());
        m_session->resetRadialCenter();
        QVERIFY((m_session->radialCenter() - QPointF(960, 540)).manhattanLength() < 1);
        click(QStringLiteral("radialButton"));
        QVERIFY(!pin->isVisible());
    }

    // Tester 01: an eyedropper in the Colour panel that picks a colour from anywhere on screen.
    void screenColourPicker()
    {
        m_session->newDocument(1920, 1080, QColor("#3366cc"));
        m_canvas->fitToView();
        m_session->setColor(QColor("#101214"));
        QTest::qWait(150);
        QObject *picker = m_engine->rootContext()->contextProperty(QStringLiteral("screenPicker")).value<QObject *>();
        QVERIFY(picker);
        click(QStringLiteral("screenPickButton"));
        QQuickWindow *cover = nullptr;
        QTRY_VERIFY((cover = windowNamed(QStringLiteral("screenPickWindow_0"))) && cover->isVisible());
        QVERIFY(QTest::qWaitForWindowExposed(cover));
        shot(QStringLiteral("draw1-screen-picker-behind"));
        // click where the picture is (in desktop coordinates, then inside the covering window)
        const QPoint global = m_window->mapToGlobal(onScreen(QPointF(960, 540)));
        const QPoint local = global - cover->position();
        QTest::mouseMove(cover, local);
        QTest::qWait(50);
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty())
            cover->grabWindow().save(qEnvironmentVariable("DRAW1_SHOT_DIR") + QStringLiteral("/draw1-screen-picker.png"));
        QTest::mouseClick(cover, Qt::LeftButton, Qt::NoModifier, local);
        QTRY_VERIFY(!picker->property("active").toBool());
        const QColor got = m_session->color();
        QVERIFY2(std::abs(got.red() - 0x33) <= 3 && std::abs(got.green() - 0x66) <= 3 && std::abs(got.blue() - 0xcc) <= 3,
                 qPrintable(got.name()));
        QTRY_VERIFY(!windowNamed(QStringLiteral("screenPickWindow_0")) || !windowNamed(QStringLiteral("screenPickWindow_0"))->isVisible());
        // Esc leaves the colour as it was
        m_session->setColor(QColor("#101214"));
        QVERIFY(QMetaObject::invokeMethod(picker, "capture"));
        QTRY_VERIFY((cover = windowNamed(QStringLiteral("screenPickWindow_0"))) && cover->isVisible());
        QVERIFY(QTest::qWaitForWindowExposed(cover));
        cover->requestActivate();
        QTest::qWait(50);
        QTest::keyClick(cover, Qt::Key_Escape);
        QTRY_VERIFY(!picker->property("active").toBool());
        QCOMPARE(m_session->colorHex(), QStringLiteral("#101214"));
        m_session->newDocument(1920, 1080, Qt::white);
    }

    void radialSymmetryAndGuides()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        click(QStringLiteral("brush_inkpen"));
        m_session->setColor(QColor("#101214"));
        click(QStringLiteral("mirrorXButton"));
        QVERIFY(m_session->symmetryX());
        click(QStringLiteral("radialButton"));
        QCOMPARE(m_session->radial(), 6);
        QVERIFY(!m_session->symmetryX());          // radial replaces mirror symmetry
        QVERIFY(item(QStringLiteral("radialCount"))->isVisible());
        dragCanvas(QPointF(960, 200), QPointF(960, 260));
        for (int k = 0; k < 6; ++k) {
            const double a = -3.14159265 / 2 + k * 3.14159265 / 3;
            QVERIFY2(pixel(int(960 + 310 * std::cos(a)), int(540 + 310 * std::sin(a))).red() < 120, qPrintable(QString::number(k)));
        }
        m_session->undo();
        click(QStringLiteral("radialButton"));
        QCOMPARE(m_session->radial(), 0);

        // perspective guides: two vanishing points with handles
        click(QStringLiteral("guidesButton"));
        QCOMPARE(m_session->guideMode(), 2);
        QVERIFY(item(QStringLiteral("guideOverlay"))->isVisible() || item(QStringLiteral("guideOverlayPainted"))->isVisible());
        {   // the guide lines: a horizon and a fan from each of the two vanishing points
            auto *guides = qobject_cast<GuideOverlay *>(item(QStringLiteral("guideOverlay")));
            QVERIFY(guides);
            const auto lines = guides->lines();
            QVERIFY2(lines.size() > 2 * 28, qPrintable(QString::number(lines.size())));
        }
        QQuickItem *h0 = item(QStringLiteral("vanishingPoint_0"));
        QVERIFY(h0 && item(QStringLiteral("vanishingPoint_1")) && !item(QStringLiteral("vanishingPoint_2")));
        shot(QStringLiteral("draw1-perspective"));
        click(QStringLiteral("guideMode_3"));
        QVERIFY(item(QStringLiteral("vanishingPoint_2")));
        click(QStringLiteral("guideMode_1"));
        QCOMPARE(m_session->guideMode(), 1);
        // move the vanishing point by dragging its handle
        h0 = item(QStringLiteral("vanishingPoint_0"));
        const QPointF before = m_session->guidePoints().at(0).toPointF();
        QVERIFY(item(QStringLiteral("guideLockToggle")));
        click(QStringLiteral("guideLockToggle"));
        QVERIFY(m_session->property("guideLocked").toBool());
        dragBy(QStringLiteral("vanishingPoint_0"), QPoint(-100, 40));
        QCOMPARE(m_session->guidePoints().at(0).toPointF(), before);
        click(QStringLiteral("guideLockToggle"));
        QVERIFY(!m_session->property("guideLocked").toBool());
        dragBy(QStringLiteral("vanishingPoint_0"), QPoint(-100, 40));
        const QPointF after = m_session->guidePoints().at(0).toPointF();
        QVERIFY2(std::abs((after - before).x() - (-100 / m_canvas->zoom())) < 4, qPrintable(QString("%1").arg((after - before).x())));
        // a rough stroke towards the vanishing point is snapped exactly onto the line to it
        const QPointF vp = after, start(1300, 900); // (clear of the pucks at the bottom left)
        const QPointF dir = (vp - start) / std::hypot(vp.x() - start.x(), vp.y() - start.y());
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(start));
        for (int i = 1; i <= 30; ++i)
            QTest::mouseMove(m_window, onScreen(start + dir * (i * 15.0) + QPointF((i % 2) ? 10 : -10, 0)), 2);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, onScreen(start + dir * 450.0));
        QTest::qWait(40);
        int on = 0;
        for (int i = 3; i <= 27; ++i) {
            const QPointF p = start + dir * (i * 15.0);
            on += pixel(int(std::round(p.x())), int(std::round(p.y()))).red() < 100;
        }
        QVERIFY2(on >= 24, qPrintable(QString::number(on)));
        m_session->undo();
        // guides can be switched off and keep their place
        click(QStringLiteral("guidesButton"));
        QCOMPARE(m_session->guideMode(), 0);
        QVERIFY(!item(QStringLiteral("guideOverlay"))->isVisible() && !item(QStringLiteral("guideOverlayPainted"))->isVisible());
        m_session->setGuidePoint(0, std::nan(""), 5);           // ignored
        m_session->setGuidePoint(7, 5, 5);                       // ignored
        QCOMPARE(m_session->guidePoints().at(0).toPointF(), after);
    }

    void clippingAndMaskInThePanel()
    {
        m_prefs->resetLayout();
        m_session->newDocument(1920, 1080, Qt::white);
        m_canvas->fitToView();
        QTest::qWait(60);
        click(QStringLiteral("brush_marker"));
        m_session->setBrushOpacity(1.0);
        m_session->setBrushSize(60);
        m_session->setColor(QColor("#cc0000"));
        dragCanvas(QPointF(500, 500), QPointF(900, 500));          // base: red, left side
        QVERIFY(!item(QStringLiteral("clipButton"))->isEnabled()); // the bottom layer has nothing to clip to
        click(QStringLiteral("addLayerButton"));
        m_session->setColor(QColor("#0000cc"));
        dragCanvas(QPointF(500, 560), QPointF(1400, 560));        // overlaps the red bar a little
        QVERIFY(pixel(1200, 560).blue() > 150);
        click(QStringLiteral("clipButton"));
        QVERIFY(m_session->activeLayerClipped());
        QCOMPARE(pixel(1200, 560), QColor(Qt::white));            // nothing below: hidden
        QVERIFY(pixel(700, 535).blue() > 150);                    // over the red: shown
        click(QStringLiteral("clipButton"));
        QVERIFY(!m_session->activeLayerClipped());
        // a layer mask: painting hides, erasing shows
        click(QStringLiteral("addMaskButton"));
        QVERIFY(m_session->activeLayerHasMask() && m_session->editingMask());
        QVERIFY(item(QStringLiteral("editMaskButton"))->isVisible());
        QVERIFY(item(QStringLiteral("maskThumb_0")));
        click(QStringLiteral("brush_marker"));
        dragCanvas(QPointF(1200, 500), QPointF(1200, 620));
        QCOMPARE(pixel(1200, 560), QColor(Qt::white));
        QVERIFY(pixel(1000, 560).blue() > 150);
        shot(QStringLiteral("draw1-layer-mask"));
        // fill does not act on the mask
        m_session->setTool(Session::Fill);
        dragCanvas(QPointF(100, 100), QPointF(101, 101), 1);
        QCOMPARE(pixel(100, 100), QColor(Qt::white));
        m_session->setTool(Session::Brush);
        // click the layer picture: back to painting the layer
        click(QStringLiteral("layerThumb_0"));
        QVERIFY(!m_session->editingMask());
        click(QStringLiteral("maskThumb_0"));
        QVERIFY(m_session->editingMask());
        click(QStringLiteral("invertMaskButton"));
        QVERIFY(pixel(1200, 560).blue() > 150);
        QCOMPARE(pixel(1000, 560), QColor(Qt::white));
        m_session->undo();
        click(QStringLiteral("applyMaskButton"));
        QVERIFY(!m_session->activeLayerHasMask() && !m_session->editingMask());
        QCOMPARE(pixel(1200, 560), QColor(Qt::white));            // hidden for good
        m_session->undo();
        click(QStringLiteral("deleteMaskButton"));
        QVERIFY(pixel(1200, 560).blue() > 150);                   // everything shows again
        m_session->newDocument(1920, 1080, Qt::white);
    }

    void galleryAndPdf()
    {
        QQuickWindow *w = m_window;
        // save into the gallery, twice: two pictures
        m_session->newDocument(800, 600, QColor("#f6f1e7"));
        click(QStringLiteral("brush_marker"));
        m_session->setColor(QColor("#336699"));
        m_canvas->fitToView();
        dragCanvas(QPointF(100, 300), QPointF(700, 300));
        QVERIFY(m_session->saveToGallery());
        QVERIFY(m_session->hasFile());
        QVERIFY(QFileInfo(QDir::fromNativeSeparators(m_session->galleryFolder())).isDir());
        m_session->newDocument(640, 480, Qt::white);
        QTest::qWait(1100); // a different time in the name
        QVERIFY(m_session->saveToGallery());
        click(QStringLiteral("galleryButton"));
        QTest::qWait(300);
        QVERIFY(item(QStringLiteral("galleryGrid")) && item(QStringLiteral("galleryGrid"))->isVisible());
        QObject *model = m_engine->rootContext()->contextProperty(QStringLiteral("gallery")).value<QObject *>();
        QVERIFY(model);
        QTRY_COMPARE(model->property("count").toInt(), 2);
        QTRY_VERIFY(item(QStringLiteral("galleryItem_1")));
        QTest::qWait(600); // thumbnails are made in the background
        shot(QStringLiteral("draw1-gallery"));
        // open the older one (the newest is first)
        click(QStringLiteral("galleryItem_1"));
        QTRY_VERIFY(!item(QStringLiteral("galleryGrid")) || !item(QStringLiteral("galleryGrid"))->isVisible());
        QCOMPARE(m_session->document()->size(), QSize(800, 600));
        QVERIFY(pixel(400, 300).blue() > 120);
        // the thumbnail maker copes with junk
        QFile junk(m_session->galleryFolder() + QStringLiteral("/broken.draw1"));
        QVERIFY(junk.open(QIODevice::WriteOnly));
        junk.write("not a picture");
        junk.close();
        QVERIFY(GalleryThumbProvider::makeThumbnail(junk.fileName(), 128).isNull());
        QSize got;
        QVERIFY(!GalleryThumbProvider().requestImage(QString::fromLatin1(QUrl::toPercentEncoding(junk.fileName())) + QStringLiteral("/1"), &got, QSize(128, 128)).isNull());
        // PDF: a real PDF file, one page the shape of the picture
        const QString pdf = m_prefsDir.path() + QStringLiteral("/picture.pdf");
        QVERIFY(m_session->exportImage(QUrl::fromLocalFile(pdf)));
        QFile f(pdf);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray head = f.read(8);
        QVERIFY(head.startsWith("%PDF-"));
        QVERIFY(f.size() > 1000);
        const QByteArray all = (f.seek(0), f.readAll());
        // 800 x 600 pixels at 300 per inch = 192 x 144 points
        const QRegularExpressionMatch box = QRegularExpression(QStringLiteral("/MediaBox \\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)")).match(QString::fromLatin1(all));
        QVERIFY2(box.hasMatch(), "no page size in the PDF");
        QVERIFY2(std::abs(box.captured(1).toDouble() - 192) < 1.5 && std::abs(box.captured(2).toDouble() - 144) < 1.5,
                 qPrintable(box.captured(0)));
        Q_UNUSED(w);
    }

    void panelsCanBeStretched()
    {
        m_window->resize(1360, 860);
        m_prefs->resetLayout();
        QTest::qWait(100);
        QQuickItem *layers = item(QStringLiteral("layerPanel"));
        QVERIFY(layers->property("resizable").toBool());
        QVERIFY(item(QStringLiteral("colorPanel"))->property("resizable").toBool());
        const qreal colourWidth = item(QStringLiteral("colorPanel"))->width();
        dragBy(QStringLiteral("color_leftEdge"), QPoint(-36, 0));
        QTRY_COMPARE(item(QStringLiteral("colorPanel"))->width(), colourWidth + 36);
        m_prefs->resetLayout();
        const qreal h0 = layers->height(), top0 = layers->y();
        // pull the bottom edge down: taller, top stays, width stays
        dragBy(QStringLiteral("layers_bottomEdge"), QPoint(0, -60));
        QVERIFY2(std::abs(layers->height() - (h0 - 60)) <= 2, qPrintable(QString("%1 -> %2").arg(h0).arg(layers->height())));
        QCOMPARE(layers->y(), top0);
        QCOMPARE(layers->width(), 240.0);
        // pull the top edge up as far as it goes: it stops at the window edge
        dragBy(QStringLiteral("layers_topEdge"), QPoint(0, -3000));
        QVERIFY(layers->y() >= 0 && layers->y() <= 10);
        QVERIFY(layers->y() + layers->height() <= m_window->height());
        // ... and the bottom edge down to the window edge: the whole height of the window
        dragBy(QStringLiteral("layers_bottomEdge"), QPoint(0, 3000));
        QVERIFY2(layers->height() > m_window->height() - 30, qPrintable(QString::number(layers->height())));
        // the layer list uses the room
        QVERIFY(item(QStringLiteral("layerList"))->height() > 400);
        // it cannot be made too small
        dragBy(QStringLiteral("layers_bottomEdge"), QPoint(0, -3000));
        QVERIFY(layers->height() >= layers->property("minHeight").toReal() - 1);
        QVERIFY(!m_prefs->value(QStringLiteral("layout/layers_h")).toString().isEmpty());
        // the Brushes panel too; its contents scroll
        QQuickItem *brushes = item(QStringLiteral("brushPalette"));
        dragBy(QStringLiteral("brushes_bottomEdge"), QPoint(0, -200));
        QVERIFY(brushes->height() < 600);
        // double-clicking the edge puts the height back
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier, centre(QStringLiteral("brushes_bottomEdge")));
        QTRY_COMPARE(brushes->property("userHeight").toReal(), 0.0);
        // floating outside the window it can be stretched to the edge of the screen
        QVERIFY(QMetaObject::invokeMethod(layers, "detachAt", Q_ARG(QVariant, m_window->x() + m_window->width() + 10), Q_ARG(QVariant, 300)));
        QQuickWindow *own = windowNamed(QStringLiteral("layers_window"));
        QTRY_VERIFY(own && own->isVisible());
        const int screenBottom = own->screen()->geometry().bottom() + 1;
        dragWindowBy(own, QStringLiteral("layers_bottomEdge"), QPoint(0, 5000));
        QTRY_VERIFY2(std::abs(own->y() + own->height() - screenBottom) <= 4, qPrintable(QString("%1 + %2 vs %3").arg(own->y()).arg(own->height()).arg(screenBottom)));
        QCOMPARE(own->width(), 240);
        // "Reset panel layout" puts the heights back
        m_prefs->resetLayout();
        QTest::qWait(100);
        QCOMPARE(layers->property("userHeight").toReal(), 0.0);
        QCOMPARE(layers->height(), h0);

        click(QStringLiteral("libraryButton"));
        QTRY_VERIFY(anywhere(QStringLiteral("library_resizeGrip")) && anywhere(QStringLiteral("library_resizeGrip"))->isVisible());
        auto *grip = anywhere(QStringLiteral("library_resizeGrip"));
        const auto firstWidth = grip->property("wantedWidth").toReal();
        dragBy(QStringLiteral("library_resizeGrip"), QPoint(-35, -25));
        QVERIFY(grip->property("wantedWidth").toReal() < firstWidth);
        click(QStringLiteral("libraryClose"));
        QTRY_VERIFY(!grip->isVisible());
        m_prefs->resetLayout();
    }

    void everythingIsKeptBetweenRuns()
    {
        m_session->newDocument(1920, 1080, Qt::white);
        m_session->setBrushIndex(m_session->indexOfBrush(QStringLiteral("charcoal")));
        m_session->setColor(QColor("#3a7d44"));
        m_session->setRadial(8);
        m_session->setRadialMirror(true);
        m_session->setPredictive(3);
        m_session->setGuideMode(2);
        m_session->setGuidePoint(1, 1500, 333);
        QVERIFY(m_session->setProperty("guideLocked", true));
        m_session->setSteadyLevel(5);
        m_session->setCloneSampleAll(true);
        m_session->setCloneAligned(true);
        m_session->setCloneScale(1.75);
        m_session->setCloneRotation(27.0);
        m_session->setCloneClampEdges(true);
        m_session->setCloneShowSourceMarker(false);
        QVERIFY(m_session->setKitSlot(5, m_session->indexOfBrush(QStringLiteral("rain"))));
        m_session->saveState(m_prefs);
        {
            Session again;
            again.setAutosaveEnabled(false);
            again.restoreState(m_prefs);
            QCOMPARE(again.currentBrush().id, QStringLiteral("charcoal"));
            QCOMPARE(again.colorHex(), QStringLiteral("#3A7D44"));
            QCOMPARE(again.radial(), 8);
            QVERIFY(again.radialMirror());
            QCOMPARE(again.predictive(), 3);
            QCOMPARE(again.guideMode(), 2);
            QVERIFY(again.property("guideLocked").toBool());
            QVERIFY((again.guidePoints().at(1).toPointF() - QPointF(1500, 333)).manhattanLength() < 0.5);
            QCOMPARE(again.steadyLevel(), 5);
            QVERIFY(again.cloneSampleAll());
            QVERIFY(again.cloneAligned());
            QCOMPARE(again.cloneScale(), 1.75);
            QCOMPARE(again.cloneRotation(), 27.0);
            QVERIFY(again.cloneClampEdges());
            QVERIFY(!again.cloneShowSourceMarker());
            QCOMPARE(again.kit(), m_session->kit());
            QCOMPARE(again.recentColors().size(), m_session->recentColors().size());
        }
        // the window's size and place too
        m_window->resize(1300, 820);
        QVERIFY(QMetaObject::invokeMethod(m_window, "saveGeometry"));
        QVERIFY(m_prefs->value(QStringLiteral("window/geometry")).toString().contains(QStringLiteral("1300 820")));
        // nonsense in the settings file does no harm
        m_prefs->setValue(QStringLiteral("state/guides"), QStringLiteral("2 1 nan 3 4 5 6 7"));
        m_prefs->setValue(QStringLiteral("state/symmetry"), QStringLiteral("x y"));
        m_prefs->setValue(QStringLiteral("state/tool"), QStringLiteral("99"));
        {
            Session again;
            again.setAutosaveEnabled(false);
            again.restoreState(m_prefs);
            QCOMPARE(again.guideMode(), 0);
            QCOMPARE(again.tool(), int(Session::Brush));
        }
        m_session->setRadial(0);
        m_session->setRadialMirror(false);
        m_session->setPredictive(0);
        m_session->setGuideMode(0);
        m_session->setSteadyLevel(0);
        m_session->resetKit();
        m_window->resize(1360, 860);
        QTest::qWait(100);
    }

    void fullScreenWithF11()
    {
        m_canvas->forceActiveFocus();
        QVERIFY(m_window->visibility() != QWindow::FullScreen);
        QTest::keyClick(m_window, Qt::Key_F11);
        QTRY_COMPARE(m_window->visibility(), QWindow::FullScreen);
        QVERIFY(m_window->property("fullScreen").toBool());
        if (QGuiApplication::focusWindow() != m_window) { // some test platforms drop focus on a state change
            qInfo("re-activating the window after entering full screen");
            m_window->requestActivate();
            (void)QTest::qWaitForWindowActive(m_window, 2000);
        }
        QTest::keyClick(m_window, Qt::Key_F11);
        QTRY_VERIFY(m_window->visibility() != QWindow::FullScreen);
        // the toolbar button does the same ...
        click(QStringLiteral("fullScreenButton"));
        QTRY_COMPARE(m_window->visibility(), QWindow::FullScreen);
        QTest::qWait(150);
        // ... and so does the File menu (which stays reachable however small the screen is)
        click(QStringLiteral("menuButton"));
        QTest::qWait(250);
        QVERIFY2(item(QStringLiteral("menu_fullscreen")), "File menu did not open");
        click(QStringLiteral("menu_fullscreen"));
        QTRY_VERIFY(m_window->visibility() != QWindow::FullScreen);
        m_window->resize(1360, 860);
        QTest::qWait(150);
    }

    void framelessToolbarWindowControls()
    {
        // QPA platformName() is "offscreen" under the screenshot test harness, even on Windows.
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
        const bool desktopWithCustomControls = true;
#else
        const bool desktopWithCustomControls = false;
#endif
        QVERIFY(!(m_window->flags() & Qt::FramelessWindowHint)); // Native title bar supplies move and maximise.
        QVERIFY(item(QStringLiteral("settingsButton")));
        QQuickItem *minimize = item(QStringLiteral("minimizeWindowButton"));
        QQuickItem *dualScreen = item(QStringLiteral("dualScreenModeButton"));
        QQuickItem *exit = item(QStringLiteral("exitWindowButton"));
        QVERIFY(minimize && dualScreen && exit);
        QVERIFY(!item(QStringLiteral("maximizeWindowButton")));
        QCOMPARE(minimize->isVisible(), desktopWithCustomControls);
        QCOMPARE(dualScreen->isVisible(), desktopWithCustomControls);
        QCOMPARE(exit->isVisible(), desktopWithCustomControls);
        QVERIFY(item(QStringLiteral("toolbar_title"))); // grip remains an independent toolbar mover
        QQuickItem *chrome = item(QStringLiteral("windowChrome"));
        QVERIFY(chrome);
        QVERIFY(!chrome->isVisible()); // Native window chrome owns moving and resizing.
        QVERIFY(item(QStringLiteral("windowMoveStrip")));
        QVERIFY(item(QStringLiteral("windowResizeLeft")));
        QVERIFY(item(QStringLiteral("windowResizeBottomRight")));

        if (desktopWithCustomControls) {
            QVERIFY(QMetaObject::invokeMethod(m_window, "toggleWindowMaximized"));
            QTRY_COMPARE(m_window->visibility(), QWindow::Maximized);
            QVERIFY(QMetaObject::invokeMethod(m_window, "toggleWindowMaximized"));
            QTRY_COMPARE(m_window->visibility(), QWindow::Windowed);
        }
    }

    void unsavedClosePromptIsAvailable()
    {
        m_window->showNormal();
        m_session->document()->setBackground(QColor("#f4d35e"));
        QVERIFY(m_session->modified());
        m_window->close();
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        shot(QStringLiteral("draw1-close-unsaved"));
        QVERIFY(item(QStringLiteral("closeSaveButton")));
        QVERIFY(item(QStringLiteral("closeDiscardButton")));
        QVERIFY(item(QStringLiteral("closeCancelButton")));
        QVERIFY(m_window->isVisible());
        click(QStringLiteral("closeCancelButton"));
        QVERIFY(m_window->isVisible());
        QVERIFY(m_session->modified());
        m_session->document()->setModified(false);
    }

    void unsavedClosePromptFitsCompactWindow()
    {
        const QSize previousSize = m_window->size();
        m_window->resize(820, 560);
        QTest::qWait(100);
        m_session->document()->setBackground(QColor("#2a9d8f"));
        m_window->close();
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QTest::qWait(150); // allow the Popup overlay to finish its resize/layout pass

        const QRectF windowBounds(QPointF(0, 0), QSizeF(m_window->size()));
        shot(QStringLiteral("draw1-close-unsaved-compact"));
        for (const QString &name : { QStringLiteral("closeSaveButton"), QStringLiteral("closeDiscardButton"),
                                     QStringLiteral("closeCancelButton") }) {
            QQuickItem *button = item(name);
            QVERIFY(button && button->isVisible() && button->isEnabled());
            const QRectF bounds = button->mapRectToItem(m_window->contentItem(), button->boundingRect());
            QVERIFY2(windowBounds.contains(bounds), qPrintable(name + QStringLiteral(" is outside the compact window")));
        }
        click(QStringLiteral("closeCancelButton"));
        QVERIFY(m_window->isVisible());
        m_session->document()->setModified(false);
        m_window->resize(previousSize);
    }

    void rejectedSaveAsKeepsDirtyPictureOpen()
    {
        m_window->showNormal();
        m_session->document()->setBackground(QColor("#4cc9f0"));
        QVERIFY(m_session->modified());
        m_window->close();
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());

        QObject *saveDialog = m_engine->rootObjects().constFirst()->findChild<QObject *>(QStringLiteral("saveDialog"));
        QVERIFY(saveDialog);
        QVERIFY(m_window->setProperty("closeAfterSaveAs", true));
        QVERIFY(QMetaObject::invokeMethod(saveDialog, "rejected", Qt::DirectConnection));
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QVERIFY(m_window->isVisible());
        QVERIFY(m_session->modified());
        click(QStringLiteral("closeCancelButton"));
        m_session->document()->setModified(false);
    }

    void failedCloseSaveKeepsDirtyPictureOpen()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.filePath(QStringLiteral("target"));
        const QString movedFolder = directory.filePath(QStringLiteral("target-hidden"));
        QVERIFY(QDir().mkpath(folder));
        const QString path = folder + QStringLiteral("/close-save-failure.draw1");
        QVERIFY(m_session->saveFile(QUrl::fromLocalFile(path)));
        m_session->document()->setBackground(QColor("#ef476f"));
        QVERIFY(m_session->modified());
        QVERIFY(QDir().rename(folder, movedFolder));

        m_window->showNormal();
        m_window->close();
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QSignalSpy saveMessages(m_session, &Session::message);
        QQuickItem *saveButton = item(QStringLiteral("closeSaveButton"));
        QVERIFY(saveButton && saveButton->isEnabled());
        QVERIFY(QMetaObject::invokeMethod(saveButton, "click", Qt::DirectConnection));

        QCOMPARE(saveMessages.count(), 1);
        QVERIFY(saveMessages.last().at(0).toString().contains(QStringLiteral("Saving failed")));
        QVERIFY(m_session->modified());
        QVERIFY(!m_window->property("allowClose").toBool());
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog"))->isVisible());

        QVERIFY(QDir().rename(movedFolder, folder));
        QVERIFY(m_session->saveCurrent());
        click(QStringLiteral("closeCancelButton"));
        QVERIFY(m_window->isVisible());
    }

    void settingsThemesAndAbout()
    {
        const QColor graphite = m_window->color();
        click(QStringLiteral("settingsButton"));
        QTest::qWait(300);
        QVERIFY2(item(QStringLiteral("settingsTab_1")), "Settings did not open");
        shot(QStringLiteral("draw1-settings"));
        click(QStringLiteral("settingsTab_1")); // Appearance page
        QTest::qWait(100);
        QVERIFY(item(QStringLiteral("theme_paper")) && item(QStringLiteral("theme_paper"))->isVisible());

        click(QStringLiteral("theme_paper"));
        QCOMPARE(m_prefs->theme(), QStringLiteral("paper"));
        QVERIFY(m_window->color() != graphite);
        QVERIFY(m_window->color().lightness() > 150); // a light theme
        click(QStringLiteral("accent_ultramarine"));
        QCOMPARE(m_prefs->accent(), QStringLiteral("ultramarine"));

        // every theme and accent applies without errors
        for (const QString &t : { QStringLiteral("charcoal"), QStringLiteral("slate"), QStringLiteral("midnight"),
                                  QStringLiteral("chalk"), QStringLiteral("graphite") }) {
            click(QStringLiteral("theme_") + t);
            QCOMPARE(m_prefs->theme(), t);
        }
        QVERIFY(!item(QStringLiteral("theme_glass")) && !item(QStringLiteral("theme_frost"))); // glass is a switch now
        QCOMPARE(m_window->color(), graphite);
        click(QStringLiteral("accent_amber"));

        // About, reached from Settings
        click(QStringLiteral("settingsAboutButton"));
        QTest::qWait(350);
        QQuickItem *version = item(QStringLiteral("aboutVersion"));
        QVERIFY2(version, "About did not open");
        QQuickItem *aboutLegal = item(QStringLiteral("aboutLegalText"));
        QVERIFY(aboutLegal);
        const QString legalText = aboutLegal->property("text").toString();
        QVERIFY(legalText.contains(QStringLiteral("Qt")));
        QVERIFY(legalText.contains(QStringLiteral("THIRD-PARTY-NOTICES")));
        QVERIFY(!legalText.contains(QStringLiteral("Sketchbook"), Qt::CaseInsensitive));
        QVERIFY(!legalText.contains(QStringLiteral("Autodesk"), Qt::CaseInsensitive));
        QVERIFY(version->property("text").toString().contains(m_session->version()));
        QVERIFY(item(QStringLiteral("aboutMaker"))->property("text").toString().contains(QStringLiteral("SarkCore")));
        const QVariantMap info = m_session->buildInfo();
        QVERIFY(!info.value(QStringLiteral("qtRuntime")).toString().isEmpty());
        QVERIFY(!m_canvas->graphicsApiName().isEmpty());
        QQuickItem *aboutLogo = item(QStringLiteral("aboutLogo"));
        QVERIFY(aboutLogo && aboutLogo->property("status").toInt() == 1);
        // the version history is folded; each version opens on its own
        QQuickItem *notes = item(QStringLiteral("historyNotes_0.6.0"));
        QVERIFY(notes && !notes->isVisible());
        QVERIFY(!item(QStringLiteral("historyNotes_0.1.0"))->isVisible());
        shot(QStringLiteral("draw1-about"));
        click(QStringLiteral("history_0.6.0"));
        QTRY_VERIFY(notes->isVisible());
        QVERIFY(notes->property("text").toString().contains(QStringLiteral("eyedropper"), Qt::CaseInsensitive));
        QVERIFY(!item(QStringLiteral("historyNotes_0.5.0"))->isVisible());
        shot(QStringLiteral("draw1-about-open"));
        click(QStringLiteral("history_0.6.0"));
        QTRY_VERIFY(!notes->isVisible());
        click(QStringLiteral("historyAll"));
        QTRY_VERIFY(item(QStringLiteral("historyNotes_0.1.0"))->isVisible() && notes->isVisible());
        click(QStringLiteral("historyAll"));
        QTRY_VERIFY(!notes->isVisible());
        click(QStringLiteral("aboutCloseButton"));
        QTest::qWait(300);
        QVERIFY(!item(QStringLiteral("aboutVersion")));

        // settings survive a restart: a second Prefs object reads the same file
        m_prefs->setTheme(QStringLiteral("slate"));
        m_prefs->setValue(QStringLiteral("panels/example"), false);
        m_prefs->sync();
        {
            Prefs again(m_prefsDir.path() + QStringLiteral("/settings.ini"));
            QCOMPARE(again.theme(), QStringLiteral("slate"));
            QCOMPARE(again.flag(QStringLiteral("panels/example"), true), false); // "false" read back as false
            QCOMPARE(again.flag(QStringLiteral("panels/never-set"), true), true);
            QVERIFY(again.value(QStringLiteral("../../etc/passwd")).isNull()); // odd keys are refused
        }
        m_prefs->setTheme(QStringLiteral("graphite"));
    }

    void scratchDiskSettingsAcceptAndPersistTwoRoots()
    {
#ifdef Q_OS_WIN
        QTemporaryDir primary;
        QTemporaryDir secondary;
        QVERIFY(primary.isValid());
        QVERIFY(secondary.isValid());
        QQuickItem *tab = item(QStringLiteral("settingsTab_1"));
        if (!tab || !tab->isVisible()) {
            click(QStringLiteral("settingsButton"));
            QTest::qWait(150);
            tab = item(QStringLiteral("settingsTab_1"));
        }
        QVERIFY(tab);
        QQuickItem *primaryField = item(QStringLiteral("scratchRootOne"));
        QQuickItem *secondaryField = item(QStringLiteral("scratchRootTwo"));
        QQuickItem *apply = item(QStringLiteral("applyScratchRootsButton"));
        QVERIFY(primaryField && secondaryField && apply);
        primaryField->setProperty("text", primary.path());
        secondaryField->setProperty("text", secondary.path());
        QVERIFY(QMetaObject::invokeMethod(apply, "clicked", Qt::DirectConnection));
        QCOMPARE(m_session->scratchRoots(), QStringList({primary.path(), secondary.path()}));
        QCOMPARE(m_prefs->value(QStringLiteral("scratch/roots")).toStringList(), m_session->scratchRoots());
        QCOMPARE(m_session->scratchStatus(), QStringLiteral("Ready"));
        QVERIFY(m_session->configureScratchRoots(m_session->defaultScratchRoots()));
        m_prefs->setValue(QStringLiteral("scratch/roots"), m_session->defaultScratchRoots());
        click(QStringLiteral("settingsCloseButton"));
#endif
    }

    // ---- v0.3: shadows, glass, appearance editor, watermark -------------------------

    QColor panelColour() { return item(QStringLiteral("brushes_surface"))->property("color").value<QColor>(); }
    int panelRadius() { return item(QStringLiteral("brushes_surface"))->property("radius").toInt(); }
    void scrollAppearanceTo(const QString &name)
    {
        QQuickItem *flick = item(QStringLiteral("appearanceFlick"));
        QQuickItem *target = item(name);
        QVERIFY2(flick && target, qPrintable(name));
        const qreal y = target->mapToItem(flick->property("contentItem").value<QQuickItem *>(), QPointF(0, 0)).y();
        const qreal maxY = std::max(0.0, flick->property("contentHeight").toReal() - flick->height());
        flick->setProperty("contentY", std::clamp(y - 60.0, 0.0, maxY));
        QTest::qWait(60);
    }
    void dragSlider(const QString &name, qreal fraction)
    {
        scrollAppearanceTo(name);
        QQuickItem *slider = item(name);
        QVERIFY2(slider, qPrintable(name));
        const QPoint from = slider->mapToScene(QPointF(slider->width() / 2, slider->height() - 10)).toPoint();
        const QPoint to = slider->mapToScene(QPointF(6 + (slider->width() - 12) * fraction, slider->height() - 10)).toPoint();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(m_window, (from + to) / 2, 5);
        QTest::mouseMove(m_window, to, 5);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, to);
        QTest::qWait(60);
    }

    void logoIcons()
    {
        // the program icon is the SarkCore Systems logo: dark navy tile, blue glow, rounded corners
        for (int px : { 16, 32, 48, 64, 256 }) {
            const QImage icon = IconProvider::appIcon(px);
            QCOMPARE(icon.size(), QSize(px, px));
            QVERIFY(qAlpha(icon.pixel(0, 0)) < 60);                 // rounded corner
            QVERIFY(qAlpha(icon.pixel(px / 2, px / 2)) > 250);      // solid in the middle
            int blue = 0, amber = 0;
            for (int y = 0; y < px; ++y) {
                for (int x = 0; x < px; ++x) {
                    const QColor c = icon.pixelColor(x, y);
                    if (c.alpha() < 200)
                        continue;
                    if (c.blue() > 150 && c.blue() > c.red() + 60)
                        ++blue;
                    if (c.red() > 200 && c.green() > 120 && c.blue() < 90)
                        ++amber;
                }
            }
            QVERIFY2(blue > px * px / 100, qPrintable(QStringLiteral("no logo blue at %1 px").arg(px)));
            QCOMPARE(amber, 0);                                     // the old brush-stroke mark is gone
        }
        // small icons use the dragon head, large ones the whole logo: they are different pictures
        QVERIFY(IconProvider::appIcon(48).scaled(32, 32) != IconProvider::appIcon(64).scaled(32, 32));
        // the see-through logo used for the watermark
        const QImage mark(QStringLiteral(":/qml/logo/sarkcore-logo.png"));
        QVERIFY(!mark.isNull() && mark.hasAlphaChannel());
        QCOMPARE(mark.width(), mark.height());
        QCOMPARE(qAlpha(mark.pixel(2, 2)), 0);                                   // background removed
        QVERIFY(qAlpha(mark.pixel(mark.width() / 2, mark.height() / 3)) > 250);  // dragon is solid
    }

    void softShadowImage()
    {
        const int corner = 4, blur = 14, offset = 5;
        const QImage img = ShadowProvider::render(corner, blur, offset, Qt::black);
        const int size = (blur + corner + offset + 2) * 2 + 8;
        QCOMPARE(img.size(), QSize(size, size));
        const int mid = size / 2;
        QCOMPARE(qAlpha(img.pixel(mid, mid)), 0);   // hollow where the panel itself sits ...
        QVERIFY(qAlpha(img.pixel(0, 0)) < 4);       // ... nothing at the far corner ...
        // ... strongest just below the panel's bottom edge, fading smoothly to nothing
        const int panelBottom = size - blur - offset;
        const int rim = qAlpha(img.pixel(mid, panelBottom + 1));
        QVERIFY2(rim > 90, qPrintable(QString::number(rim)));
        int previous = 256;
        for (int y = panelBottom + 1; y < size; ++y) {
            const int a = qAlpha(img.pixel(mid, y));
            QVERIFY2(a <= previous, qPrintable(QStringLiteral("y=%1 a=%2 prev=%3").arg(y).arg(a).arg(previous)));
            previous = a;
        }
        QVERIFY(previous < 12);
        // the shadow is heavier below than above (the light comes from the top)
        QVERIFY(qAlpha(img.pixel(mid, panelBottom + 3)) > qAlpha(img.pixel(mid, blur - offset - 3)));
        QCOMPARE(ShadowProvider::render(0, 0, 0, Qt::black).isNull(), false);
        QCOMPARE(ShadowProvider::render(9999, 9999, 9999, Qt::black).isNull(), false); // silly sizes are clamped
    }

    void appearanceEditorAndGlass()
    {
        QCOMPARE(m_prefs->theme(), QStringLiteral("graphite"));
        QCOMPARE(panelRadius(), 4);
        QCOMPARE(panelColour().alpha(), 255); // solid theme

        click(QStringLiteral("settingsButton"));
        QTest::qWait(300);
        click(QStringLiteral("settingsTab_1"));
        QTest::qWait(100);

        // glass is a switch on top of the colour theme: panels become see-through
        scrollAppearanceTo(QStringLiteral("glassToggle"));
        click(QStringLiteral("glassToggle"));
        QCOMPARE(m_prefs->flag(QStringLiteral("appearance/glass"), false), true);
        QCOMPARE(m_prefs->theme(), QStringLiteral("graphite"));
        QVERIFY2(panelColour().alphaF() < 0.7, qPrintable(QString::number(panelColour().alphaF())));
        QCOMPARE(item(QStringLiteral("statusPanel"))->property("color").value<QColor>().alpha(), 255);
        QVERIFY(!item(QStringLiteral("statusPanel"))->property("blurOn").toBool());
        shot(QStringLiteral("draw1-appearance"));

        // change the colour theme: the glass stays
        const QRgb graphitePanel = panelColour().rgb();
        for (const QString &t : { QStringLiteral("slate"), QStringLiteral("paper"), QStringLiteral("midnight") }) {
            scrollAppearanceTo(QStringLiteral("theme_") + t);
            click(QStringLiteral("theme_") + t);
            QCOMPARE(m_prefs->theme(), t);
            QVERIFY2(panelColour().alphaF() < 0.7, qPrintable(t));
            QVERIFY2(panelColour().rgb() != graphitePanel, qPrintable(t));
            QCOMPARE(item(QStringLiteral("statusPanel"))->property("color").value<QColor>().alpha(), 255);
        }
        scrollAppearanceTo(QStringLiteral("theme_graphite"));
        click(QStringLiteral("theme_graphite"));

        // the glass sliders change the live interface, and are saved once for all themes
        dragSlider(QStringLiteral("glass_panelAlpha"), 1.0);
        QCOMPARE(panelColour().alpha(), 255);
        QVERIFY(!item(QStringLiteral("brushes_surface"))->property("blurOn").toBool()
                || panelColour().alpha() == 255); // fully solid glass may still use a backdrop
        dragSlider(QStringLiteral("glass_panelAlpha"), 0.0);
        QVERIFY(panelColour().alphaF() < 0.2);
        dragSlider(QStringLiteral("glass_blur"), 0.2);
        dragSlider(QStringLiteral("glass_controlAlpha"), 0.6);
        const QString glassSaved = m_prefs->value(QStringLiteral("appearance/glassSettings")).toString();
        for (const char *key : { "panelAlpha", "blur", "controlAlpha" })
            QVERIFY2(glassSaved.contains(QLatin1String(key)), key);
        scrollAppearanceTo(QStringLiteral("theme_slate"));
        click(QStringLiteral("theme_slate"));
        QVERIFY(panelColour().alphaF() < 0.2);                   // the same glass on another theme
        scrollAppearanceTo(QStringLiteral("theme_graphite"));
        click(QStringLiteral("theme_graphite"));

        // every theme slider changes the live interface and is saved for this theme
        dragSlider(QStringLiteral("slider_radius"), 1.0);
        QCOMPARE(panelRadius(), 16);
        dragSlider(QStringLiteral("slider_elevation"), 0.0);
        dragSlider(QStringLiteral("slider_shadowAlpha"), 0.5);
        dragSlider(QStringLiteral("slider_highlight"), 0.8);
        dragSlider(QStringLiteral("slider_borderWidth"), 1.0);
        const QString saved = m_prefs->value(QStringLiteral("appearance/custom_graphite")).toString();
        for (const char *key : { "radius", "elevation", "shadowAlpha", "highlight", "borderWidth" })
            QVERIFY2(saved.contains(QLatin1String(key)), key);
        QVERIFY(!saved.contains(QLatin1String("panelAlpha")));   // glass values are not part of a theme

        // a colour: type a code into the Panel colour box
        scrollAppearanceTo(QStringLiteral("color_panel"));
        QQuickItem *hex = item(QStringLiteral("color_panel_hex"));
        QVERIFY(hex);
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier,
                           hex->mapToScene(QPointF(hex->width() / 2, hex->height() / 2)).toPoint());
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("#204060"))
            QTest::keyClick(m_window, c);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(panelColour().rgb(), QColor("#204060").rgb());
        // nonsense is refused and the colour stays
        QTest::mouseDClick(m_window, Qt::LeftButton, Qt::NoModifier,
                           hex->mapToScene(QPointF(hex->width() / 2, hex->height() / 2)).toPoint());
        QTest::keyClick(m_window, Qt::Key_A, Qt::ControlModifier);
        for (const char c : QByteArray("zzz"))
            QTest::keyClick(m_window, c);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(panelColour().rgb(), QColor("#204060").rgb());

        // adjustments belong to one theme only
        scrollAppearanceTo(QStringLiteral("theme_slate"));
        click(QStringLiteral("theme_slate"));
        QCOMPARE(panelRadius(), 4);
        QVERIFY(panelColour().rgb() != QColor("#204060").rgb());
        click(QStringLiteral("theme_graphite"));
        QCOMPARE(panelRadius(), 16);
        QCOMPARE(panelColour().rgb(), QColor("#204060").rgb());

        // reset puts the theme back exactly, and leaves the glass alone
        scrollAppearanceTo(QStringLiteral("resetThemeButton"));
        click(QStringLiteral("resetThemeButton"));
        click(QStringLiteral("resetThemeButton_confirm")); // resets ask first
        QCOMPARE(panelRadius(), 4);
        QCOMPARE(panelColour().rgb(), graphitePanel);
        QVERIFY(panelColour().alphaF() < 0.2);
        QCOMPARE(m_prefs->value(QStringLiteral("appearance/custom_graphite")).toString(), QStringLiteral("{}"));

        // "Reset glass" puts the glass back; switching glass off makes panels solid again
        scrollAppearanceTo(QStringLiteral("glassReset"));
        QVERIFY(item(QStringLiteral("glassReset"))->isVisible());
        click(QStringLiteral("glassReset"));
        click(QStringLiteral("glassReset_confirm")); // resets ask first
        QVERIFY(panelColour().alphaF() > 0.55 && panelColour().alphaF() < 0.7);
        QCOMPARE(m_prefs->value(QStringLiteral("appearance/glassSettings")).toString(), QStringLiteral("{}"));
        // out-of-range and nonsense values are clamped or ignored, never fatal
        QVERIFY(QMetaObject::invokeMethod(m_window, "setGlassValue", Q_ARG(QVariant, QStringLiteral("panelAlpha")), Q_ARG(QVariant, -5)));
        QVERIFY(panelColour().alphaF() >= 0.14 && panelColour().alphaF() < 0.2);
        QVERIFY(QMetaObject::invokeMethod(m_window, "setGlassValue", Q_ARG(QVariant, QStringLiteral("panelAlpha")), Q_ARG(QVariant, QStringLiteral("soup"))));
        QVERIFY(panelColour().alphaF() > 0.55 && panelColour().alphaF() < 0.7);
        QVariant parsed;
        QVERIFY(QMetaObject::invokeMethod(m_window, "parseObject", Q_RETURN_ARG(QVariant, parsed), Q_ARG(QVariant, QStringLiteral("{ this is not json"))));
        QVERIFY(parsed.toMap().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(m_window, "resetGlass"));
        click(QStringLiteral("glassToggle"));
        QCOMPARE(m_prefs->flag(QStringLiteral("appearance/glass"), true), false);
        QCOMPARE(panelColour().alpha(), 255);
        QVERIFY(!item(QStringLiteral("statusPanel"))->property("blurOn").toBool());

        // someone who used the old "Glass" theme keeps their look: it becomes Midnight + glass
        m_prefs->setValue(QStringLiteral("appearance/theme"), QStringLiteral("glass"));
        m_prefs->setValue(QStringLiteral("appearance/custom_glass"), QStringLiteral("{\"panelAlpha\":0.4,\"radius\":8}"));
        QVERIFY(QMetaObject::invokeMethod(m_window, "migrateGlassThemes"));
        QCOMPARE(m_prefs->theme(), QStringLiteral("midnight"));
        QCOMPARE(m_prefs->flag(QStringLiteral("appearance/glass"), false), true);
        QVERIFY(m_prefs->value(QStringLiteral("appearance/glassSettings")).toString().contains(QStringLiteral("0.4")));
        QVERIFY(m_prefs->value(QStringLiteral("appearance/custom_midnight")).toString().contains(QStringLiteral("radius")));
        QVERIFY(!m_prefs->value(QStringLiteral("appearance/custom_midnight")).toString().contains(QStringLiteral("panelAlpha")));
        m_prefs->setValue(QStringLiteral("appearance/custom_midnight"), QStringLiteral("{}"));
        m_prefs->setValue(QStringLiteral("appearance/glass"), false);
        m_prefs->setValue(QStringLiteral("appearance/glassSettings"), QStringLiteral("{}"));
        m_prefs->setTheme(QStringLiteral("graphite"));
        scrollAppearanceTo(QStringLiteral("theme_graphite"));

        // damaged saved adjustments are ignored, not fatal
        m_prefs->setValue(QStringLiteral("appearance/custom_slate"), QStringLiteral("{ this is not json"));
        m_prefs->setValue(QStringLiteral("appearance/custom_chalk"), QStringLiteral("{\"radius\": \"huge\", \"elevation\": -5}"));
        scrollAppearanceTo(QStringLiteral("theme_slate"));
        click(QStringLiteral("theme_slate"));
        QCOMPARE(panelRadius(), 4);
        click(QStringLiteral("theme_chalk"));
        QCOMPARE(panelRadius(), 4);                 // "huge" is not a number: default used
        m_prefs->setValue(QStringLiteral("appearance/custom_chalk"), QStringLiteral("{}"));
        click(QStringLiteral("theme_graphite"));

        // watermark: on by default, faint, bottom-right, and it never blocks drawing
        QQuickItem *mark = item(QStringLiteral("watermark"));
        QVERIFY(mark && mark->isVisible());
        QVERIFY(mark->opacity() > 0.05 && mark->opacity() < 0.35);
        QVERIFY(mark->x() + mark->width() > m_window->width() - 40);
        QVERIFY(mark->y() + mark->height() > m_window->height() - 40);
        // it is the SarkCore Systems logo picture, loaded from inside the program, kept square
        QCOMPARE(mark->property("status").toInt(), 1); // Image.Ready
        QVERIFY(mark->property("source").toString().contains(QStringLiteral("sarkcore-logo")));
        QVERIFY(mark->width() >= 48 && qAbs(mark->width() - mark->height()) < 1);
        scrollAppearanceTo(QStringLiteral("watermarkToggle"));
        click(QStringLiteral("watermarkToggle"));
        QVERIFY(!mark->isVisible());
        QCOMPARE(m_prefs->flag(QStringLiteral("appearance/watermark"), true), false);
        click(QStringLiteral("watermarkToggle"));
        QVERIFY(mark->isVisible());
        // size control: smaller, then larger, remembered, and never more than 45% of the window
        dragSlider(QStringLiteral("watermarkSize"), 0.0);
        const qreal small = mark->width();
        QVERIFY(small >= 48 && small <= 70);
        dragSlider(QStringLiteral("watermarkSize"), 1.0);
        QVERIFY(mark->width() > small + 60);
        QVERIFY(mark->width() <= m_window->width() * 0.45 + 1 && mark->height() <= m_window->height() * 0.45 + 1);
        QVERIFY(mark->x() + mark->width() > m_window->width() - 40); // still in the corner
        QCOMPARE(m_prefs->value(QStringLiteral("appearance/watermarkSize"), 0).toInt(), 400);
        dragSlider(QStringLiteral("watermarkSize"), (170.0 - 60.0) / 340.0);
        QVERIFY(qAbs(m_prefs->value(QStringLiteral("appearance/watermarkSize"), 0).toInt() - 170) <= 12);
        shot(QStringLiteral("draw1-watermark-settings"));

        click(QStringLiteral("settingsCloseButton"));
        QTest::qWait(300);

        // drawing straight through the watermark works (it takes no input)
        m_canvas->fitToView();
        const QPointF under = m_canvas->itemToCanvas(QPointF(mark->x() + mark->width() / 2, mark->y() + mark->height() / 2));
        const bool onPicture = m_session->document()->rect().contains(under.toPoint());
        if (onPicture) {
            // The watermark does not take input; a floating panel legitimately does.
            // Hide the right-hand panels so this checks the watermark itself.
            const bool hadColour = m_window->property("showColor").toBool();
            const bool hadLayers = m_window->property("showLayers").toBool();
            if (hadColour) QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("color"))));
            if (hadLayers) QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("layers"))));
            click(QStringLiteral("brush_inkpen"));
            m_session->setColor(QColor("#14161a"));
            dragCanvas(under - QPointF(40, 0), under + QPointF(40, 0));
            QVERIFY(pixel(int(under.x()), int(under.y())).red() < 90);
            m_session->undo();
            if (hadColour) QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("color"))));
            if (hadLayers) QVERIFY(QMetaObject::invokeMethod(m_window, "togglePanel", Q_ARG(QVariant, QStringLiteral("layers"))));
        }
    }

    void placeAnImageWithTheHandles()
    {
        m_prefs->setTheme(QStringLiteral("graphite"));
        m_session->newDocument(1920, 1080, Qt::white);
        QTest::qWait(80);
        m_canvas->fitToView();
        QVERIFY(item(QStringLiteral("addImageButton")));       // toolbar button
        QVERIFY(item(QStringLiteral("layerAddImageButton")));  // layers panel button

        // an image file to add: orange with a dark band along its top edge
        QTemporaryDir dir;
        QImage photo(600, 400, QImage::Format_ARGB32_Premultiplied);
        photo.fill(QColor("#f49d37"));
        {
            QPainter p(&photo);
            p.fillRect(0, 0, 600, 60, QColor("#2e4057"));
        }
        const QString file = dir.path() + QStringLiteral("/sunset photo.png");
        QVERIFY(photo.save(file));

        QVERIFY(m_session->importLayer(QUrl::fromLocalFile(file)));
        QTest::qWait(120);
        QVERIFY(m_session->placing());
        QCOMPARE(m_session->layerCount(), 2);
        QCOMPARE(m_session->activeLayerName(), QStringLiteral("sunset photo"));
        QCOMPARE(m_session->placementCenter(), QPointF(960, 540));
        QCOMPARE(m_session->placementScale(), 1.0);
        QCOMPARE(pixel(960, 540), QColor("#f49d37"));
        QVERIFY(item(QStringLiteral("placementBox")) && item(QStringLiteral("placementBox"))->isVisible());

        // drawing tools wait while an image is being placed
        const QImage floating = m_session->document()->composite().copy();
        m_session->setTool(Session::Brush);
        dragCanvas(QPointF(200, 900), QPointF(400, 950));
        QCOMPARE(m_session->document()->composite(), floating);

        // drag inside the box: the image follows the pointer
        const QPoint grab = onScreen(QPointF(960, 600));
        const QPoint drop = onScreen(QPointF(660, 400));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, grab);
        for (int i = 1; i <= 8; ++i)
            QTest::mouseMove(m_window, grab + (drop - grab) * i / 8, 3);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, drop);
        QTest::qWait(40);
        QVERIFY2(std::abs(m_session->placementCenter().x() - 660) < 4 && std::abs(m_session->placementCenter().y() - 340) < 4,
                 qPrintable(QStringLiteral("%1,%2").arg(m_session->placementCenter().x()).arg(m_session->placementCenter().y())));
        QCOMPARE(pixel(960, 700), QColor(Qt::white));

        // drag a corner outwards: it grows, keeping its shape
        const QPointF c = m_session->placementCenter();
        const QPoint corner = onScreen(c + QPointF(300, 200)); // bottom-right corner
        const QPoint farther = onScreen(c + QPointF(450, 300));
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, corner);
        for (int i = 1; i <= 8; ++i)
            QTest::mouseMove(m_window, corner + (farther - corner) * i / 8, 3);
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, farther);
        QTest::qWait(40);
        QVERIFY2(std::abs(m_session->placementScale() - 1.5) < 0.05, qPrintable(QString::number(m_session->placementScale())));
        QVERIFY2(std::abs(m_session->placementCenter().x() - c.x()) < 1, "resizing must not move the centre");

        // drag the round knob a quarter turn clockwise (image first moved clear of the panels)
        m_session->setPlacement(960, 640, 1.0, 0);
        QTest::qWait(40);
        QQuickItem *knob = item(QStringLiteral("placeRotate"));
        QVERIFY(knob);
        const QPoint knobAt = knob->mapToScene(QPointF(knob->width() / 2, knob->height() / 2)).toPoint();
        const QPoint centreAt = onScreen(m_session->placementCenter());
        const int reach = centreAt.y() - knobAt.y();
        QTest::mousePress(m_window, Qt::LeftButton, Qt::NoModifier, knobAt);
        for (int i = 1; i <= 9; ++i) {
            const double a = -3.14159265 / 2 + (3.14159265 / 2) * i / 9;
            QTest::mouseMove(m_window, centreAt + QPoint(int(std::round(reach * std::cos(a))), int(std::round(reach * std::sin(a)))), 3);
        }
        QTest::mouseRelease(m_window, Qt::LeftButton, Qt::NoModifier, centreAt + QPoint(reach, 0));
        QTest::qWait(40);
        QVERIFY2(std::abs(m_session->placementRotation() - 90.0) < 3.0, qPrintable(QString::number(m_session->placementRotation())));

        // the options bar: opacity slider, fit, flip
        QQuickItem *opacity = item(QStringLiteral("placeOpacity"));
        QVERIFY(opacity && opacity->isVisible());
        const QPoint mid = opacity->mapToScene(QPointF(opacity->width() / 2, opacity->height() - 10)).toPoint();
        QTest::mouseClick(m_window, Qt::LeftButton, Qt::NoModifier, mid);
        QVERIFY2(std::abs(m_session->activeLayerOpacity() - 0.5) < 0.06, qPrintable(QString::number(m_session->activeLayerOpacity())));
        m_session->setActiveLayerOpacity(1.0);
        m_session->fitPlacement();
        QCOMPARE(m_session->placementCenter(), QPointF(960, 540));
        m_session->resetPlacement();
        QCOMPARE(m_session->placementScale(), 1.0);
        QCOMPARE(m_session->placementRotation(), 0.0);
        QVERIFY(pixel(960, 360).blue() > pixel(960, 360).red());   // dark band on top ...
        m_session->flipPlacement(false);
        QVERIFY(pixel(960, 720).blue() > pixel(960, 720).red());   // ... and after flipping, on the bottom
        shot(QStringLiteral("draw1-place-image"));

        // Esc cancels: the new layer is gone
        m_canvas->forceActiveFocus();
        QTest::keyClick(m_window, Qt::Key_Escape);
        QVERIFY(!m_session->placing());
        QCOMPARE(m_session->layerCount(), 1);
        QCOMPARE(pixel(960, 540), QColor(Qt::white));

        // do it again and press Enter: it stays, as a single undo step
        QVERIFY(m_session->importLayer(QUrl::fromLocalFile(file)));
        QTest::qWait(80);
        m_session->setPlacement(500, 400, 0.5, 30);
        QTest::keyClick(m_window, Qt::Key_Return);
        QVERIFY(!m_session->placing());
        QCOMPARE(m_session->layerCount(), 2);
        QCOMPARE(pixel(500, 400), QColor("#f49d37"));
        QVERIFY(!item(QStringLiteral("placementBox"))->isVisible());

        // later: pick the layer up again with the Move tool's button and shrink it
        m_session->setTool(Session::Move);
        QTest::qWait(60);
        click(QStringLiteral("transformLayerButton"));
        QVERIFY(m_session->placing());
        QVERIFY(std::abs(m_session->placementCenter().x() - 500) < 2);
        m_session->setPlacement(1400, 800, 0.4, 0);
        click(QStringLiteral("placeCommit"));
        QVERIFY(!m_session->placing());
        QCOMPARE(pixel(500, 400), QColor(Qt::white));
        m_session->undo();
        QCOMPARE(pixel(500, 400), QColor("#f49d37"));
        m_session->undo();
        QCOMPARE(m_session->layerCount(), 1);
        m_session->setTool(Session::Brush);
    }

    void takeScreenshots()
    {
        // paint a small demo picture through the same engine the UI uses
        Document *doc = m_session->document();
        m_session->newDocument(1920, 1080, QColor("#f6f1e7"));
        QTest::qWait(60);
        auto stroke = [&](const QString &id, const QColor &col, std::function<QPointF(double)> path,
                          std::function<double(double)> pressure, double size = 0) {
            BrushPreset b;
            for (int i = 0; i < m_session->brushCount(); ++i) {
                if (m_session->brushAt(i).id == id)
                    b = m_session->brushAt(i);
            }
            if (size > 0)
                b.size = size;
            BrushEngine e;
            QVERIFY(e.begin(doc, b, col, StrokeOptions()));
            for (int i = 0; i <= 80; ++i)
                e.addPoint(path(i / 80.0), pressure(i / 80.0));
            e.end();
        };
        auto bell = [](double t) { return 0.15 + 0.85 * std::sin(t * 3.14159); };
        auto full = [](double) { return 1.0; };
        const double pi = 3.14159265358979;
        // layer 1: evening sky and sun
        stroke("airbrush", QColor("#f7c59f"), [](double t) { return QPointF(-100 + 2100 * t, 150); }, full, 520);
        stroke("airbrush", QColor("#f49d37"), [](double t) { return QPointF(-100 + 2100 * t, 420 + 30 * std::sin(t * 5)); }, full, 420);
        stroke("airbrush", QColor("#d7263d"), [](double t) { return QPointF(-100 + 2100 * t, 640); }, full, 300);
        stroke("paintbrush", QColor("#fff3c4"), [pi](double t) { return QPointF(1420 + 78 * t * std::cos(t * 10 * pi), 300 + 78 * t * std::sin(t * 10 * pi)); }, full, 34);
        m_session->renameActiveLayer(QStringLiteral("Sky"));
        m_session->addLayer();
        // layer 2: the mountain, blocked in with the paintbrush, then a snow cap
        for (int k = 0; k <= 24; ++k) {
            const double y = 330 + k * 19.5;
            const double hw = 26 + 600 * std::pow(k / 24.0, 1.55);
            stroke("paintbrush", QColor("#2e4057"), [y, hw](double t) { return QPointF(900 - hw + 2 * hw * t, y); }, full, 36);
        }
        for (int k = 0; k <= 5; ++k) {
            const double y = 322 + k * 15;
            const double hw = 14 + 26 * k;
            stroke("paintbrush", QColor("#f4f1ea"), [y, hw, k](double t) { return QPointF(900 - hw + 2 * hw * t, y + 9 * std::sin(t * 9 + k)); }, full, 22);
        }
        stroke("paintbrush", QColor("#1d2a3a"), [](double t) { return QPointF(-60 + 2040 * t, 850 + 12 * std::sin(t * 7)); }, full, 120);
        stroke("paintbrush", QColor("#1d2a3a"), [](double t) { return QPointF(-60 + 2040 * t, 960); }, full, 200);
        m_session->renameActiveLayer(QStringLiteral("Mountain"));
        m_session->addLayer();
        // layer 3: ink line work, pencil hatching, a few birds
        stroke("inkpen", QColor("#14161a"), [](double t) { const double k = 24 * (1 - t); return QPointF(900 - 26 - 600 * std::pow(k / 24.0, 1.55) - 14, 330 + k * 19.5); }, bell, 12);
        stroke("inkpen", QColor("#14161a"), [](double t) { const double k = 24 * t; return QPointF(900 + 26 + 600 * std::pow(k / 24.0, 1.55) + 14, 330 + k * 19.5); }, bell, 12);
        for (int k = 0; k < 11; ++k)
            stroke("pencil", QColor("#0d1117"), [k](double t) { return QPointF(980 + k * 30 + 70 * t, 470 + k * 26 + 150 * t); }, bell, 5);
        for (int k = 0; k < 4; ++k) {
            const QPointF c(430 + k * 95, 250 - k * 22 + (k % 2) * 30);
            stroke("ballpoint", QColor("#14161a"), [c](double t) { return c + QPointF(-22 + 44 * t, -14 * std::abs(std::sin(t * 6.2831853))); }, full, 3.5);
        }
        m_session->renameActiveLayer(QStringLiteral("Ink"));
        m_session->setColor(QColor("#f49d37"));
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
            const QString dir = qEnvironmentVariable("DRAW1_SHOT_DIR");
            for (int px : { 1024, 256, 192, 64, 48, 32, 16 })
                IconProvider::appIcon(px).save(dir + QStringLiteral("/icon-%1.png").arg(px));
            m_session->document()->flattened(true).save(dir + QStringLiteral("/demo-picture.png"));
        }
        click(QStringLiteral("brush_paintbrush"));
        QTest::mouseMove(m_window, onScreen(QPointF(1050, 560)), 10);
        QTest::qWait(150);
        shot(QStringLiteral("draw1-main"));

        // two panels floating outside the main window, drawn the way the desktop shows them
        if (!qEnvironmentVariable("DRAW1_SHOT_DIR").isEmpty()) {
            m_window->setPosition(30, 30);
            QTest::qWait(100);
            QQuickItem *layersPanel = item(QStringLiteral("layerPanel"));
            QQuickItem *colourPanel = item(QStringLiteral("colorPanel"));
            const int right = m_window->x() + m_window->width() + 14;
            QVERIFY(QMetaObject::invokeMethod(colourPanel, "detachAt", Q_ARG(QVariant, right), Q_ARG(QVariant, 60)));
            QVERIFY(QMetaObject::invokeMethod(layersPanel, "detachAt", Q_ARG(QVariant, right), Q_ARG(QVariant, 440)));
            QQuickWindow *colourWindow = windowNamed(QStringLiteral("color_window"));
            QQuickWindow *layersWindow = windowNamed(QStringLiteral("layers_window"));
            QVERIFY(colourWindow && layersWindow);
            QTRY_VERIFY(colourWindow->isVisible() && layersWindow->isVisible());
            QTest::qWait(250);
            QImage desktop(m_window->width() + 60 + 270, m_window->height() + 60, QImage::Format_RGB32);
            desktop.fill(QColor("#5b6470"));
            {
                QPainter p(&desktop);
                for (QQuickWindow *w : { m_window, colourWindow, layersWindow }) {
                    p.fillRect(QRect(w->position() + QPoint(3, 5), w->size()), QColor(0, 0, 0, 70)); // a hint of shadow
                    p.drawImage(w->position(), w->grabWindow());
                }
            }
            desktop.save(qEnvironmentVariable("DRAW1_SHOT_DIR") + QStringLiteral("/draw1-floating-panels.png"));
            m_prefs->resetLayout();
            QTest::qWait(150);
            QVERIFY(layersPanel->window() == m_window && colourPanel->window() == m_window);
        }

        auto accentFor = [](const QString &t) {
            return t == QLatin1String("paper") ? QStringLiteral("vermilion")
                   : t == QLatin1String("chalk") ? QStringLiteral("ultramarine")
                   : t == QLatin1String("slate") ? QStringLiteral("viridian") : QStringLiteral("amber");
        };
        for (const QString &t : { QStringLiteral("charcoal"), QStringLiteral("slate"), QStringLiteral("midnight"),
                                  QStringLiteral("paper"), QStringLiteral("chalk") }) {
            m_prefs->setTheme(t);
            m_prefs->setAccent(accentFor(t));
            shot(QStringLiteral("draw1-theme-") + t);
        }
        // the same themes with the glass switch on
        QVERIFY(QMetaObject::invokeMethod(m_window, "setGlass", Q_ARG(QVariant, true)));
        for (const QString &t : { QStringLiteral("graphite"), QStringLiteral("slate"), QStringLiteral("midnight"),
                                  QStringLiteral("paper"), QStringLiteral("chalk") }) {
            m_prefs->setTheme(t);
            m_prefs->setAccent(accentFor(t));
            shot(QStringLiteral("draw1-glass-") + t);
        }
        QVERIFY(QMetaObject::invokeMethod(m_window, "setGlass", Q_ARG(QVariant, false)));
        m_prefs->setTheme(QStringLiteral("graphite"));
        m_prefs->setAccent(QStringLiteral("amber"));

        m_window->resize(820, 560); // small window: panels fold away
        QTest::qWait(250);
        shot(QStringLiteral("draw1-compact"));
        m_window->resize(1360, 860);
        QTest::qWait(150);
    }

    void dualScreenToolbarControlUsesAndLeavesDualScreenMode()
    {
        QQuickItem *dualButton = findItem(m_window->contentItem(), QStringLiteral("dualScreenModeButton"));
        QVERIFY(dualButton);
        QCOMPARE(dualButton->property("label").toString(), QStringLiteral("Dual Monitor"));
        QCOMPARE(dualButton->property("icon").toString(), QStringLiteral("screens"));

        const QRectF secondScreen(m_window->x() + m_window->width() + 40, m_window->y(), 1280, 1000);
        QVERIFY(QMetaObject::invokeMethod(m_window, "spreadPanels", Q_ARG(QVariant, secondScreen)));
        QCOMPARE(m_window->property("dualScreenMode").toBool(), true);
        QCOMPARE(dualButton->property("checked").toBool(), true);
        QCOMPARE(dualButton->property("label").toString(), QStringLiteral("Dual Monitor"));

        QVERIFY(QMetaObject::invokeMethod(m_window, "toggleDualScreenMode"));
        QCOMPARE(m_window->property("dualScreenMode").toBool(), false);
        QCOMPARE(m_prefs->flag(QStringLiteral("workspace/twoScreens"), true), false);
        QQuickWindow *layers = windowNamed(QStringLiteral("layers_window"));
        QVERIFY(layers);
        QTRY_VERIFY(!layers->isVisible());
        m_prefs->resetLayout();
        m_window->requestActivate();
        (void)QTest::qWaitForWindowActive(m_window, 2000);
    }

    void dualMonitorPanelsFaceCanvas()
    {
        const auto restoreLayout = qScopeGuard([this] {
            QMetaObject::invokeMethod(m_window, "gatherPanels");
            m_prefs->resetLayout();
            m_window->requestActivate();
        });
        QQuickWindow *brushes = windowNamed(QStringLiteral("brushes_window"));
        QQuickWindow *colour = windowNamed(QStringLiteral("color_window"));
        QQuickWindow *layers = windowNamed(QStringLiteral("layers_window"));
        QVERIFY(brushes && colour && layers);

        const QRect canvasScreen = m_window->screen()->geometry();
        // A shorter screen offset vertically from the canvas, with a negative desktop X.
        const QRectF left(canvasScreen.x() - 1280, canvasScreen.y() + 140, 1280, 940);
        QVERIFY(QMetaObject::invokeMethod(m_window, "spreadPanels", Q_ARG(QVariant, left)));
        QTRY_VERIFY(brushes->isVisible() && colour->isVisible() && layers->isVisible());
        QTRY_COMPARE(layers->x() + layers->width(), int(left.right()) - 12);
        QCOMPARE(layers->x() - colour->x() - colour->width(), 12);
        QCOMPARE(colour->x() - brushes->x() - brushes->width(), 12);
        QCOMPARE(brushes->y(), int(left.top()) + 12);

        const QRectF right(canvasScreen.x() + canvasScreen.width(), canvasScreen.y(), 1280, 1000);
        QVERIFY(QMetaObject::invokeMethod(m_window, "spreadPanels", Q_ARG(QVariant, right)));
        QTRY_COMPARE(brushes->x(), int(right.x()) + 12);
    }

    void dualMonitorPanelsFollowDrawingDisplay()
    {
        const auto screens = QGuiApplication::screens();
        QScreen *left = nullptr;
        QScreen *right = nullptr;
        for (QScreen *display : screens) {
            if (display->name() == QStringLiteral("Draw1 test left"))
                left = display;
            else if (display->name() == QStringLiteral("Draw1 test right"))
                right = display;
        }
        if (!left || !right)
            QSKIP("Start Qt with the Draw1 two-display offscreen configuration.");

        const auto restoreLayout = qScopeGuard([this] {
            QMetaObject::invokeMethod(m_window, "gatherPanels");
            m_prefs->resetLayout();
            m_window->requestActivate();
        });
        m_window->showNormal();
        m_window->setScreen(right);
        m_window->setPosition(right->geometry().topLeft() + QPoint(45, 45));
        click(QStringLiteral("dualScreenModeButton"));
        QTRY_VERIFY(m_window->property("dualScreenMode").toBool());
        QQuickWindow *brushes = windowNamed(QStringLiteral("brushes_window"));
        QQuickWindow *layers = windowNamed(QStringLiteral("layers_window"));
        QVERIFY(brushes && layers);
        QTRY_VERIFY(brushes->isVisible() && layers->isVisible());
        QTRY_COMPARE(layers->x() + layers->width(), left->geometry().right() + 1 - 12);

        m_window->showNormal();
        m_window->setPosition(left->geometry().topLeft() + QPoint(45, 45));
        QTRY_COMPARE(m_window->screen(), left);
        QTRY_COMPARE(brushes->x(), right->geometry().x() + 12);
        click(QStringLiteral("dualScreenModeButton"));
        QTRY_VERIFY(!m_window->property("dualScreenMode").toBool());
        QTRY_VERIFY(!brushes->isVisible() && !layers->isVisible());
    }

    void closeAfterSuccessfulSavePersistsPicture()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("close-save.draw1"));
        QVERIFY(m_session->saveFile(QUrl::fromLocalFile(path)));
        QVERIFY(m_session->hasFile());
        m_session->document()->setBackground(QColor("#f4d35e"));
        QVERIFY(m_session->modified());

        m_window->showNormal();
        m_window->close();
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QSignalSpy saveMessages(m_session, &Session::message);
        QQuickItem *saveButton = item(QStringLiteral("closeSaveButton"));
        QVERIFY(saveButton && saveButton->isEnabled());
        QSignalSpy buttonClicks(saveButton, SIGNAL(clicked()));
        QVERIFY(QMetaObject::invokeMethod(saveButton, "click", Qt::DirectConnection));
        QCOMPARE(buttonClicks.count(), 1);
        QVERIFY2(!saveMessages.isEmpty(), "Save click did not call Session save logic");
        qInfo() << "Save close message:" << saveMessages.last().at(0).toString();
        QVERIFY2(m_window->property("allowClose").toBool(), "Save button did not complete the save-and-close path");
        QVERIFY(!m_session->modified());
        QVERIFY(m_window->property("allowClose").toBool());
        QTRY_VERIFY(!m_window->isVisible());

        Session reopened;
        QVERIFY(reopened.openFile(QUrl::fromLocalFile(path)));
        QCOMPARE(reopened.document()->background(), QColor("#f4d35e"));
    }

    void newDocumentRequiresAChoiceBeforeReplacingUnsavedArtwork()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        m_session->newDocument(32, 24, Qt::white);
        m_session->document()->setBackground(QColor("#cc3355"));
        QVERIFY(m_session->modified());
        const QImage before = m_session->document()->composite();

        QVERIFY(QMetaObject::invokeMethod(m_window, "requestNewDocument",
            Q_ARG(QVariant, QVariant(48)), Q_ARG(QVariant, QVariant(36)),
            Q_ARG(QVariant, QVariant(QColor("#f0e0c0")))));

        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("closeCancelButton")), "click", Qt::DirectConnection));
        QTRY_VERIFY(!item(QStringLiteral("closeUnsavedDialog")) || !item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QCOMPARE(m_session->document()->composite(), before);
        QVERIFY(m_session->modified());
        QVERIFY(m_session->saveFile(QUrl::fromLocalFile(directory.filePath(QStringLiteral("cancelled-new.draw1")))));
        QVERIFY(!m_session->modified());
    }

    void openFileCancelPreservesUnsavedArtworkAndDiscardOpensSelectedFile()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("replacement.draw1"));
        Session replacement;
        replacement.newDocument(40, 30, QColor("#336699"));
        QVERIFY(replacement.saveFile(QUrl::fromLocalFile(path)));

        m_session->newDocument(32, 24, Qt::white);
        m_session->document()->setBackground(QColor("#cc3355"));
        const QImage before = m_session->document()->composite();
        const QVariant url = QVariant::fromValue(QUrl::fromLocalFile(path));
        QVERIFY(QMetaObject::invokeMethod(m_window, "requestOpenFile", Q_ARG(QVariant, url)));
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("closeCancelButton")), "click", Qt::DirectConnection));
        QCOMPARE(m_session->document()->composite(), before);
        QVERIFY(m_session->modified());

        const QVariant missingUrl = QVariant::fromValue(QUrl::fromLocalFile(directory.filePath(QStringLiteral("missing.draw1"))));
        QVERIFY(QMetaObject::invokeMethod(m_window, "requestOpenFile", Q_ARG(QVariant, missingUrl)));
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        m_session->saveAutosave();
        QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("closeDiscardButton")), "click", Qt::DirectConnection));
        QCOMPARE(m_session->document()->composite(), before);
        QVERIFY(m_session->modified());

        QVERIFY(QMetaObject::invokeMethod(m_window, "requestOpenFile", Q_ARG(QVariant, url)));
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        m_session->saveAutosave();
        QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("closeDiscardButton")), "click", Qt::DirectConnection));
        QCOMPARE(m_session->document()->background(), QColor("#336699"));
        QVERIFY(!m_session->modified());
    }

    void newDocumentSaveCompletesBeforeReplacement()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("save-before-new.draw1"));
        m_session->newDocument(32, 24, Qt::white);
        QVERIFY(m_session->saveFile(QUrl::fromLocalFile(path)));
        m_session->document()->setBackground(QColor("#cc3355"));

        QVERIFY(QMetaObject::invokeMethod(m_window, "requestNewDocument",
            Q_ARG(QVariant, QVariant(48)), Q_ARG(QVariant, QVariant(36)),
            Q_ARG(QVariant, QVariant(QColor("#f0e0c0")))));
        QTRY_VERIFY(item(QStringLiteral("closeUnsavedDialog")) && item(QStringLiteral("closeUnsavedDialog"))->isVisible());
        QVERIFY(QMetaObject::invokeMethod(item(QStringLiteral("closeSaveButton")), "click", Qt::DirectConnection));
        QCOMPARE(m_session->document()->size(), QSize(48, 36));
        QCOMPARE(m_session->document()->background(), QColor("#f0e0c0"));

        Session reopened;
        QVERIFY(reopened.openFile(QUrl::fromLocalFile(path)));
        QCOMPARE(reopened.document()->background(), QColor("#cc3355"));
    }


};

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    UiTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_ui.moc"
