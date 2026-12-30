// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "CanvasItem.h"

#include "core/StrokeShaper.h"

#include "Session.h"
#include "core/Document.h"

#include <QCursor>
#include <QMatrix4x4>
#include <QNativeGestureEvent>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <QSGTextureMaterial>
#include <QSGTransformNode>
#include <QTabletEvent>

#include <algorithm>
#include <cmath>

using namespace draw1;

namespace {

class CanvasRootNode : public QSGTransformNode
{
public:
    int generation = -1;
    QSGSimpleRectNode *frame = nullptr;
    QVector<QSGSimpleTextureNode *> tiles;
    QSGSimpleRectNode *guideV = nullptr;
    QSGSimpleRectNode *guideH = nullptr;
    QSGGeometryNode *selectionOutline = nullptr;
};

const double kPi = 3.14159265358979323846;

inline qreal distance(const QPointF &a, const QPointF &b)
{
    return std::hypot(a.x() - b.x(), a.y() - b.y());
}

// Tile pixels padded to a full power-of-two square (edge pixels repeated) so
// mipmaps work on every GPU and the picture's edge does not pick up a fringe.
QImage paddedTile(const QImage &composite, const QRect &valid, int tile)
{
    QImage out(tile, tile, QImage::Format_ARGB32_Premultiplied);
    const int vw = valid.width();
    const int vh = valid.height();
    for (int y = 0; y < tile; ++y) {
        const int sy = valid.top() + std::min(y, vh - 1);
        const QRgb *src = reinterpret_cast<const QRgb *>(composite.constScanLine(sy)) + valid.left();
        QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
        std::copy(src, src + vw, dst);
        const QRgb edge = src[vw - 1];
        for (int x = vw; x < tile; ++x)
            dst[x] = edge;
    }
    return out;
}

} // namespace

CanvasItem::CanvasItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptTouchEvents(true);
    setAcceptHoverEvents(true);
    setFlag(ItemIsFocusScope, false);
    setActiveFocusOnTab(true);
    setCursor(Qt::CrossCursor);
    m_quiet = new QTimer(this);
    m_quiet->setSingleShot(true);
    m_quiet->setInterval(250);
    connect(m_quiet, &QTimer::timeout, this, [this] {
        if (m_action != Action::None) { // still holding on
            m_quiet->start();
            return;
        }
        m_interacting = false;
        emit interactingChanged();
    });
    updateTransform();
}

void CanvasItem::noteActivity()
{
    if (!m_interacting) {
        m_interacting = true;
        emit interactingChanged();
    }
    if (m_quiet)
        m_quiet->start();
}

CanvasItem::~CanvasItem()
{
    if (m_filteredWindow)
        m_filteredWindow->removeEventFilter(this);
    if (m_session)
        m_session->document()->setDeferredCompositing(false);
}

void CanvasItem::setSession(Session *session)
{
    if (session == m_session)
        return;
    if (m_session) {
        disconnect(m_session, nullptr, this, nullptr);
        disconnect(m_session->document(), nullptr, this, nullptr);
        m_session->document()->setDeferredCompositing(false);
    }
    m_session = session;
    if (m_session) {
        Document *doc = m_session->document();
        connect(doc, &Document::dirty, this, &CanvasItem::onDocDirty);
        connect(doc, &Document::selectionChanged, this, [this] {
            if (!m_preserveSelectionPreview && m_action != Action::Selection)
                m_selectionPreview.clear();
            update();
        });
        connect(doc, &Document::sizeChanged, this, &CanvasItem::onDocReplaced);
        // A pen reports 100 - 1000 positions a second, the screen shows 60 frames: dabs are
        // laid at once, but the picture is redrawn only once per frame (in updatePolish).
        connect(doc, &Document::settleRequested, this, [this] {
            polish();
            noteActivity();
        });
        doc->setDeferredCompositing(true);
        connect(m_session, &Session::optionsChanged, this, [this] { update(); });
        connect(m_session, &Session::toolChanged, this, [this] { refreshCursorShape(); });
    }
    onDocReplaced();
    emit sessionChanged();
}

void CanvasItem::onDocReplaced()
{
    if (!m_session)
        return;
    const QSize s = m_session->document()->size();
    m_tilesX = std::max(1, (s.width() - 1 + kStep - 1) / kStep);
    m_tilesY = std::max(1, (s.height() - 1 + kStep - 1) / kStep);
    m_dirtyTiles = QBitArray(m_tilesX * m_tilesY, true);
    ++m_generation;
    m_action = Action::None;
    m_fitted = false;
    if (width() > 0 && height() > 0)
        fitToView();
    update();
}

void CanvasItem::onDocDirty(const QRect &area)
{
    if (!m_session || area.isEmpty() || m_tilesX <= 0)
        return;
    const int x0 = std::clamp((area.left() - 1) / kStep, 0, m_tilesX - 1);
    const int x1 = std::clamp(area.right() / kStep, 0, m_tilesX - 1);
    const int y0 = std::clamp((area.top() - 1) / kStep, 0, m_tilesY - 1);
    const int y1 = std::clamp(area.bottom() / kStep, 0, m_tilesY - 1);
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x)
            m_dirtyTiles.setBit(y * m_tilesX + x);
    }
    update();
}

