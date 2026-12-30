// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//

#pragma once

#include "app/InAppTaskCoordinator.h"

#include <QColor>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

class Prefs;

class ColourWorkspace final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QStringList toolOrder READ toolOrder NOTIFY layoutChanged)
    Q_PROPERTY(QStringList hiddenTools READ hiddenTools NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList palettes READ palettes NOTIFY palettesChanged)
    Q_PROPERTY(int activeIndex READ activeIndex WRITE setActiveIndex NOTIFY activeIndexChanged)
    Q_PROPERTY(bool importing READ importing NOTIFY importingChanged)

public:
    explicit ColourWorkspace(Prefs *prefs, QObject *parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    QStringList toolOrder() const { return m_order; }
    QStringList hiddenTools() const { return m_hidden; }
    QVariantList palettes() const;
    int activeIndex() const { return m_active; }
    void setActiveIndex(int index);
    bool importing() const { return m_importId != 0; }

    Q_INVOKABLE void setToolShown(const QString &tool, bool shown);
    Q_INVOKABLE void moveTool(const QString &tool, int to, bool showOnDrop = false);
    Q_INVOKABLE void resetTools();
    Q_INVOKABLE void addPalette();
    Q_INVOKABLE void renamePalette(const QString &name);
    Q_INVOKABLE void removePalette();
    Q_INVOKABLE void addSwatch(const QColor &colour);
    Q_INVOKABLE void removeSwatch(int index);
    Q_INVOKABLE void importReference(const QUrl &url);

signals:
    void enabledChanged();
    void layoutChanged();
    void palettesChanged();
    void activeIndexChanged();
    void importingChanged();
    void message(const QString &text);

private:
    struct Palette {
        QString name;
        QStringList swatches;
    };
    void load();
    void saveTools();
    void savePalettes();
    void appendPalette(const QString &name, const QStringList &swatches = {});

    Prefs *m_prefs;
    bool m_enabled = true;
    QStringList m_order;
    QStringList m_hidden;
    QList<Palette> m_palettes;
    int m_active = -1;
    draw1::TaskId m_importId = 0;
    draw1::InAppTaskCoordinator m_worker{1, 1};
};
