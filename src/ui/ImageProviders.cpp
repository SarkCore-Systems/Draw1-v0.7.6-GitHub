// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ImageProviders.h"

#include "Session.h"
#include "core/BrushEngine.h"
#include "core/Document.h"

#include <QHash>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace draw1;

// ---------------------------------------------------------------------------
// icons: tiny path language on a 24 x 24 grid
//   M x y | L x y | H x | V y | C x1 y1 x2 y2 x y | Q x1 y1 x y | Z
//   O cx cy r (circle) | E cx cy rx ry (ellipse) | R x y w h r (round rect)
//   f = fill the shapes that follow, n = back to outline only
// ---------------------------------------------------------------------------

namespace {

const QHash<QString, QString> &iconTable()
{
    static const QHash<QString, QString> t = {
        { "undo", "M9 14 L4 9 L9 4 M4 9 H14 C17.9 9 20 11.5 20 14.5 C20 17.5 17.9 20 14.5 20 H11" },
        // a panel leaving the window / coming back into it
        { "popout", "M14 4 H20 V10 M20 4 L11 13 M18 14 V19 C18 19.6 17.6 20 17 20 H5 C4.4 20 4 19.6 4 19 V7 C4 6.4 4.4 6 5 "
                    "6 H10" },
        { "dock", "M17 13 H11 V7 M11 13 L20 4 M18 15 V19 C18 19.6 17.6 20 17 20 H5 C4.4 20 4 19.6 4 19 V7 C4 6.4 4.4 6 5 6 "
                  "H9" },
        { "redo", "M15 14 L20 9 L15 4 M20 9 H10 C6.1 9 4 11.5 4 14.5 C4 17.5 6.1 20 9.5 20 H13" },
        { "brush", "M20.5 3.5 L10.5 13.5 M8.5 13 C6.6 13 5.5 14.4 5.5 16 C5.5 17.8 4.6 18.8 3 19.4 C6.8 21 11.5 19.6 "
                   "11.5 15.6 C11.5 14.2 10.2 13 8.5 13 Z" },
        { "eraser", "M4 15 L13 6 C13.8 5.2 15 5.2 15.8 6 L19.5 9.7 C20.3 10.5 20.3 11.7 19.5 12.5 L12.5 19.5 H7.5 L4 "
                    "16 C3.7 15.7 3.7 15.3 4 15 Z M9 10 L15.5 16.5 M12.5 19.5 H20" },
        { "fill", "M10 3.5 L18.5 12 L12 18.5 C11.2 19.3 9.9 19.3 9.1 18.5 L4.5 13.9 C3.7 13.1 3.7 11.8 4.5 11 Z M5 "
                  "12.5 H18 f M20 15.5 C20 15.5 18.5 17.5 18.5 18.7 C18.5 19.6 19.2 20.3 20 20.3 C20.8 20.3 21.5 19.6 "
                  "21.5 18.7 C21.5 17.5 20 15.5 20 15.5 Z" },
        { "picker", "M15.5 4.5 C16.6 3.4 18.4 3.4 19.5 4.5 C20.6 5.6 20.6 7.4 19.5 8.5 L17.5 10.5 L13.5 6.5 Z M12.5 "
                    "7.5 L16.5 11.5 M14 9 L5.5 17.5 L4.5 19.5 L6.5 18.5 L15 10" },
        { "line", "M5.5 18.5 L18.5 5.5 f O 5 19 1.5 O 19 5 1.5" },
        { "rect", "R 4 6 16 12 1.5" },
        { "triangle", "M12 4 L21 20 H3 Z" },
        { "ellipse", "E 12 12 8.5 6.5" },
        { "move", "M12 3 V21 M3 12 H21 M12 3 L9 6 M12 3 L15 6 M12 21 L9 18 M12 21 L15 18 M3 12 L6 9 M3 12 L6 15 M21 "
                  "12 L18 9 M21 12 L18 15" },
        { "hand", "M8 12 V6.5 C8 5.7 8.7 5 9.5 5 C10.3 5 11 5.7 11 6.5 V11 M11 10.5 V5 C11 4.2 11.7 3.5 12.5 3.5 C13.3 "
                  "3.5 14 4.2 14 5 V11 M14 10.5 V6 C14 5.2 14.7 4.5 15.5 4.5 C16.3 4.5 17 5.2 17 6 V12 M17 11.5 V8.5 "
                  "C17 7.7 17.7 7 18.5 7 C19.3 7 20 7.7 20 8.5 V15 C20 18.3 17.3 21 14 21 H12.5 C10.6 21 9 20.1 7.9 "
                  "18.6 L4.6 13.9 C4.1 13.2 4.3 12.3 5 11.8 C5.7 11.3 6.6 11.5 7.1 12.1 L8 13.3" },
        { "symx", "M12 3 V21 M9 7.5 L4.5 12 L9 16.5 Z M15 7.5 L19.5 12 L15 16.5 Z" },
        { "symy", "M3 12 H21 M7.5 9 L12 4.5 L16.5 9 Z M7.5 15 L12 19.5 L16.5 15 Z" },
        { "steady", "M4 17.5 C9 17.5 9.5 7 19 7 f O 19.5 7 1.8 n M4 12 L5.5 9.5 L7 12.5 L8.5 10" },
        { "layers", "M12 4 L20 8.5 L12 13 L4 8.5 Z M4 12.5 L12 17 L20 12.5 M4 16 L12 20.5 L20 16" },
        { "color", "O 12 12 8.5 f O 8.8 9.6 1.4 O 14.6 8.6 1.4 O 8.4 14.4 1.4" },
        { "menu", "M4 7 H20 M4 12 H20 M4 17 H20" },
        { "new", "M7 3.5 H14 L18.5 8 V19 C18.5 19.8 17.8 20.5 17 20.5 H7 C6.2 20.5 5.5 19.8 5.5 19 V5 C5.5 4.2 6.2 3.5 "
                 "7 3.5 Z M14 3.5 V8 H18.5 M12 11 V17 M9 14 H15" },
        { "open", "M3.5 7 C3.5 6.2 4.2 5.5 5 5.5 H9.5 L11.5 7.5 H19 C19.8 7.5 20.5 8.2 20.5 9 V17.5 C20.5 18.3 19.8 19 "
                  "19 19 H5 C4.2 19 3.5 18.3 3.5 17.5 Z" },
        { "save", "M5 4 H16 L20 8 V19 C20 19.6 19.6 20 19 20 H5 C4.4 20 4 19.6 4 19 V5 C4 4.4 4.4 4 5 4 Z M8 4 V9 H15 "
                  "V4 M7.5 20 V14 H16.5 V20" },
        { "export", "M12 15 V4 M12 4 L8 8 M12 4 L16 8 M5 14 V18.5 C5 19.3 5.7 20 6.5 20 H17.5 C18.3 20 19 19.3 19 18.5 "
                    "V14" },
        { "import", "M12 4 V15 M12 15 L8 11 M12 15 L16 11 M5 14 V18.5 C5 19.3 5.7 20 6.5 20 H17.5 C18.3 20 19 19.3 19 "
                    "18.5 V14" },
        { "plus", "M12 5 V19 M5 12 H19" },
        { "trash", "M4.5 7 H19.5 M9.5 7 V4.5 H14.5 V7 M6.5 7 L7.5 20 H16.5 L17.5 7 M10 10.5 V16.5 M14 10.5 V16.5" },
        { "duplicate", "R 8.5 8.5 11.5 11.5 2 M5.5 15.5 H5 C4.4 15.5 4 15.1 4 14.5 V5 C4 4.4 4.4 4 5 4 H14.5 C15.1 4 "
                       "15.5 4.4 15.5 5 V5.5" },
        { "merge", "M12 4 V14 M12 14 L8 10 M12 14 L16 10 M4 19.5 H20" },
        { "up", "M12 19 V5 M12 5 L6 11 M12 5 L18 11" },
        { "down", "M12 5 V19 M12 19 L6 13 M12 19 L18 13" },
        { "eye", "M2.5 12 C5 7.5 8.3 5.5 12 5.5 C15.7 5.5 19 7.5 21.5 12 C19 16.5 15.7 18.5 12 18.5 C8.3 18.5 5 16.5 "
                 "2.5 12 Z O 12 12 3" },
        { "eyeoff", "M2.5 12 C5 7.5 8.3 5.5 12 5.5 C15.7 5.5 19 7.5 21.5 12 C19 16.5 15.7 18.5 12 18.5 C8.3 18.5 5 "
                    "16.5 2.5 12 Z M4.5 4.5 L19.5 19.5" },
        { "lock", "R 5.5 10.5 13 10 2 M8.5 10.5 V8 C8.5 6 10 4.5 12 4.5 C14 4.5 15.5 6 15.5 8 V10.5" },
        { "unlock", "R 5.5 10.5 13 10 2 M8.5 10.5 V8 C8.5 6 10 4.5 12 4.5 C13.6 4.5 14.9 5.5 15.3 6.9" },
        { "fit", "M4 9 V4 H9 M15 4 H20 V9 M20 15 V20 H15 M9 20 H4 V15" },
        { "rotl", "M5 5 V10 H10 M5.5 10 C6.5 7 9 5 12 5 C16 5 19 8 19 12 C19 16 16 19 12 19 C9 19 6.5 17.3 5.5 14.5" },
        { "rotr", "M19 5 V10 H14 M18.5 10 C17.5 7 15 5 12 5 C8 5 5 8 5 12 C5 16 8 19 12 19 C15 19 17.5 17.3 18.5 14.5" },
        { "zoomin", "O 10.5 10.5 6.5 M15.5 15.5 L20.5 20.5 M10.5 7.5 V13.5 M7.5 10.5 H13.5" },
        { "zoomout", "O 10.5 10.5 6.5 M15.5 15.5 L20.5 20.5 M7.5 10.5 H13.5" },
        { "panels", "R 3.5 4.5 17 15 2 M3.5 9 H20.5 M9 9 V19.5" },
        { "close", "M6 6 L18 18 M18 6 L6 18" },
        { "check", "M5 12.5 L10 17.5 L19 6.5" },
        { "pen", "M4 20 L5.2 15.5 L16 4.7 C16.8 3.9 18.1 3.9 18.9 4.7 L19.3 5.1 C20.1 5.9 20.1 7.2 19.3 8 L8.5 18.8 Z "
                 "M14.5 6.2 L17.8 9.5" },
        { "reference", "R 2.5 5 14 12 1.5 M4 15 L8 10 L12 14 M17 16 L20.5 20 M20.5 20 L22 18.5 M16 14 L19 11 L22 14 L19 17 Z" },
        { "image", "R 4 5 16 14 2 M4.5 16 L9 11.5 L13 15.5 L16 12.5 L19.5 16 f O 15.5 9.3 1.3" },
        { "chevron", "M6 9 L12 15 L18 9" },
        { "chevronup", "M6 15 L12 9 L18 15" },
        // the toolbar turning between lying flat and standing upright
        { "orient", "R 3 15 12 5 1.5 R 16 3 5 12 1.5 M5 12 C5 7.5 7.5 5 12 5 M12 5 L10 3 M12 5 L10 7" },
        // a centre pin, and the same pin held fast
        { "pin", "O 12 9.5 4.5 M12 14 V21 f O 12 9.5 1.6" },
        // two screens side by side
        { "screens", "R 2.5 5 9.5 7.5 1 R 13 5 8.5 7.5 1 M7.2 12.5 V16 M17.2 12.5 V16 M4.5 16 H10 M14.7 16 H19.7" },
        // a pointed finish: a stroke tapering to its end
        { "taper", "f M3 10 C9 9 14 10.5 21 12 C14 13.5 9 15 3 14 Z" },
        { "radial", "O 12 12 8 M12 4 V20 M4 12 H20 M6.3 6.3 L17.7 17.7 M17.7 6.3 L6.3 17.7" },
        { "perspective", "M2 9.5 H22 M12 9.5 L3 21 M12 9.5 L8.5 21 M12 9.5 L15.5 21 M12 9.5 L21 21 f O 12 9.5 1.4" },
        { "predictive", "M3 18 C4.5 14.5 6.2 19.5 8 16 C9 14 9.6 13.6 10.5 13.6 M12.5 12 L20.5 4.5 f O 12.5 12 1.3 O 20.5 4.5 1.3" },
        { "gallery", "R 3.5 3.5 7.5 7.5 1.5 R 13 3.5 7.5 7.5 1.5 R 3.5 13 7.5 7.5 1.5 R 13 13 7.5 7.5 1.5" },
        { "library", "R 3.5 4 4.5 16 1 R 9.8 4 4.5 16 1 M16.2 5.2 L20.6 4.2 L23 19 L18.6 20 Z M3.5 8 H8 M9.8 8 H14.3" },
        { "clip", "M7 4 V12 C7 14.5 8.5 16 11 16 H18.5 M15.5 13 L18.5 16 L15.5 19" },
        { "mask", "R 4 4 16 16 2.5 f O 12 12 4.4" },
        { "star", "M12 3.5 L14.5 9 L20.5 9.6 L16 13.6 L17.3 19.5 L12 16.5 L6.7 19.5 L8 13.6 L3.5 9.6 L9.5 9 Z" },
        { "invert", "O 12 12 8 M12 4 V20 f M12 4 C16.4 4 20 7.6 20 12 C20 16.4 16.4 20 12 20 Z" },
        { "grip", "f O 9 6 1.3 O 15 6 1.3 O 9 12 1.3 O 15 12 1.3 O 9 18 1.3 O 15 18 1.3" },
        { "fullscreen", "M4 9 V4 H9 M15 4 H20 V9 M20 15 V20 H15 M9 20 H4 V15 M9 9 H15 V15 H9 Z" },
        { "windowed", "M9 4 V9 H4 M15 4 V9 H20 M20 15 H15 V20 M4 15 H9 V20" },
        { "minimize", "M5 12 H19" },
        { "maximize", "R 4.5 4.5 15 15 1.5" },
        { "restore", "R 7 4 13 13 1.5 M4 8 V19 H15" },
        { "info", "O 12 12 8.5 M12 11 V16.5 f O 12 7.8 1.1" },
        { "reset", "M5 5 V10 H10 M5.5 10 C6.5 7 9 5 12 5 C16 5 19 8 19 12 C19 16 16 19 12 19 C9 19 6.5 17.3 5.5 14.5" },
        { "drop", "M12 3.5 C12 3.5 6 10 6 14.5 C6 17.8 8.7 20.5 12 20.5 C15.3 20.5 18 17.8 18 14.5 C18 10 12 3.5 12 "
                  "3.5 Z" },
        { "smudge", "M9 20 C9 16 8 15 8 12 V6.5 C8 5.7 8.7 5 9.5 5 C10.3 5 11 5.7 11 6.5 V12 M11 11 C11 10.2 11.7 9.5 "
                    "12.5 9.5 C13.3 9.5 14 10.2 14 11 V12.5 M14 12 C14 11.2 14.7 10.5 15.5 10.5 C16.3 10.5 17 11.2 17 "
                    "12 V13.5 C17 16 16 17.5 16 20 M3.5 8 C4.5 7 5.5 7 6 8" },
    };
    return t;
}

struct IconShape {
    QPainterPath path;
    bool filled = false;
};

QVector<IconShape> parseIcon(const QString &spec)
{
    QVector<IconShape> shapes;
    // split into command letters and numbers ("M9 14" and "M 9 14" both work)
    QStringList tok;
    QString number;
    for (const QChar ch : spec) {
        if (ch.isLetter()) {
            if (!number.isEmpty())
                tok << number;
            number.clear();
            tok << QString(ch);
        } else if (ch.isSpace()) {
            if (!number.isEmpty())
                tok << number;
            number.clear();
        } else {
            number += ch;
        }
    }
    if (!number.isEmpty())
        tok << number;
    int i = 0;
    bool fill = false;
    QPainterPath path;
    QPointF cur;
    auto num = [&tok, &i]() { return i < tok.size() ? tok[i++].toDouble() : 0.0; };
    auto flush = [&shapes, &path, &fill]() {
        if (!path.isEmpty())
            shapes.push_back({ path, fill });
        path = QPainterPath();
    };
    while (i < tok.size()) {
        const QString cmd = tok[i++];
        if (cmd == QLatin1String("f")) {
            flush();
            fill = true;
        } else if (cmd == QLatin1String("n")) {
            flush();
            fill = false;
        } else if (cmd == QLatin1String("M")) {
            const double x = num(), y = num();
            cur = QPointF(x, y);
            path.moveTo(cur);
        } else if (cmd == QLatin1String("L")) {
            const double x = num(), y = num();
            cur = QPointF(x, y);
            path.lineTo(cur);
        } else if (cmd == QLatin1String("H")) {
            cur.setX(num());
            path.lineTo(cur);
        } else if (cmd == QLatin1String("V")) {
            cur.setY(num());
            path.lineTo(cur);
        } else if (cmd == QLatin1String("C")) {
            const double a = num(), b = num(), c = num(), d = num(), x = num(), y = num();
            cur = QPointF(x, y);
            path.cubicTo(QPointF(a, b), QPointF(c, d), cur);
        } else if (cmd == QLatin1String("Q")) {
            const double a = num(), b = num(), x = num(), y = num();
            cur = QPointF(x, y);
            path.quadTo(QPointF(a, b), cur);
        } else if (cmd == QLatin1String("Z")) {
            path.closeSubpath();
        } else if (cmd == QLatin1String("O")) {
            const double x = num(), y = num(), r = num();
            path.addEllipse(QPointF(x, y), r, r);
        } else if (cmd == QLatin1String("E")) {
            const double x = num(), y = num(), rx = num(), ry = num();
            path.addEllipse(QPointF(x, y), rx, ry);
        } else if (cmd == QLatin1String("R")) {
            const double x = num(), y = num(), w = num(), h = num(), r = num();
            path.addRoundedRect(QRectF(x, y, w, h), r, r);
        }
    }
    flush();
    return shapes;
}

} // namespace