// --- view --------------------------------------------------------------------------

void CanvasItem::updateTransform()
{
    QSizeF s(1, 1);
    if (m_session)
        s = m_session->document()->size();
    QTransform t;
    t.translate(m_center.x(), m_center.y());
    t.rotate(m_rotation);
    t.scale(m_zoom, m_zoom);
    t.translate(-s.width() / 2.0, -s.height() / 2.0);
    m_c2i = t;
    m_i2c = t.inverted();
    ++m_viewRevision;
    noteActivity();
    update();
    emit viewChanged();
}

void CanvasItem::fitToView()
{
    if (!m_session || width() <= 0 || height() <= 0)
        return;
    const QSizeF s = m_session->document()->size();
    const qreal margin = std::min(width(), height()) > 500 ? 72.0 : 24.0;
    const qreal z = std::min((width() - margin * 2) / s.width(), (height() - margin * 2) / s.height());
    m_zoom = std::clamp(z, 0.02, 64.0);
    m_rotation = 0.0;
    m_center = QPointF(width() / 2.0, height() / 2.0);
    m_fitted = true;
    updateTransform();
}

qreal CanvasItem::pixelZoom() const
{
    return m_zoom * (window() ? window()->effectiveDevicePixelRatio() : 1.0);
}

void CanvasItem::setSharpPixels(bool on)
{
    if (on == m_sharpPixels)
        return;
    m_sharpPixels = on;
    emit sharpPixelsChanged();
    update();
}

// "100%": one picture pixel on one real screen pixel, also on a scaled (125%, 150% ...) display.
void CanvasItem::actualSize()
{
    zoomAt(QPointF(width() / 2.0, height() / 2.0), 1.0 / pixelZoom());
}

void CanvasItem::zoomBy(qreal factor)
{
    zoomAt(QPointF(width() / 2.0, height() / 2.0), factor);
}

void CanvasItem::rotateBy(qreal degrees)
{
    rotateAt(QPointF(width() / 2.0, height() / 2.0), degrees);
}

void CanvasItem::resetRotation()
{
    rotateAt(QPointF(width() / 2.0, height() / 2.0), -m_rotation);
}

QString CanvasItem::graphicsApiName() const
{
    if (!window() || !window()->rendererInterface())
        return QStringLiteral("unknown");
    switch (window()->rendererInterface()->graphicsApi()) {
    case QSGRendererInterface::Software: return QStringLiteral("Software");
    case QSGRendererInterface::OpenGL: return QStringLiteral("OpenGL");
    case QSGRendererInterface::Direct3D11: return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Vulkan: return QStringLiteral("Vulkan");
    case QSGRendererInterface::Metal: return QStringLiteral("Metal");
    case QSGRendererInterface::OpenVG: return QStringLiteral("OpenVG");
    case QSGRendererInterface::Null: return QStringLiteral("None");
    default: return QStringLiteral("Other");
    }
}

void CanvasItem::zoomAt(const QPointF &itemPos, qreal factor)
{
    if (!std::isfinite(factor) || factor <= 0.0)
        return;
    const QPointF anchor = m_i2c.map(itemPos);
    m_zoom = std::clamp(m_zoom * factor, 0.02, 64.0);
    updateTransform();
    m_center += itemPos - m_c2i.map(anchor);
    updateTransform();
}

void CanvasItem::rotateAt(const QPointF &itemPos, qreal degrees)
{
    if (!std::isfinite(degrees) || degrees == 0.0)
        return;
    const QPointF anchor = m_i2c.map(itemPos);
    m_rotation = std::fmod(m_rotation + degrees, 360.0);
    if (m_rotation > 180.0)
        m_rotation -= 360.0;
    if (m_rotation < -180.0)
        m_rotation += 360.0;
    if (std::abs(m_rotation) < 0.01)
        m_rotation = 0.0;
    updateTransform();
    m_center += itemPos - m_c2i.map(anchor);
    updateTransform();
}

void CanvasItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.width() <= 0 || newGeometry.height() <= 0)
        return;
    if (!m_fitted) {
        fitToView();
    } else {
        m_center += QPointF((newGeometry.width() - oldGeometry.width()) / 2.0,
                            (newGeometry.height() - oldGeometry.height()) / 2.0);
        updateTransform();
    }
}

// --- rendering -----------------------------------------------------------------------

void CanvasItem::updatePolish()
{
    if (m_session)
        m_session->document()->settle(); // redraws what changed; dirty() marks the tiles
}

