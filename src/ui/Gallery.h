// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QQuickImageProvider>
#include <QVector>

// The pictures in the gallery folder (newest first): Draw1 pictures and plain images.
class GalleryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
public:
    enum Roles { UrlRole = Qt::UserRole + 1, NameRole, WhenRole, ThumbRole, KindRole };

    explicit GalleryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString folder() const { return m_folder; }
    void setFolder(const QString &folder);
    Q_INVOKABLE void refresh();

signals:
    void countChanged();
    void folderChanged();

private:
    struct Entry {
        QString path;
        QString name;
        QDateTime modified;
        qint64 size = 0;
    };
    QString m_folder;
    QVector<Entry> m_entries;
};

// image://gallery/<percent-encoded path>/<anything>
// Thumbnails are made on a background thread and kept on disk, so the gallery opens fast.
class GalleryThumbProvider : public QQuickImageProvider
{
public:
    GalleryThumbProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    static QImage makeThumbnail(const QString &path, int longSide);
};