IconProvider::IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

QImage IconProvider::render(const QString &name, const QColor &color, int pixels)
{
    const int px = std::clamp(pixels, 8, 512);
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(px / 24.0, px / 24.0);
    QPen pen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (name == QLatin1String("settings")) { // cog wheel: 8 teeth around a hub
        QPainterPath gear;
        const int teeth = 8;
        const double pi = 3.14159265358979;
        for (int i = 0; i < teeth * 4; ++i) {
            const int phase = i % 4; // 0,1 = tooth top   2,3 = valley
            const double r = phase < 2 ? 9.3 : 7.0;
            const double a = (i - 0.5) * (2.0 * pi / (teeth * 4));
            const QPointF pt(12.0 + r * std::cos(a), 12.0 + r * std::sin(a));
            if (i == 0)
                gear.moveTo(pt);
            else
                gear.lineTo(pt);
        }
        gear.closeSubpath();
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(gear);
        p.drawEllipse(QPointF(12, 12), 3.0, 3.0);
        return img;
    }
    const auto it = iconTable().constFind(name);
    if (it == iconTable().constEnd())
        return img;
    for (const IconShape &s : parseIcon(*it)) {
        p.setPen(pen);
        p.setBrush(s.filled ? QBrush(color) : QBrush(Qt::NoBrush));
        p.drawPath(s.path);
    }
    return img;
}

