// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "Types.h"
#include "DocumentBudget.h"
#include "ScratchBlobRef.h"
#include "SelectionModel.h"

#include <QObject>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QVector>

#include <memory>
#include <vector>

class QIODevice;

namespace draw1 {

class Document;

struct PixelUndoPayload {
    int layerId = 0;
    QRect rect;
    QImage before;
    QImage after;
    bool onMask = false;
};

struct UndoSpillCandidate {
    quint64 commandId = 0;
    quint64 residentBytes = 0;
    PixelUndoPayload payload;
};

QByteArray encodePixelUndoPayload(const PixelUndoPayload &payload);
bool decodePixelUndoPayload(const QByteArray &bytes, PixelUndoPayload *payload, QString *error = nullptr);

// One reversible change. Commands are owned by the Document's undo stack.
class UndoCommand
{
public:
    virtual ~UndoCommand() = default;
    virtual void undo(Document &doc) = 0;
    virtual void redo(Document &doc) = 0;
    virtual qint64 bytes() const { return 256; }
    virtual bool affectsSavedDocument() const { return true; }
    quint64 commandId() const noexcept { return m_commandId; }
    void setCommandId(quint64 id) noexcept { m_commandId = id; }
    virtual bool spillPayload(PixelUndoPayload *) const { return false; }
    virtual bool setSpilled(const ScratchBlobRef &) { return false; }
    virtual const ScratchBlobRef *spilledRef() const { return nullptr; }
    virtual bool restorePayload(const PixelUndoPayload &) { return false; }

private:
    quint64 m_commandId = 0;
};

// One touch of the brush tip on the paper.
struct Dab {
    double x = 0, y = 0;
    double radius = 4;         // half the long side of the tip
    double hardness = 1;       // 0 = soft edge, 1 = hard edge
    double alpha = 1;          // how fast this dab lays colour down (0..1)
    double ceiling = 1;        // the most colour this dab can leave, however often it overlaps (0..1)
    double roundness = 1;      // short side / long side of the tip, 0.05..1
    double angle = 0;          // direction of the long side, radians
    double grain = 0;          // paper tooth: 0 = smooth, 1 = only the peaks of the paper take colour
    double grainScale = 1;     // size of the paper tooth
    const float *bristles = nullptr; // strength of each bristle across the tip (0..1), or none
    int bristleCount = 0;
    double bristleDepth = 0;   // how strongly the bristles show
    double dirX = 1, dirY = 0; // direction of travel (unit length); bristle streaks run along it
    int tip = 0;               // TipId (Surfaces.h): 0 = round, otherwise a picture tip
    int texture = 0;           // TextureId (Surfaces.h) that `grain` applies: 0 = paper
    int variant = 0;           // which version of a picture tip (0 .. kTipVariants - 1)
    bool flip = false;         // the picture tip mirrored
};

// The parts of the picture that need redrawing, kept as a few separate rectangles. A
// mirrored or radial stroke touches several far-apart places at once; one rectangle
// around all of them would be most of the picture.
class DirtyRects
{
public:
    void add(const QRect &r);
    void add(const DirtyRects &other);
    bool isEmpty() const { return m_rects.isEmpty(); }
    const QVector<QRect> &rects() const { return m_rects; }
    QRect bounds() const;
    void clear() { m_rects.clear(); }

private:
    QVector<QRect> m_rects;
};

// The picture: a stack of raster layers, a background colour, a composited
// preview image, the in-progress stroke, and the undo history.
class Document : public QObject
{
    Q_OBJECT
public:
    explicit Document(QObject *parent = nullptr);
    Document(const QSize &size, const QColor &background, QObject *parent = nullptr);
    ~Document() override;

    static constexpr int kMaxDimension = 8192;
    static constexpr int kMaxLayers = 64;

    void reset(const QSize &size, const QColor &background, bool withFirstLayer = true);

    QSize size() const { return m_size; }
    QRect rect() const { return QRect(QPoint(0, 0), m_size); }
    // The picture as shown. Brings any waiting redraws up to date first.
    const QImage &composite() const { settle(); return m_composite; }
    // The composited image exactly as it is now, without catching up (for the render thread).
    const QImage &compositeAsIs() const { return m_composite; }

    // With deferred compositing on (the canvas switches it on), edits only note what needs
    // redrawing and ask for it with settleRequested(); the redrawing, and the latest image
    // drag or layer move, happen once per screen frame in settle(). Without it (tests,
    // tools) everything is redrawn at once, as before.
    void setDeferredCompositing(bool on);
    void settle() const;
    int compositeCount() const { return m_compositeCount; } // redraws so far (for the tests)

    // --- layers (index 0 = bottom) -------------------------------------
    int layerCount() const { return int(m_layers.size()); }
    const Layer &layer(int index) const { settle(); return m_layers[size_t(index)]; }
    int activeIndex() const { return m_active; }
    void setActiveIndex(int index);
    int indexOfId(int id) const;

