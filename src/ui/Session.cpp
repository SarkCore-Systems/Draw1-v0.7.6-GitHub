// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "Session.h"

#include "LayerModel.h"
#include "Prefs.h"
#include "core/Surfaces.h"
#include "core/Greyscale.h"
#include "core/GridPatch.h"
#include "core/AdjustableGrid.h"
#include "core/CheckerStencil.h"
#include "io/OpenRasterAdapter.h"

#include <QBuffer>
#include <QDateTime>
#include <QClipboard>
#include <QGuiApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QRegularExpression>
#include <QPageSize>
#include <QPdfWriter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace draw1;

namespace {
constexpr quint64 kScratchSpillThreshold = quint64(128) * 1024 * 1024;

struct ScratchSpillResult {
    quint64 commandId = 0;
    ScratchBlobRef ref;
    QString error;
};

struct ScratchHistoryResult {
    quint64 commandId = 0;
    bool redo = false;
    PixelUndoPayload payload;
    QString error;
};
struct AdjustableGridWorkResult { QImage image; AdjustableGridStatus status = AdjustableGridStatus::Failed; };
struct CheckerWorkResult { QImage mask; CheckerStatus status = CheckerStatus::Failed; };
struct GridPatchWorkResult { QImage image; GridPatchStatus status = GridPatchStatus::Failed; };
struct GreyscaleWorkResult {
    QImage image;
    GreyscaleStatus status = GreyscaleStatus::Failed;
    bool changed = false;
};
}

#ifndef DRAW1_VERSION
#define DRAW1_VERSION "0.0.0"
#endif

Session::Session(QObject *parent) : QObject(parent), m_brushes(defaultBrushes()), m_defaults(m_brushes)
{
    QString scratchError;
    const ScratchDiskConfig scratchConfig = ScratchDiskManager::defaultConfig();
    m_scratchReady = m_scratch.configure(scratchConfig, &scratchError) && m_scratch.createSession(&scratchError);
    m_scratchStatus = m_scratchReady ? QStringLiteral("Ready") : scratchError;
    m_kit = defaultKit();
    resetGuides();
    m_layerModel = new LayerModel(&m_doc, this);
    connect(&m_doc, &Document::editMaskChanged, this, &Session::layersChanged);
    connect(&m_doc, &Document::undoChanged, this, &Session::undoChanged);
    connect(&m_doc, &Document::layersChanged, this, &Session::layersChanged);
    connect(&m_doc, &Document::activeChanged, this, &Session::layersChanged);
    connect(&m_doc, &Document::backgroundChanged, this, &Session::backgroundChanged);
    connect(&m_doc, &Document::sizeChanged, this, &Session::canvasSizeChanged);
    connect(&m_doc, &Document::modifiedChanged, this, &Session::titleChanged);
    connect(&m_doc, &Document::placementChanged, this, &Session::placementChanged);
    connect(&m_doc, &Document::dirty, this, [this] {
        m_autosaveStale = true;
        emit documentMemoryChanged();
    });
    connect(&m_doc, &Document::layersChanged, this, &Session::documentMemoryChanged);
    connect(&m_doc, &Document::undoChanged, this, &Session::documentMemoryChanged);
    connect(&m_doc, &Document::undoChanged, this, &Session::scheduleScratchSpill);
    connect(&m_doc, &Document::undoPayloadLoadRequested, this, &Session::handleUndoPayloadLoad);
    connect(&m_doc, &Document::sizeChanged, this, &Session::documentMemoryChanged);
    connect(&m_doc, &Document::placementChanged, this, &Session::documentMemoryChanged);
    connect(&m_doc, &Document::selectionChanged, this, &Session::selectionChanged);
    connect(&m_doc, &Document::selectionChanged, this, &Session::documentMemoryChanged);
    const auto noteDocumentEdit = [this] {
        ++m_documentRevision;
        if (m_documentRevision == 0)
            ++m_documentRevision;
    };
    connect(&m_doc, &Document::dirty, this, noteDocumentEdit);
    connect(&m_doc, &Document::layersChanged, this, noteDocumentEdit);
    connect(&m_doc, &Document::backgroundChanged, this, noteDocumentEdit);
    connect(&m_doc, &Document::sizeChanged, this, noteDocumentEdit);
    connect(&m_doc, &Document::selectionChanged, this, noteDocumentEdit);
    connect(&m_doc, &Document::undoChanged, this, noteDocumentEdit);

    // crash insurance: quietly write the session out every few minutes
    auto *timer = new QTimer(this);
    timer->setInterval(3 * 60 * 1000);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!m_doc.strokeActive())
            saveAutosave();
    });
    timer->start();

    const QStringList starters = { QStringLiteral("#14161a"), QStringLiteral("#ffffff"), QStringLiteral("#ff2d38"),
                                   QStringLiteral("#ff7a00"), QStringLiteral("#ffd600"), QStringLiteral("#21c44b"),
                                   QStringLiteral("#1677ff"), QStringLiteral("#5144db"), QStringLiteral("#a65a24"),
                                   QStringLiteral("#f2c9a1"), QStringLiteral("#7d8597"), QStringLiteral("#2e4057") };
    for (const QString &s : starters)
        m_recent.push_back(QColor(s));
}

Session::~Session()
{
    m_tasks.shutdown();
    m_scratch.cleanupSession();
}

bool Session::configureScratchRoots(const QStringList &roots)
{
    if (m_scratchSpillTaskId != 0 || m_historyLoadPending || m_tasks.pendingCount() != 0 || m_scratch.scratchBytes() != 0) {
        m_scratchStatus = QStringLiteral("Finish this session before changing scratch folders.");
        emit scratchStatusChanged();
        return false;
    }
    const QStringList previous = m_scratch.configuredRoots();
    m_scratch.cleanupSession();
    ScratchDiskConfig config = ScratchDiskManager::defaultConfig();
    config.roots = roots;
    QString error;
    if (!m_scratch.configure(config, &error) || !m_scratch.createSession(&error)) {
        m_scratch.cleanupSession();
        config.roots = previous;
        QString fallbackError;
        m_scratchReady = m_scratch.configure(config, &fallbackError) && m_scratch.createSession(&fallbackError);
        m_scratchStatus = error.isEmpty() ? QStringLiteral("Scratch folders could not be opened.") : error;
        emit scratchStatusChanged();
        return false;
    }
    m_scratchReady = true;
    m_scratchStatus = QStringLiteral("Ready");
    emit scratchStatusChanged();
    return true;
}

void Session::scheduleScratchSpill()
{
    if (!m_scratchReady || m_scratchSpillTaskId != 0 || m_historyLoadPending || m_doc.busy()
        || m_doc.residentUndoBytes() < kScratchSpillThreshold)
        return;

    UndoSpillCandidate candidate;
    if (!m_doc.nextUndoSpillCandidate(&candidate))
        return;
    auto ticket = std::make_shared<BudgetTicket>();
    if (m_resources.tryReserve(0, candidate.residentBytes, ticket.get()) != BudgetStatus::Granted)
        return;

    QPointer<Session> self(this);
    ScratchDiskManager *scratch = &m_scratch;
    TaskSpec task;
    task.priority = TaskPriority::Maintenance;
    task.generation = m_documentGeneration;
    task.run = [candidate = std::move(candidate), scratch](const TaskContext &context, const ProgressCallback &) mutable {
        TaskResult result;
        ScratchSpillResult spill;
        spill.commandId = candidate.commandId;
        if (context.cancel.isCancellationRequested()) {
            result.cancelled = true;
            return result;
        }
        const QByteArray bytes = encodePixelUndoPayload(candidate.payload);
        if (bytes.isEmpty()) {
            spill.error = QStringLiteral("This undo action could not be prepared for scratch storage.");
        } else if (!scratch->writeBlob(bytes, &spill.ref, &spill.error)) {
            // Keeping the command's resident images is the safe fallback.
        } else {
            result.succeeded = true;
        }
        result.error = spill.error;
        result.payload = std::move(spill);
        return result;
    };
    task.completed = [self, ticket](TaskResult result) mutable {
        ticket->release();
        if (!self)
            return;
        self->m_scratchSpillTaskId = 0;
        auto *spill = std::any_cast<ScratchSpillResult>(&result.payload);
        if (result.succeeded && spill && self->m_doc.commitUndoSpill(spill->commandId, spill->ref)) {
            self->m_scratchStatus = QStringLiteral("Ready");
            emit self->scratchStatusChanged();
        } else {
            if (spill && !spill->ref.fileName.isEmpty())
                self->m_scratch.removeBlob(spill->ref);
            if (!result.cancelled && !result.error.isEmpty()) {
                self->m_scratchStatus = result.error;
                emit self->scratchStatusChanged();
            }
        }
        QTimer::singleShot(100, self, &Session::scheduleScratchSpill);
    };
    m_scratchSpillTaskId = m_tasks.submit(std::move(task));
    if (m_scratchSpillTaskId == 0)
        ticket->release();
}

void Session::handleUndoPayloadLoad(quint64 commandId, const ScratchBlobRef &ref, bool redoDirection)
{
    if (m_historyLoadPending || !m_scratchReady)
        return;
    m_historyLoadPending = true;
    m_doc.setHistoryLoadPending(true);
    emit undoChanged();

    QPointer<Session> self(this);
    ScratchDiskManager *scratch = &m_scratch;
    TaskSpec task;
    task.priority = TaskPriority::InteractiveSupport;
    task.generation = m_documentGeneration;
    task.run = [scratch, commandId, ref, redoDirection](const TaskContext &context, const ProgressCallback &) {
        TaskResult result;
        ScratchHistoryResult loaded;
        loaded.commandId = commandId;
        loaded.redo = redoDirection;
        if (context.cancel.isCancellationRequested()) {
            result.cancelled = true;
            return result;
        }
        QByteArray bytes;
        if (!scratch->readBlob(ref, &bytes, &loaded.error)
            || !decodePixelUndoPayload(bytes, &loaded.payload, &loaded.error)) {
            result.error = loaded.error;
        } else {
            result.succeeded = true;
        }
        result.payload = std::move(loaded);
        return result;
    };
    task.completed = [self, ref](TaskResult result) {
        if (!self)
            return;
        self->m_historyLoadTaskId = 0;
        self->m_historyLoadPending = false;
        auto *loaded = std::any_cast<ScratchHistoryResult>(&result.payload);
        bool restored = result.succeeded && loaded
            && self->m_doc.restoreUndoPayload(loaded->commandId, loaded->payload);
        self->m_doc.setHistoryLoadPending(false);
        if (restored) {
            self->m_scratch.removeBlob(ref);
            if (loaded->redo)
                self->m_doc.redo();
            else
                self->m_doc.undo();
            self->m_scratchStatus = QStringLiteral("Ready");
            emit self->scratchStatusChanged();
        } else if (!result.cancelled) {
            emit self->message(result.error.isEmpty()
                                   ? QStringLiteral("The undo data could not be restored. The picture and undo history were kept.")
                                   : result.error);
        }
        emit self->undoChanged();
    };
    m_historyLoadTaskId = m_tasks.submit(std::move(task));
    if (m_historyLoadTaskId == 0) {
        m_historyLoadPending = false;
        m_doc.setHistoryLoadPending(false);
        emit undoChanged();
        emit message(QStringLiteral("Scratch storage is busy. Try Undo again."));
    }
}

quint64 Session::documentMemoryBytes() const
{
    quint64 bytes = 0;
    if (!DocumentBudget::estimate(m_doc.memoryFootprint(), &bytes))
        return std::numeric_limits<quint64>::max();
    return bytes;
}