// The SarkCore Systems logo. Large sizes show the whole logo on its dark tile; at 48 px
// and below the lettering would be unreadable, so only the dragon head is used.
QImage IconProvider::appIcon(int pixels)
{
    static const QImage tile(QStringLiteral(":/qml/logo/sarkcore-icon.png"));
    static const QImage emblem(QStringLiteral(":/qml/logo/sarkcore-emblem.png"));
    const int px = std::clamp(pixels, 16, 1024);
    const QImage &source = (px <= 48 && !emblem.isNull()) ? emblem : tile;
    if (source.isNull()) { // resources missing: a plain dark tile rather than nothing
        QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#050a1c"));
        p.drawRoundedRect(QRectF(0, 0, px, px), px * 0.18, px * 0.18);
        return img;
    }
    return source.scaled(px, px, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QPixmap IconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringList parts = id.split(QLatin1Char('/'));
    const QString name = parts.value(0);
    QColor color(QLatin1Char('#') + parts.value(1, QStringLiteral("ffffff")));
    if (!color.isValid())
        color = Qt::white;
    const int px = requestedSize.width() > 0 ? requestedSize.width() : 24;
    const QImage img = name == QLatin1String("app") ? appIcon(px) : render(name, color, px);
    if (size)
        *size = img.size();
    return QPixmap::fromImage(img);
}

// ---------------------------------------------------------------------------

ShadowProvider::ShadowProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

QImage ShadowProvider::render(int corner, int blur, int offset, const QColor &color, int roundDiameter)
{
    corner = std::clamp(corner, 0, 96);
    blur = std::clamp(blur, 0, 64);
    offset = std::clamp(offset, 0, 32);
    roundDiameter = std::clamp(roundDiameter, 0, 512);
    const int edge = blur + corner + offset + 2; // must match Shadow.qml
    // A round shadow (pucks) is made at its exact size; a panel shadow is a
    // small tile that the interface stretches.
    int size = edge * 2 + 8;
    if (roundDiameter > 0) {
        size = roundDiameter + 2 * blur;
        corner = roundDiameter / 2;
    }
    const QRectF body(blur, blur, size - 2 * blur, size - 2 * blur);

    // 1. a solid rounded rectangle, inset by the blur distance
    QImage mask(size, size, QImage::Format_Grayscale8);
    mask.fill(0);
    {
        QPainter p(&mask);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawRoundedRect(body, corner, corner);
    }
    // 2. three box blurs approximate a Gaussian
    const int r = std::max(1, blur / 3);
    if (blur > 0) {
        std::vector<int> line(static_cast<size_t>(size));
        for (int pass = 0; pass < 3; ++pass) {
            for (int axis = 0; axis < 2; ++axis) {
                for (int a = 0; a < size; ++a) {
                    auto at = [&](int i) -> uchar & {
                        return axis == 0 ? mask.scanLine(a)[i] : mask.scanLine(i)[a];
                    };
                    for (int i = 0; i < size; ++i)
                        line[size_t(i)] = at(i);
                    int sum = 0;
                    for (int i = -r; i <= r; ++i)
                        sum += line[size_t(std::clamp(i, 0, size - 1))];
                    for (int i = 0; i < size; ++i) {
                        at(i) = uchar(sum / (2 * r + 1));
                        sum += line[size_t(std::clamp(i + r + 1, 0, size - 1))]
                               - line[size_t(std::clamp(i - r, 0, size - 1))];
                    }
                }
            }
        }
    }
    // 3. colour it
    QImage out(size, size, QImage::Format_ARGB32_Premultiplied);
    const int cr = color.red(), cg = color.green(), cb = color.blue();
    for (int y = 0; y < size; ++y) {
        const uchar *m = mask.constScanLine(y);
        QRgb *d = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < size; ++x) {
            const int a = m[x];
            d[x] = qRgba(cr * a / 255, cg * a / 255, cb * a / 255, a);
        }
    }
    // 4. cut out the part hidden behind the panel itself (the shadow is drawn
    //    `offset` pixels lower than the panel). Without this a see-through
    //    glass panel would be darkened by its own shadow.
    {
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        p.drawRoundedRect(body.translated(0, -offset).adjusted(0.5, 0.5, -0.5, -0.5), corner, corner);
    }
    return out;
}

