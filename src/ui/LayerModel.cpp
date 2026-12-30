// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "LayerModel.h"

#include "core/Document.h"

using namespace draw1;

LayerModel::LayerModel(Document *doc, QObject *parent) : QAbstractListModel(parent), m_doc(doc)
{
    connect(doc, &Document::layersChanged, this, &LayerModel::refresh);
    connect(doc, &Document::activeChanged, this, &LayerModel::refresh);
    refresh();
}

int LayerModel::indexForRow(int row) const
{
    return m_doc->layerCount() - 1 - row;
}

int LayerModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_ids.size());
}

QVariant LayerModel::data(const QModelIndex &index, int role) const
{
    const int i = indexForRow(index.row());
    if (!index.isValid() || i < 0 || i >= m_doc->layerCount())
        return QVariant();
    const Layer &l = m_doc->layer(i);
    switch (role) {
    case IdRole: return l.id;
    case NameRole: return l.name;
    case VisibleRole: return l.visible;
    case OpacityRole: return l.opacity;
    case BlendRole: return int(l.blend);
    case LockRole: return l.lockAlpha;
    case ActiveRole: return i == m_doc->activeIndex();
    case ThumbRole: return QStringLiteral("image://layerthumb/%1/%2").arg(l.id).arg(l.revision);
    case ClippedRole: return m_doc->clipBase(i) >= 0;
    case HasMaskRole: return !l.mask.isNull();
    case MaskThumbRole: return QStringLiteral("image://layerthumb/%1/%2/mask").arg(l.id).arg(l.revision);
    default: return QVariant();
    }
}

QHash<int, QByteArray> LayerModel::roleNames() const
{
    return { { IdRole, "layerId" },     { NameRole, "name" },   { VisibleRole, "layerVisible" },
             { OpacityRole, "layerOpacity" }, { BlendRole, "blend" }, { LockRole, "lockAlpha" },
             { ActiveRole, "active" },  { ThumbRole, "thumb" },  { ClippedRole, "clipped" },
             { HasMaskRole, "hasMask" }, { MaskThumbRole, "maskThumb" } };
}

void LayerModel::refresh()
{
    QVector<int> ids;
    for (int row = 0; row < m_doc->layerCount(); ++row)
        ids.push_back(m_doc->layer(indexForRow(row)).id);
    if (ids == m_ids) {
        if (!m_ids.isEmpty())
            emit dataChanged(index(0), index(int(m_ids.size()) - 1));
        return;
    }
    beginResetModel();
    m_ids = ids;
    endResetModel();
}