void Session::advanceDocumentGeneration()
{
    if (m_scratchSpillTaskId != 0) {
        m_tasks.cancel(m_scratchSpillTaskId);
        m_scratchSpillTaskId = 0;
    }
    if (m_historyLoadTaskId != 0) {
        m_tasks.cancel(m_historyLoadTaskId);
        m_historyLoadTaskId = 0;
        m_historyLoadPending = false;
        m_doc.setHistoryLoadPending(false);
    }
    const bool cancelledImport = m_openRasterLoading;
    const bool cancelledExport = m_exportRasterBusy;
    const bool cancelledGreyscale = m_greyscaleBusy;
    m_greyscaleBusy = false;
    m_greyscaleCancelling = false;
    m_greyscaleTaskId = 0;
    m_exportRasterBusy = false;
    m_exportRasterTaskId = 0;
    ++m_openRasterRequest;
    if (m_openRasterRequest == 0)
        ++m_openRasterRequest;
    m_openRasterTaskId = 0;
    m_openRasterCancelling = false;
    ++m_documentGeneration;
    if (m_documentGeneration == 0)
        ++m_documentGeneration;
    m_tasks.setCurrentGeneration(m_documentGeneration);
    m_cloneHasSource = false;
    if (cancelledImport) {
        setOpenRasterStatus(false, 0, tr("OpenRaster import cancelled because the document changed."));
        emit message(m_openRasterStatus);
    }
    if (cancelledExport) {
        m_exportRasterStatus = tr("OpenRaster export stopped because the document changed. Check the destination if it was finishing.");
        emit exportRasterStatusChanged();
        emit message(m_exportRasterStatus);
    }
    if (cancelledGreyscale) {
        m_greyscaleStatus = m_patternActive ? tr("Pattern cancelled because the picture changed.") : tr("Greyscale conversion cancelled because the picture changed.");
        m_patternActive = false;
        emit greyscaleStatusChanged();
        emit message(m_greyscaleStatus);
    }
    emit optionsChanged();
}

void Session::setOpenRasterStatus(bool loading, int progress, const QString &status)
{
    progress = std::clamp(progress, 0, 100);
    if (m_openRasterLoading == loading && m_openRasterProgress == progress && m_openRasterStatus == status)
        return;
    m_openRasterLoading = loading;
    m_openRasterProgress = progress;
    m_openRasterStatus = status;
    emit openRasterStatusChanged();
}

QString Session::version() const
{
    return QStringLiteral(DRAW1_VERSION);
}

bool Session::demo() const
{
#ifdef DRAW1_DEMO
    return true;
#else
    return false;
#endif
}

QVariantMap Session::buildInfo() const
{
    QVariantMap m;
    m.insert(QStringLiteral("version"), version());
    m.insert(QStringLiteral("built"), QStringLiteral(__DATE__));
    m.insert(QStringLiteral("qtRuntime"), QString::fromLatin1(qVersion()));
    m.insert(QStringLiteral("qtBuild"), QStringLiteral(QT_VERSION_STR));
#if defined(Q_CC_MSVC)
    m.insert(QStringLiteral("compiler"), QStringLiteral("Microsoft Visual C++ %1").arg(_MSC_VER));
#elif defined(Q_CC_CLANG)
    m.insert(QStringLiteral("compiler"), QStringLiteral("Clang %1.%2").arg(__clang_major__).arg(__clang_minor__));
#elif defined(Q_CC_GNU)
    m.insert(QStringLiteral("compiler"), QStringLiteral("GCC %1.%2").arg(__GNUC__).arg(__GNUC_MINOR__));
#else
    m.insert(QStringLiteral("compiler"), QStringLiteral("unknown"));
#endif
    m.insert(QStringLiteral("system"), QSysInfo::prettyProductName());
    m.insert(QStringLiteral("cpu"), QSysInfo::currentCpuArchitecture());
    m.insert(QStringLiteral("fileFormat"), QStringLiteral(".draw1 format 2 (reads 1 and 2)"));
    return m;
}

// --- tool / brush -----------------------------------------------------------------

void Session::setTool(int tool)
{
    if (tool < Brush || tool > Triangle || tool == m_tool)
        return;
    m_tool = tool;
    emit toolChanged();
}

void Session::returnToBrush()
{
    if (brushIsEraser()) {
        const int paint = m_brushes[m_previousBrush].kind == StrokeKind::Erase ? kitIndex(0) : m_previousBrush;
        setBrushIndex(paint);
    }
    setTool(Brush);
}

bool Session::selectAll()
{
    const SelectionResult result = m_doc.selectAllSelection();
    if (!result.accepted)
        emit message(result.error);
    return result.accepted;
}

bool Session::invertSelection()
{
    const SelectionResult result = m_doc.invertSelection();
    if (!result.accepted)
        emit message(result.error);
    return result.accepted;
}

bool Session::clearSelection()
{
    const SelectionResult result = m_doc.clearSelection();
    if (!result.accepted)
        emit message(result.error);
    return result.accepted;
}

bool Session::deselectSelection()
{
    const SelectionResult result = m_doc.deselectSelection();
    if (!result.accepted)
        emit message(result.error);
    return result.accepted;
}

QVariantList Session::brushes() const
{
    QVariantList list;
    for (const BrushPreset &b : m_brushes) {
        QVariantMap m;
        m.insert(QStringLiteral("id"), b.id);
        m.insert(QStringLiteral("name"), b.name);
        m.insert(QStringLiteral("set"), b.set);
        m.insert(QStringLiteral("kind"), b.kind == StrokeKind::Erase ? QStringLiteral("erase")
                                         : b.kind == StrokeKind::Smudge ? QStringLiteral("smudge")
                                         : b.kind == StrokeKind::Clone ? QStringLiteral("clone") : QStringLiteral("paint"));
        m.insert(QStringLiteral("user"), b.user);
        list.push_back(m);
    }
    return list;
}

QStringList Session::brushSets() const
{
    QStringList out;
    for (const QString &set : brushSetOrder()) {
        for (const BrushPreset &b : m_brushes) {
            if (b.set == set) {
                out << set;
                break;
            }
        }
    }
    return out;
}

QStringList Session::tipNames() const
{
    QStringList out;
    for (int i = 0; i < TipCount; ++i)
        out << tipName(i);
    return out;
}

QStringList Session::textureNames() const
{
    QStringList out;
    for (int i = 0; i < TexCount; ++i)
        out << textureName(i);
    return out;
}

int Session::indexOfBrush(const QString &id) const
{
    for (int i = 0; i < m_brushes.size(); ++i) {
        if (m_brushes[i].id == id)
            return i;
    }
    return -1;
}

int Session::kitIndex(int slot) const
{
    if (slot < 0 || slot >= m_kit.size())
        return 0;
    const int i = indexOfBrush(m_kit[slot]);
    return i >= 0 ? i : std::max(0, indexOfBrush(defaultKit().value(slot)));
}

QVariantList Session::kit() const
{
    QVariantList out;
    for (int i = 0; i < m_kit.size(); ++i)
        out << kitIndex(i);
    return out;
}

bool Session::setKitSlot(int slot, int libraryIndex)
{
    if (slot < 0 || slot >= 12 || libraryIndex < 0 || libraryIndex >= m_brushes.size())
        return false;
    // the last two places are for erasers, the first ten for everything else
    const bool eraser = m_brushes[libraryIndex].kind == StrokeKind::Erase;
    if (eraser != (slot >= 10))
        return false;
    if (m_kit[slot] == m_brushes[libraryIndex].id)
        return true;
    m_kit[slot] = m_brushes[libraryIndex].id;
    emit kitChanged();
    return true;
}

void Session::resetKit()
{
    if (m_kit == defaultKit())
        return;
    m_kit = defaultKit();
    emit kitChanged();
}

QString Session::kitText() const
{
    return m_kit.join(QLatin1Char(','));
}

void Session::loadKitText(const QString &text)
{
    const QStringList ids = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (ids.size() != 12)
        return;
    QStringList kit = defaultKit();
    for (int slot = 0; slot < 12; ++slot) {
        const int i = indexOfBrush(ids[slot].trimmed());
        if (i >= 0 && (m_brushes[i].kind == StrokeKind::Erase) == (slot >= 10))
            kit[slot] = m_brushes[i].id;
    }
    m_kit = kit;
    emit kitChanged();
}

int Session::savePreset(const QString &name)
{
    BrushPreset b = currentBrush();
    QString clean = name.trimmed().left(40);
    clean.remove(QRegularExpression(QStringLiteral("[\\x00-\\x1f]")));
    if (clean.isEmpty())
        clean = tr("%1 preset").arg(b.name);
    QString id;
    do {
        id = QStringLiteral("user_%1").arg(++m_presetCounter);
    } while (indexOfBrush(id) >= 0);
    b.id = id;
    b.name = clean;
    b.set = QStringLiteral("My presets");
    b.user = true;
    // the tweaks now live in the preset; the brush it came from goes back to how it was
    const int from = brushIndex();
    if (from >= 0 && from < m_brushes.size() && from < m_defaults.size())
        m_brushes[from] = m_defaults[from];
    m_brushes.push_back(b);
    m_defaults.push_back(b);
    emit libraryChanged();
    setBrushIndex(int(m_brushes.size()) - 1);
    emit message(tr("Saved \u201c%1\u201d under My presets.").arg(clean));
    return int(m_brushes.size()) - 1;
}

bool Session::deletePreset(int index)
{
    if (index < 0 || index >= m_brushes.size() || !m_brushes[index].user)
        return false;
    const QString id = m_brushes[index].id;
    const QStringList fallback = defaultKit();
    bool kitTouched = false;
    for (int slot = 0; slot < m_kit.size(); ++slot) {
        if (m_kit[slot] == id) {
            m_kit[slot] = fallback[slot];
            kitTouched = true;
        }
    }
    const QString currentId = currentBrush().id, previousId = m_brushes.value(m_previousBrush).id;
    m_brushes.removeAt(index);
    m_defaults.removeAt(index);
    m_brushIndex = currentId == id ? kitIndex(0) : indexOfBrush(currentId);
    m_previousBrush = std::max(0, previousId == id ? kitIndex(2) : indexOfBrush(previousId));
    emit libraryChanged();
    if (kitTouched)
        emit kitChanged();
    brushEdited();
    return true;
}

QString Session::presetsJson() const
{
    QJsonArray list;
    for (const BrushPreset &b : m_brushes) {
        if (!b.user)
            continue;
        QJsonObject o;
        o.insert(QStringLiteral("id"), b.id);
        o.insert(QStringLiteral("name"), b.name);
        o.insert(QStringLiteral("kind"), int(b.kind));
        o.insert(QStringLiteral("minSize"), b.minSize);
        o.insert(QStringLiteral("maxSize"), b.maxSize);
        o.insert(QStringLiteral("smudgeLength"), b.smudgeLength);
        QJsonObject settings;
        for (const BrushParam &p : brushParams())
            settings.insert(QLatin1String(p.key), b.*(p.field));
        o.insert(QStringLiteral("settings"), settings);
        list.append(o);
    }
    return QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact));
}

void Session::loadPresetsJson(const QString &json)
{
    if (json.size() > 2000000)
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray())
        return;
    bool added = false;
    for (const QJsonValue &v : doc.array()) {
        if (!v.isObject() || m_brushes.size() >= 2000)
            continue;
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString();
        if (!id.startsWith(QLatin1String("user_")) || id.size() > 40 || indexOfBrush(id) >= 0)
            continue;
        const int kind = o.value(QStringLiteral("kind")).toInt(0);
        BrushPreset b;
        b.id = id;
        b.name = o.value(QStringLiteral("name")).toString().trimmed().left(40);
        if (b.name.isEmpty())
            b.name = QStringLiteral("Preset");
        b.set = QStringLiteral("My presets");
        b.user = true;
        b.kind = kind == int(StrokeKind::Erase) ? StrokeKind::Erase
               : kind == int(StrokeKind::Smudge) ? StrokeKind::Smudge
               : kind == int(StrokeKind::Clone) ? StrokeKind::Clone : StrokeKind::Paint;
        b.minSize = std::clamp(o.value(QStringLiteral("minSize")).toDouble(1.0), 0.5, 100.0);
        b.maxSize = std::clamp(o.value(QStringLiteral("maxSize")).toDouble(300.0), b.minSize, 1000.0);
        b.smudgeLength = std::clamp(o.value(QStringLiteral("smudgeLength")).toDouble(0.7), 0.0, 0.98);
        const QJsonObject settings = o.value(QStringLiteral("settings")).toObject();
        for (const BrushParam &p : brushParams()) {
            const QJsonValue jv = settings.value(QLatin1String(p.key));
            if (!jv.isDouble() || !std::isfinite(jv.toDouble()))
                continue;
            b.*(p.field) = std::clamp(jv.toDouble(), p.min, p.max);
        }
        b.size = std::clamp(b.size, b.minSize, b.maxSize);
        m_brushes.push_back(b);
        m_defaults.push_back(b);
        const int n = id.mid(5).toInt();
        m_presetCounter = std::max(m_presetCounter, n);
        added = true;
    }
    if (added)
        emit libraryChanged();
}