    bool addLayer();                 // above the active layer
    bool removeLayer(int index);
    bool duplicateLayer(int index);
    bool mergeDown(int index);       // merges index into index-1
    bool moveLayer(int from, int to);
    void clearLayer(int index);

    void setLayerVisible(int index, bool visible);
    void setAllLayersVisible(bool visible);
    void setLayerOpacity(int index, double opacity);
    void setLayerBlend(int index, BlendMode mode);
    void setLayerLockAlpha(int index, bool lock);
    void setLayerName(int index, const QString &name);

    // --- clipping and layer masks ------------------------------------------
    bool setLayerClipped(int index, bool clipped);   // one undo step each
    bool addLayerMask(int index);                    // starts fully shown
    bool removeLayerMask(int index, bool apply);     // apply = bake it into the pixels first
    bool invertLayerMask(int index);
    // While on, brush strokes on the active layer go to its mask: painting hides, erasing shows.
    void setEditingMask(bool on);
    bool editingMask() const { return m_editMask; }
    int clipBase(int index) const;                   // the layer a clipped layer is clipped to, or -1
    // The layer as it is seen: its pixels with the stroke in progress, its mask and its clipping.
    QImage layerRegion(int index, const QRect &area) const;

    QColor background() const { return m_background; }
    void setBackground(const QColor &c);
    bool backgroundVisible() const { return m_backgroundVisible; }
    void setBackgroundVisible(bool v);

    // --- brush stroke ----------------------------------------------------
    // Paint/Erase strokes accumulate into a 16-bit coverage mask which is
    // merged into the layer at the end (this is what gives a per-stroke
    // opacity ceiling). Smudge strokes edit the layer directly.
    bool beginStroke(StrokeKind kind, const QColor &color, double opacity);
    bool beginCloneStroke(const QPointF &sourceAnchor, const QPointF &destinationAnchor,
                          const CloneSettings &settings, double opacity);
    QRect stampDab(const Dab &dab);
    QRect stampCloneDab(const Dab &dab);
    QRect stampDab(double cx, double cy, double radius, double hardness, double alpha, double grain);
    QRect smudgeDab(int slot, double cx, double cy, double radius, double hardness, double strength,
                    double length);
    QRect resetStroke();             // wipes the in-progress stroke (shape previews)
    void endStroke(bool commit);
    bool strokeActive() const { return m_strokeActive; }

    // --- other pixel edits -----------------------------------------------
    QRect floodFill(const QPoint &seed, const QColor &color, int tolerance, bool sampleAllLayers);
    bool applyGreyscaleResult(int layerId, qint64 expectedImageKey, const QImage &result);
    bool applyPatternResult(int layerId, qint64 expectedImageKey, const QImage &result);
    bool beginMove();
    void moveBy(const QPoint &offset);
    void endMove(bool commit);
    QColor pickColor(const QPoint &p, bool *ok = nullptr) const;
    bool pasteImageAsLayer(const QImage &image, const QString &name);

    // --- placing an image / transforming a layer ---------------------------
    // While placing, the image "floats": it can be moved, resized, rotated
    // and flipped as often as needed and is only resampled from the original
    // each time, so nothing is lost until it is finally put down.
    bool beginPlacement(const QImage &image, const QString &layerName); // on a new layer
    bool beginLayerTransform();                                         // lifts the active layer's contents
    bool beginMeshTransform(int pointsPerSide = 4);
    bool setMeshPoint(int index, const QPointF &position);
    bool meshTransforming() const { return m_meshTransforming; }
    QVector<QPointF> meshPoints() const { return m_meshPoints; }
    void setPlacement(const QPointF &center, double scale, double rotationDegrees, bool flipH, bool flipV);
    void endPlacement(bool commit);
    bool placing() const { return m_placing; }
    QSize placementSourceSize() const { return m_placeSource.size(); }
    QPointF placementCenter() const { return m_placeCenter; }
    double placementScale() const { return m_placeScale; }
    double placementRotation() const { return m_placeRotation; }
    bool placementFlipH() const { return m_placeFlipH; }
    bool placementFlipV() const { return m_placeFlipV; }
    bool busy() const { return m_strokeActive || m_moving || m_placing || m_snapshotTransition || m_historyLoadPending; }
    // Places `image` with its centre at `centre` (canvas pixels), scaled and rotated, on a new
    // layer above the active one. One undo step.
    bool addImageLayer(const QImage &image, const QPointF &centre, double scale, double rotationDegrees,
                       double opacity, const QString &name);

    // --- undo ------------------------------------------------------------
    bool canUndo() const { return m_undoPos > 0; }
    bool canRedo() const { return m_undoPos < int(m_undo.size()); }
    void undo();
    void redo();
    void clearUndo();
    quint64 residentUndoBytes() const;
    bool nextUndoSpillCandidate(UndoSpillCandidate *candidate) const;
    bool commitUndoSpill(quint64 commandId, const ScratchBlobRef &ref);
    bool undoPayloadForHistory(bool redo, quint64 *commandId, ScratchBlobRef *ref) const;
    bool restoreUndoPayload(quint64 commandId, const PixelUndoPayload &payload);
    void setHistoryLoadPending(bool pending);

