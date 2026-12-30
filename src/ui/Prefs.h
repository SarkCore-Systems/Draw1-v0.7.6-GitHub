// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QObject>
#include <QSettings>
#include <QVariant>

#include <memory>

// User preferences, kept in a plain settings.ini file in the app's config folder
// (no registry). The interface reads and writes them through this object.
class Prefs : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY accentChanged)
    Q_PROPERTY(bool restoreSession READ restoreSession WRITE setRestoreSession NOTIFY optionsChanged)
    Q_PROPERTY(bool startFullScreen READ startFullScreen WRITE setStartFullScreen NOTIFY optionsChanged)
    Q_PROPERTY(bool showBrushOutline READ showBrushOutline WRITE setShowBrushOutline NOTIFY optionsChanged)
    Q_PROPERTY(QString filePath READ filePath CONSTANT)

public:
    explicit Prefs(const QString &iniFile = QString(), QObject *parent = nullptr);
    ~Prefs() override;

    QString theme() const;
    void setTheme(const QString &name);
    QString accent() const;
    void setAccent(const QString &name);
    bool restoreSession() const;
    void setRestoreSession(bool on);
    bool startFullScreen() const;
    void setStartFullScreen(bool on);
    bool showBrushOutline() const;
    void setShowBrushOutline(bool on);
    QString filePath() const;

    // free-form storage for the interface (panel positions and visibility)
    Q_INVOKABLE QVariant value(const QString &key, const QVariant &fallback = QVariant()) const;
    Q_INVOKABLE bool flag(const QString &key, bool fallback) const;
    Q_INVOKABLE void setValue(const QString &key, const QVariant &value);
    Q_INVOKABLE void resetLayout();
    Q_INVOKABLE void sync();

signals:
    void themeChanged();
    void accentChanged();
    void optionsChanged();
    void layoutReset();

private:
    static bool validKey(const QString &key);
    std::unique_ptr<QSettings> m_settings;
};