void Session::setBrushIndex(int index)
{
    if (index < 0 || index >= m_brushes.size())
        return;
    if (index != m_brushIndex) {
        m_previousBrush = m_brushIndex;
        m_brushIndex = index;
        brushEdited();
    }
    if (m_tool == Fill || m_tool == Picker || m_tool == Move || m_tool == Hand)
        setTool(Brush);
}

int Session::eraserIndex() const
{
    return kitIndex(10);
}

void Session::selectEraser()
{
    if (brushIsEraser())
        swapBrush();
    else
        setBrushIndex(eraserIndex());
}

void Session::swapBrush()
{
    setBrushIndex(m_previousBrush);
}

void Session::setBrushSize(qreal v)
{
    BrushPreset &b = m_brushes[m_brushIndex];
    v = std::clamp(double(v), b.minSize, b.maxSize);
    if (qFuzzyCompare(b.size, v))
        return;
    b.size = v;
    brushEdited();
}

void Session::setBrushOpacity(qreal v)
{
    BrushPreset &b = m_brushes[m_brushIndex];
    v = std::clamp(double(v), 0.01, 1.0);
    if (qFuzzyCompare(b.opacity, v))
        return;
    b.opacity = v;
    brushEdited();
}

void Session::setBrushFlow(qreal v)
{
    BrushPreset &b = m_brushes[m_brushIndex];
    v = std::clamp(double(v), 0.01, 1.0);
    if (qFuzzyCompare(b.flow, v))
        return;
    b.flow = v;
    brushEdited();
}

void Session::setBrushHardness(qreal v)
{
    BrushPreset &b = m_brushes[m_brushIndex];
    v = std::clamp(double(v), 0.0, 1.0);
    if (qFuzzyCompare(b.hardness + 1.0, v + 1.0))
        return;
    b.hardness = v;
    brushEdited();
}

QSize Session::startCanvasFor(const QSize &screenPixels)
{
    static const QSize ladder[] = { QSize(1920, 1080), QSize(2560, 1440), QSize(3840, 2160) };
    const int w = std::max(screenPixels.width(), screenPixels.height());
    const int h = std::min(screenPixels.width(), screenPixels.height());
    for (const QSize &s : ladder) {
        if (s.width() >= w && s.height() >= h)
            return s;
    }
    return ladder[2];
}

void Session::brushEdited()
{
    ++m_brushRevision;
    emit brushChanged();
}

QVariantMap Session::brushSettings() const
{
    QVariantMap m;
    const BrushPreset &b = currentBrush();
    for (const BrushParam &p : brushParams())
        m.insert(QLatin1String(p.key), b.*(p.field));
    return m;
}

bool Session::brushModified() const
{
    const BrushPreset &b = currentBrush();
    const BrushPreset &d = m_defaults[m_brushIndex];
    for (const BrushParam &p : brushParams()) {
        if (std::abs(b.*(p.field) - d.*(p.field)) > 1e-6)
            return true;
    }
    return false;
}

void Session::setBrushSetting(const QString &key, qreal value)
{
    const BrushParam *p = findBrushParam(key);
    if (!p || !std::isfinite(value))
        return;
    BrushPreset &b = m_brushes[m_brushIndex];
    double v = std::clamp(double(value), p->min, p->max);
    if (key == QLatin1String("size"))
        v = std::clamp(v, b.minSize, b.maxSize);
    if (std::abs(b.*(p->field) - v) < 1e-9)
        return;
    b.*(p->field) = v;
    brushEdited();
}

void Session::resetBrush()
{
    if (!brushModified())
        return;
    m_brushes[m_brushIndex] = m_defaults[m_brushIndex];
    brushEdited();
}

void Session::scaleDefaultBrushes(double factor)
{
    factor = std::clamp(factor, 1.0, 4.0);
    const QVector<BrushPreset> fresh = defaultBrushes();
    for (int i = 0; i < m_defaults.size() && i < fresh.size(); ++i) {
        const bool untouched = std::abs(m_brushes[i].size - m_defaults[i].size) < 1e-6;
        m_defaults[i].size = std::clamp(fresh[i].size * factor, fresh[i].minSize, fresh[i].maxSize);
        if (untouched)
            m_brushes[i].size = m_defaults[i].size;
    }
    brushEdited();
}

// Only what differs from the brush as it came is written, so improved defaults in a
// later version reach everything the user never touched.
QString Session::brushSettingsJson() const
{
    QJsonObject all;
    for (int i = 0; i < m_brushes.size(); ++i) {
        QJsonObject changed;
        for (const BrushParam &p : brushParams()) {
            const double v = m_brushes[i].*(p.field);
            if (std::abs(v - m_defaults[i].*(p.field)) > 1e-6)
                changed.insert(QLatin1String(p.key), v);
        }
        if (!changed.isEmpty())
            all.insert(m_brushes[i].id, changed);
    }
    return QString::fromUtf8(QJsonDocument(all).toJson(QJsonDocument::Compact));
}

void Session::loadBrushSettingsJson(const QString &json)
{
    if (json.size() > 200000)
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject())
        return;
    const QJsonObject all = doc.object();
    for (int i = 0; i < m_brushes.size(); ++i) {
        const QJsonValue entry = all.value(m_brushes[i].id);
        if (!entry.isObject())
            continue;
        const QJsonObject changed = entry.toObject();
        BrushPreset &b = m_brushes[i];
        for (const BrushParam &p : brushParams()) {
            const QJsonValue jv = changed.value(QLatin1String(p.key));
            if (!jv.isDouble())
                continue;
            double v = jv.toDouble();
            if (!std::isfinite(v))
                continue;
            v = std::clamp(v, p.min, p.max);
            if (QLatin1String(p.key) == QLatin1String("size"))
                v = std::clamp(v, b.minSize, b.maxSize);
            b.*(p.field) = v;
        }
    }
    brushEdited();
}

StrokeOptions Session::strokeOptions(double zoom) const
{
    StrokeOptions o;
    o.symmetryX = m_symX;
    o.symmetryY = m_symY;
    o.steadyRadius = m_steady > 0 ? (m_steady * 5.0) / std::max(0.01, zoom) : 0.0;
    o.radial = m_radial;
    o.radialMirror = m_radialMirror;
    o.center = radialCenter();
    if (o.center.isNull()) // (0, 0) means "the middle" to the engine; a hair off the corner is the corner
        o.center = QPointF(0.01, 0.01);
    return o;
}

// --- colour --------------------------------------------------------------------------

QColor Session::color() const
{
    return QColor::fromHsvF(float(std::clamp(m_h, 0.0, 0.999999)), float(m_s), float(m_v)).toRgb();
}

void Session::setHsv(qreal h, qreal s, qreal v)
{
    h = std::clamp(double(h), 0.0, 1.0);
    s = std::clamp(double(s), 0.0, 1.0);
    v = std::clamp(double(v), 0.0, 1.0);
    if (qFuzzyCompare(h + 1.0, m_h + 1.0) && qFuzzyCompare(s + 1.0, m_s + 1.0) && qFuzzyCompare(v + 1.0, m_v + 1.0))
        return;
    m_h = h;
    m_s = s;
    m_v = v;
    emit colorChanged();
}

void Session::setColor(const QColor &c)
{
    if (!c.isValid())
        return;
    float h = 0, s = 0, v = 0;
    c.toHsv().getHsvF(&h, &s, &v);
    // grey has no hue and black has no saturation: keep what the user had
    const qreal nh = (s <= 0.0f || h < 0.0f) ? m_h : qreal(h);
    const qreal ns = (v <= 0.0f) ? m_s : qreal(s);
    setHsv(nh, ns, qreal(v));
}

bool Session::setColorHex(const QString &hex)
{
    QString t = hex.trimmed();
    if (!t.startsWith(QLatin1Char('#')))
        t.prepend(QLatin1Char('#'));
    if (t.size() != 7 && t.size() != 4)
        return false;
    const QColor c(t);
    if (!c.isValid())
        return false;
    setColor(c);
    return true;
}

QVariantList Session::recentColors() const
{
    QVariantList list;
    for (const QColor &c : m_recent)
        list.push_back(c);
    return list;
}

void Session::noteColorUsed()
{
    const QColor c = color();
    if (!m_recent.isEmpty() && m_recent.first() == c)
        return;
    m_recent.removeAll(c);
    m_recent.prepend(c);
    while (m_recent.size() > 12)
        m_recent.removeLast();
    emit recentColorsChanged();
}

// --- options -------------------------------------------------------------------------

// Mirror symmetry (X, Y) and radial symmetry do not mix: switching one on switches the other off.
void Session::setSymmetryX(bool v)
{
    if (m_symX == v)
        return;
    m_symX = v;
    if (v)
        m_radial = 0;
    emit optionsChanged();
}

void Session::setSymmetryY(bool v)
{
    if (m_symY == v)
        return;
    m_symY = v;
    if (v)
        m_radial = 0;
    emit optionsChanged();
}

void Session::setRadial(int n)
{
    n = n < 2 ? 0 : std::min(n, 16);
    if (n == m_radial)
        return;
    m_radial = n;
    if (n) {
        m_symX = false;
        m_symY = false;
    }
    emit optionsChanged();
}

void Session::setRadialMirror(bool v)
{
    if (v == m_radialMirror)
        return;
    m_radialMirror = v;
    emit optionsChanged();
}

QPointF Session::radialCenter() const
{
    const QSizeF sz = m_doc.size();
    return QPointF(m_radialFrac.x() * sz.width(), m_radialFrac.y() * sz.height());
}

void Session::setRadialCenter(const QPointF &p)
{
    if (m_radialLocked || !std::isfinite(p.x()) || !std::isfinite(p.y()))
        return;
    const QSizeF sz = m_doc.size();
    const QPointF f(std::clamp(p.x() / sz.width(), 0.0, 1.0), std::clamp(p.y() / sz.height(), 0.0, 1.0));
    if (f == m_radialFrac)
        return;
    m_radialFrac = f;
    emit optionsChanged();
}

void Session::setRadialLocked(bool v)
{
    if (v == m_radialLocked)
        return;
    m_radialLocked = v;
    emit optionsChanged();
}

void Session::resetRadialCenter()
{
    setRadialCenter(QPointF(m_doc.size().width() / 2.0, m_doc.size().height() / 2.0));
}

void Session::setPredictive(int level)
{
    level = std::clamp(level, 0, 3);
    if (level == m_predictive)
        return;
    m_predictive = level;
    emit optionsChanged();
}

// --- perspective guides ---------------------------------------------------------------

void Session::resetGuides()
{
    const QSizeF s = m_doc.size();
    const int mode = m_guides.mode;
    if (mode == 1) {
        m_guides.vp[0] = QPointF(s.width() * 0.5, s.height() * 0.42);
    } else {
        m_guides.vp[0] = QPointF(-s.width() * 0.25, s.height() * 0.42);
        m_guides.vp[1] = QPointF(s.width() * 1.25, s.height() * 0.42);
    }
    m_guides.vp[2] = QPointF(s.width() * 0.5, s.height() * 2.2);
    emit guidesChanged();
}

void Session::setGuideMode(int mode)
{
    mode = std::clamp(mode, 0, 3);
    if (mode == m_guides.mode)
        return;
    const int old = m_guides.mode;
    m_guides.mode = mode;
    if (mode != 0 && (old == 0 || (old == 1) != (mode == 1)))
        resetGuides(); // one point and two/three points start from different places
    emit guidesChanged();
}

void Session::setGuideSnap(bool v)
{
    if (v == m_guideSnap)
        return;
    m_guideSnap = v;
    emit guidesChanged();
}

void Session::setGuideLocked(bool locked)
{
    if (m_guideLocked == locked)
        return;
    m_guideLocked = locked;
    emit guidesChanged();
}