QPixmap ShadowProvider::requestPixmap(const QString &id, QSize *size, const QSize &)
{
    const QStringList parts = id.split(QLatin1Char('/'));
    QColor color(QLatin1Char('#') + parts.value(3, QStringLiteral("000000")));
    if (!color.isValid())
        color = Qt::black;
    const QImage img = parts.value(0) == QLatin1String("round")
                           ? render(0, parts.value(2).toInt(), parts.value(3).toInt(),
                                    QColor(QLatin1Char('#') + parts.value(4, QStringLiteral("000000"))),
                                    parts.value(1).toInt())
                           : render(parts.value(0).toInt(), parts.value(1).toInt(), parts.value(2).toInt(), color);
    if (size)
        *size = img.size();
    return QPixmap::fromImage(img);
}

// ---------------------------------------------------------------------------

BrushPreviewProvider::BrushPreviewProvider(Session *session)
    : QQuickImageProvider(QQuickImageProvider::Pixmap), m_session(session)
{
}

// image://brushprev/<brush id | "current">/<rrggbb>/<anything>
// A test stroke made with the real brush engine: light at both ends, firm in the middle,
// the way a hand makes it. "current" is the large preview in the Brushes panel; it uses
// the brush exactly as it is set, at a size that fits. The last part of the address only
// makes the address change when the brush does.
QPixmap BrushPreviewProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int w = std::clamp(requestedSize.width() > 0 ? requestedSize.width() : 128, 32, 1024);
    const int h = std::clamp(requestedSize.height() > 0 ? requestedSize.height() : 48, 16, 512);
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    const QString which = id.section(QLatin1Char('/'), 0, 0);
    const bool large = which == QLatin1String("current");
    const int index = !m_session ? -1 : (large ? m_session->brushIndex() : m_session->indexOfBrush(which));
    QColor ink(QLatin1Char('#') + id.section(QLatin1Char('/'), 1, 1));
    if (!ink.isValid())
        ink = QColor("#f2f2f2");
    if (m_session && index >= 0 && index < m_session->brushCount()) {
        BrushPreset brush = m_session->brushAt(index);
        // The stroke is drawn as if on a strip 48 pixels high and then fitted to the picture
        // asked for, so a small tile and a large preview show the same stroke.
        const qreal k = h / 48.0;
        // a representative size, so every brush reads clearly
        static const QHash<QString, double> sizes = {
            { "pencil", 3.2 },    { "ballpoint", 2.4 }, { "inkpen", 7.0 },     { "calligraphy", 11.0 },
            { "marker", 13.0 },   { "paintbrush", 15.0 }, { "drybrush", 17.0 }, { "airbrush", 24.0 },
            { "charcoal", 15.0 }, { "smudge", 16.0 },   { "eraser_hard", 12.0 }, { "eraser_soft", 22.0 },
        };
        // brushes from the library sets: their own size, within what reads well in a small picture
        const double typical = sizes.value(brush.id, std::clamp(brush.size * 0.42, 2.5, 21.0));
        if (large) {
            // follow the size slider, within what fits on the scrap of paper
            const double ownDefault = m_session->defaultBrushAt(index).size;
            const double ratio = ownDefault > 0.0 ? brush.size / ownDefault : 1.0;
            brush.size = std::clamp(typical * std::pow(ratio, 0.6), 1.0, 22.0) * k;
        } else {
            brush.size = typical * k;
        }
        // paper grain and the like are measured in pixels: keep them in step with the picture size
        brush.grainScale *= std::max(0.6, k * 0.75);
        Document doc(QSize(w, h), Qt::white);
        doc.setBackgroundVisible(false);

        auto wave = [&](BrushEngine &e, bool pressureTaper) {
            const int steps = 64;
            for (int i = 0; i <= steps; ++i) {
                const qreal t = qreal(i) / steps;
                const qreal x = w * (0.08 + 0.84 * t);
                const qreal y = h * (0.52 - 0.22 * std::sin(t * 6.28318));
                e.addPoint(QPointF(x, y), pressureTaper ? 0.12 + 0.88 * std::sin(t * 3.14159) : 1.0);
            }
        };
        BrushEngine e;
        if (brush.kind == StrokeKind::Paint) {
            if (e.begin(&doc, brush, ink, StrokeOptions())) {
                wave(e, true);
                e.end();
            }
        } else {
            // erasers and smudge need something to act on
            BrushPreset base;
            base.size = h * 0.52;
            base.hardness = 0.9;
            base.spacing = 0.08;
            if (e.begin(&doc, base, brush.kind == StrokeKind::Erase ? QColor("#8e949e") : QColor("#f5a524"),
                        StrokeOptions())) {
                if (brush.kind == StrokeKind::Erase) {
                    e.addPoint(QPointF(w * 0.12, h * 0.5), 1.0);
                    e.addPoint(QPointF(w * 0.88, h * 0.5), 1.0);
                } else {
                    e.addPoint(QPointF(w * 0.22, h * 0.5), 1.0);
                    e.addPoint(QPointF(w * 0.30, h * 0.5), 1.0);
                }
                e.end();
            }
            if (e.begin(&doc, brush, Qt::white, StrokeOptions())) {
                if (brush.kind == StrokeKind::Erase) {
                    wave(e, true);
                } else {
                    for (int i = 0; i <= 30; ++i)
                        e.addPoint(QPointF(w * (0.24 + 0.62 * i / 30.0), h * 0.5), 1.0);
                }
                e.end();
            }
        }
        out = doc.flattened(false);
    }
    if (size)
        *size = out.size();
    return QPixmap::fromImage(out);
}