    // --- files -----------------------------------------------------------
    QImage flattened(bool withBackground) const;
    bool save(QIODevice *device) const;
    bool load(QIODevice *device, QString *error = nullptr);
    bool loadFlatImage(const QImage &image);
    bool snapshot(DocumentSnapshot *out, QString *error = nullptr) const;
    bool replaceWithSnapshot(const DocumentSnapshot &snapshot, QString *error = nullptr,
                             quint64 maxUndoBytes = 512ULL * 1024 * 1024);
    MemoryFootprint memoryFootprint() const;
    SelectionModel &selectionModel() noexcept { return m_selection; }
    const SelectionModel &selectionModel() const noexcept { return m_selection; }
    SelectionResult finishSelection();
    SelectionResult selectAllSelection();
    SelectionResult invertSelection();
    SelectionResult clearSelection();
    SelectionResult deselectSelection();
    bool restoreSelectionState(const QImage &mask, bool active);
    bool applySelectionMask(const QImage &mask);

    bool modified() const { return m_modified; }
    void setModified(bool m);

    void recomposite(const QRect &area);
    QImage maskRegion(int index, const QRect &area) const; // layer mask with the stroke in progress

signals:
    void dirty(const QRect &area);
    void layersChanged();
    void activeChanged();
    void sizeChanged();
    void undoChanged();
    void undoPayloadLoadRequested(quint64 commandId, const draw1::ScratchBlobRef &ref, bool redo);
    void modifiedChanged();
    void backgroundChanged();
    void editMaskChanged();
    void placementChanged();
    void selectionChanged();
    void settleRequested();

private:
    friend class PixelsCommand;
    friend class LayerListCommand;
    friend class DocumentStateCommand;

    void push(std::unique_ptr<UndoCommand> cmd);
    SelectionResult commitSelection(SelectionResult result);
    void applyMask(QImage &img, const QPoint &origin, const QRect &area, bool lockAlpha) const;
    void applyCloneMask(QImage &img, const QPoint &origin, const QRect &area, bool lockAlpha) const;
    void applyStrokeToLayerMask(QImage &mask, const QPoint &origin, const QRect &area) const;
    void drawLayers(QPainter &p, const QRect &area) const;
    void pushLayerList(std::vector<Layer> before, int activeBefore);
    Layer makeLayer(const QString &name);
    void touch(int index);
    void structureChanged();
    void requestSettle();
    void doSettle();
    void compositeNow(const QRect &area);
    void applyMove();
    QImage placementLevel(double scale, double *levelScale) const;

    QSize m_size;
    QColor m_background = Qt::white;
    bool m_backgroundVisible = true;
    std::vector<Layer> m_layers;
    int m_active = -1;
    int m_layerCounter = 0;
    QImage m_composite;

    // stroke state
    bool m_strokeActive = false;
    StrokeKind m_strokeKind = StrokeKind::Paint;
    QColor m_strokeColor;
    double m_strokeOpacity = 1.0;
    std::vector<quint16> m_mask;
    QRect m_strokeBounds;
    QImage m_before;          // layer pixels before the current edit
    QImage m_cloneSource;     // immutable source for this clone stroke
    QPointF m_cloneSourceAnchor;
    QPointF m_cloneDestinationAnchor;
    CloneSettings m_cloneSettings;
    struct Carry { bool valid = false; double r = 0, g = 0, b = 0, a = 0; };
    static constexpr int kCarrySlots = 64; // one per symmetry copy
    Carry m_carry[kCarrySlots];

    bool m_moving = false;
    QPoint m_moveOffset;
    QRect m_moveContent;      // where the moving layer has paint, before the move
    QRect m_moveLast;         // where it was drawn last time
    bool m_moveStarted = false;
    bool m_movePending = false;

    bool m_defer = false;
    DirtyRects m_pending;
    bool m_settleAsked = false;
    bool m_settling = false;
    int m_compositeCount = 0;
    bool m_editMask = false;
    bool m_strokeOnMask = false;
    QImage m_beforeMask;

    // placement state
    void renderPlacement();
    bool m_placing = false;
    bool m_meshTransforming = false;
    int m_meshPointsPerSide = 4;
    QVector<QPointF> m_meshPoints;
    QImage m_placeSource;
    std::vector<QImage> m_placeLevels; // the source at 1/2, 1/4, ... for quick, clean shrinking
    bool m_placePending = false;
    std::vector<Layer> m_placeBeforeLayers;
    int m_placeBeforeActive = -1;
    QRect m_placeLastRect;
    QPointF m_placeCenter;
    double m_placeScale = 1.0;
    double m_placeRotation = 0.0;
    bool m_placeFlipH = false;
    bool m_placeFlipV = false;

    std::vector<std::unique_ptr<UndoCommand>> m_undo;
    int m_undoPos = 0;
    bool m_modified = false;
    SelectionModel m_selection;
    bool m_snapshotTransition = false;
    bool m_historyLoadPending = false;
    quint64 m_nextUndoCommandId = 1;
};

} // namespace draw1
