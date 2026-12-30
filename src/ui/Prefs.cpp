// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "Prefs.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

Prefs::Prefs(const QString &iniFile, QObject *parent) : QObject(parent)
{
    QString path = iniFile;
    if (path.isEmpty()) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        QDir().mkpath(dir);
        path = dir + QStringLiteral("/settings.ini");
    }
    m_settings = std::make_unique<QSettings>(path, QSettings::IniFormat);
}

Prefs::~Prefs()
{
    m_settings->sync();
}

QString Prefs::filePath() const
{
    return QDir::toNativeSeparators(m_settings->fileName());
}

// Keys come from the interface; keep them to a safe, boring alphabet.
bool Prefs::validKey(const QString &key)
{
    if (key.isEmpty() || key.size() > 80)
        return false;
    for (const QChar c : key) {
        if (!(c.isLetterOrNumber() || c == QLatin1Char('/') || c == QLatin1Char('_') || c == QLatin1Char('-')))
            return false;
    }
    return true;
}

QString Prefs::theme() const
{
    return m_settings->value(QStringLiteral("appearance/theme"), QStringLiteral("graphite")).toString();
}

void Prefs::setTheme(const QString &name)
{
    if (name == theme() || !validKey(name))
        return;
    m_settings->setValue(QStringLiteral("appearance/theme"), name);
    emit themeChanged();
}

QString Prefs::accent() const
{
    return m_settings->value(QStringLiteral("appearance/accent"), QStringLiteral("amber")).toString();
}

void Prefs::setAccent(const QString &name)
{
    if (name == accent() || !validKey(name))
        return;
    m_settings->setValue(QStringLiteral("appearance/accent"), name);
    emit accentChanged();
}

bool Prefs::restoreSession() const
{
    return m_settings->value(QStringLiteral("general/restoreSession"), true).toBool();
}

void Prefs::setRestoreSession(bool on)
{
    if (on == restoreSession())
        return;
    m_settings->setValue(QStringLiteral("general/restoreSession"), on);
    emit optionsChanged();
}

bool Prefs::startFullScreen() const
{
    return m_settings->value(QStringLiteral("general/startFullScreen"), false).toBool();
}

void Prefs::setStartFullScreen(bool on)
{
    if (on == startFullScreen())
        return;
    m_settings->setValue(QStringLiteral("general/startFullScreen"), on);
    emit optionsChanged();
}

bool Prefs::showBrushOutline() const
{
    return m_settings->value(QStringLiteral("general/showBrushOutline"), true).toBool();
}

void Prefs::setShowBrushOutline(bool on)
{
    if (on == showBrushOutline())
        return;
    m_settings->setValue(QStringLiteral("general/showBrushOutline"), on);
    emit optionsChanged();
}

QVariant Prefs::value(const QString &key, const QVariant &fallback) const
{
    if (!validKey(key))
        return fallback;
    return m_settings->value(key, fallback);
}

// Booleans come back from an .ini file as the text "true" / "false"; this
// returns a real bool so the interface cannot mistake "false" for true.
bool Prefs::flag(const QString &key, bool fallback) const
{
    if (!validKey(key))
        return fallback;
    return m_settings->value(key, fallback).toBool();
}

void Prefs::setValue(const QString &key, const QVariant &value)
{
    if (!validKey(key))
        return;
    m_settings->setValue(key, value);
}

void Prefs::resetLayout()
{
    m_settings->remove(QStringLiteral("layout"));
    m_settings->remove(QStringLiteral("panels"));
    emit layoutReset();
}

void Prefs::sync()
{
    m_settings->sync();
}