// ---------------------------------------------------------------------------

LayerThumbProvider::LayerThumbProvider(Session *session)
    : QQuickImageProvider(QQuickImageProvider::Pixmap), m_session(session)
{
}

QPixmap LayerThumbProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int w = std::clamp(requestedSize.width() > 0 ? requestedSize.width() : 96, 16, 512);
    const int h = std::clamp(requestedSize.height() > 0 ? requestedSize.height() : 72, 16, 512);
    QImage out(w, h, QImage::Format_ARGB32_Premultiplied);
    out.fill(QColor("#f4f4f4"));
    {
        QPainter p(&out);
        const int cell = std::max(4, h / 6);
        for (int y = 0; y < h; y += cell) {
            for (int x = 0; x < w; x += cell) {
                if (((x / cell) + (y / cell)) & 1)
                    p.fillRect(x, y, cell, cell, QColor("#d2d2d2"));
            }
        }
        if (m_session) {
            const Document *doc = m_session->document();
            const int index = doc->indexOfId(id.section(QLatin1Char('/'), 0, 0).toInt());
            const bool mask = id.section(QLatin1Char('/'), 2, 2) == QLatin1String("mask");
            if (index >= 0 && mask && !doc->layer(index).mask.isNull()) {
                const QImage scaled = doc->layer(index).mask.convertToFormat(QImage::Format_RGB32)
                                          .scaled(QSize(w, h), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                p.fillRect(out.rect(), QColor("#000000"));
                p.drawImage(QPoint((w - scaled.width()) / 2, (h - scaled.height()) / 2), scaled);
            } else if (index >= 0) {
                const Layer &layer = doc->layer(index);
                if (layer.vector) {
                    p.setRenderHint(QPainter::Antialiasing);
                    p.save();
                    p.scale(double(w) / doc->size().width(), double(h) / doc->size().height());
                    for (const VectorPath &path : layer.paths) {
                        if (path.points.isEmpty()) continue;
                        p.setPen(QPen(path.color, path.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                        if (path.points.size() == 1) p.drawPoint(path.points.front());
                        else p.drawPolyline(path.points.constData(), path.points.size());
                    }
                    p.restore();
                } else {
                    const QImage scaled = layer.image.scaled(QSize(w, h), Qt::KeepAspectRatio,
                                                              Qt::SmoothTransformation);
                    p.drawImage(QPoint((w - scaled.width()) / 2, (h - scaled.height()) / 2), scaled);
                }
            }
        }
    }
    if (size)
        *size = out.size();
    return QPixmap::fromImage(out);
}