QSGNode *CanvasItem::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *root = static_cast<CanvasRootNode *>(old);
    if (!m_session || !window() || m_tilesX <= 0) {
        delete root;
        return nullptr;
    }
    const Document *doc = m_session->document();
    const QImage &composite = doc->compositeAsIs(); // brought up to date in updatePolish
    const QSize size = doc->size();

    if (root && root->generation != m_generation) {
        delete root;
        root = nullptr;
    }
    if (!root) {
        root = new CanvasRootNode;
        root->generation = m_generation;
        root->frame = new QSGSimpleRectNode(QRectF(), QColor(0, 0, 0, 120));
        root->appendChildNode(root->frame);
        for (int i = 0; i < m_tilesX * m_tilesY; ++i) {
            auto *node = new QSGSimpleTextureNode;
            node->setOwnsTexture(true);
            root->tiles.push_back(node);
        }
        root->guideV = new QSGSimpleRectNode(QRectF(), QColor(70, 170, 255, 210));
        root->guideH = new QSGSimpleRectNode(QRectF(), QColor(70, 170, 255, 210));
        root->selectionOutline = new QSGGeometryNode;
        auto *outlineGeometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 0);
        outlineGeometry->setDrawingMode(QSGGeometry::DrawLineStrip);
        outlineGeometry->setLineWidth(1.5f);
        root->selectionOutline->setGeometry(outlineGeometry);
        auto *outlineMaterial = new QSGFlatColorMaterial;
        outlineMaterial->setColor(QColor(255, 228, 92, 230));
        root->selectionOutline->setMaterial(outlineMaterial);
        root->selectionOutline->setFlag(QSGNode::OwnsGeometry);
        root->selectionOutline->setFlag(QSGNode::OwnsMaterial);
        m_dirtyTiles.fill(true);
    }

    // Smooth at every zoom unless the user asked for square pixels when zoomed far in.
    const bool nearest = m_sharpPixels && pixelZoom() >= 4.0;
    for (int ty = 0; ty < m_tilesY; ++ty) {
        for (int tx = 0; tx < m_tilesX; ++tx) {
            const int i = ty * m_tilesX + tx;
            QSGSimpleTextureNode *node = root->tiles[i];
            const QRect valid = QRect(tx * kStep, ty * kStep, kTile, kTile) & QRect(QPoint(0, 0), size);
            if (m_dirtyTiles.testBit(i)) {
                const QImage pixels = paddedTile(composite, valid, kTile);
                QSGTexture *texture = window()->createTextureFromImage(
                    pixels, QQuickWindow::CreateTextureOptions(QQuickWindow::TextureIsOpaque
                                                               | QQuickWindow::TextureHasMipmaps));
                node->setTexture(texture);
                node->setRect(QRectF(valid));
                node->setSourceRect(QRectF(0, 0, valid.width(), valid.height()));
                if (!node->parent()) {
                    root->appendChildNode(node);
                    if (auto *material = dynamic_cast<QSGOpaqueTextureMaterial *>(node->material()))
                        material->setMipmapFiltering(QSGTexture::Linear);
                    if (auto *material = dynamic_cast<QSGOpaqueTextureMaterial *>(node->opaqueMaterial()))
                        material->setMipmapFiltering(QSGTexture::Linear);
                }
            }
            node->setFiltering(nearest ? QSGTexture::Nearest : QSGTexture::Linear);
        }
    }
    m_dirtyTiles.fill(false);

    if (!root->guideV->parent()) {
        root->appendChildNode(root->guideV);
        root->appendChildNode(root->guideH);
    }
    if (!root->selectionOutline->parent())
        root->appendChildNode(root->selectionOutline);
    QSGGeometry *outline = root->selectionOutline->geometry();
    outline->allocate(m_selectionPreview.size());
    QSGGeometry::Point2D *vertices = outline->vertexDataAsPoint2D();
    for (int i = 0; i < m_selectionPreview.size(); ++i)
        vertices[i].set(float(m_selectionPreview[i].x()), float(m_selectionPreview[i].y()));
    root->selectionOutline->markDirty(QSGNode::DirtyGeometry);
    const qreal px = 1.0 / std::max(0.02, m_zoom); // one screen pixel in canvas units
    root->frame->setRect(QRectF(-px, -px, size.width() + 2 * px, size.height() + 2 * px));
    root->guideV->setRect(m_session->symmetryX() ? QRectF(size.width() / 2.0 - px * 0.75, 0, px * 1.5, size.height())
                                                 : QRectF());
    root->guideH->setRect(m_session->symmetryY() ? QRectF(0, size.height() / 2.0 - px * 0.75, size.width(), px * 1.5)
                                                 : QRectF());
    root->setMatrix(QMatrix4x4(m_c2i));
    return root;
}

// --- event plumbing --------------------------------------------------------------------

void CanvasItem::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemSceneChange) {
        if (m_filteredWindow)
            m_filteredWindow->removeEventFilter(this);
        m_filteredWindow = value.window;
        if (m_filteredWindow)
            m_filteredWindow->installEventFilter(this);
    }
    QQuickItem::itemChange(change, value);
}

