// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
#pragma once
#include <QImage>
#include <QQuickPaintedItem>
#include <QThread>
#include <QUrl>

class PaperCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QSize pixels READ pixels NOTIFY changed)
    Q_PROPERTY(int dpi READ dpi NOTIFY changed)
    Q_PROPERTY(QString sheet READ sheet NOTIFY changed)
    Q_PROPERTY(bool horizontal READ horizontal NOTIFY changed)
    Q_PROPERTY(bool modified READ modified NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
    struct Stroke {
        QColor ink;
        int width;
        QList<QPoint> points;
    };
    PaperCanvas() = default;
    ~PaperCanvas() override;
    QSize pixels() const;
    int dpi() const { return m_dpi; }
    QString sheet() const { return m_sheet; }
    bool horizontal() const { return m_horizontal; }
    bool modified() const { return m_count != m_saved; }
    bool canUndo() const { return m_count > 0; }
    bool canRedo() const { return m_count < m_strokes.size(); }
    bool busy() const { return m_worker != nullptr; }
    Q_INVOKABLE bool start(const QString& paper, int resolution, bool horizontal = false);
    Q_INVOKABLE void begin(QPointF view, QColor ink, int penWidth);
    Q_INVOKABLE void extend(QPointF view);
    Q_INVOKABLE void end() { m_drawing = false; }
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void fit();
    Q_INVOKABLE void zoomAt(QPointF view, double factor);
    Q_INVOKABLE void pan(QPointF delta);
    Q_INVOKABLE bool save(const QUrl& url);
    Q_INVOKABLE bool load(const QUrl& url);
    Q_INVOKABLE void printSheet();
    Q_INVOKABLE bool nativePrintAvailable() const;
    Q_INVOKABLE bool printPdf(const QUrl& url);
    void paint(QPainter* p) override;
signals:
    void changed();
    void result(const QString& message);

private:
    qreal scale() const;
    QPointF origin() const;
    QPoint native(QPointF view) const;
    QString m_sheet = QStringLiteral("A3");
    int m_dpi = 300;
    bool m_horizontal = false;
    QList<Stroke> m_strokes;
    qsizetype m_pointCount = 0;
    int m_count = 0, m_saved = 0;
    bool m_drawing = false;
    qreal m_zoom = 1;
    QPointF m_pan;
    QImage m_preview;
    int m_cachedStroke = 0;
    int m_cachedPoints = 0;
    bool m_rebuildPreview = true;
    QThread* m_worker = nullptr;
};
