// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QAbstractListModel>
#include <QVector>

namespace draw1 {
class Document;
}

// Layer list for the Layer Editor. Row 0 is the TOP layer.
class LayerModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles { IdRole = Qt::UserRole + 1, NameRole, VisibleRole, OpacityRole, BlendRole, LockRole, ActiveRole, ThumbRole,
                 ClippedRole, HasMaskRole, MaskThumbRole };

    explicit LayerModel(draw1::Document *doc, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int indexForRow(int row) const;

private slots:
    void refresh();

private:
    draw1::Document *m_doc;
    QVector<int> m_ids;
};