QVariantList Session::guidePoints() const
{
    QVariantList out;
    for (int i = 0; i < 3; ++i)
        out << m_guides.vp[i];
    return out;
}

void Session::setGuidePoint(int index, qreal x, qreal y)
{
    if (m_guideLocked || index < 0 || index > 2 || !std::isfinite(x) || !std::isfinite(y))
        return;
    // vanishing points may lie well outside the picture, but not absurdly far
    const QSizeF s = m_doc.size();
    const double lim = 20.0 * std::max(s.width(), s.height());
    m_guides.vp[index] = QPointF(std::clamp(double(x), -lim, lim), std::clamp(double(y), -lim, lim));
    emit guidesChanged();
}

void Session::setSteadyLevel(int v)
{
    v = std::clamp(v, 0, 10);
    if (m_steady == v)
        return;
    m_steady = v;
    emit optionsChanged();
}

void Session::setFillTolerance(int v)
{
    v = std::clamp(v, 0, 255);
    if (m_fillTolerance == v)
        return;
    m_fillTolerance = v;
    emit optionsChanged();
}

void Session::setFillSampleAll(bool v)
{
    if (m_fillSampleAll == v)
        return;
    m_fillSampleAll = v;
    emit optionsChanged();
}

void Session::setFingerDraws(bool v)
{
    if (m_fingerDraws == v)
        return;
    m_fingerDraws = v;
    emit optionsChanged();
}

void Session::setCloneSource(const QPointF &point)
{
    if (!std::isfinite(point.x()) || !std::isfinite(point.y()) || !m_doc.rect().contains(point.toPoint()))
        return;
    m_cloneSource = point;
    m_cloneHasSource = true;
    emit optionsChanged();
    emit message(tr("Clone source set. Paint to clone from this point."));
}

void Session::advanceCloneSource(const QPointF &delta)
{
    const QPointF next = m_cloneSource + delta;
    if (!m_cloneHasSource || !std::isfinite(next.x()) || !std::isfinite(next.y()))
        return;
    m_cloneSource = next;
    emit optionsChanged();
}

void Session::setCloneSampleAll(bool on)
{
    if (m_cloneSettings.sampleAllLayers == on) return;
    m_cloneSettings.sampleAllLayers = on; emit optionsChanged();
}
void Session::setCloneAligned(bool on)
{
    if (m_cloneSettings.aligned == on) return;
    m_cloneSettings.aligned = on; emit optionsChanged();
}
void Session::setCloneScale(qreal value)
{
    if (!std::isfinite(value)) return;
    value = std::clamp(value, 0.10, 4.0);
    if (std::abs(m_cloneSettings.scale - value) < 1e-6) return;
    m_cloneSettings.scale = value; emit optionsChanged();
}
void Session::setCloneRotation(qreal value)
{
    if (!std::isfinite(value)) return;
    value = std::clamp(value, -180.0, 180.0);
    if (std::abs(m_cloneSettings.rotationDegrees - value) < 1e-6) return;
    m_cloneSettings.rotationDegrees = value; emit optionsChanged();
}
void Session::setCloneClampEdges(bool on)
{
    const auto mode = on ? draw1::CloneEdgeMode::Clamp : draw1::CloneEdgeMode::Transparent;
    if (m_cloneSettings.edgeMode == mode) return;
    m_cloneSettings.edgeMode = mode; emit optionsChanged();
}
void Session::setCloneShowSourceMarker(bool on)
{
    if (m_cloneSettings.showSourceMarker == on) return;
    m_cloneSettings.showSourceMarker = on; emit optionsChanged();
}

// --- undo ----------------------------------------------------------------------------

void Session::undo()
{
    m_doc.undo();
}

void Session::redo()
{
    m_doc.redo();
}

// --- layers --------------------------------------------------------------------------

QString Session::activeLayerName() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 ? m_doc.layer(i).name : QString();
}

qreal Session::activeLayerOpacity() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 ? m_doc.layer(i).opacity : 1.0;
}

int Session::activeLayerBlend() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 ? int(m_doc.layer(i).blend) : 0;
}

bool Session::activeLayerLock() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 && m_doc.layer(i).lockAlpha;
}

QStringList Session::blendModes() const
{
    QStringList list;
    for (int i = 0; i < int(BlendMode::Count); ++i)
        list << blendModeName(BlendMode(i));
    return list;
}

void Session::addLayer()
{
    if (!m_doc.addLayer())
        emit message(m_doc.layerCount() >= Document::kMaxLayers
                         ? tr("Layer limit reached (%1).").arg(Document::kMaxLayers)
                         : tr("Finish the current stroke, move or mesh edit before adding a layer."));
}

void Session::deleteLayer()
{
    if (!m_doc.removeLayer(m_doc.activeIndex()))
        emit message(tr("A picture needs at least one layer."));
}

void Session::duplicateLayer()
{
    if (!m_doc.duplicateLayer(m_doc.activeIndex()))
        emit message(m_doc.layerCount() >= Document::kMaxLayers
                         ? tr("Layer limit reached (%1).").arg(Document::kMaxLayers)
                         : tr("Finish the current stroke, move or mesh edit before duplicating a layer."));
}

void Session::mergeLayerDown()
{
    if (!m_doc.mergeDown(m_doc.activeIndex()))
        emit message(tr("There is no layer underneath to merge into."));
}

void Session::clearLayer()
{
    m_doc.clearLayer(m_doc.activeIndex());
}

void Session::moveLayerUp()
{
    const int i = m_doc.activeIndex();
    m_doc.moveLayer(i, i + 1);
}

void Session::moveLayerDown()
{
    const int i = m_doc.activeIndex();
    m_doc.moveLayer(i, i - 1);
}

void Session::selectLayerRow(int row)
{
    m_doc.setActiveIndex(m_layerModel->indexForRow(row));
}

void Session::setLayerRowVisible(int row, bool visible)
{
    m_doc.setLayerVisible(m_layerModel->indexForRow(row), visible);
}

bool Session::allLayersVisible() const
{
    for (int index = 0; index < m_doc.layerCount(); ++index) {
        if (!m_doc.layer(index).visible)
            return false;
    }
    return m_doc.layerCount() > 0;
}

void Session::toggleAllLayerVisibility()
{
    m_doc.setAllLayersVisible(!allLayersVisible());
}

void Session::setActiveLayerOpacity(qreal opacity)
{
    m_doc.setLayerOpacity(m_doc.activeIndex(), opacity);
}

void Session::setActiveLayerBlend(int mode)
{
    m_doc.setLayerBlend(m_doc.activeIndex(), BlendMode(mode));
}

void Session::setActiveLayerLock(bool lock)
{
    m_doc.setLayerLockAlpha(m_doc.activeIndex(), lock);
}

void Session::renameActiveLayer(const QString &name)
{
    m_doc.setLayerName(m_doc.activeIndex(), name);
}

// --- files ---------------------------------------------------------------------------

QString Session::pathFor(const QUrl &url)
{
    if (url.isLocalFile())
        return url.toLocalFile();
    if (url.scheme().isEmpty())
        return url.toString();
    return url.toString(); // e.g. Android content:// addresses, which QFile understands
}

bool Session::activeLayerClipped() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 && m_doc.layer(i).clipped;
}

bool Session::activeLayerHasMask() const
{
    const int i = m_doc.activeIndex();
    return i >= 0 && !m_doc.layer(i).mask.isNull();
}

void Session::setEditingMask(bool on)
{
    m_doc.setEditingMask(on);
}

void Session::setActiveLayerClipped(bool clipped)
{
    const int i = m_doc.activeIndex();
    if (clipped && i == 0) {
        emit message(tr("The bottom layer has nothing below it to clip to."));
        return;
    }
    m_doc.setLayerClipped(i, clipped);
}

void Session::addLayerMask()
{
    if (m_doc.addLayerMask(m_doc.activeIndex()))
        emit message(tr("Mask added. Paint to hide, erase to show again."));
}

void Session::deleteLayerMask(bool apply)
{
    m_doc.removeLayerMask(m_doc.activeIndex(), apply);
}

void Session::invertLayerMask()
{
    m_doc.invertLayerMask(m_doc.activeIndex());
}

// --- gallery -------------------------------------------------------------------------

QString Session::galleryFolder() const
{
    const QString chosen = qEnvironmentVariable("DRAW1_GALLERY_DIR"); // for tests, and for anyone who wants it elsewhere
    if (!chosen.isEmpty())
        return QDir::cleanPath(chosen);
#ifdef Q_OS_ANDROID
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
#endif
    return QDir::cleanPath(base + QStringLiteral("/Draw1"));
}

bool Session::saveToGallery()
{
    const QString folder = galleryFolder();
    if (!QDir().mkpath(folder)) {
        emit message(tr("The gallery folder could not be made: %1").arg(QDir::toNativeSeparators(folder)));
        return false;
    }
    if (!m_file.isEmpty() && QFileInfo(m_file).absolutePath() == QFileInfo(folder).absoluteFilePath()
        && m_file.endsWith(QLatin1String(".draw1"), Qt::CaseInsensitive))
        return saveCurrent();
    QString name = folder + QStringLiteral("/Picture %1.draw1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss")));
    for (int n = 2; QFileInfo::exists(name) && n < 100; ++n)
        name = folder + QStringLiteral("/Picture %1 (%2).draw1").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss"))).arg(n);
    return saveFile(QUrl::fromLocalFile(name));
}

bool Session::openFromGallery(const QUrl &url)
{
    return openFileFromOutside(url);
}

// --- what is kept between runs --------------------------------------------------------

void Session::saveState(Prefs *prefs) const
{
    if (!prefs)
        return;
    prefs->setValue(QStringLiteral("state/brush"), currentBrush().id);
    prefs->setValue(QStringLiteral("state/previousBrush"), m_brushes.value(m_previousBrush).id);
    prefs->setValue(QStringLiteral("state/kit"), kitText());
    prefs->setValue(QStringLiteral("state/color"), colorHex());
    QStringList recent;
    for (const QColor &c : m_recent)
        recent << c.name(QColor::HexRgb);
    prefs->setValue(QStringLiteral("state/recent"), recent.join(QLatin1Char(',')));
    prefs->setValue(QStringLiteral("state/tool"), m_tool);
    prefs->setValue(QStringLiteral("state/symmetry"), QStringLiteral("%1 %2 %3 %4").arg(int(m_symX)).arg(int(m_symY)).arg(m_radial).arg(int(m_radialMirror)));
    prefs->setValue(QStringLiteral("state/radialCenter"), QStringLiteral("%1 %2 %3").arg(m_radialFrac.x(), 0, 'g', 6).arg(m_radialFrac.y(), 0, 'g', 6).arg(int(m_radialLocked)));
    prefs->setValue(QStringLiteral("state/steady"), m_steady);
    prefs->setValue(QStringLiteral("state/predictive"), m_predictive);
    prefs->setValue(QStringLiteral("state/fill"), QStringLiteral("%1 %2").arg(m_fillTolerance).arg(int(m_fillSampleAll)));
    prefs->setValue(QStringLiteral("state/fingerDraws"), m_fingerDraws);
    prefs->setValue(QStringLiteral("state/clone"), QStringLiteral("%1 %2 %3 %4 %5 %6")
                    .arg(int(m_cloneSettings.sampleAllLayers)).arg(int(m_cloneSettings.aligned))
                    .arg(m_cloneSettings.scale, 0, 'g', 8).arg(m_cloneSettings.rotationDegrees, 0, 'g', 8)
                    .arg(int(m_cloneSettings.edgeMode == draw1::CloneEdgeMode::Clamp))
                    .arg(int(m_cloneSettings.showSourceMarker)));
    // guides are kept as fractions of the picture size, so they suit the next picture too
    const QSizeF s = m_doc.size();
    QStringList g{ QString::number(m_guides.mode), QString::number(int(m_guideSnap)) };
    for (const QPointF &p : m_guides.vp)
        g << QString::number(p.x() / s.width(), 'g', 6) << QString::number(p.y() / s.height(), 'g', 6);
    prefs->setValue(QStringLiteral("state/guides"), g.join(QLatin1Char(' ')));
    prefs->setValue(QStringLiteral("state/guidesLocked"), m_guideLocked);
}

