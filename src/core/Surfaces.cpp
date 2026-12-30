// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "Surfaces.h"

#include <QImage>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

namespace draw1 {

namespace {

const double kPi = 3.14159265358979323846;
const int N = kTextureSize;

// Small fast random numbers, the same every run (so a texture never changes).
struct Rng {
    quint32 s;
    explicit Rng(quint32 seed) : s(seed ? seed : 1u) {}
    double next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return double(s & 0xFFFFFF) / double(0xFFFFFF);
    }
};

inline int wrap(int v) { return v & kTextureMask; }
inline double smooth01(double e0, double e1, double v)
{
    const double t = std::clamp((v - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
// 1 on a line, 0 one half-width away: lines at every `period` of the value v
inline double lineProfile(double v, double period, double halfWidth)
{
    double f = std::fmod(v, period);
    if (f < 0)
        f += period;
    const double d = std::min(f, period - f);
    return 1.0 - smooth01(halfWidth * 0.35, halfWidth, d);
}
// 1 at the middle between lines, 0 on them (a triangle wave)
inline double triangle(double v, double period)
{
    double f = std::fmod(v, period) / period;
    if (f < 0)
        f += 1.0;
    return 1.0 - std::abs(f - 0.5) * 2.0;
}

using Field = std::vector<float>;

// Spread values evenly over 0..1 (rank of each pixel), so "the top 30%" really is 30% of the area.
void rankNormalize(Field &f)
{
    std::vector<quint32> order(f.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = quint32(i);
    std::sort(order.begin(), order.end(), [&f](quint32 l, quint32 r) { return f[l] < f[r]; });
    Field out(f.size());
    const float last = float(order.size() - 1);
    for (size_t i = 0; i < order.size(); ++i)
        out[order[i]] = float(i) / last;
    f.swap(out);
}

// Random noise softened by a wrap-around Gaussian blur, scaled to unit strength.
Field blurredNoise(double sigma, quint32 seed)
{
    Rng rng(seed);
    Field img(size_t(N) * N), tmp(size_t(N) * N);
    for (float &v : img)
        v = float(rng.next() - 0.5);
    const int radius = std::max(1, int(std::ceil(sigma * 3.0)));
    std::vector<float> kernel(size_t(2 * radius + 1));
    float total = 0.0f;
    for (int i = -radius; i <= radius; ++i)
        total += kernel[size_t(i + radius)] = float(std::exp(-(i * i) / (2.0 * sigma * sigma)));
    for (float &k : kernel)
        k /= total;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            float acc = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                acc += img[size_t(y) * N + wrap(x + i)] * kernel[size_t(i + radius)];
            tmp[size_t(y) * N + x] = acc;
        }
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            float acc = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                acc += tmp[size_t(wrap(y + i)) * N + x] * kernel[size_t(i + radius)];
            img[size_t(y) * N + x] = acc;
        }
    double sq = 0.0;
    for (float v : img)
        sq += double(v) * v;
    const float norm = float(1.0 / std::sqrt(sq / img.size()));
    for (float &v : img)
        v *= norm;
    return img;
}

// Cellular ("Worley") noise that tiles: distance to the nearest and second nearest of a
// set of random points, one per cell of a `cells` x `cells` grid.
struct Worley {
    int cells;
    std::vector<double> px, py;
    Worley(int c, quint32 seed) : cells(c), px(size_t(c) * c), py(size_t(c) * c)
    {
        Rng rng(seed);
        const double cs = double(N) / c;
        for (int j = 0; j < c; ++j)
            for (int i = 0; i < c; ++i) {
                px[size_t(j) * c + i] = (i + 0.1 + 0.8 * rng.next()) * cs;
                py[size_t(j) * c + i] = (j + 0.1 + 0.8 * rng.next()) * cs;
            }
    }
    void at(double x, double y, double &f1, double &f2) const
    {
        const double cs = double(N) / cells;
        const int ci = int(x / cs), cj = int(y / cs);
        f1 = f2 = 1e9;
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di) {
                const int i = ((ci + di) % cells + cells) % cells;
                const int j = ((cj + dj) % cells + cells) % cells;
                double dx = px[size_t(j) * cells + i] - x, dy = py[size_t(j) * cells + i] - y;
                dx -= std::round(dx / N) * N;
                dy -= std::round(dy / N) * N;
                const double d = std::sqrt(dx * dx + dy * dy);
                if (d < f1) {
                    f2 = f1;
                    f1 = d;
                } else if (d < f2) {
                    f2 = d;
                }
            }
    }
};

template <typename F> Field make(F &&fn)
{
    Field f(size_t(N) * N);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
            f[size_t(y) * N + x] = float(std::clamp(fn(x + 0.5, y + 0.5), 0.0, 1.0));
    return f;
}

Field buildTexture(int id)
{
    switch (id) {
    case TexCanvas: { // woven threads, over and under, with a little unevenness
        const Field n = blurredNoise(1.2, 0x51A7u);
        const double P = 8.0;
        Field f = make([&](double x, double y) {
            const double tx = std::fmod(x, P) / P, ty = std::fmod(y, P) / P;
            const bool over = ((int(x / P) + int(y / P)) & 1) != 0;
            const double vert = std::sin(kPi * tx), horz = std::sin(kPi * ty);
            const double v = over ? 0.75 * vert + 0.25 * horz * vert : 0.75 * horz + 0.25 * vert * horz;
            return v + 0.12 * n[size_t(int(y)) * N + int(x)];
        });
        rankNormalize(f);
        return f;
    }
    case TexHatch: // lines in three directions: a light touch shows one, a firm press all three
        return make([](double x, double y) {
            return std::max({ lineProfile(x + y, 16.0, 1.7) * 1.0, lineProfile(x - y + 8.0, 16.0, 1.7) * 0.72,
                              lineProfile(y + 4.0, 11.3, 1.2) * 0.46 });
        });
    case TexHatchWavy:
        return make([](double x, double y) {
            const double a = y + 3.0 * std::sin(2 * kPi * x / 64.0);
            const double b = x + 3.0 * std::sin(2 * kPi * y / 64.0);
            const double c = (x + y) * 0.7071 + 2.5 * std::sin(2 * kPi * (x - y) / 128.0);
            return std::max({ lineProfile(a, 12.8, 1.6) * 1.0, lineProfile(b + 6.0, 12.8, 1.6) * 0.72,
                              lineProfile(c, 11.3, 1.2) * 0.46 });
        });
    case TexHatchCurvy:
        return make([](double x, double y) {
            const double a = y + 22.0 * std::sin(2 * kPi * x / 256.0) + 9.0 * std::sin(2 * kPi * (x + y) / 128.0);
            const double b = x + 22.0 * std::sin(2 * kPi * y / 256.0) - 9.0 * std::sin(2 * kPi * (x - y) / 128.0);
            return std::max({ lineProfile(a, 12.8, 1.7) * 1.0, lineProfile(b, 12.8, 1.7) * 0.72 });
        });
    case TexScales: { // overlapping fish scales: outlines first, shading with a firmer press
        const double R = 16.0, rowH = 16.0;
        return make([&](double x, double y) {
            double best = 0.0;
            // the scale of the lowest row that contains the pixel is the one on top
            for (int dj = 1; dj >= -1; --dj) {
                const int row = int(std::floor(y / rowH)) + dj;
                const double cy = (row + 1) * rowH - 2.0;
                const double off = (row & 1) ? R : 0.0;
                const double cx = std::round((x - off) / (2 * R)) * 2 * R + off;
                const double d = std::hypot(x - cx, y - cy);
                if (d < R && y <= cy + 0.5) {
                    const double rim = 1.0 - smooth01(0.6, 1.8, std::abs(d - R + 1.2));
                    best = std::max(rim, (d / R) * 0.55);
                    break;
                }
            }
            return best;
        });
    }
    case TexDimples: { // hammered metal: shallow dents, each in shadow at the top and lit at the bottom
        Rng rng(0xD1Au);
        const int G = 32; // 32 x 32 dents, about 16 px apart
        std::vector<double> jx(size_t(G) * G), jy(size_t(G) * G), jr(size_t(G) * G);
        for (size_t i = 0; i < jx.size(); ++i) {
            jx[i] = (rng.next() - 0.5) * 4.0;
            jy[i] = (rng.next() - 0.5) * 4.0;
            jr[i] = 5.5 + rng.next() * 2.0;
        }
        return make([&](double x, double y) {
            const double cs = double(N) / G;
            double v = 0.5;
            for (int dj = -1; dj <= 1; ++dj)
                for (int di = -1; di <= 1; ++di) {
                    const int i = ((int(x / cs) + di) % G + G) % G, j = ((int(y / cs) + dj) % G + G) % G;
                    const double ox = (i + 0.5 + ((j & 1) ? 0.5 : 0.0)) * cs + jx[size_t(j) * G + i];
                    const double oy = (j + 0.5) * cs + jy[size_t(j) * G + i];
                    double dx = x - ox, dy = y - oy;
                    dx -= std::round(dx / N) * N;
                    dy -= std::round(dy / N) * N;
                    const double r = jr[size_t(j) * G + i];
                    const double d = std::hypot(dx, dy);
                    if (d < r) {
                        const double fall = 1.0 - (d / r) * (d / r);
                        v = std::clamp(0.5 - 0.62 * (dy / r) * fall + 0.06 * fall, 0.0, 1.0);
                    }
                }
            return v;
        });
    }
    case TexSponge: {
        const Worley w(48, 0x5B0Eu);
        const Field n = blurredNoise(1.0, 0x5B0Fu);
        Field f = make([&](double x, double y) {
            double f1, f2;
            w.at(x, y, f1, f2);
            return f1 / (double(N) / 48) + 0.15 * n[size_t(int(y)) * N + int(x)];
        });
        rankNormalize(f);
        return f;
    }
    case TexFrost: { // ice crystals: sharp cell edges plus fine glitter
        const Worley big(24, 0xF057u), small(80, 0xF058u);
        return make([&](double x, double y) {
            double a1, a2, b1, b2;
            big.at(x, y, a1, a2);
            small.at(x, y, b1, b2);
            const double edge = 1.0 - smooth01(0.0, 2.2, a2 - a1);
            const double glitter = 1.0 - smooth01(0.0, 1.2, b2 - b1);
            return std::max(edge, glitter * 0.7);
        });
    }
    case TexWater: { // the bright web of light on the bottom of a pool
        const Worley w(16, 0x3A7Eu);
        return make([&](double x, double y) {
            const double wx = x + 6.0 * std::sin(2 * kPi * y / 128.0);
            const double wy = y + 6.0 * std::sin(2 * kPi * x / 128.0);
            double f1, f2;
            w.at(std::fmod(wx + N, double(N)), std::fmod(wy + N, double(N)), f1, f2);
            return 1.0 - smooth01(0.0, 5.0, f2 - f1);
        });
    }
    case TexStipple: { // ink dots, a second smaller set appears with pressure
        const Worley w(96, 0x5719u), w2(150, 0x571Au);
        return make([&](double x, double y) {
            double a1, a2, b1, b2;
            w.at(x, y, a1, a2);
            w2.at(x, y, b1, b2);
            return std::max(1.0 - smooth01(0.6, 1.5, a1), (1.0 - smooth01(0.4, 1.1, b1)) * 0.6);
        });
    }
    case TexHalftone: // printing dots that grow with pressure
        return make([](double x, double y) {
            const double P = 8.0;
            const double row = std::floor(y / P);
            const double ox = (int(row) & 1) ? P / 2 : 0.0;
            const double cx = std::floor((x - ox) / P) * P + ox + P / 2, cy = row * P + P / 2;
            return 1.0 - std::min(1.0, std::hypot(x - cx, y - cy) / (P * 0.62));
        });
    case TexStripes:
        return make([](double x, double y) { return triangle(x + y, 16.0); });
    case TexGrid:
        return make([](double x, double y) { return std::max(triangle(x + 8.0, 16.0), triangle(y + 8.0, 16.0)); });
    case TexZigzag:
        return make([](double x, double y) { return triangle(y + 4.0 * triangle(x, 16.0) * 2.0, 12.8); });
    case TexPaper:
    default: { // fine random bumps (about two pixels) with broader unevenness, as drawing paper looks
        const Field fine = blurredNoise(0.7, 0x9E3779B9u), mid = blurredNoise(1.5, 0x7F4A7C15u),
                    broad = blurredNoise(4.0, 0x2545F491u);
        Field f(size_t(N) * N);
        for (size_t i = 0; i < f.size(); ++i)
            f[i] = fine[i] * 0.86f + mid[i] * 0.42f + broad[i] * 0.16f;
        rankNormalize(f);
        return f;
    }
    }
}

bool textureIsCrisp(int id)
{
    switch (id) {
    case TexHatch: case TexHatchWavy: case TexHatchCurvy: case TexScales: case TexStipple: case TexHalftone:
    case TexStripes: case TexGrid: case TexZigzag: case TexFrost: case TexWater:
        return true;
    default:
        return false;
    }
}

// ---- tips ------------------------------------------------------------------------

const int kTip = 256;

// Draws white shapes on a 256 x 256 sheet; the result is the alpha channel.
template <typename F> std::vector<float> paintTip(F &&paint)
{
    QImage img(kTip, kTip, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        paint(p);
    }
    std::vector<float> out(size_t(kTip) * kTip);
    for (int y = 0; y < kTip; ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < kTip; ++x)
            out[size_t(y) * kTip + x] = qAlpha(row[x]) / 255.0f;
    }
    return out;
}

template <typename F> std::vector<float> computeTip(F &&fn)
{
    std::vector<float> out(size_t(kTip) * kTip);
    for (int y = 0; y < kTip; ++y)
        for (int x = 0; x < kTip; ++x) {
            const double u = (x + 0.5) / kTip * 2.0 - 1.0, v = (y + 0.5) / kTip * 2.0 - 1.0;
            out[size_t(y) * kTip + x] = float(std::clamp(fn(u, v), 0.0, 1.0));
        }
    return out;
}

QPainterPath starPath(int points, double outer, double inner)
{
    QPainterPath path;
    for (int i = 0; i < points * 2; ++i) {
        const double r = (i & 1) ? inner : outer;
        const double a = -kPi / 2 + i * kPi / points;
        const QPointF pt(128 + r * std::cos(a), 128 + r * std::sin(a));
        if (i == 0)
            path.moveTo(pt);
        else
            path.lineTo(pt);
    }
    path.closeSubpath();
    return path;
}

void branch(QPainter &p, QPointF from, double angle, double length, double width, int depth, Rng &rng)
{
    const QPointF to = from + QPointF(std::cos(angle), std::sin(angle)) * length;
    p.setPen(QPen(Qt::white, width, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(from, to);
    if (depth <= 0)
        return;
    const int kids = 3;
    for (int k = 1; k <= kids; ++k) {
        const QPointF at = from + (to - from) * (k / double(kids + 1));
        const double len = length * (0.35 + 0.15 * rng.next()) * (1.0 - k * 0.15);
        branch(p, at, angle + kPi / 3, len, width * 0.65, depth - 1, rng);
        branch(p, at, angle - kPi / 3, len, width * 0.65, depth - 1, rng);
    }
}

std::vector<float> buildTip(int id, int variant)
{
    switch (id) {
    case TipSplatter:
        return paintTip([variant](QPainter &p) {
            Rng rng(0x5917u + quint32(variant) * 7919u);
            for (int i = 0; i < 46; ++i) {
                const double a = rng.next() * 2 * kPi;
                const double d = std::pow(rng.next(), 0.8) * 108.0;
                const double r = 3.0 + 15.0 * std::pow(rng.next(), 2.2) * (1.0 - d / 140.0);
                p.drawEllipse(QPointF(128 + std::cos(a) * d, 128 + std::sin(a) * d), r, r);
            }
        });
    case TipSpray:
        return paintTip([variant](QPainter &p) {
            Rng rng(0x5A21u + quint32(variant) * 7919u);
            for (int i = 0; i < 1100; ++i) {
                // denser in the middle, like the cone of a spray can
                const double a = rng.next() * 2 * kPi;
                const double d = std::sqrt(-2.0 * std::log(std::max(1e-6, rng.next()))) * 38.0;
                if (d > 120)
                    continue;
                const double r = 0.8 + rng.next() * 1.6;
                p.drawEllipse(QPointF(128 + std::cos(a) * d, 128 + std::sin(a) * d), r, r);
            }
        });
    case TipScale:
        return paintTip([](QPainter &p) {
            QPainterPath outline;
            outline.moveTo(20, 40);
            outline.cubicTo(20, 170, 70, 236, 128, 236);
            outline.cubicTo(186, 236, 236, 170, 236, 40);
            p.setBrush(QColor(255, 255, 255, 70));
            p.drawPath(outline);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white, 16, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(outline);
        });
    case TipDroplet: // a drop of water lying on the paper: dark rim, lighter body, a bright highlight
        return computeTip([](double u, double v) {
            const double d = std::hypot(u, v);
            if (d > 0.95)
                return 0.0;
            const double rim = smooth01(0.6, 0.9, d);
            const double body = 0.35 + 0.25 * v;
            const double hl = 1.0 - smooth01(0.0, 0.18, std::hypot(u + 0.32, v + 0.36));
            return std::max(rim, body) * (1.0 - hl) * (1.0 - smooth01(0.9, 0.95, d));
        });
    case TipTeardrop:
        return paintTip([](QPainter &p) {
            QPainterPath path;
            path.moveTo(128, 10);
            path.cubicTo(150, 80, 200, 130, 200, 175);
            path.arcTo(QRectF(56, 103, 144, 144), 0, -180);
            path.cubicTo(56, 130, 106, 80, 128, 10);
            p.drawPath(path);
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            p.drawEllipse(QPointF(105, 170), 14, 20);
        });
    case TipStreak:
        return computeTip([](double u, double v) {
            const double w = 0.06 * (1.0 - v * v);
            return (1.0 - smooth01(w * 0.4, w, std::abs(u))) * (1.0 - smooth01(0.85, 1.0, std::abs(v)));
        });
    case TipSnowflake:
        return paintTip([variant](QPainter &p) {
            Rng rng(0x5E0Au + quint32(variant) * 7919u);
            for (int arm = 0; arm < 6; ++arm) {
                const double a = -kPi / 2 + arm * kPi / 3;
                branch(p, QPointF(128, 128), a, 112, 12, 1, rng);
            }
        });
    case TipStar:
        return paintTip([](QPainter &p) { p.drawPath(starPath(5, 118, 48)); });
    case TipHeart:
        return paintTip([](QPainter &p) {
            QPainterPath path;
            path.moveTo(128, 232);
            path.cubicTo(30, 160, 6, 110, 20, 70);
            path.cubicTo(36, 24, 104, 14, 128, 70);
            path.cubicTo(152, 14, 220, 24, 236, 70);
            path.cubicTo(250, 110, 226, 160, 128, 232);
            p.drawPath(path);
        });
    case TipLeaf: // points "up": along the stroke when the tip turns with it
        return paintTip([](QPainter &p) {
            QPainterPath path;
            path.moveTo(128, 6);
            path.cubicTo(200, 60, 214, 170, 128, 250);
            path.cubicTo(42, 170, 56, 60, 128, 6);
            p.drawPath(path);
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            p.setPen(QPen(Qt::black, 5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(128, 40), QPointF(128, 236));
            for (int i = 0; i < 4; ++i) {
                const double y = 80 + i * 38;
                p.drawLine(QPointF(128, y + 20), QPointF(88, y));
                p.drawLine(QPointF(128, y + 20), QPointF(168, y));
            }
        });
    case TipArrow: // points "up": along the stroke when the tip turns with it
        return paintTip([](QPainter &p) {
            QPainterPath path;
            path.moveTo(128, 8);
            path.lineTo(232, 120);
            path.lineTo(166, 120);
            path.lineTo(166, 248);
            path.lineTo(90, 248);
            path.lineTo(90, 120);
            path.lineTo(24, 120);
            path.closeSubpath();
            p.drawPath(path);
        });
    case TipRing:
        return computeTip([](double u, double v) {
            const double d = std::hypot(u, v);
            return 1.0 - smooth01(0.05, 0.14, std::abs(d - 0.8));
        });
    case TipSquare:
        return computeTip([](double u, double v) {
            const double d = std::max(std::abs(u), std::abs(v));
            return 1.0 - smooth01(0.9, 0.96, d);
        });
    case TipFur: // a tuft of hairs growing "up" from the bottom
        return paintTip([variant](QPainter &p) {
            Rng rng(0xF0F0u + quint32(variant) * 7919u);
            p.setBrush(Qt::NoBrush);
            for (int i = 0; i < 34; ++i) {
                const double spread = (rng.next() - 0.5) * 0.9;
                const double len = 120 + rng.next() * 110;
                const QPointF base(128 + (rng.next() - 0.5) * 70, 250);
                const QPointF tip = base + QPointF(std::sin(spread) * len, -std::cos(spread) * len);
                const QPointF mid = (base + tip) / 2 + QPointF((rng.next() - 0.5) * 30, 0);
                for (int s = 0; s < 6; ++s) { // tapered: thick at the root, fine at the end
                    const double t0 = s / 6.0, t1 = (s + 1) / 6.0;
                    auto at = [&](double t) { return base * (1 - t) * (1 - t) + mid * 2 * t * (1 - t) + tip * t * t; };
                    p.setPen(QPen(Qt::white, 5.5 * (1.0 - t0 * 0.85), Qt::SolidLine, Qt::RoundCap));
                    p.drawLine(at(t0), at(t1));
                }
            }
        });
    case TipDimple:
        return computeTip([](double u, double v) {
            const double d = std::hypot(u, v);
            if (d > 0.96)
                return 0.0;
            // a dent lit from below: dark on top, a light bottom edge
            return std::clamp(0.55 - 0.45 * v * (1.0 - d * d) + 0.35 * smooth01(0.75, 0.95, d) * (v < 0 ? 1 : 0.3), 0.0, 1.0)
                   * (1.0 - smooth01(0.9, 0.96, d));
        });
    case TipRough: { // a lump of chalk: ragged outline and a few holes
        Rng rng(0x2069u + quint32(variant) * 7919u);
        std::vector<double> bumps(12);
        for (double &b : bumps)
            b = rng.next();
        return computeTip([&](double u, double v) {
            const double a = std::atan2(v, u);
            double r = 0.78;
            for (int k = 0; k < 6; ++k)
                r += 0.05 * std::sin(a * (k + 2) + bumps[size_t(k)] * 6.28) * (1.0 - k * 0.12);
            const double d = std::hypot(u, v);
            double c = 1.0 - smooth01(r - 0.06, r, d);
            const double holes = std::sin(u * 23 + bumps[6] * 9) * std::sin(v * 19 + bumps[7] * 9) + std::sin((u + v) * 31);
            if (holes > 1.35)
                c *= 0.25;
            return c;
        });
    }
    case TipFrost:
        return paintTip([variant](QPainter &p) {
            Rng rng(0xF205u + quint32(variant) * 7919u);
            for (int arm = 0; arm < 6; ++arm) {
                const double a = -kPi / 2 + arm * kPi / 3 + (rng.next() - 0.5) * 0.3;
                branch(p, QPointF(128, 128), a, 90 + rng.next() * 25, 6, 2, rng);
            }
        });
    default:
        return {};
    }
}

// Another version of a tip: the same thing, but with its outline pushed in and out a little
// at random, so no two drops, flakes or splashes in a stroke are the same.
std::vector<float> warpTip(const std::vector<float> &src, int variant)
{
    if (variant <= 0 || src.empty())
        return src;
    Rng rng(0xC0FFEEu + quint32(variant) * 104729u);
    double amp[4], phase[4];
    const int waves[4] = { 2, 3, 5, 7 };
    for (int k = 0; k < 4; ++k) {
        amp[k] = (0.03 + 0.05 * rng.next()) / (1.0 + k * 0.6);
        phase[k] = rng.next() * 2.0 * kPi;
    }
    const double stretch = 0.88 + 0.24 * rng.next(); // a little longer or wider
    std::vector<float> out(src.size(), 0.0f);
    auto at = [&](double x, double y) { // bilinear, 0 outside
        if (x < 0 || y < 0 || x > kTip - 1.001 || y > kTip - 1.001)
            return 0.0;
        const int x0 = int(x), y0 = int(y);
        const double fx = x - x0, fy = y - y0;
        const float *row0 = &src[size_t(y0) * kTip], *row1 = &src[size_t(y0 + 1) * kTip];
        return (row0[x0] * (1 - fx) + row0[x0 + 1] * fx) * (1 - fy) + (row1[x0] * (1 - fx) + row1[x0 + 1] * fx) * fy;
    };
    const double c = (kTip - 1) / 2.0;
    for (int y = 0; y < kTip; ++y) {
        for (int x = 0; x < kTip; ++x) {
            const double dx = (x - c) / stretch, dy = (y - c) * stretch;
            const double a = std::atan2(dy, dx);
            double f = 1.0;
            for (int k = 0; k < 4; ++k)
                f += amp[k] * std::sin(waves[k] * a + phase[k]);
            out[size_t(y) * kTip + x] = float(at(c + dx * f, c + dy * f));
        }
    }
    return out;
}

struct TipStore {
    std::vector<float> levels[TipImage::kLevels];
    TipImage image;
};

} // namespace

Texture surfaceTexture(int id)
{
    static std::mutex lock;
    static std::array<std::unique_ptr<Field>, TexCount> cache;
    if (id < 0 || id >= TexCount)
        id = TexPaper;
    std::lock_guard<std::mutex> guard(lock);
    if (!cache[size_t(id)])
        cache[size_t(id)] = std::make_unique<Field>(buildTexture(id));
    Texture t;
    t.data = cache[size_t(id)]->data();
    t.crisp = textureIsCrisp(id);
    return t;
}

QString textureName(int id)
{
    static const char *names[TexCount] = { "Paper", "Canvas", "Crosshatch", "Wavy crosshatch", "Curvy crosshatch",
                                           "Scales", "Dimples", "Sponge", "Frost", "Water light", "Stipple dots",
                                           "Halftone dots", "Stripes", "Grid", "Zigzag" };
    return QString::fromLatin1(names[(id >= 0 && id < TexCount) ? id : 0]);
}

const TipImage *tipImage(int id, int variant)
{
    static std::mutex lock;
    static std::array<std::unique_ptr<TipStore>, size_t(TipCount) * kTipVariants> cache;
    if (id <= TipRound || id >= TipCount)
        return nullptr;
    variant = std::clamp(variant, 0, kTipVariants - 1);
    std::lock_guard<std::mutex> guard(lock);
    auto &slot = cache[size_t(id) * kTipVariants + size_t(variant)];
    if (!slot) {
        auto store = std::make_unique<TipStore>();
        store->levels[0] = warpTip(buildTip(id, variant), variant);
        int size = kTip;
        for (int l = 1; l < TipImage::kLevels; ++l) { // box-filtered halves
            const int half = size / 2;
            const std::vector<float> &src = store->levels[l - 1];
            std::vector<float> &dst = store->levels[l];
            dst.resize(size_t(half) * half);
            for (int y = 0; y < half; ++y)
                for (int x = 0; x < half; ++x)
                    dst[size_t(y) * half + x] = 0.25f * (src[size_t(2 * y) * size + 2 * x] + src[size_t(2 * y) * size + 2 * x + 1]
                                                         + src[size_t(2 * y + 1) * size + 2 * x] + src[size_t(2 * y + 1) * size + 2 * x + 1]);
            size = half;
        }
        size = kTip;
        for (int l = 0; l < TipImage::kLevels; ++l) {
            store->image.level[l] = store->levels[l].data();
            store->image.size[l] = size;
            size /= 2;
        }
        slot = std::move(store);
    }
    return &slot->image;
}

QString tipName(int id)
{
    static const char *names[TipCount] = { "Round", "Splatter", "Spray", "Scale", "Water drop", "Raindrop", "Streak",
                                           "Snowflake", "Star", "Heart", "Leaf", "Arrow", "Ring", "Square", "Fur tuft",
                                           "Dimple", "Rough chalk", "Ice crystal" };
    return QString::fromLatin1(names[(id >= 0 && id < TipCount) ? id : 0]);
}

double sampleTip(const TipImage &tip, int level, double fx, double fy)
{
    level = std::clamp(level, 0, TipImage::kLevels - 1);
    const int n = tip.size[level];
    const float *d = tip.level[level];
    const double x = fx * n - 0.5, y = fy * n - 0.5;
    const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    const double tx = x - x0, ty = y - y0;
    auto at = [&](int xx, int yy) -> double {
        if (xx < 0 || yy < 0 || xx >= n || yy >= n)
            return 0.0;
        return d[size_t(yy) * n + xx];
    };
    const double top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * tx;
    const double bottom = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * tx;
    return top + (bottom - top) * ty;
}

int tipLevelFor(const TipImage &tip, double diameterPixels)
{
    int level = 0;
    while (level + 1 < TipImage::kLevels && tip.size[level + 1] >= diameterPixels)
        ++level;
    return level;
}

} // namespace draw1
