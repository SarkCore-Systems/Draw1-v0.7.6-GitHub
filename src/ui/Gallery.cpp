// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "Gallery.h"

#include "core/Document.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QPainter>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

GalleryModel::GalleryModel(QObject *parent) : QAbstractListModel(parent) {}

int GalleryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_entries.size());
}

QVariant GalleryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return QVariant();
    const Entry &e = m_entries[index.row()];
    switch (role) {
    case UrlRole: return QUrl::fromLocalFile(e.path);
    case NameRole: return e.name;
    case WhenRole: return QLocale().toString(e.modified, QLocale::ShortFormat);
    case ThumbRole:
        // the date and size are part of the address: a changed picture gets a new thumbnail
        return QStringLiteral("image://gallery/%1/%2-%3")
            .arg(QString::fromLatin1(QUrl::toPercentEncoding(e.path)))
            .arg(e.modified.toMSecsSinceEpoch())
            .arg(e.size);
    case KindRole: return e.path.endsWith(QLatin1String(".draw1"), Qt::CaseInsensitive) ? QStringLiteral("draw1") : QStringLiteral("image");
    default: return QVariant();
    }
}

QHash<int, QByteArray> GalleryModel::roleNames() const
{
    return { { UrlRole, "url" }, { NameRole, "name" }, { WhenRole, "when" }, { ThumbRole, "thumb" }, { KindRole, "kind" } };
}

void GalleryModel::setFolder(const QString &folder)
{
    if (folder == m_folder)
        return;
    m_folder = folder;
    emit folderChanged();
    refresh();
}

void GalleryModel::refresh()
{
    beginResetModel();
    m_entries.clear();
    if (!m_folder.isEmpty()) {
        QDir dir(m_folder);
        const QFileInfoList files = dir.entryInfoList({ QStringLiteral("*.draw1"), QStringLiteral("*.png"), QStringLiteral("*.jpg"),
                                                        QStringLiteral("*.jpeg") },
                                                      QDir::Files | QDir::Readable, QDir::Time);
        for (const QFileInfo &f : files) {
            if (m_entries.size() >= 500) // a gallery, not a file browser
                break;
            m_entries.push_back({ f.absoluteFilePath(), f.completeBaseName(), f.lastModified(), f.size() });
        }
    }
    endResetModel();
    emit countChanged();
}

// ---------------------------------------------------------------------------

GalleryThumbProvider::GalleryThumbProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
{
}

QImage GalleryThumbProvider::makeThumbnail(const QString &path, int longSide)
{
    QImage picture;
    if (path.endsWith(QLatin1String(".draw1"), Qt::CaseInsensitive)) {
        QFile file(path);
        if (file.size() > qint64(1024) * 1024 * 1024 || !file.open(QIODevice::ReadOnly))
            return QImage();
        draw1::Document doc;
        if (!doc.load(&file))
            return QImage();
        picture = doc.flattened(true);
    } else {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize s = reader.size();
        if (s.isValid() && (s.width() > longSide || s.height() > longSide))
            reader.setScaledSize(s.scaled(QSize(longSide * 2, longSide * 2), Qt::KeepAspectRatio));
        picture = reader.read();
    }
    if (picture.isNull())
        return QImage();
    return picture.scaled(QSize(longSide, longSide), Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

QImage GalleryThumbProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString path = QUrl::fromPercentEncoding(id.section(QLatin1Char('/'), 0, 0).toLatin1());
    const QString stamp = id.section(QLatin1Char('/'), 1, 1);
    const int longSide = std::clamp(std::max(requestedSize.width(), requestedSize.height()), 64, 512);
    QImage out;
    if (QFileInfo(path).isFile()) {
        const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/gallery");
        const QByteArray key = QCryptographicHash::hash((path + QLatin1Char('|') + stamp + QLatin1Char('|') + QString::number(longSide)).toUtf8(),
                                                        QCryptographicHash::Sha1).toHex();
        const QString cached = cacheDir + QLatin1Char('/') + QString::fromLatin1(key) + QStringLiteral(".png");
        if (!out.load(cached)) {
            out = makeThumbnail(path, longSide);
            if (!out.isNull() && QDir().mkpath(cacheDir))
                out.save(cached, "PNG");
        }
    }
    if (out.isNull()) { // unreadable: a plain grey card rather than nothing
        out = QImage(longSide, longSide * 3 / 4, QImage::Format_ARGB32_Premultiplied);
        out.fill(QColor("#9aa0a8"));
    }
    if (size)
        *size = out.size();
    return out;
}