void Session::restoreState(const Prefs *prefs)
{
    if (!prefs)
        return;
    setGuideLocked(prefs->flag(QStringLiteral("state/guidesLocked"), false));
    auto text = [prefs](const char *key) { return prefs->value(QString::fromLatin1(key), QString()).toString(); };
    loadKitText(text("state/kit"));
    const int prev = indexOfBrush(text("state/previousBrush"));
    const int brush = indexOfBrush(text("state/brush"));
    if (brush >= 0)
        setBrushIndex(brush);
    if (prev >= 0)
        m_previousBrush = prev;
    setColorHex(text("state/color"));
    const QStringList recent = text("state/recent").split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (recent.size() >= 4) {
        QVector<QColor> colours;
        for (const QString &r : recent) {
            const QColor c(r.trimmed());
            if (c.isValid() && colours.size() < 12)
                colours << c;
        }
        if (colours.size() >= 4) {
            m_recent = colours;
            emit recentColorsChanged();
        }
    }
    bool ok = false;
    const int tool = text("state/tool").toInt(&ok);
    if (ok && tool >= Brush && tool <= Hand && tool != Move)
        setTool(tool);
    const QStringList sym = text("state/symmetry").split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (sym.size() == 4) {
        setSymmetryX(sym[0] == QLatin1String("1"));
        setSymmetryY(sym[1] == QLatin1String("1"));
        setRadial(sym[2].toInt());
        setRadialMirror(sym[3] == QLatin1String("1"));
    }
    const QStringList rc = text("state/radialCenter").split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (rc.size() == 3) {
        bool okX = false, okY = false;
        const double fx = rc[0].toDouble(&okX), fy = rc[1].toDouble(&okY);
        if (okX && okY && std::isfinite(fx) && std::isfinite(fy)) {
            m_radialLocked = false;
            setRadialCenter(QPointF(std::clamp(fx, 0.0, 1.0) * m_doc.size().width(), std::clamp(fy, 0.0, 1.0) * m_doc.size().height()));
        }
        setRadialLocked(rc[2] == QLatin1String("1"));
    }
    const int steady = text("state/steady").toInt(&ok);
    if (ok)
        setSteadyLevel(steady);
    const int predictive = text("state/predictive").toInt(&ok);
    if (ok)
        setPredictive(predictive);
    const QStringList fill = text("state/fill").split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (fill.size() == 2) {
        setFillTolerance(fill[0].toInt());
        setFillSampleAll(fill[1] == QLatin1String("1"));
    }
    if (!text("state/fingerDraws").isEmpty())
        setFingerDraws(prefs->flag(QStringLiteral("state/fingerDraws"), true));
    const QStringList clone = text("state/clone").split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (clone.size() == 6) {
        bool scaleOk = false, rotationOk = false;
        const double scale = clone[2].toDouble(&scaleOk);
        const double rotation = clone[3].toDouble(&rotationOk);
        if (scaleOk && rotationOk && std::isfinite(scale) && std::isfinite(rotation)) {
            setCloneSampleAll(clone[0] == QLatin1String("1"));
            setCloneAligned(clone[1] == QLatin1String("1"));
            setCloneScale(scale);
            setCloneRotation(rotation);
            setCloneClampEdges(clone[4] == QLatin1String("1"));
            setCloneShowSourceMarker(clone[5] == QLatin1String("1"));
        }
    }
    const QStringList g = text("state/guides").split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (g.size() == 8) {
        const QSizeF s = m_doc.size();
        bool good = true;
        double v[6];
        for (int i = 0; i < 6; ++i) {
            v[i] = g[i + 2].toDouble(&ok);
            good = good && ok && std::isfinite(v[i]) && std::abs(v[i]) < 20.0;
        }
        if (good) {
            m_guides.mode = std::clamp(g[0].toInt(), 0, 3);
            m_guideSnap = g[1] == QLatin1String("1");
            for (int i = 0; i < 3; ++i)
                m_guides.vp[i] = QPointF(v[i * 2] * s.width(), v[i * 2 + 1] * s.height());
            emit guidesChanged();
        }
    }
}

QString Session::title() const
{
    QString name = m_file.isEmpty() ? tr("Untitled") : QFileInfo(m_file).fileName();
    if (name.isEmpty() || name.contains(QLatin1Char('%')))
        name = tr("Drawing");
    return m_doc.modified() ? name + QStringLiteral(" *") : name;
}

void Session::setFile(const QString &file)
{
    m_file = file;
    emit titleChanged();
}

void Session::newDocument(int width, int height, const QColor &background)
{
    advanceDocumentGeneration();
    m_doc.reset(QSize(width, height), background.isValid() ? background : QColor(Qt::white));
    returnToBrush();
    if (m_guides.mode)
        resetGuides();
    setFile(QString());
    emit documentReplaced();
}

bool Session::openFile(const QUrl &url)
{
    const QString path = pathFor(url);
    if (QFileInfo(path).suffix().compare(QStringLiteral("ora"), Qt::CaseInsensitive) == 0)
        return openRasterFile(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit message(tr("Could not open that file."));
        return false;
    }
    if (file.size() > qint64(1024) * 1024 * 1024) {
        emit message(tr("That file is too large to open."));
        return false;
    }
    const QByteArray bytes = file.readAll();
    file.close();

    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QString error;
    if (m_doc.load(&buffer, &error)) {
        advanceDocumentGeneration();
        setFile(path);
        emit documentReplaced();
        if (m_doc.modified())
            emit message(tr("Old vector layers were converted to pixels. Save a new copy to keep the original file."));
        return true;
    }
    buffer.seek(0);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && (sz.width() > Document::kMaxDimension || sz.height() > Document::kMaxDimension)) {
        emit message(tr("This image exceeds the layered editor limit of %1 pixels per side. Opening it at full resolution is unavailable.").arg(Document::kMaxDimension));
        return false;
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        emit message(error.isEmpty() ? tr("That file is not a picture Draw1 can read.") : error);
        return false;
    }
    if (!m_doc.loadFlatImage(image)) {
        emit message(tr("This image exceeds the layered editor limit of %1 pixels per side. Opening it at full resolution is unavailable.").arg(Document::kMaxDimension));
        return false;
    }
    advanceDocumentGeneration();
    setFile(QString()); // opened pictures are saved as a new Draw1 file
    m_doc.setModified(true);
    emit documentReplaced();
    if (QFileInfo(path).suffix().compare(QStringLiteral("gif"), Qt::CaseInsensitive) == 0)
        emit message(tr("GIF opened as a still image. Only the first frame is used."));
    return true;
}

bool Session::cancelOpenRaster()
{
    if (!m_openRasterLoading || m_openRasterTaskId == 0 || m_openRasterCancelling)
        return false;
    m_openRasterCancelling = true;
    setOpenRasterStatus(true, m_openRasterProgress, tr("Cancelling OpenRaster import…"));
    if (!m_tasks.cancel(m_openRasterTaskId)) {
        m_openRasterCancelling = false;
        return false;
    }
    return true;
}

bool Session::openRasterFile(const QString &path)
{
    if (m_exportRasterBusy || m_greyscaleBusy) {
        emit message(tr("Finish the current background task before importing another picture."));
        return false;
    }
    const QFileInfo info(path);
    if (path.isEmpty() || !info.exists() || !info.isFile() || !info.isReadable()) {
        emit message(tr("Could not open that OpenRaster picture."));
        return false;
    }
    constexpr quint64 maxArchiveBytes = 512ULL * 1024 * 1024;
    const quint64 archiveBytes = info.size() > 0 ? static_cast<quint64>(info.size()) : 0;
    if (archiveBytes == 0 || archiveBytes > maxArchiveBytes) {
        emit message(tr("That OpenRaster file is empty or larger than the 512 MB import limit."));
        return false;
    }

    const quint64 limit = m_resources.documentLimitBytes();
    const quint64 current = documentMemoryBytes();
    if (current >= limit || archiveBytes >= limit - current) {
        emit message(tr("There is not enough available memory to stage this OpenRaster import safely."));
        return false;
    }
    const quint64 stagingBytes = std::min<quint64>(limit - current, maxArchiveBytes + maxArchiveBytes);
    if (archiveBytes >= stagingBytes) {
        emit message(tr("There is not enough available memory to stage this OpenRaster import safely."));
        return false;
    }

    auto reservation = std::make_shared<BudgetTicket>();
    if (m_resources.tryReserveWithDocument(0, stagingBytes, current, reservation.get()) != BudgetStatus::Granted) {
        emit message(tr("Another task is using the available memory. Try importing again shortly."));
        return false;
    }

    OraImportLimits limits;
    limits.maxArchiveBytes = archiveBytes;
    limits.maxDecodedWorkingBytes = stagingBytes - archiveBytes;
    const quint64 sourceRevision = m_documentRevision;
    const quint64 generation = m_documentGeneration;
    ++m_openRasterRequest;
    if (m_openRasterRequest == 0)
        ++m_openRasterRequest;
    const quint64 request = m_openRasterRequest;
    m_openRasterCancelling = false;
    const QString sourcePath = QFileInfo(path).absoluteFilePath();

    TaskSpec task;
    task.priority = TaskPriority::UserIo;
    task.generation = generation;
    task.coalesceKey = QStringLiteral("openraster-import");
    task.run = [sourcePath, limits, reservation](const TaskContext &context, const ProgressCallback &progress) {
        TaskResult taskResult;
        QFile source(sourcePath);
        if (!source.open(QIODevice::ReadOnly)) {
            taskResult.error = QStringLiteral("Could not read the OpenRaster file.");
            return taskResult;
        }
        OraImportResult imported = OpenRasterAdapter::readArchive(
            &source, limits,
            [&context] { return context.cancel.isCancellationRequested(); },
            [&progress](int percent, QString text) { if (progress) progress(percent, std::move(text)); });
        taskResult.cancelled = imported.cancelled || context.cancel.isCancellationRequested();
        taskResult.succeeded = !taskResult.cancelled && imported.error.isEmpty();
        taskResult.error = imported.error;
        taskResult.payload = std::move(imported);
        return taskResult;
    };
    task.progress = [this, request](int percent, QString text) {
        if (request != m_openRasterRequest || m_openRasterCancelling)
            return;
        setOpenRasterStatus(true, percent, tr("Importing OpenRaster: %1% — %2").arg(percent).arg(text));
    };
    task.completed = [this, sourceRevision, generation, request](TaskResult taskResult) {
        if (request != m_openRasterRequest)
            return;
        m_openRasterTaskId = 0;
        m_openRasterCancelling = false;
        if (generation != m_documentGeneration)
            return;
        if (taskResult.cancelled) {
            setOpenRasterStatus(false, 0, tr("OpenRaster import cancelled."));
            emit message(m_openRasterStatus);
            return;
        }
        OraImportResult *imported = std::any_cast<OraImportResult>(&taskResult.payload);
        if (!taskResult.succeeded || !imported || !imported->error.isEmpty()) {
            const QString reason = imported && !imported->error.isEmpty()
                ? imported->error : taskResult.error;
            const QString status = reason.isEmpty()
                ? tr("OpenRaster import failed. The open picture was kept.")
                : tr("OpenRaster import failed: %1").arg(reason);
            setOpenRasterStatus(false, 0, status);
            emit message(status);
            return;
        }
        if (sourceRevision != m_documentRevision || m_doc.busy()) {
            const QString status = tr("The open picture changed during import. The imported file was not opened.");
            setOpenRasterStatus(false, 0, status);
            emit message(status);
            return;
        }
        QString error;
        if (!m_doc.replaceWithSnapshot(imported->document, &error)) {
            const QString status = error.isEmpty()
                ? tr("OpenRaster import could not replace the picture. The open picture was kept.")
                : tr("OpenRaster import could not be committed: %1").arg(error);
            setOpenRasterStatus(false, 0, status);
            emit message(status);
            return;
        }
        QString status = tr("OpenRaster picture imported. Save as a Draw1 picture to keep it editable.");
        if (!imported->warnings.isEmpty()) {
            QStringList warnings = imported->warnings.mid(0, 3);
            if (imported->warnings.size() > warnings.size())
                warnings.append(tr("%1 more warnings.").arg(imported->warnings.size() - warnings.size()));
            status += QLatin1Char(' ') + warnings.join(QLatin1Char(' '));
        }
        setOpenRasterStatus(false, 100, status);
        advanceDocumentGeneration();
        setFile(QString()); // OpenRaster is imported; native editing is saved as .draw1.
        m_doc.setModified(true);
        emit documentReplaced();
        emit message(status);
    };
    m_openRasterTaskId = m_tasks.submit(std::move(task));
    if (m_openRasterTaskId == 0) {
        setOpenRasterStatus(false, 0, tr("Draw1 could not start the OpenRaster import task."));
        emit message(tr("Draw1 could not start the OpenRaster import task."));
        return false;
    }
    setOpenRasterStatus(true, 0, tr("Preparing OpenRaster import…"));
    return true;
}