// Stylus events are only *observed* here (pressure, eraser end). Qt then turns
// them into mouse events, which reach this item through the normal route, so
// panels on top of the canvas keep working with the pen.
bool CanvasItem::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease: {
        auto *te = static_cast<QTabletEvent *>(event);
        m_tabletPressure = te->pressure();
        m_tabletEraser = te->pointerType() == QPointingDevice::PointerType::Eraser;
        if (event->type() == QEvent::TabletPress)
            m_tabletDown = true;
        else if (event->type() == QEvent::TabletRelease)
            m_tabletDown = false;
        m_tabletClock.restart();
        if (!m_stylusSeen) {
            m_stylusSeen = true;
            emit stylusSeenChanged();
            if (m_session && m_session->fingerDraws()) {
                m_session->setFingerDraws(false);
                emit m_session->message(tr("Pen detected: fingers now move the canvas."));
            }
        }
        break;
    }
    case QEvent::NativeGesture: {
        // Trackpad pinch and twist (this is how a MacBook reports them)
        auto *ge = static_cast<QNativeGestureEvent *>(event);
        const QPointF pos = mapFromScene(ge->position());
        if (!contains(pos))
            break;
        if (ge->gestureType() == Qt::ZoomNativeGesture)
            zoomAt(pos, std::clamp(1.0 + ge->value(), 0.5, 2.0));
        else if (ge->gestureType() == Qt::RotateNativeGesture)
            rotateAt(pos, std::clamp(ge->value(), -45.0, 45.0));
        else if (ge->gestureType() == Qt::SmartZoomNativeGesture)
            fitToView();
        else
            break;
        return true;
    }
    default:
        break;
    }
    return QQuickItem::eventFilter(watched, event);
}

bool CanvasItem::tabletActive() const
{
    if (!m_tabletClock.isValid())
        return false;
    const qint64 age = m_tabletClock.elapsed();
    return (m_tabletDown && age < 2000) || age < 60;
}

double CanvasItem::currentPressure() const
{
    return tabletActive() ? std::clamp(m_tabletPressure, 0.02, 1.0) : 1.0;
}

void CanvasItem::setCursorState(const QPointF &pos, bool visible)
{
    if (m_cursorVisible == visible && (!visible || m_cursorPos == pos))
        return;
    m_cursorPos = pos;
    m_cursorVisible = visible;
    emit cursorChanged();
}

void CanvasItem::refreshCursorShape()
{
    const bool hand = m_spaceDown || (m_session && m_session->tool() == Session::Hand);
    if (m_action == Action::Pan)
        setCursor(Qt::ClosedHandCursor);
    else if (hand)
        setCursor(Qt::OpenHandCursor);
    else
        setCursor(Qt::CrossCursor);
}

// --- unified pointer handling -------------------------------------------------------

void CanvasItem::pickAt(const QPointF &itemPos)
{
    if (!m_session)
        return;
    const QPointF c = m_i2c.map(itemPos);
    bool ok = false;
    const QColor col = m_session->document()->pickColor(QPoint(int(std::floor(c.x())), int(std::floor(c.y()))), &ok);
    if (ok) {
        m_pickedColour = true;
        m_session->setColor(col);
    }
}

QVector<QPointF> CanvasItem::shapePoints(const QPointF &a, const QPointF &b0, Qt::KeyboardModifiers mods) const
{
    QPointF b = b0;
    const bool constrain = mods.testFlag(Qt::ShiftModifier);
    const int tool = m_session ? m_session->tool() : int(Session::Line);
    QVector<QPointF> pts;
    if (tool == Session::Line) {
        if (constrain) { // snap to 45 degree steps
            const qreal len = distance(a, b);
            const qreal step = kPi / 4.0;
            const qreal ang = std::round(std::atan2(b.y() - a.y(), b.x() - a.x()) / step) * step;
            b = a + QPointF(std::cos(ang), std::sin(ang)) * len;
        }
        pts << a << b;
        return pts;
    }
    qreal w = b.x() - a.x();
    qreal h = b.y() - a.y();
    if (constrain && tool != Session::Triangle) {
        const qreal side = std::max(std::abs(w), std::abs(h));
        w = std::copysign(side, w);
        h = std::copysign(side, h);
    }
    if (tool == Session::Rect) {
        pts << a << QPointF(a.x() + w, a.y()) << QPointF(a.x() + w, a.y() + h) << QPointF(a.x(), a.y() + h) << a;
        return pts;
    }
    if (tool == Session::Triangle) {
        if (constrain) {
            constexpr qreal root3Over2 = 0.8660254037844386;
            const qreal width = std::abs(w);
            const qreal height = std::abs(h);
            const qreal side = std::max(width, height / root3Over2);
            w = std::copysign(side, w == 0.0 ? 1.0 : w);
            h = std::copysign(side * root3Over2, h == 0.0 ? 1.0 : h);
        }
        pts << QPointF(a.x() + w / 2.0, a.y())
            << QPointF(a.x() + w, a.y() + h)
            << QPointF(a.x(), a.y() + h)
            << QPointF(a.x() + w / 2.0, a.y());
        return pts;
    }
    const QPointF c(a.x() + w / 2.0, a.y() + h / 2.0);
    const qreal rx = std::abs(w) / 2.0;
    const qreal ry = std::abs(h) / 2.0;
    const int n = std::clamp(int((rx + ry) * 0.8), 24, 720);
    for (int i = 0; i <= n; ++i) {
        const qreal t = 2.0 * kPi * i / n;
        pts << QPointF(c.x() + rx * std::cos(t), c.y() + ry * std::sin(t));
    }
    return pts;
}

