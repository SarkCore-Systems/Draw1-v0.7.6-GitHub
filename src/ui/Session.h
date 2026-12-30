// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "core/BrushEngine.h"
#include "core/BrushPreset.h"
#include "core/Document.h"
#include "core/StrokeShaper.h"
#include "app/InAppTaskCoordinator.h"
#include "app/InAppResourceCoordinator.h"
#include "app/ScratchDiskManager.h"

#include <QColor>
#include <QPointF>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "LayerModel.h"

// Everything the interface talks to: the open picture, the current tool,
// brush and colour, and the file commands.
class Session : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int tool READ tool WRITE setTool NOTIFY toolChanged)

    // the whole brush library: { id, name, set, kind ("paint" | "erase" | "smudge"), user }
    Q_PROPERTY(QVariantList brushes READ brushes NOTIFY libraryChanged)
    Q_PROPERTY(QStringList brushSets READ brushSets NOTIFY libraryChanged)
    // the Brushes panel: library indices of 10 brushes, then 2 erasers
    Q_PROPERTY(QVariantList kit READ kit NOTIFY kitChanged)
    Q_PROPERTY(QString brushSet READ brushSet NOTIFY brushChanged)
    Q_PROPERTY(bool brushIsUser READ brushIsUser NOTIFY brushChanged)
    Q_PROPERTY(QStringList tipNames READ tipNames CONSTANT)
    Q_PROPERTY(QStringList textureNames READ textureNames CONSTANT)
    Q_PROPERTY(int brushIndex READ brushIndex WRITE setBrushIndex NOTIFY brushChanged)
    Q_PROPERTY(QString brushName READ brushName NOTIFY brushChanged)
    Q_PROPERTY(bool brushIsSmudge READ brushIsSmudge NOTIFY brushChanged)
    Q_PROPERTY(bool brushIsEraser READ brushIsEraser NOTIFY brushChanged)
    Q_PROPERTY(qreal brushSize READ brushSize WRITE setBrushSize NOTIFY brushChanged)
    Q_PROPERTY(qreal brushMinSize READ brushMinSize NOTIFY brushChanged)
    Q_PROPERTY(qreal brushMaxSize READ brushMaxSize NOTIFY brushChanged)
    Q_PROPERTY(qreal brushOpacity READ brushOpacity WRITE setBrushOpacity NOTIFY brushChanged)
    Q_PROPERTY(qreal brushFlow READ brushFlow WRITE setBrushFlow NOTIFY brushChanged)
    Q_PROPERTY(qreal brushHardness READ brushHardness WRITE setBrushHardness NOTIFY brushChanged)
    // every adjustable number of the current brush, by name (see draw1::brushParams())
    Q_PROPERTY(QVariantMap brushSettings READ brushSettings NOTIFY brushChanged)
    Q_PROPERTY(bool brushModified READ brushModified NOTIFY brushChanged)
    Q_PROPERTY(int brushRevision READ brushRevision NOTIFY brushChanged)

    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qreal hue READ hue NOTIFY colorChanged)
    Q_PROPERTY(qreal saturation READ saturation NOTIFY colorChanged)
    Q_PROPERTY(qreal value READ value NOTIFY colorChanged)
    Q_PROPERTY(QString colorHex READ colorHex NOTIFY colorChanged)
    Q_PROPERTY(QVariantList recentColors READ recentColors NOTIFY recentColorsChanged)

    Q_PROPERTY(bool symmetryX READ symmetryX WRITE setSymmetryX NOTIFY optionsChanged)
    Q_PROPERTY(bool symmetryY READ symmetryY WRITE setSymmetryY NOTIFY optionsChanged)
    Q_PROPERTY(int radial READ radial WRITE setRadial NOTIFY optionsChanged)            // 0 = off, else 2..16 copies
    Q_PROPERTY(bool radialMirror READ radialMirror WRITE setRadialMirror NOTIFY optionsChanged)
    // where radial symmetry turns (picture pixels; the middle unless moved), and whether the pin is held fast
    Q_PROPERTY(QPointF radialCenter READ radialCenter WRITE setRadialCenter NOTIFY optionsChanged)
    Q_PROPERTY(bool radialLocked READ radialLocked WRITE setRadialLocked NOTIFY optionsChanged)
    Q_PROPERTY(int predictive READ predictive WRITE setPredictive NOTIFY optionsChanged) // 0 = off, 1..3
    Q_PROPERTY(int guideMode READ guideMode WRITE setGuideMode NOTIFY guidesChanged)     // 0 = off, 1..3-point
    Q_PROPERTY(bool guideSnap READ guideSnap WRITE setGuideSnap NOTIFY guidesChanged)
    Q_PROPERTY(bool guideLocked READ guideLocked WRITE setGuideLocked NOTIFY guidesChanged)
    Q_PROPERTY(QVariantList guidePoints READ guidePoints NOTIFY guidesChanged)          // vanishing points, picture coordinates
    Q_PROPERTY(int steadyLevel READ steadyLevel WRITE setSteadyLevel NOTIFY optionsChanged)
    Q_PROPERTY(int fillTolerance READ fillTolerance WRITE setFillTolerance NOTIFY optionsChanged)
    Q_PROPERTY(bool fillSampleAll READ fillSampleAll WRITE setFillSampleAll NOTIFY optionsChanged)
    Q_PROPERTY(bool fingerDraws READ fingerDraws WRITE setFingerDraws NOTIFY optionsChanged)
    Q_PROPERTY(bool cloneHasSource READ cloneHasSource NOTIFY optionsChanged)
    Q_PROPERTY(QPointF cloneSource READ cloneSource WRITE setCloneSource NOTIFY optionsChanged)
    Q_PROPERTY(bool cloneSampleAll READ cloneSampleAll WRITE setCloneSampleAll NOTIFY optionsChanged)
    Q_PROPERTY(bool cloneAligned READ cloneAligned WRITE setCloneAligned NOTIFY optionsChanged)
    Q_PROPERTY(qreal cloneScale READ cloneScale WRITE setCloneScale NOTIFY optionsChanged)
    Q_PROPERTY(qreal cloneRotation READ cloneRotation WRITE setCloneRotation NOTIFY optionsChanged)
    Q_PROPERTY(bool cloneClampEdges READ cloneClampEdges WRITE setCloneClampEdges NOTIFY optionsChanged)
    Q_PROPERTY(bool cloneShowSourceMarker READ cloneShowSourceMarker WRITE setCloneShowSourceMarker NOTIFY optionsChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY undoChanged)
    Q_PROPERTY(bool historyBusy READ historyBusy NOTIFY undoChanged)
    Q_PROPERTY(QStringList scratchRoots READ scratchRoots NOTIFY scratchStatusChanged)
    Q_PROPERTY(QString scratchStatus READ scratchStatus NOTIFY scratchStatusChanged)
    Q_PROPERTY(quint64 scratchBytes READ scratchBytes NOTIFY scratchStatusChanged)
    Q_PROPERTY(quint64 documentMemoryBytes READ documentMemoryBytes NOTIFY documentMemoryChanged)
    Q_PROPERTY(bool selectionActive READ selectionActive NOTIFY selectionChanged)

    Q_PROPERTY(LayerModel *layers READ layers CONSTANT)
    Q_PROPERTY(int layerCount READ layerCount NOTIFY layersChanged)
    Q_PROPERTY(bool allLayersVisible READ allLayersVisible NOTIFY layersChanged)
    Q_PROPERTY(int activeLayer READ activeLayer NOTIFY layersChanged)
    Q_PROPERTY(QString activeLayerName READ activeLayerName NOTIFY layersChanged)
    Q_PROPERTY(qreal activeLayerOpacity READ activeLayerOpacity NOTIFY layersChanged)
    Q_PROPERTY(int activeLayerBlend READ activeLayerBlend NOTIFY layersChanged)
    Q_PROPERTY(bool activeLayerLock READ activeLayerLock NOTIFY layersChanged)
    Q_PROPERTY(bool activeLayerClipped READ activeLayerClipped NOTIFY layersChanged)
    Q_PROPERTY(bool activeLayerHasMask READ activeLayerHasMask NOTIFY layersChanged)
    Q_PROPERTY(bool editingMask READ editingMask WRITE setEditingMask NOTIFY layersChanged)
    Q_PROPERTY(QStringList blendModes READ blendModes CONSTANT)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY backgroundChanged)
    Q_PROPERTY(bool backgroundVisible READ backgroundVisible WRITE setBackgroundVisible NOTIFY backgroundChanged)

    Q_PROPERTY(bool placing READ placing NOTIFY placementChanged)
    Q_PROPERTY(bool meshTransforming READ meshTransforming NOTIFY placementChanged)
    Q_PROPERTY(QVariantList meshPoints READ meshPoints NOTIFY placementChanged)
    Q_PROPERTY(QPointF placementCenter READ placementCenter NOTIFY placementChanged)
    Q_PROPERTY(qreal placementScale READ placementScale NOTIFY placementChanged)
    Q_PROPERTY(qreal placementRotation READ placementRotation NOTIFY placementChanged)
    Q_PROPERTY(qreal placementWidth READ placementWidth NOTIFY placementChanged)
    Q_PROPERTY(qreal placementHeight READ placementHeight NOTIFY placementChanged)

    Q_PROPERTY(int canvasWidth READ canvasWidth NOTIFY canvasSizeChanged)
    Q_PROPERTY(int canvasHeight READ canvasHeight NOTIFY canvasSizeChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(bool hasFile READ hasFile NOTIFY titleChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY titleChanged)
    Q_PROPERTY(bool openRasterLoading READ openRasterLoading NOTIFY openRasterStatusChanged)
    Q_PROPERTY(int openRasterProgress READ openRasterProgress NOTIFY openRasterStatusChanged)
    Q_PROPERTY(QString openRasterStatus READ openRasterStatus NOTIFY openRasterStatusChanged)
    Q_PROPERTY(bool exportRasterBusy READ exportRasterBusy NOTIFY exportRasterStatusChanged)
    Q_PROPERTY(QString exportRasterStatus READ exportRasterStatus NOTIFY exportRasterStatusChanged)
    Q_PROPERTY(bool greyscaleBusy READ greyscaleBusy NOTIFY greyscaleStatusChanged)
    Q_PROPERTY(QString greyscaleStatus READ greyscaleStatus NOTIFY greyscaleStatusChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool demo READ demo CONSTANT)
    Q_PROPERTY(QString galleryFolder READ galleryFolder CONSTANT)

public:
    // Append new tools only so saved numeric tool values and earlier QML enum values stay stable.
    enum Tool { Brush = 0, Fill, Picker, Line, Rect, Ellipse, Move, Hand, SelectRectangle, SelectLasso, Triangle };
    Q_ENUM(Tool)

    explicit Session(QObject *parent = nullptr);
    ~Session() override;

    draw1::Document *document() { return &m_doc; }
    const draw1::BrushPreset &currentBrush() const { return m_brushes[m_brushIndex]; }
    const draw1::BrushPreset &brushAt(int index) const { return m_brushes[index]; }
    int brushCount() const { return int(m_brushes.size()); }
    int eraserIndex() const;
    draw1::StrokeOptions strokeOptions(double zoom) const;

    int tool() const { return m_tool; }
    void setTool(int tool);
    Q_INVOKABLE void returnToBrush();

    QVariantList brushes() const;
    QStringList brushSets() const;
    QVariantList kit() const;
    QString brushSet() const { return currentBrush().set; }
    bool brushIsUser() const { return currentBrush().user; }
    QStringList tipNames() const;
    QStringList textureNames() const;
    int kitIndex(int slot) const;   // library index of a panel slot
    int brushIndex() const { return m_brushIndex; }
    void setBrushIndex(int index);
    QString brushName() const { return currentBrush().name; }
    bool brushIsSmudge() const { return currentBrush().kind == draw1::StrokeKind::Smudge; }
    bool brushIsEraser() const { return currentBrush().kind == draw1::StrokeKind::Erase; }
    qreal brushSize() const { return currentBrush().size; }
    void setBrushSize(qreal v);
    qreal brushMinSize() const { return currentBrush().minSize; }
    qreal brushMaxSize() const { return currentBrush().maxSize; }
    qreal brushOpacity() const { return currentBrush().opacity; }
    void setBrushOpacity(qreal v);
    qreal brushFlow() const { return currentBrush().flow; }
    void setBrushFlow(qreal v);
    qreal brushHardness() const { return currentBrush().hardness; }
    void setBrushHardness(qreal v);
    QVariantMap brushSettings() const;
    bool brushModified() const;
    int brushRevision() const { return m_brushRevision; }
    const draw1::BrushPreset &defaultBrushAt(int index) const { return m_defaults[index]; }
    // Start-up only: brush sizes are in picture pixels, so a larger first picture gets larger brushes.
    void scaleDefaultBrushes(double factor);

    QColor color() const;
    void setColor(const QColor &c);
    qreal hue() const { return m_h; }
    qreal saturation() const { return m_s; }
    qreal value() const { return m_v; }
    QString colorHex() const { return color().name(QColor::HexRgb).toUpper(); }
    QVariantList recentColors() const;

    bool symmetryX() const { return m_symX; }
    void setSymmetryX(bool v);
    bool symmetryY() const { return m_symY; }
    void setSymmetryY(bool v);
    int radial() const { return m_radial; }
    void setRadial(int n);
    bool radialMirror() const { return m_radialMirror; }
    void setRadialMirror(bool v);
    QPointF radialCenter() const;
    void setRadialCenter(const QPointF &p);      // ignored while locked
    bool radialLocked() const { return m_radialLocked; }
    void setRadialLocked(bool v);
    Q_INVOKABLE void resetRadialCenter();        // back to the middle of the picture (unless locked)
    int predictive() const { return m_predictive; }
    void setPredictive(int level);
    int guideMode() const { return m_guides.mode; }
    void setGuideMode(int mode);
    bool guideSnap() const { return m_guideSnap; }
    bool guideLocked() const { return m_guideLocked; }
    void setGuideLocked(bool locked);
    void setGuideSnap(bool v);
    QVariantList guidePoints() const;
    const draw1::PerspectiveGuides &guides() const { return m_guides; }
    int steadyLevel() const { return m_steady; }
    void setSteadyLevel(int v);
    int fillTolerance() const { return m_fillTolerance; }
    void setFillTolerance(int v);
    bool fillSampleAll() const { return m_fillSampleAll; }
    void setFillSampleAll(bool v);
    bool fingerDraws() const { return m_fingerDraws; }
    void setFingerDraws(bool v);
    bool cloneHasSource() const { return m_cloneHasSource; }
    QPointF cloneSource() const { return m_cloneSource; }
    const draw1::CloneSettings &cloneSettings() const { return m_cloneSettings; }
    void setCloneSource(const QPointF &point);
    void advanceCloneSource(const QPointF &delta);
    bool cloneSampleAll() const { return m_cloneSettings.sampleAllLayers; }
    void setCloneSampleAll(bool on);
    bool cloneAligned() const { return m_cloneSettings.aligned; }
    void setCloneAligned(bool on);
    qreal cloneScale() const { return m_cloneSettings.scale; }
    void setCloneScale(qreal value);
    qreal cloneRotation() const { return m_cloneSettings.rotationDegrees; }
    void setCloneRotation(qreal value);
    bool cloneClampEdges() const { return m_cloneSettings.edgeMode == draw1::CloneEdgeMode::Clamp; }
    void setCloneClampEdges(bool on);
    bool cloneShowSourceMarker() const { return m_cloneSettings.showSourceMarker; }
    void setCloneShowSourceMarker(bool on);

    bool canUndo() const { return !m_historyLoadPending && m_doc.canUndo(); }
    bool canRedo() const { return !m_historyLoadPending && m_doc.canRedo(); }
    bool historyBusy() const { return m_historyLoadPending; }
    QStringList scratchRoots() const { return m_scratch.configuredRoots(); }
    QString scratchStatus() const { return m_scratchStatus; }
    quint64 scratchBytes() const { return m_scratch.scratchBytes(); }
    Q_INVOKABLE QStringList defaultScratchRoots() const { return draw1::ScratchDiskManager::defaultConfig().roots; }
    Q_INVOKABLE bool configureScratchRoots(const QStringList &roots);
    quint64 documentMemoryBytes() const;
    bool selectionActive() const { return m_doc.selectionModel().active(); }
    Q_INVOKABLE bool selectAll();
    Q_INVOKABLE bool invertSelection();
    Q_INVOKABLE bool clearSelection();
    Q_INVOKABLE bool deselectSelection();

    LayerModel *layers() const { return m_layerModel; }
    int layerCount() const { return m_doc.layerCount(); }
    bool allLayersVisible() const;
    int activeLayer() const { return m_doc.activeIndex(); }
    QString activeLayerName() const;
    qreal activeLayerOpacity() const;
    int activeLayerBlend() const;
    bool activeLayerLock() const;
    bool activeLayerClipped() const;
    bool activeLayerHasMask() const;
    bool editingMask() const { return m_doc.editingMask(); }
    void setEditingMask(bool on);
    QStringList blendModes() const;
    QColor backgroundColor() const { return m_doc.background(); }
    void setBackgroundColor(const QColor &c) { m_doc.setBackground(c); }
    bool backgroundVisible() const { return m_doc.backgroundVisible(); }
    void setBackgroundVisible(bool v) { m_doc.setBackgroundVisible(v); }

    bool placing() const { return m_doc.placing(); }
    bool meshTransforming() const { return m_doc.meshTransforming(); }
    QVariantList meshPoints() const;
    QPointF placementCenter() const { return m_doc.placementCenter(); }
    qreal placementScale() const { return m_doc.placementScale(); }
    qreal placementRotation() const { return m_doc.placementRotation(); }
    qreal placementWidth() const { return m_doc.placementSourceSize().width(); }
    qreal placementHeight() const { return m_doc.placementSourceSize().height(); }

    int canvasWidth() const { return m_doc.size().width(); }
    int canvasHeight() const { return m_doc.size().height(); }
    QString title() const;
    bool hasFile() const { return !m_file.isEmpty(); }
    bool modified() const { return m_doc.modified(); }
    bool openRasterLoading() const { return m_openRasterLoading; }
    int openRasterProgress() const { return m_openRasterProgress; }
    QString openRasterStatus() const { return m_openRasterStatus; }
    bool exportRasterBusy() const { return m_exportRasterBusy; }
    QString exportRasterStatus() const { return m_exportRasterStatus; }
    bool greyscaleBusy() const { return m_greyscaleBusy; }
    QString greyscaleStatus() const { return m_greyscaleStatus; }
    QString version() const;
    bool demo() const;
    QString galleryFolder() const;
    // everything the user had set up, written at exit and read at start (see AppSetup)
    void saveState(class Prefs *prefs) const;
    void restoreState(const class Prefs *prefs);

    // The picture Draw1 starts with on a screen of this many real pixels: at least as
    // large as the screen, so it is never stretched (and blurred) to fill the window.
    static QSize startCanvasFor(const QSize &screenPixels);
    void setAutosaveEnabled(bool on) { m_autosave = on; }
    Q_INVOKABLE void noteColorUsed(); // puts the current colour first in the recent colours

    Q_INVOKABLE QVariantMap buildInfo() const;
    Q_INVOKABLE void setHsv(qreal h, qreal s, qreal v);
    Q_INVOKABLE bool setColorHex(const QString &hex);
    Q_INVOKABLE void selectEraser();
    Q_INVOKABLE void swapBrush();
    Q_INVOKABLE void setBrushSetting(const QString &key, qreal value);
    Q_INVOKABLE void resetBrush();                       // the current brush back to how it came
    Q_INVOKABLE QString brushSettingsJson() const;       // what the user changed, for saving
    Q_INVOKABLE void loadBrushSettingsJson(const QString &json);
    Q_INVOKABLE int indexOfBrush(const QString &id) const;
    // Puts a brush from the library into a panel slot (0..9 brushes, 10..11 erasers).
    Q_INVOKABLE bool setKitSlot(int slot, int libraryIndex);
    Q_INVOKABLE void resetKit();
    QString kitText() const;                 // ids, comma separated
    void loadKitText(const QString &text);
    // Presets: the current brush as it is set now, kept under "My presets".
    Q_INVOKABLE int savePreset(const QString &name);
    Q_INVOKABLE bool deletePreset(int libraryIndex);
    QString presetsJson() const;
    void loadPresetsJson(const QString &json);

    Q_INVOKABLE void setGuidePoint(int index, qreal x, qreal y);
    Q_INVOKABLE void resetGuides();

    Q_INVOKABLE void setActiveLayerClipped(bool clipped);
    Q_INVOKABLE void addLayerMask();
    Q_INVOKABLE void deleteLayerMask(bool apply);
    Q_INVOKABLE void invertLayerMask();

    Q_INVOKABLE bool saveToGallery();                 // saves the picture into the gallery folder
    Q_INVOKABLE bool openFromGallery(const QUrl &url); // unsaved work is set aside first

    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    Q_INVOKABLE void addLayer();
    Q_INVOKABLE void deleteLayer();
    Q_INVOKABLE void duplicateLayer();
    Q_INVOKABLE void mergeLayerDown();
    Q_INVOKABLE void clearLayer();
    Q_INVOKABLE void moveLayerUp();
    Q_INVOKABLE void moveLayerDown();
    Q_INVOKABLE void selectLayerRow(int row);
    Q_INVOKABLE void setLayerRowVisible(int row, bool visible);
    Q_INVOKABLE void toggleAllLayerVisibility();
    Q_INVOKABLE void setActiveLayerOpacity(qreal opacity);
    Q_INVOKABLE void setActiveLayerBlend(int mode);
    Q_INVOKABLE void setActiveLayerLock(bool lock);
    Q_INVOKABLE void renameActiveLayer(const QString &name);

    Q_INVOKABLE void newDocument(int width, int height, const QColor &background);
    Q_INVOKABLE bool openFile(const QUrl &url);
    Q_INVOKABLE bool cancelOpenRaster();
    Q_INVOKABLE bool exportOpenRaster(const QUrl &url);
    Q_INVOKABLE bool cancelOpenRasterExport();
    Q_INVOKABLE QString gridPreviewToken() const;
    Q_INVOKABLE bool createAdjustableGrid(int width, int height, int lineWidth, double angle, double wave, double period, const QColor &color, bool selectedArea);
    Q_INVOKABLE bool createCheckerSelection(int width, int height, bool reverse, bool selectedArea);
    Q_INVOKABLE bool createGridPatch(int style, int width, int height, int lineWidth, int sides, int gap, const QColor &first, const QColor &second, const QColor &line, bool selectedArea);
    Q_INVOKABLE bool convertActiveLayerToGreyscale();
    Q_INVOKABLE bool cancelGreyscale();
    // For files handed over by the system (double-click, "Open with", drag onto the icon):
    // an unsaved picture that is open is first set aside in the Recovered folder.
    bool openFileFromOutside(const QUrl &url);
    Q_INVOKABLE QString recoveredFolder() const;
    Q_INVOKABLE bool saveFile(const QUrl &url);     // layered .draw1
    Q_INVOKABLE bool saveCurrent();                 // save to the known file
    Q_INVOKABLE bool exportImage(const QUrl &url);  // flat PNG or JPG
    Q_INVOKABLE bool importLayer(const QUrl &url);  // opens the image on a new layer, ready to be placed
    Q_INVOKABLE bool transformActiveLayer();        // move / resize / rotate what is on the active layer
    Q_INVOKABLE bool startMeshTransform(int pointsPerSide);
    Q_INVOKABLE bool moveMeshPoint(int index, qreal x, qreal y);
    Q_INVOKABLE void setPlacement(qreal centerX, qreal centerY, qreal scale, qreal rotationDegrees);
    Q_INVOKABLE void flipPlacement(bool horizontally);
    Q_INVOKABLE void fitPlacement();                // as large as fits inside the picture, centred
    Q_INVOKABLE void resetPlacement();              // original size, no rotation
    Q_INVOKABLE void commitPlacement();
    Q_INVOKABLE void cancelPlacement();
    Q_INVOKABLE bool pasteImage();                  // an image from the clipboard, on a new layer
    Q_INVOKABLE void saveAutosave();
    Q_INVOKABLE bool discardAutosave();
    Q_INVOKABLE bool restoreAutosave();

signals:
    void toolChanged();
    void brushChanged();
    void colorChanged();
    void recentColorsChanged();
    void optionsChanged();
    void undoChanged();
    void layersChanged();
    void backgroundChanged();
    void canvasSizeChanged();
    void titleChanged();
    void message(const QString &text);
    void documentReplaced();
    void placementChanged();
    void libraryChanged();
    void kitChanged();
    void guidesChanged();
    void documentMemoryChanged();
    void selectionChanged();
    void openRasterStatusChanged();
    void exportRasterStatusChanged();
    void greyscaleStatusChanged();
    void scratchStatusChanged();

private:
    static QString pathFor(const QUrl &url);
    QString autosavePath() const;
    void setFile(const QString &file);
    void advanceDocumentGeneration();
    bool openRasterFile(const QString &path);
    void setOpenRasterStatus(bool loading, int progress, const QString &status);
    void scheduleScratchSpill();
    void handleUndoPayloadLoad(quint64 commandId, const draw1::ScratchBlobRef &ref, bool redo);

    draw1::Document m_doc;
    draw1::InAppTaskCoordinator m_tasks;
    draw1::InAppResourceCoordinator m_resources;
    draw1::ScratchDiskManager m_scratch;
    quint64 m_documentGeneration = 0;
    quint64 m_documentRevision = 0;
    quint64 m_openRasterRequest = 0;
    draw1::TaskId m_openRasterTaskId = 0;
    bool m_openRasterLoading = false;
    bool m_openRasterCancelling = false;
    int m_openRasterProgress = 0;
    QString m_openRasterStatus;
    draw1::TaskId m_exportRasterTaskId = 0;
    bool m_exportRasterBusy = false;
    QString m_exportRasterStatus;
    draw1::TaskId m_greyscaleTaskId = 0;
    bool m_greyscaleBusy = false;
    bool m_greyscaleCancelling = false;
    bool m_patternActive = false;
    QString m_greyscaleStatus;
    LayerModel *m_layerModel = nullptr;
    QVector<draw1::BrushPreset> m_brushes;
    QVector<draw1::BrushPreset> m_defaults;
    QStringList m_kit;   // ids of the panel's 10 brushes + 2 erasers
    int m_presetCounter = 0;
    int m_radial = 0;
    bool m_radialMirror = false;
    QPointF m_radialFrac{ 0.5, 0.5 };  // the centre as a fraction of the picture, so it suits any size
    bool m_radialLocked = false;
    int m_predictive = 0;
    draw1::PerspectiveGuides m_guides;
    bool m_guideSnap = true;
    bool m_guideLocked = false;
    int m_brushRevision = 0;
    void brushEdited();
    int m_brushIndex = 0;
    int m_previousBrush = 2;
    int m_tool = Brush;
    qreal m_h = 0.0, m_s = 0.0, m_v = 0.08;
    QVector<QColor> m_recent;
    bool m_symX = false;
    bool m_symY = false;
    int m_steady = 0;
    int m_fillTolerance = 48;
    bool m_fillSampleAll = true;
    bool m_fingerDraws = true;
    draw1::CloneSettings m_cloneSettings;
    QPointF m_cloneSource;
    bool m_cloneHasSource = false;
    bool m_autosave = true;
    bool m_autosaveStale = false;
    draw1::TaskId m_scratchSpillTaskId = 0;
    draw1::TaskId m_historyLoadTaskId = 0;
    bool m_scratchReady = false;
    bool m_historyLoadPending = false;
    QString m_scratchStatus;
    QString m_file;
};