static bool writeAll(const QString &path, const QByteArray &bytes);

bool Session::cancelOpenRasterExport()
{
    if (!m_exportRasterBusy || !m_exportRasterTaskId) return false;
    if (!m_tasks.cancel(m_exportRasterTaskId)) return false;
    if (m_exportRasterBusy) {
        m_exportRasterStatus = tr("Cancelling OpenRaster export…");
        emit exportRasterStatusChanged();
    }
    return true;
}

bool Session::exportOpenRaster(const QUrl &url)
{
    QString path = pathFor(url);
    if (m_exportRasterBusy || m_openRasterLoading || m_greyscaleBusy || m_doc.busy() || !url.isLocalFile() || path.isEmpty()) {
        emit message(tr("Finish the current edit or export and choose a local file."));
        return false;
    }
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".ora");
    const QFileInfo targetInfo(path), currentInfo(m_file);
    const bool sameFile = !m_file.isEmpty() && (targetInfo.absoluteFilePath().compare(currentInfo.absoluteFilePath(), Qt::CaseInsensitive) == 0
        || (!targetInfo.canonicalFilePath().isEmpty() && targetInfo.canonicalFilePath().compare(currentInfo.canonicalFilePath(), Qt::CaseInsensitive) == 0));
    if (targetInfo.suffix().compare(QStringLiteral("ora"), Qt::CaseInsensitive) != 0 || sameFile) {
        emit message(tr("Choose a separate OpenRaster file ending in .ora."));
        return false;
    }
    const quint64 limit = m_resources.documentLimitBytes();
    const quint64 current = documentMemoryBytes();
    if (current >= limit || limit - current < 16ULL * 1024 * 1024) {
        emit message(tr("There is not enough memory to export OpenRaster safely."));
        return false;
    }
    const quint64 reservationBytes = limit - current;
    quint64 planeBytes = 0;
    const MemoryFootprint footprint = m_doc.memoryFootprint();
    if (!DocumentBudget::planeBytes(m_doc.size(), 4, &planeBytes)
        || planeBytes > std::numeric_limits<quint64>::max() / 4
        || footprint.layerBytes > reservationBytes
        || 4 * planeBytes > reservationBytes - footprint.layerBytes) {
        emit message(tr("There is not enough memory to prepare this OpenRaster export safely."));
        return false;
    }
    const quint64 workingBytes = reservationBytes - footprint.layerBytes - 4 * planeBytes;
    if (workingBytes < 8ULL * 1024 * 1024) {
        emit message(tr("There is not enough memory to prepare this OpenRaster export safely."));
        return false;
    }
    auto reservation = std::make_shared<BudgetTicket>();
    if (m_resources.tryReserveWithDocument(0, reservationBytes, current, reservation.get()) != BudgetStatus::Granted) {
        emit message(tr("Another task is using the available memory. Try again shortly."));
        return false;
    }
    DocumentSnapshot snapshot;
    QString error;
    if (!m_doc.snapshot(&snapshot, &error)) {
        emit message(error);
        return false;
    }
    for (const LayerSnapshot &layer : snapshot.layers) {
        if (!layer.mask.isNull() || layer.clipped || layer.lockAlpha) {
            emit message(tr("OpenRaster export cannot preserve layer masks, clipping or transparency locks. Save as Draw1 to keep them."));
            return false;
        }
    }
    QImage merged = m_doc.flattened(true);
    if (merged.isNull()) {
        emit message(tr("There is not enough memory to prepare the OpenRaster preview."));
        return false;
    }
    OraImportLimits limits;
    limits.maxArchiveBytes = std::min<quint64>(256ULL * 1024 * 1024, workingBytes / 2);
    limits.maxDecodedWorkingBytes = workingBytes - limits.maxArchiveBytes;
    const quint64 generation = m_documentGeneration;
    TaskSpec task;
    task.priority = TaskPriority::UserIo;
    task.generation = generation;
    task.run = [snapshot = std::move(snapshot), merged = std::move(merged), path, limits, reservation](const TaskContext &context, const ProgressCallback &progress) {
        TaskResult result;
        OraExportResult exported = OpenRasterAdapter::writeArchive(snapshot, merged, false, limits,
            [&context] { return context.cancel.isCancellationRequested(); }, progress);
        if (exported.cancelled || context.cancel.isCancellationRequested()) { result.cancelled = true; return result; }
        if (!exported.error.isEmpty()) { result.error = exported.error; return result; }
        QSaveFile output(path);
        if (!output.open(QIODevice::WriteOnly)) { result.error = QStringLiteral("Could not open the destination."); return result; }
        constexpr qint64 chunk = 1024 * 1024;
        for (qint64 offset = 0; offset < exported.archive.size();) {
            if (context.cancel.isCancellationRequested()) { output.cancelWriting(); result.cancelled = true; return result; }
            const qint64 count = std::min(chunk, qint64(exported.archive.size()) - offset);
            if (output.write(exported.archive.constData() + offset, count) != count) {
                output.cancelWriting(); result.error = QStringLiteral("Could not write the destination."); return result;
            }
            offset += count;
        }
        if (context.cancel.isCancellationRequested()) { output.cancelWriting(); result.cancelled = true; return result; }
        if (!output.commit()) { result.error = QStringLiteral("Could not safely finish the destination file."); return result; }
        result.succeeded = true;
        return result;
    };
    task.progress = [this](int percent, QString text) {
        m_exportRasterStatus = tr("Exporting OpenRaster: %1% — %2").arg(percent).arg(text);
        emit exportRasterStatusChanged();
    };
    task.completed = [this](TaskResult result) {
        m_exportRasterTaskId = 0;
        m_exportRasterBusy = false;
        // A cancellation can arrive after the file has already been committed.
        // A successful commit must be reported as complete, even in that race.
        m_exportRasterStatus = result.succeeded ? tr("OpenRaster export complete.")
            : result.cancelled ? tr("OpenRaster export cancelled.")
            : tr("OpenRaster export failed: %1").arg(result.error);
        emit exportRasterStatusChanged();
        emit message(m_exportRasterStatus);
    };
    m_exportRasterTaskId = m_tasks.submit(std::move(task));
    if (!m_exportRasterTaskId) {
        emit message(tr("Could not start OpenRaster export."));
        return false;
    }
    m_exportRasterBusy = true;
    m_exportRasterStatus = tr("Preparing OpenRaster export…");
    emit exportRasterStatusChanged();
    return true;
}

QString Session::recoveredFolder() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : QDir::toNativeSeparators(dir + QStringLiteral("/Recovered"));
}

bool Session::openFileFromOutside(const QUrl &url)
{
    if (m_doc.placing())
        m_doc.endPlacement(true);
    if (m_doc.modified() && m_autosave) {
        const QString folder = QDir::fromNativeSeparators(recoveredFolder());
        if (!folder.isEmpty() && QDir().mkpath(folder)) {
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            const QString name = folder + QStringLiteral("/Recovered-%1.draw1")
                                              .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
            if (m_doc.save(&buffer) && writeAll(name, bytes)) {
                // keep the newest ten, so this folder cannot grow without limit
                QDir dir(folder);
                const QStringList old = dir.entryList({ QStringLiteral("Recovered-*.draw1") }, QDir::Files, QDir::Name | QDir::Reversed);
                for (int i = 10; i < old.size(); ++i)
                    dir.remove(old.at(i));
                emit message(tr("Your unsaved picture was kept in the Recovered folder (Settings shows where)."));
            }
        }
    }
    return openFile(url);
}

static bool writeAll(const QString &path, const QByteArray &bytes)
{
    if (path.contains(QStringLiteral("://"))) { // content:// etc: no atomic rename available
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        const bool ok = f.write(bytes) == bytes.size();
        f.close();
        return ok;
    }
    QSaveFile f(path); // writes to a temp file first, so a crash cannot corrupt the old one
    if (!f.open(QIODevice::WriteOnly))
        return false;
    if (f.write(bytes) != bytes.size()) {
        f.cancelWriting();
        return false;
    }
    return f.commit();
}

bool Session::saveFile(const QUrl &url)
{
    QString path = pathFor(url);
    if (path.isEmpty())
        return false;
    if (!path.contains(QStringLiteral("://")) && QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".draw1");
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!m_doc.save(&buffer) || !writeAll(path, bytes)) {
        emit message(tr("Saving failed. Check the folder is writable."));
        return false;
    }
    m_doc.setModified(false);
    setFile(path);
    const QImage &canvas = m_doc.compositeAsIs();
    const int xDpi = qRound(canvas.dotsPerMeterX() * 0.0254);
    const int yDpi = qRound(canvas.dotsPerMeterY() * 0.0254);
    const QString density = xDpi == yDpi ? QString::number(xDpi) : tr("%1 × %2").arg(xDpi).arg(yDpi);
    emit message(tr("Saved %1 × %2 pixels at %3 DPI.").arg(canvas.width()).arg(canvas.height()).arg(density));
    return true;
}

bool Session::saveCurrent()
{
    if (m_file.isEmpty())
        return false;
    return saveFile(m_file.contains(QStringLiteral("://")) ? QUrl(m_file) : QUrl::fromLocalFile(m_file));
}

bool Session::cancelGreyscale()
{
    if (!m_greyscaleBusy || !m_greyscaleTaskId || m_greyscaleCancelling) return false;
    m_greyscaleCancelling = true;
    if (!m_tasks.cancel(m_greyscaleTaskId)) { m_greyscaleCancelling = false; return false; }
    if (m_greyscaleBusy) {
        m_greyscaleStatus = m_patternActive ? tr("Cancelling pattern…") : tr("Cancelling greyscale conversion…");
        emit greyscaleStatusChanged();
    }
    return true;
}