void CanvasItem::pointerPress(const QPointF &pos, double pressure, Qt::MouseButton button,
                              Qt::KeyboardModifiers mods, bool eraserEnd)
{
    if (!m_session || m_action != Action::None)
        return;
    Document *doc = m_session->document();
    m_pressItem = m_lastItem = pos;
    m_pressCanvas = m_i2c.map(pos);
    const int tool = m_session->tool();

    if (button == Qt::MiddleButton || m_spaceDown || tool == Session::Hand) {
        m_action = Action::Pan;
        refreshCursorShape();
        return;
    }
    if (doc->placing())
        return; // an image is being placed: its own handles do the work, the tools wait
    const bool cloneMode = m_session->currentBrush().kind == StrokeKind::Clone;
    if (button == Qt::RightButton || (mods.testFlag(Qt::AltModifier) && !cloneMode) || tool == Session::Picker) {
        m_pickedColour = false;
        m_action = Action::Pick;
        pickAt(pos);
        return;
    }
    if (mods.testFlag(Qt::AltModifier) && cloneMode && button == Qt::LeftButton) {
        m_session->setCloneSource(m_pressCanvas);
        return;
    }
    if (button != Qt::LeftButton)
        return;

    switch (tool) {
    case Session::SelectRectangle:
        doc->selectionModel().beginRect(QPoint(qRound(m_pressCanvas.x()), qRound(m_pressCanvas.y())));
        m_action = Action::Selection;
        m_selectionPreviewRect = true;
        m_selectionPreview = {m_pressCanvas, m_pressCanvas, m_pressCanvas, m_pressCanvas, m_pressCanvas};
        update();
        return;
    case Session::SelectLasso:
        doc->selectionModel().beginLasso(QPoint(qRound(m_pressCanvas.x()), qRound(m_pressCanvas.y())));
        m_action = Action::Selection;
        m_selectionPreviewRect = false;
        m_selectionPreview = {m_pressCanvas};
        update();
        return;
    case Session::Brush:
    case Session::Line:
    case Session::Rect:
    case Session::Triangle:
    case Session::Ellipse: {
        const BrushPreset &brush = eraserEnd ? m_session->brushAt(m_session->eraserIndex())
                                             : m_session->currentBrush();
        if (tool == Session::Brush && brush.kind == StrokeKind::Clone) {
            if (!m_session->cloneHasSource()) {
                emit m_session->message(tr("Hold Alt and click the picture to choose a clone source first."));
                return;
            }
            if (!doc->beginCloneStroke(m_session->cloneSource(), m_pressCanvas, m_session->cloneSettings(), 1.0)) {
                emit m_session->message(tr("Clone could not start. Check the active layer and available memory."));
                return;
            }
            if (!m_engine.beginClone(doc, brush, m_session->strokeOptions(m_zoom))) {
                doc->endStroke(false);
                return;
            }
        } else if (!m_engine.begin(doc, brush, m_session->color(), m_session->strokeOptions(m_zoom))) {
            emit m_session->message(tr("The active layer is hidden. Show it to draw on it."));
            return;
        }
        if (brush.kind == StrokeKind::Paint)
            m_session->noteColorUsed();
        if (tool == Session::Brush) {
            m_action = Action::Stroke;
            m_strokePts.clear();
            m_strokePressures.clear();
            m_waitPts.clear();
            m_waitPressures.clear();
            // perspective guides with snapping: hold the first few points back until it is
            // clear which guide line the stroke follows
            m_snap = (m_session->guideMode() > 0 && m_session->guideSnap()) ? Snap::Waiting : Snap::Off;
            const QPointF rulerVector = m_straightRulerB - m_straightRulerA;
            const double rulerLength = std::hypot(rulerVector.x(), rulerVector.y());
            if (m_straightRulerEnabled && rulerLength > 1e-6) {
                const QPointF direction = rulerVector / rulerLength;
                const QPointF projected = projectOnto(m_pressCanvas, m_straightRulerA, direction);
                if (distance(pos, m_c2i.map(projected)) <= 64.0) {
                    m_pressCanvas = projected;
                    m_snapDir = direction;
                    m_snap = Snap::Locked;
                }
            }
            if (m_snap == Snap::Waiting) {
                m_waitPts << m_pressCanvas;
                m_waitPressures << pressure;
            } else {
                feedStroke(m_pressCanvas, pressure);
            }
        } else {
            m_action = Action::Shape;
        }
        break;
    }
    case Session::Fill: {
        const QPoint seed(int(std::floor(m_pressCanvas.x())), int(std::floor(m_pressCanvas.y())));
        if (!doc->rect().contains(seed))
            break;
        const int active = doc->activeIndex();
        if (active >= 0 && !doc->layer(active).visible) {
            emit m_session->message(tr("The active layer is hidden. Show it to fill it."));
            break;
        }
        if (doc->editingMask()) {
            emit m_session->message(tr("Fill works on the layer itself. Paint the mask with a brush, or click the layer picture to leave the mask."));
            break;
        }
        if (!doc->floodFill(seed, m_session->color(), m_session->fillTolerance(), m_session->fillSampleAll()).isEmpty()) {
            m_session->noteColorUsed();
        }
        break;
    }
    case Session::Move:
        if (doc->beginMove())
            m_action = Action::Move;
        else
            emit m_session->message(tr("The active layer is hidden. Show it to move it."));
        break;
    default:
        break;
    }
}