QString Session::gridPreviewToken() const
{
    const int i = m_doc.activeIndex();
    const int id = i >= 0 && i < m_doc.layerCount() ? m_doc.layer(i).id : -1;
    return QStringLiteral("%1:%2:%3").arg(m_documentGeneration).arg(m_documentRevision).arg(id);
}
bool Session::createAdjustableGrid(int width, int height, int lineWidth, double angle, double wave, double period,
                                   const QColor &color, bool selectedArea)
{
    const int index = m_doc.activeIndex();
    if (m_greyscaleBusy || m_openRasterLoading || m_exportRasterBusy || m_doc.busy() || m_doc.editingMask()
        || m_doc.selectionModel().mode() != SelectionMode::None || index < 0 || index >= m_doc.layerCount()
        || !m_doc.layer(index).visible || m_doc.layer(index).lockAlpha
        || (selectedArea && !m_doc.selectionModel().active())) {
        emit message(tr("Select a visible unlocked paint layer and finish the current task. Select an area first if needed.")); return false;
    }
    if (width < 4 || width > 2048 || height < 4 || height > 2048 || lineWidth < 1 || lineWidth > qMin(width,height)/2
        || !std::isfinite(angle) || std::abs(angle) > 360 || !std::isfinite(wave) || std::abs(wave) > 512
        || !std::isfinite(period) || period < 20 || period > 4096 || !color.isValid()) {
        emit message(tr("Check the grid size and wave settings.")); return false;
    }
    m_doc.settle(); const Layer &layer = m_doc.layer(index);
    quint64 bytes = 0;
    if (!DocumentBudget::planeBytes(m_doc.size(), 4, &bytes) || bytes > (std::numeric_limits<quint64>::max() - 8ull*1024*1024)/4
        || quint64(m_doc.size().width()) * quint64(m_doc.size().height()) > 16ull*1024*1024) {
        emit message(tr("This picture is too large for the grid.")); return false;
    }
    try {
        auto ticket = std::make_shared<BudgetTicket>();
        if (m_resources.tryReserveWithDocument(0, bytes*4 + 8ull*1024*1024, documentMemoryBytes(), ticket.get()) != BudgetStatus::Granted) {
            emit message(tr("There is not enough memory for the grid.")); return false;
        }
        AdjustableGridOptions o; o.cellWidth = width; o.cellHeight = height; o.lineWidth = lineWidth;
        o.angleDegrees = angle; o.waveAmplitude = wave; o.wavePeriod = period; o.color = color;
        if (!adjustableGridWithinWorkLimit(m_doc.size(), o)) {
            emit message(tr("This grid is too detailed. Increase the spacing or wave size.")); return false;
        }
        const QImage source = layer.image, mask = selectedArea ? m_doc.selectionModel().maskSnapshot() : QImage();
        const int layerId = layer.id; const qint64 key = source.cacheKey();
        const quint64 generation = m_documentGeneration, revision = m_documentRevision;
        TaskSpec task; task.priority = TaskPriority::UserIo; task.generation = generation;
        task.run = [source, mask, o, ticket](const TaskContext &context, const ProgressCallback &) {
            AdjustableGridWorkResult grid;
            grid.status = renderAdjustableGrid(source, mask, o, grid.image, [&context] { return context.cancel.isCancellationRequested(); });
            TaskResult result; result.cancelled = grid.status == AdjustableGridStatus::Cancelled;
            result.succeeded = grid.status == AdjustableGridStatus::Succeeded; result.payload = std::move(grid); return result;
        };
        task.completed = [this, generation, revision, layerId, key](TaskResult result) {
            const bool cancelled = result.cancelled || m_greyscaleCancelling;
            m_greyscaleTaskId = 0; m_greyscaleBusy = false; m_greyscaleCancelling = false; m_patternActive = false;
            auto *grid = std::any_cast<AdjustableGridWorkResult>(&result.payload);
            if (cancelled) m_greyscaleStatus = tr("Grid cancelled.");
            else if (generation != m_documentGeneration || revision != m_documentRevision)
                m_greyscaleStatus = tr("The picture changed; the grid was not applied.");
            else if (!result.succeeded || !grid || !m_doc.applyPatternResult(layerId, key, grid->image))
                m_greyscaleStatus = tr("The grid could not be applied. Try larger spacing or a longer wave.");
            else m_greyscaleStatus = tr("Grid drawn. Use Undo to remove it.");
            emit greyscaleStatusChanged(); emit message(m_greyscaleStatus);
        };
        m_greyscaleTaskId = m_tasks.submit(std::move(task));
        if (!m_greyscaleTaskId) { emit message(tr("Could not start the grid.")); return false; }
        m_patternActive = true; m_greyscaleBusy = true; m_greyscaleCancelling = false;
        m_greyscaleStatus = tr("Drawing grid…"); emit greyscaleStatusChanged(); return true;
    } catch (const std::bad_alloc &) { emit message(tr("There is not enough memory for the grid.")); return false; }
}
bool Session::createCheckerSelection(int width, int height, bool reverse, bool selectedArea)
{
    if (m_greyscaleBusy || m_openRasterLoading || m_exportRasterBusy || m_doc.busy()
        || m_doc.selectionModel().mode() != SelectionMode::None || width < 1 || height < 1
        || width > 8192 || height > 8192 || (selectedArea && !m_doc.selectionModel().active())) {
        emit message(tr("Finish the current task and select an area first if needed.")); return false;
    }
    quint64 maskBytes = 0;
    if (!DocumentBudget::planeBytes(m_doc.size(), 1, &maskBytes) || maskBytes > 16ull * 1024 * 1024) {
        emit message(tr("This picture is too large for the checker selection.")); return false;
    }
    try {
        auto ticket = std::make_shared<BudgetTicket>();
        if (m_resources.tryReserveWithDocument(0, maskBytes * 4 + 8ull * 1024 * 1024, documentMemoryBytes(), ticket.get()) != BudgetStatus::Granted) {
            emit message(tr("There is not enough memory for the checker selection.")); return false;
        }
        const QSize size = m_doc.size();
        const QImage limit = selectedArea ? m_doc.selectionModel().maskSnapshot() : QImage();
        const quint64 generation = m_documentGeneration, revision = m_documentRevision;
        TaskSpec task; task.priority = TaskPriority::UserIo; task.generation = generation;
        task.run = [size, limit, width, height, reverse, ticket](const TaskContext &context, const ProgressCallback &) {
            CheckerWorkResult work;
            work.status = makeCheckerStencil(size, QSize(width, height), QPoint(), reverse, limit, work.mask,
                                              [&context] { return context.cancel.isCancellationRequested(); });
            TaskResult result; result.cancelled = work.status == CheckerStatus::Cancelled;
            result.succeeded = work.status == CheckerStatus::Succeeded; result.payload = std::move(work); return result;
        };
        task.completed = [this, generation, revision](TaskResult result) {
            const bool cancelled = result.cancelled || m_greyscaleCancelling;
            m_greyscaleTaskId = 0; m_greyscaleBusy = false; m_greyscaleCancelling = false; m_patternActive = false;
            auto *work = std::any_cast<CheckerWorkResult>(&result.payload);
            if (cancelled) m_greyscaleStatus = tr("Checker selection cancelled.");
            else if (generation != m_documentGeneration || revision != m_documentRevision)
                m_greyscaleStatus = tr("The picture changed; the selection was not applied.");
            else if (!result.succeeded || !work || !m_doc.applySelectionMask(work->mask))
                m_greyscaleStatus = tr("The checker selection could not be applied.");
            else m_greyscaleStatus = tr("Checks selected. Paint inside them; use Deselect when finished.");
            emit greyscaleStatusChanged(); emit message(m_greyscaleStatus);
        };
        m_greyscaleTaskId = m_tasks.submit(std::move(task));
        if (!m_greyscaleTaskId) { emit message(tr("Could not start the checker selection.")); return false; }
        m_patternActive = true; m_greyscaleBusy = true; m_greyscaleCancelling = false;
        m_greyscaleStatus = tr("Selecting checks…"); emit greyscaleStatusChanged(); return true;
    } catch (const std::bad_alloc &) { emit message(tr("There is not enough memory for the checker selection.")); return false; }
}
bool Session::createGridPatch(int style, int width, int height, int lineWidth, int sides, int gap,
                              const QColor &first, const QColor &second, const QColor &line, bool selectedArea)
{
    const int index = m_doc.activeIndex();
    if (m_greyscaleBusy || m_openRasterLoading || m_exportRasterBusy || m_doc.busy() || m_doc.editingMask()
        || m_doc.selectionModel().mode() != SelectionMode::None || index < 0 || index >= m_doc.layerCount()
        || !m_doc.layer(index).visible || m_doc.layer(index).lockAlpha
        || (selectedArea && !m_doc.selectionModel().active())) {
        emit message(tr("Select a visible unlocked paint layer and finish the current task. Select an area first if needed."));
        return false;
    }
    if (style < 0 || style > 4 || width < 2 || width > 8192 || height < 2 || height > 8192
        || lineWidth < 0 || lineWidth > qMin(width, height) / 2 || sides < 3 || sides > 12 || gap < 0
        || (style == 4 && gap >= qMin(width, height) - 1) || !first.isValid() || !second.isValid() || !line.isValid()) {
        emit message(tr("Check the piece size, line width and gap.")); return false;
    }
    m_doc.settle();
    const Layer &layer = m_doc.layer(index);
    quint64 bytes = 0;
    if (!DocumentBudget::planeBytes(m_doc.size(), 4, &bytes) || bytes > (std::numeric_limits<quint64>::max() - 8ull * 1024 * 1024) / 4
        || quint64(m_doc.size().width()) * quint64(m_doc.size().height()) > (style >= 3 ? 4ull : 16ull) * 1024 * 1024) {
        emit message(tr("This picture is too large for this pattern.")); return false;
    }
    try {
        auto ticket = std::make_shared<BudgetTicket>();
        if (m_resources.tryReserveWithDocument(0, bytes * 4 + 8ull * 1024 * 1024, documentMemoryBytes(), ticket.get()) != BudgetStatus::Granted) {
            emit message(tr("There is not enough memory for this pattern.")); return false;
        }
        GridPatchOptions options; options.style = static_cast<GridPatchStyle>(style);
        options.cellWidth = width; options.cellHeight = height; options.lineWidth = lineWidth;
        options.sides = sides; options.gap = gap; options.palette = {first, second}; options.lineColor = line;
        const QImage source = layer.image;
        const QImage mask = selectedArea ? m_doc.selectionModel().maskSnapshot() : QImage();
        const int layerId = layer.id; const qint64 key = source.cacheKey();
        const quint64 generation = m_documentGeneration, revision = m_documentRevision;
        TaskSpec task; task.priority = TaskPriority::UserIo; task.generation = generation;
        task.run = [source, mask, options, ticket](const TaskContext &context, const ProgressCallback &) {
            GridPatchWorkResult pattern;
            pattern.status = renderGridPatch(source, mask, options, pattern.image, [&context] { return context.cancel.isCancellationRequested(); });
            TaskResult result; result.cancelled = pattern.status == GridPatchStatus::Cancelled;
            result.succeeded = pattern.status == GridPatchStatus::Succeeded; result.payload = std::move(pattern); return result;
        };
        task.completed = [this, generation, revision, layerId, key](TaskResult result) {
            const bool cancelled = result.cancelled || m_greyscaleCancelling;
            m_greyscaleTaskId = 0; m_greyscaleBusy = false; m_greyscaleCancelling = false; m_patternActive = false;
            auto *pattern = std::any_cast<GridPatchWorkResult>(&result.payload);
            if (cancelled) m_greyscaleStatus = tr("Pattern cancelled.");
            else if (generation != m_documentGeneration || revision != m_documentRevision)
                m_greyscaleStatus = tr("The picture changed; the pattern was not applied.");
            else if (!result.succeeded || !pattern || !m_doc.applyPatternResult(layerId, key, pattern->image))
                m_greyscaleStatus = tr("The pattern could not be applied.");
            else m_greyscaleStatus = tr("Pattern painted. Use Undo to remove it.");
            emit greyscaleStatusChanged(); emit message(m_greyscaleStatus);
        };
        m_greyscaleTaskId = m_tasks.submit(std::move(task));
        if (!m_greyscaleTaskId) { emit message(tr("Could not start the pattern.")); return false; }
        m_patternActive = true; m_greyscaleBusy = true; m_greyscaleCancelling = false;
        m_greyscaleStatus = tr("Painting pattern…"); emit greyscaleStatusChanged(); return true;
    } catch (const std::bad_alloc &) { emit message(tr("There is not enough memory for this pattern.")); return false; }
}
bool Session::convertActiveLayerToGreyscale()
{
    const int index = m_doc.activeIndex();
    if (m_greyscaleBusy || m_openRasterLoading || m_exportRasterBusy || m_doc.busy()
        || m_doc.editingMask() || m_doc.selectionModel().active()
        || m_doc.selectionModel().mode() != SelectionMode::None
        || index < 0 || index >= m_doc.layerCount() || !m_doc.layer(index).visible) {
        emit message(tr("Finish the current task, clear the selection and select a visible paint layer."));
        return false;
    }
    m_doc.settle();
    const Layer &layer = m_doc.layer(index);
    quint64 planeBytes = 0;
    if (!DocumentBudget::planeBytes(m_doc.size(), 4, &planeBytes)
        || quint64(m_doc.size().width()) * quint64(m_doc.size().height()) > 16ull * 1024 * 1024
        || planeBytes > (std::numeric_limits<quint64>::max() - 8ull * 1024 * 1024) / 3) {
        emit message(tr("This picture is too large for greyscale conversion."));
        return false;
    }
    try {
        auto reservation = std::make_shared<BudgetTicket>();
        const quint64 required = planeBytes * 3 + 8ull * 1024 * 1024;
        if (m_resources.tryReserveWithDocument(0, required, documentMemoryBytes(), reservation.get()) != BudgetStatus::Granted) {
            emit message(tr("There is not enough available memory for greyscale conversion."));
            return false;
        }
        const QImage source = layer.image;
        const int layerId = layer.id;
        const qint64 imageKey = source.cacheKey();
        const quint64 generation = m_documentGeneration;
        const quint64 revision = m_documentRevision;
        TaskSpec task;
        task.priority = TaskPriority::UserIo;
        task.generation = generation;
        task.run = [source, reservation](const TaskContext &context, const ProgressCallback &) {
            GreyscaleWorkResult converted;
            converted.status = convertLayerToGreyscale(source, converted.image, converted.changed,
                                                        [&context] { return context.cancel.isCancellationRequested(); });
            TaskResult result;
            result.cancelled = converted.status == GreyscaleStatus::Cancelled;
            result.succeeded = converted.status == GreyscaleStatus::Succeeded;
            result.payload = std::move(converted);
            return result;
        };
        task.completed = [this, generation, revision, layerId, imageKey](TaskResult result) {
            const bool cancelled = result.cancelled || m_greyscaleCancelling;
            m_greyscaleTaskId = 0;
            m_greyscaleBusy = false;
            m_greyscaleCancelling = false;
            auto *converted = std::any_cast<GreyscaleWorkResult>(&result.payload);
            if (cancelled) {
                m_greyscaleStatus = tr("Greyscale conversion cancelled.");
            } else if (generation != m_documentGeneration || revision != m_documentRevision
                       || m_doc.busy() || m_doc.editingMask() || m_doc.selectionModel().active()
                       || m_doc.selectionModel().mode() != SelectionMode::None
                       || m_doc.activeIndex() < 0 || m_doc.activeIndex() >= m_doc.layerCount()
                       || m_doc.layer(m_doc.activeIndex()).id != layerId
                       || m_doc.layer(m_doc.activeIndex()).image.cacheKey() != imageKey) {
                m_greyscaleStatus = tr("The picture changed; greyscale conversion was not applied.");
            } else if (!result.succeeded || !converted || converted->status != GreyscaleStatus::Succeeded) {
                m_greyscaleStatus = tr("Greyscale conversion could not be completed.");
            } else if (!converted->changed) {
                m_greyscaleStatus = tr("This layer is already greyscale.");
            } else if (!m_doc.applyGreyscaleResult(layerId, imageKey, converted->image)) {
                m_greyscaleStatus = tr("The active layer changed; greyscale conversion was not applied.");
            } else {
                m_greyscaleStatus = tr("Layer converted to greyscale. Use Undo to restore colour.");
            }
            emit greyscaleStatusChanged();
            emit message(m_greyscaleStatus);
        };
        m_greyscaleTaskId = m_tasks.submit(std::move(task));
        if (!m_greyscaleTaskId) {
            emit message(tr("Could not start greyscale conversion."));
            return false;
        }
        m_greyscaleBusy = true;
        m_greyscaleCancelling = false;
        m_greyscaleStatus = tr("Converting the active layer to greyscale…");
        emit greyscaleStatusChanged();
        return true;
    } catch (const std::bad_alloc &) {
        emit message(tr("There is not enough memory to start greyscale conversion."));
        return false;
    }
}