void CanvasItem::pointerMove(const QPointF &pos, double pressure, Qt::KeyboardModifiers mods)
{
    if (!m_session)
        return;
    switch (m_action) {
    case Action::Stroke: {
        const QPointF p = m_i2c.map(pos);
        if (m_snap == Snap::Waiting) {
            m_waitPts << p;
            m_waitPressures << pressure;
            if (distance(pos, m_pressItem) > 10.0 && snapDirection(m_session->guides(), m_pressCanvas, p, &m_snapDir)) {
                m_snap = Snap::Locked;
                for (int i = 0; i < m_waitPts.size(); ++i)
                    feedStroke(projectOnto(m_waitPts[i], m_pressCanvas, m_snapDir), m_waitPressures[i]);
                m_waitPts.clear();
                m_waitPressures.clear();
            }
        } else if (m_snap == Snap::Locked) {
            feedStroke(projectOnto(p, m_pressCanvas, m_snapDir), pressure);
        } else {
            feedStroke(p, pressure);
        }
        break;
    }
    case Action::Shape:
        m_engine.setShape(shapePoints(m_pressCanvas, m_i2c.map(pos), mods), 1.0);
        break;
    case Action::Selection: {
        const QPointF canvasPoint = m_i2c.map(pos);
        const QPoint current(qRound(canvasPoint.x()), qRound(canvasPoint.y()));
        if (m_session->document()->selectionModel().mode() == SelectionMode::Rectangle)
            m_session->document()->selectionModel().updateRect(current);
        else {
            m_session->document()->selectionModel().appendLasso(current);
            if (m_selectionPreview.isEmpty() || distance(m_selectionPreview.back(), canvasPoint) >= 0.75)
                m_selectionPreview.push_back(canvasPoint);
        }
        if (m_selectionPreviewRect) {
            const QPointF start = m_pressCanvas;
            const QPointF end = canvasPoint;
            m_selectionPreview = {start, QPointF(end.x(), start.y()), end, QPointF(start.x(), end.y()), start};
        }
        update();
        break;
    }
    case Action::Pan:
        m_center += pos - m_lastItem;
        updateTransform();
        break;
    case Action::Move: {
        const QPointF delta = m_i2c.map(pos) - m_pressCanvas;
        m_session->document()->moveBy(QPoint(int(std::round(delta.x())), int(std::round(delta.y()))));
        break;
    }
    case Action::Pick:
        pickAt(pos);
        break;
    case Action::None:
        break;
    }
    m_lastItem = pos;
}

void CanvasItem::pointerRelease(const QPointF &pos, Qt::KeyboardModifiers mods)
{
    if (!m_session)
        return;
    const Action action = m_action;
    m_action = Action::None;
    switch (action) {
    case Action::Stroke:
        finishStroke();
        break;
    case Action::Shape:
        if (distance(pos, m_pressItem) < 3.0) {
            m_engine.end(false); // a click without a drag draws nothing
        } else {
            m_engine.setShape(shapePoints(m_pressCanvas, m_i2c.map(pos), mods), 1.0);
            m_engine.end(true);
        }
        break;
    case Action::Move:
        m_session->document()->endMove(true);
        break;
    case Action::Selection: {
        const QPointF canvasPoint = m_i2c.map(pos);
        const QPoint current(qRound(canvasPoint.x()), qRound(canvasPoint.y()));
        SelectionModel &selection = m_session->document()->selectionModel();
        if (selection.mode() == SelectionMode::Rectangle)
            selection.updateRect(current);
        else
            selection.appendLasso(current);
        m_preserveSelectionPreview = true;
        const SelectionResult result = m_session->document()->finishSelection();
        m_preserveSelectionPreview = false;
        if (!result.accepted && !result.error.isEmpty())
            emit m_session->message(result.error);
        if (!result.accepted)
            m_selectionPreview.clear();
        update();
        break;
    }
    case Action::Pick:
        break;
    case Action::Pan:
        refreshCursorShape();
        break;
    default:
        break;
    }
}

void CanvasItem::feedStroke(const QPointF &canvasPos, double pressure)
{
    m_strokePts << canvasPos;
    m_strokePressures << pressure;
    m_engine.addPoint(canvasPos, pressure);
}

// The pen has lifted. With Predictive Stroke on, a stroke that was meant to be a line,
// a circle, an oval or a simple polygon becomes the clean shape; anything else is smoothed.
void CanvasItem::finishStroke()
{
    const bool clone = m_session && m_session->currentBrush().kind == StrokeKind::Clone;
    for (int i = 0; i < m_waitPts.size(); ++i) // never decided on a guide line: draw it as it came
        feedStroke(m_waitPts[i], m_waitPressures[i]);
    m_waitPts.clear();
    m_waitPressures.clear();
    const int level = m_session ? m_session->predictive() : 0;
    if (level > 0 && m_snap != Snap::Locked && m_strokePts.size() >= 6) {
        const ShapeResult shape = recogniseShape(m_strokePts, level);
        if (shape.kind != ShapeKind::None) {
            QVector<double> sorted = m_strokePressures;
            std::sort(sorted.begin(), sorted.end());
            m_engine.setShape(shape.outline, sorted[sorted.size() / 2]);
        } else {
            QVector<double> pressures = m_strokePressures;
            const QVector<QPointF> smooth = smoothPath(m_strokePts, &pressures, level);
            m_engine.replay(smooth, pressures);
        }
    }
    const QPointF last = m_strokePts.isEmpty() ? m_pressCanvas : m_strokePts.back();
    m_engine.end(true);
    if (clone && m_session->cloneAligned())
        m_session->advanceCloneSource(last - m_pressCanvas);
    m_snap = Snap::Off;
    m_strokePts.clear();
    m_strokePressures.clear();
}

void CanvasItem::pointerCancel()
{
    m_snap = Snap::Off;
    m_waitPts.clear();
    m_waitPressures.clear();
    m_strokePts.clear();
    m_strokePressures.clear();
    if (!m_session)
        return;
    const Action action = m_action;
    m_action = Action::None;
    if (action == Action::Stroke || action == Action::Shape)
        m_engine.end(false);
    else if (action == Action::Move)
        m_session->document()->endMove(false);
    else if (action == Action::Selection)
        m_session->document()->selectionModel().cancel();
    m_selectionPreview.clear();
    update();
    refreshCursorShape();
}

// --- mouse (and stylus, via synthesized mouse events) ----------------------------------

void CanvasItem::mousePressEvent(QMouseEvent *event)
{
    forceActiveFocus(Qt::MouseFocusReason);
    if (m_touchMode != TouchMode::None) { // a touch gesture owns the canvas right now
        event->accept();
        return;
    }
    if (m_tabletClock.isValid() && m_tabletClock.elapsed() > 500)
        m_tabletDown = false; // stale pen state: this is a real mouse press
    const double pressure = currentPressure();
    if (!qFuzzyCompare(m_lastPressure, pressure)) {
        m_lastPressure = pressure;
        emit pressureChanged();
    }
    pointerPress(event->position(), pressure, event->button(), event->modifiers(),
                 m_tabletEraser && tabletActive());
    setCursorState(event->position(), true);
    event->accept();
}

void CanvasItem::mouseMoveEvent(QMouseEvent *event)
{
    const double pressure = currentPressure();
    if (!qFuzzyCompare(m_lastPressure, pressure)) {
        m_lastPressure = pressure;
        emit pressureChanged();
    }
    pointerMove(event->position(), pressure, event->modifiers());
    setCursorState(event->position(), true);
    event->accept();
}

void CanvasItem::mouseReleaseEvent(QMouseEvent *event)
{
    pointerRelease(event->position(), event->modifiers());
    event->accept();
}

void CanvasItem::mouseUngrabEvent()
{
    if (m_touchMode == TouchMode::None)
        pointerCancel();
}

void CanvasItem::wheelEvent(QWheelEvent *event)
{
    const QPoint pixels = event->pixelDelta();
    const QPoint angle = event->angleDelta();
    const bool ctrl = event->modifiers().testFlag(Qt::ControlModifier);
    const bool trackpad = event->phase() != Qt::NoScrollPhase
                          || (event->pointingDevice()
                              && event->pointingDevice()->type() == QInputDevice::DeviceType::TouchPad);
    if (!pixels.isNull() && trackpad && !ctrl) { // trackpad two-finger scroll = pan
        m_center += QPointF(pixels);
        updateTransform();
    } else if (event->modifiers().testFlag(Qt::AltModifier) && !angle.isNull()) {
        rotateAt(event->position(), (angle.y() ? angle.y() : angle.x()) / 120.0 * 5.0);
    } else if (angle.y() != 0) {
        zoomAt(event->position(), std::pow(1.0015, double(angle.y())));
    }
    event->accept();
}

void CanvasItem::hoverMoveEvent(QHoverEvent *event)
{
    setCursorState(event->position(), true);
}

void CanvasItem::hoverLeaveEvent(QHoverEvent *)
{
    setCursorState(m_cursorPos, false);
}

void CanvasItem::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space) {
        if (!event->isAutoRepeat()) {
            m_spaceDown = true;
            refreshCursorShape();
        }
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape && m_action != Action::None) {
        pointerCancel();
        event->accept();
        return;
    }
    QQuickItem::keyPressEvent(event);
}

void CanvasItem::keyReleaseEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space) {
        if (!event->isAutoRepeat()) {
            m_spaceDown = false;
            refreshCursorShape();
        }
        event->accept();
        return;
    }
    QQuickItem::keyReleaseEvent(event);
}

// --- touch -----------------------------------------------------------------------------