bool Session::exportImage(const QUrl &url)
{
    QString path = pathFor(url);
    if (path.isEmpty())
        return false;
    QString suffix = QFileInfo(path).suffix().toLower();
    if (!path.contains(QStringLiteral("://")) && suffix.isEmpty()) {
        path += QStringLiteral(".png");
        suffix = QStringLiteral("png");
    }
    const bool jpeg = suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg");
    const bool bmp = suffix == QLatin1String("bmp");
    const bool tiff = suffix == QLatin1String("tif") || suffix == QLatin1String("tiff");
    if (!jpeg && !bmp && !tiff && suffix != QLatin1String("png") && suffix != QLatin1String("pdf")) {
        emit message(tr("Unsupported export format. Choose PNG, JPEG, BMP, TIFF or PDF."));
        return false;
    }
    QImage flat = m_doc.flattened(true);
    if (flat.isNull()) {
        emit message(tr("Export failed. There is not enough memory to prepare the picture."));
        return false;
    }
    if (suffix == QLatin1String("pdf")) {
        // Keep the physical size from the document and preserve the source pixels.
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        {
            QPdfWriter pdf(&buffer);
            pdf.setResolution(300);
            pdf.setCreator(QStringLiteral("Draw1 %1 - SarkCore Systems").arg(version()));
            pdf.setTitle(QFileInfo(m_file.isEmpty() ? path : m_file).completeBaseName());
            pdf.setPageSize(QPageSize(QSizeF(flat.width() * 1000.0 / flat.dotsPerMeterX(), flat.height() * 1000.0 / flat.dotsPerMeterY()), QPageSize::Millimeter,
                                      QString(), QPageSize::ExactMatch));
            pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
            QPainter p(&pdf);
            p.setRenderHint(QPainter::LosslessImageRendering);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(QRect(0, 0, pdf.width(), pdf.height()), flat);
        }
        if (bytes.size() < 64 || !writeAll(path, bytes)) {
            emit message(tr("Export failed. Check the folder is writable."));
            return false;
        }
        emit message(tr("Exported as PDF."));
        return true;
    }
    if (jpeg || bmp) { // Use an opaque white background for consistent flat exports.
        QImage opaque(flat.size(), QImage::Format_RGB32);
        if (opaque.isNull()) {
            emit message(tr("Export failed. There is not enough memory to prepare the picture."));
            return false;
        }
        opaque.setDotsPerMeterX(flat.dotsPerMeterX());
        opaque.setDotsPerMeterY(flat.dotsPerMeterY());
        opaque.fill(Qt::white);
        QPainter p(&opaque);
        p.drawImage(0, 0, flat);
        p.end();
        flat = opaque;
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    if (!flat.save(&buffer, jpeg ? "JPG" : (bmp ? "BMP" : (tiff ? "TIFF" : "PNG")), jpeg ? 92 : -1) || !writeAll(path, bytes)) {
        emit message(tr("Export failed. Check the folder is writable."));
        return false;
    }
    emit message(tr("Exported."));
    return true;
}

bool Session::importLayer(const QUrl &url)
{
    if (m_doc.placing())
        m_doc.endPlacement(true); // put down whatever was still floating first
    const QString path = pathFor(url);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && qint64(sz.width()) * sz.height() > qint64(16384) * 16384) {
        emit message(tr("That image is too large to add."));
        return false;
    }
    const QImage image = reader.read();
    QString name = QFileInfo(path).completeBaseName();
    if (name.isEmpty() || name.contains(QLatin1Char('%')) || name.contains(QLatin1Char(':')))
        name = tr("Image");
    if (image.isNull() || !m_doc.beginPlacement(image, name.left(40))) {
        emit message(m_doc.layerCount() >= Document::kMaxLayers ? tr("Layer limit reached (%1).").arg(Document::kMaxLayers)
                                                                 : tr("That file could not be added as an image."));
        return false;
    }
    setTool(Move);
    if (QFileInfo(path).suffix().compare(QStringLiteral("gif"), Qt::CaseInsensitive) == 0)
        emit message(tr("GIF added as a still image. Only the first frame is used."));
    return true;
}

bool Session::pasteImage()
{
    const QClipboard *clipboard = QGuiApplication::clipboard();
    const QImage image = clipboard ? clipboard->image() : QImage();
    if (image.isNull()) {
        emit message(tr("There is no picture on the clipboard."));
        return false;
    }
    if (m_doc.placing())
        m_doc.endPlacement(true);
    if (!m_doc.beginPlacement(image, tr("Pasted"))) {
        emit message(tr("Layer limit reached (%1).").arg(Document::kMaxLayers));
        return false;
    }
    setTool(Move);
    return true;
}

bool Session::transformActiveLayer()
{
    if (m_doc.placing())
        return true;
    if (!m_doc.beginLayerTransform()) {
        emit message(tr("There is nothing on this layer to resize (or the layer is hidden)."));
        return false;
    }
    return true;
}

QVariantList Session::meshPoints() const
{
    QVariantList result;
    for (const QPointF &point : m_doc.meshPoints()) result << point;
    return result;
}

bool Session::startMeshTransform(int pointsPerSide)
{
    if (m_doc.beginMeshTransform(pointsPerSide)) return true;
    emit message(tr("Mesh needs a visible, non-empty layer without a selection, mask or transparency lock. Large canvases are not supported yet."));
    return false;
}

bool Session::moveMeshPoint(int index, qreal x, qreal y)
{
    return m_doc.setMeshPoint(index, QPointF(x, y));
}

void Session::setPlacement(qreal centerX, qreal centerY, qreal scale, qreal rotationDegrees)
{
    m_doc.setPlacement(QPointF(centerX, centerY), scale, rotationDegrees, m_doc.placementFlipH(), m_doc.placementFlipV());
}

void Session::flipPlacement(bool horizontally)
{
    m_doc.setPlacement(m_doc.placementCenter(), m_doc.placementScale(), m_doc.placementRotation(),
                       horizontally ? !m_doc.placementFlipH() : m_doc.placementFlipH(),
                       horizontally ? m_doc.placementFlipV() : !m_doc.placementFlipV());
}

void Session::fitPlacement()
{
    if (!m_doc.placing())
        return;
    const QSizeF src = m_doc.placementSourceSize();
    const double rad = m_doc.placementRotation() * 3.14159265358979323846 / 180.0;
    // size of the rotated image's outer box at scale 1
    const double w = std::abs(src.width() * std::cos(rad)) + std::abs(src.height() * std::sin(rad));
    const double h = std::abs(src.width() * std::sin(rad)) + std::abs(src.height() * std::cos(rad));
    const double scale = std::min(m_doc.size().width() / w, m_doc.size().height() / h);
    m_doc.setPlacement(QPointF(m_doc.size().width() / 2.0, m_doc.size().height() / 2.0), scale, m_doc.placementRotation(),
                       m_doc.placementFlipH(), m_doc.placementFlipV());
}

void Session::resetPlacement()
{
    m_doc.setPlacement(m_doc.placementCenter(), 1.0, 0.0, false, false);
}

void Session::commitPlacement()
{
    const bool placed = m_doc.placing();
    m_doc.endPlacement(true);
    if (placed && m_tool == Move)
        returnToBrush();
}

void Session::cancelPlacement()
{
    const bool mesh = m_doc.meshTransforming();
    m_doc.endPlacement(false);
    if (mesh) returnToBrush();
}

QString Session::autosavePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return dir.isEmpty() ? QString() : dir + QStringLiteral("/autosave.draw1");
}

void Session::saveAutosave()
{
    if (!m_autosave || !m_autosaveStale)
        return;
    const QString path = autosavePath();
    if (path.isEmpty())
        return;
    m_autosaveStale = false;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QDataStream meta(&buffer);
    meta.setVersion(QDataStream::Qt_6_0);
    meta << m_file << m_doc.modified();
    if (m_doc.save(&buffer))
        writeAll(path, bytes);
}

bool Session::discardAutosave()
{
    const QString path = autosavePath();
    if (path.isEmpty()) {
        emit message(tr("Could not locate Draw1's recovery file. The picture was kept open."));
        return false;
    }
    if (QFile::exists(path) && !QFile::remove(path)) {
        emit message(tr("Could not clear Draw1's recovery file. The picture was kept open."));
        return false;
    }
    // aboutToQuit calls saveAutosave(); do not recreate work the user explicitly discarded.
    m_autosaveStale = false;
    return true;
}

bool Session::restoreAutosave()
{
    if (!m_autosave)
        return false;
    QFile file(autosavePath());
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QDataStream meta(&file);
    meta.setVersion(QDataStream::Qt_6_0);
    QString name;
    bool modified = false;
    meta >> name >> modified;
    if (meta.status() != QDataStream::Ok || !m_doc.load(&file))
        return false;
    advanceDocumentGeneration();
    m_doc.setModified(modified);
    setFile(name);
    m_autosaveStale = false;
    emit documentReplaced();
    return true;
}