void CanvasItem::touchUngrabEvent()
{
    if (m_touchMode == TouchMode::Draw)
        pointerCancel();
    m_touchMode = TouchMode::None;
}

void CanvasItem::touchEvent(QTouchEvent *event)
{
    event->accept();
    if (!m_session)
        return;
    if (event->type() == QEvent::TouchCancel) {
        touchUngrabEvent();
        return;
    }

    QList<QEventPoint> points = event->points();
    std::sort(points.begin(), points.end(), [](const QEventPoint &a, const QEventPoint &b) { return a.id() < b.id(); });
    QVector<QPointF> pts;
    for (const QEventPoint &p : points) {
        if (p.state() != QEventPoint::Released)
            pts.push_back(p.position());
    }
    const int n = int(pts.size());
    setCursorState(m_cursorPos, false);

    if (event->type() == QEvent::TouchBegin) {
        m_touchClock.restart();
        m_touchMaxFingers = 0;
        m_touchFingers = 0;
        m_touchTravel = 0.0;
        m_touchRotationPending = 0.0;
        m_touchRotating = false;
        m_touchMode = TouchMode::None;
        // palm rejection: ignore hands that land while the pen or mouse is busy
        if (m_tabletDown || m_action != Action::None)
            m_touchMode = TouchMode::Finished;
    }
    if (m_touchMode == TouchMode::Finished) {
        if (n == 0)
            m_touchMode = TouchMode::None;
        return;
    }
    m_touchMaxFingers = std::max(m_touchMaxFingers, n);

    if (n == 0) { // every finger has lifted
        if (m_touchMode == TouchMode::Draw) {
            pointerRelease(m_lastItem, Qt::NoModifier);
        } else if (m_touchMode == TouchMode::Gesture) {
            if (m_touchClock.elapsed() < 350 && m_touchTravel < 18.0) {
                if (m_touchMaxFingers == 2)
                    m_session->undo();
                else if (m_touchMaxFingers == 3)
                    m_session->redo();
            } else {
                const qreal snapped = std::round(m_rotation / 90.0) * 90.0;
                if (std::abs(m_rotation - snapped) < 4.0 && m_rotation != snapped)
                    rotateBy(snapped - m_rotation);
            }
        }
        m_touchMode = TouchMode::None;
        return;
    }

    if (n == 1) {
        const QPointF p = pts[0];
        switch (m_touchMode) {
        case TouchMode::None:
            m_touchStart = p;
            if (m_session->fingerDraws() && m_session->tool() != Session::Hand && !m_session->placing()) {
                m_touchMode = TouchMode::Draw;
                pointerPress(p, 1.0, Qt::LeftButton, Qt::NoModifier, false);
            } else {
                m_touchMode = TouchMode::OneFingerPan;
                m_lastItem = p;
            }
            break;
        case TouchMode::Draw:
            pointerMove(p, 1.0, Qt::NoModifier);
            break;
        case TouchMode::OneFingerPan:
            m_center += p - m_lastItem;
            m_lastItem = p;
            updateTransform();
            break;
        case TouchMode::Gesture:
            m_touchFingers = 1; // wait for the last finger to lift
            break;
        case TouchMode::Finished:
            break;
        }
        return;
    }

    // two or more fingers: pan + pinch zoom + twist rotate
    if (m_touchMode == TouchMode::Draw) {
        const bool young = m_touchClock.elapsed() < 250 || distance(m_touchStart, m_lastItem) < 24.0;
        if (young)
            pointerCancel(); // it was the first finger of a gesture, not a stroke
        else
            pointerRelease(m_lastItem, Qt::NoModifier);
    }
    QPointF centroid;
    for (const QPointF &p : pts)
        centroid += p;
    centroid /= n;
    const qreal dist = distance(pts[0], pts[1]);
    const qreal angle = std::atan2(pts[1].y() - pts[0].y(), pts[1].x() - pts[0].x()) * 180.0 / kPi;

    if (m_touchMode != TouchMode::Gesture || m_touchFingers != n) {
        m_touchMode = TouchMode::Gesture;
        m_touchFingers = n;
        m_touchCentroid = centroid;
        m_touchDistance = dist;
        m_touchAngle = angle;
        return;
    }

    const QPointF pan = centroid - m_touchCentroid;
    m_touchTravel += std::hypot(pan.x(), pan.y()) + std::abs(dist - m_touchDistance);
    m_center += pan;
    updateTransform();
    if (m_touchDistance > 8.0 && dist > 8.0)
        zoomAt(centroid, dist / m_touchDistance);
    qreal turn = angle - m_touchAngle;
    while (turn > 180.0)
        turn -= 360.0;
    while (turn < -180.0)
        turn += 360.0;
    if (!m_touchRotating) { // small dead zone so a plain pinch does not tilt the canvas
        m_touchRotationPending += turn;
        turn = 0.0;
        if (std::abs(m_touchRotationPending) > 9.0)
            m_touchRotating = true;
    }
    if (turn != 0.0)
        rotateAt(centroid, turn);
    m_touchCentroid = centroid;
    m_touchDistance = dist;
    m_touchAngle = angle;
}
