// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "BrushPreset.h"
#include "Surfaces.h"

#include <utility>

namespace draw1 {

static BrushPreset make(const char *id, const char *name, StrokeKind kind, double size, double minSize,
                        double maxSize, double sizeMinRatio, double hardness, double spacing, double flow,
                        double flowMinRatio, double opacity, double grain, double gamma)
{
    BrushPreset b;
    b.id = QString::fromLatin1(id);
    b.name = QString::fromLatin1(name);
    b.kind = kind;
    b.size = size;
    b.minSize = minSize;
    b.maxSize = maxSize;
    b.sizeMinRatio = sizeMinRatio;
    b.hardness = hardness;
    b.spacing = spacing;
    b.flow = flow;
    b.flowMinRatio = flowMinRatio;
    b.opacity = opacity;
    b.grain = grain;
    b.pressureGamma = gamma;
    return b;
}

namespace {

// Shorthand for the library: a brush starts from these numbers and changes a few.
BrushPreset base(const char *id, const char *name, StrokeKind kind, double size, double maxSize = 300.0)
{
    BrushPreset b;
    b.id = QString::fromLatin1(id);
    b.name = QString::fromLatin1(name);
    b.kind = kind;
    b.size = size;
    b.minSize = 1.0;
    b.maxSize = maxSize;
    return b;
}

// A brush that paints a pattern (hatching, scales, dots): the pattern shows where you brush.
BrushPreset pattern(const char *id, const char *name, int texture, double scale, double size, double press = 0.5)
{
    BrushPreset b = base(id, name, StrokeKind::Paint, size, 400.0);
    b.texture = texture;
    b.grain = 1.0;
    b.grainScale = scale;
    b.grainPressure = press;
    b.hardness = 0.55;
    b.spacing = 0.06;
    b.flow = 0.9;
    b.sizeMinRatio = 0.75;
    return b;
}

// A brush that stamps a picture along the stroke (a star, a snowflake, a drop of water).
BrushPreset stamp(const char *id, const char *name, int tip, double size, double spacing)
{
    BrushPreset b = base(id, name, StrokeKind::Paint, size, 400.0);
    b.tip = tip;
    b.spacing = spacing;
    b.hardness = 1.0;
    b.sizeMinRatio = 0.5;
    return b;
}

} // namespace

QStringList brushSetOrder()
{
    return { QStringLiteral("Essentials"), QStringLiteral("Pencils"), QStringLiteral("Mechanical pencils"),
             QStringLiteral("Calligraphy 1 - broad nibs"), QStringLiteral("Calligraphy 2 - brush pens"),
             QStringLiteral("Calligraphy 3 - markers"), QStringLiteral("Spray cans"),
             QStringLiteral("Paint brushes 1 - oils"), QStringLiteral("Paint brushes 2 - water"),
             QStringLiteral("Texture pack"), QStringLiteral("Crosshatch 1 - straight"),
             QStringLiteral("Crosshatch 2 - wavy"), QStringLiteral("Crosshatch 3 - curvy"), QStringLiteral("Nature"),
             QStringLiteral("Animal"), QStringLiteral("Scales"), QStringLiteral("Dimples"), QStringLiteral("Patterns"),
             QStringLiteral("Vector shapes"), QStringLiteral("Blenders"), QStringLiteral("Erasers"), QStringLiteral("Clone"), QStringLiteral("My presets") };
}

QStringList defaultKit()
{
    return { QStringLiteral("pencil"), QStringLiteral("ballpoint"), QStringLiteral("inkpen"), QStringLiteral("calligraphy"),
             QStringLiteral("marker"), QStringLiteral("paintbrush"), QStringLiteral("drybrush"), QStringLiteral("airbrush"),
             QStringLiteral("charcoal"), QStringLiteral("smudge"), QStringLiteral("eraser_hard"), QStringLiteral("eraser_soft") };
}

QVector<BrushPreset> defaultBrushes()
{
    using K = StrokeKind;
    QVector<BrushPreset> v;
    BrushPreset b;
    QString set;
    auto add = [&](const BrushPreset &brush) {
        BrushPreset copy = brush;
        copy.set = set;
        v << copy;
    };

    // ================================================================ Essentials
    // (the first twelve; also the panel's starting brushes)
    set = QStringLiteral("Essentials");
    {
        QVector<BrushPreset> e;
        //         id             name           kind      size  min  max   szMin hard  space flow  flMin opac  grain gamma
        // Graphite on paper: the tooth of the paper shows, a light touch gives a pale line.
        b = make("pencil",      "Pencil",       K::Paint,   4.0, 1.0,  60.0, 0.60, 0.55, 0.10, 0.80, 0.45, 0.95, 0.55, 1.0);
        b.pressureOpacity = 0.75;
        b.sizeJitter = 0.06;
        e << b;

        // Even line, slightly paler when the pen barely touches.
        b = make("ballpoint",   "Ballpoint",    K::Paint,   2.5, 1.0,  30.0, 0.80, 0.90, 0.08, 1.00, 0.60, 1.00, 0.10, 1.0);
        b.pressureOpacity = 0.35;
        e << b;

        // Flexible nib: swells with pressure, thins when the hand moves fast, starts with a point.
        b = make("inkpen",      "Ink Pen",      K::Paint,   7.0, 1.0,  80.0, 0.10, 0.98, 0.05, 1.00, 1.00, 1.00, 0.00, 1.4);
        b.taperIn = 1.2;
        b.speedThin = 0.30;
        e << b;

        // Broad-edged nib held at a fixed angle: thick and thin come from the direction of the stroke.
        b = make("calligraphy", "Calligraphy",  K::Paint,  14.0, 2.0, 120.0, 0.75, 0.98, 0.04, 1.00, 1.00, 1.00, 0.00, 1.0);
        b.roundness = 0.16;
        b.angle = 40.0;
        e << b;

        // Chisel-tip felt marker: flat see-through colour that darkens where strokes cross.
        b = make("marker",      "Marker",       K::Paint,  22.0, 2.0, 200.0, 0.85, 0.92, 0.05, 0.90, 0.85, 0.55, 0.00, 1.0);
        b.roundness = 0.45;
        b.angle = 35.0;
        e << b;

        // Flat bristle brush with plenty of paint: faint streaks along the stroke.
        b = make("paintbrush",  "Paintbrush",   K::Paint,  28.0, 2.0, 300.0, 0.35, 0.80, 0.05, 0.90, 0.60, 1.00, 0.00, 1.0);
        b.roundness = 0.55;
        b.followDirection = 1.0;
        b.bristles = 0.40;
        b.pressureOpacity = 0.25;
        b.taperIn = 0.5;
        e << b;

        // The same brush nearly out of paint: broken, streaky, catches the paper.
        b = make("drybrush",    "Dry Brush",    K::Paint,  34.0, 2.0, 300.0, 0.45, 0.85, 0.05, 0.85, 0.50, 1.00, 0.35, 1.0);
        b.roundness = 0.50;
        b.followDirection = 1.0;
        b.bristles = 0.95;
        b.load = 14.0;
        b.grainScale = 1.2;
        b.pressureOpacity = 0.45;
        e << b;

        b = make("airbrush",    "Airbrush",     K::Paint,  90.0, 4.0, 500.0, 0.60, 0.00, 0.10, 0.10, 0.25, 1.00, 0.00, 1.0);
        e << b;

        // Stick of charcoal dragged on its side: wide, rough, grabs only the peaks of the paper.
        b = make("charcoal",    "Charcoal",     K::Paint,  30.0, 2.0, 300.0, 0.70, 0.45, 0.07, 0.60, 0.35, 0.95, 0.85, 1.0);
        b.grainScale = 1.25;
        b.roundness = 0.70;
        b.angle = 20.0;
        b.angleJitter = 25.0;
        b.sizeJitter = 0.15;
        b.scatter = 0.05;
        b.flowJitter = 0.30;
        b.pressureOpacity = 0.70;
        e << b;

        e << make("smudge",      "Smudge",      K::Smudge, 36.0, 4.0, 300.0, 0.70, 0.35, 0.10, 0.65, 0.60, 1.00, 0.00, 1.0);
        e << make("eraser_hard", "Hard Eraser", K::Erase,  24.0, 1.0, 400.0, 0.60, 0.95, 0.06, 1.00, 1.00, 1.00, 0.00, 1.0);
        e << make("eraser_soft", "Soft Eraser", K::Erase,  80.0, 4.0, 500.0, 0.70, 0.00, 0.12, 0.20, 0.30, 1.00, 0.00, 1.0);
        for (const BrushPreset &x : e)
            add(x);
    }

    // ================================================================ Blenders
    // These use the existing smudge engine; they do not simulate wet paint.
    set = QStringLiteral("Blenders");
    b = base("blender_finger", "Finger Smudge", K::Smudge, 36.0);
    b.hardness = 0.35;
    b.spacing = 0.10;
    b.flow = 0.65;
    b.sizeMinRatio = 0.70;
    b.smudgeLength = 0.70;
    add(b);
    b = base("blender_painterly", "Painterly Smudge", K::Smudge, 48.0);
    b.hardness = 0.55;
    b.spacing = 0.08;
    b.flow = 0.80;
    b.sizeMinRatio = 0.55;
    b.smudgeLength = 0.85;
    add(b);

    // ================================================================ Pencils (2H ... 8B)
    set = QStringLiteral("Pencils");
    {
        struct Grade { const char *id, *name; double size, opacity, grain, hardness, flow; };
        const Grade grades[] = {
            { "pencil_2h", "2H pencil", 3.0, 0.55, 0.72, 0.78, 0.70 }, { "pencil_h", "H pencil", 3.2, 0.65, 0.66, 0.72, 0.74 },
            { "pencil_hb", "HB pencil", 3.5, 0.80, 0.60, 0.65, 0.78 }, { "pencil_2b", "2B pencil", 4.0, 0.90, 0.55, 0.58, 0.82 },
            { "pencil_4b", "4B pencil", 5.0, 0.95, 0.50, 0.52, 0.86 }, { "pencil_6b", "6B pencil", 6.0, 1.00, 0.45, 0.45, 0.90 },
            { "pencil_8b", "8B pencil", 7.0, 1.00, 0.40, 0.40, 0.92 },
        };
        for (const Grade &g : grades) {
            b = base(g.id, g.name, K::Paint, g.size, 60.0);
            b.opacity = g.opacity;
            b.grain = g.grain;
            b.hardness = g.hardness;
            b.flow = g.flow;
            b.flowMinRatio = 0.45;
            b.sizeMinRatio = 0.6;
            b.pressureOpacity = 0.8;
            b.sizeJitter = 0.05;
            add(b);
        }
    }

    // ================================================================ Mechanical pencils: even width
    set = QStringLiteral("Mechanical pencils");
    {
        const struct { const char *id, *name; double size; } leads[] = {
            { "mech_03", "Mechanical 0.3 mm", 2.0 }, { "mech_05", "Mechanical 0.5 mm", 3.0 },
            { "mech_07", "Mechanical 0.7 mm", 4.0 }, { "mech_09", "Mechanical 0.9 mm", 5.0 },
        };
        for (const auto &l : leads) {
            b = base(l.id, l.name, K::Paint, l.size, 20.0);
            b.sizeMinRatio = 0.9;
            b.hardness = 0.85;
            b.grain = 0.5;
            b.opacity = 0.85;
            b.pressureOpacity = 0.6;
            b.flow = 0.8;
            b.spacing = 0.08;
            add(b);
        }
    }

    // ================================================================ Calligraphy 1: broad-edged nibs
    set = QStringLiteral("Calligraphy 1 - broad nibs");
    for (const auto &n : { std::make_pair("nib_30", 30.0), std::make_pair("nib_45", 45.0), std::make_pair("nib_60", 60.0) }) {
        b = base(n.first, "", K::Paint, 14.0, 120.0);
        b.name = QStringLiteral("Nib %1\u00b0").arg(int(n.second));
        b.roundness = 0.14;
        b.angle = n.second;
        b.hardness = 0.98;
        b.spacing = 0.04;
        b.sizeMinRatio = 0.75;
        add(b);
    }
    b = base("italic_wide", "Wide italic", K::Paint, 22.0, 160.0);
    b.roundness = 0.1;
    b.angle = 40;
    b.hardness = 0.98;
    b.spacing = 0.04;
    b.sizeMinRatio = 0.85;
    add(b);

    // ================================================================ Calligraphy 2: pointed brush pens
    set = QStringLiteral("Calligraphy 2 - brush pens");
    b = base("brushpen", "Brush pen", K::Paint, 12.0, 120.0);
    b.sizeMinRatio = 0.08;
    b.pressureGamma = 1.3;
    b.taperIn = 1.5;
    b.speedThin = 0.35;
    b.hardness = 0.95;
    b.spacing = 0.05;
    add(b);
    b = base("copperplate", "Copperplate", K::Paint, 9.0, 80.0);
    b.sizeMinRatio = 0.04;
    b.pressureGamma = 1.7;
    b.hardness = 0.98;
    b.spacing = 0.04;
    add(b);
    b = base("sumi", "Sumi brush", K::Paint, 26.0, 200.0);
    b.bristles = 0.35;
    b.bristleCount = 30;
    b.roundness = 0.6;
    b.followDirection = 1;
    b.taperIn = 1.0;
    b.sizeMinRatio = 0.15;
    b.hardness = 0.85;
    b.load = 40;
    b.spacing = 0.05;
    add(b);

    // ================================================================ Calligraphy 3: chisel markers
    set = QStringLiteral("Calligraphy 3 - markers");
    b = base("chisel", "Chisel marker", K::Paint, 24.0, 200.0);
    b.roundness = 0.3;
    b.angle = 30;
    b.opacity = 0.75;
    b.hardness = 0.95;
    b.flow = 0.9;
    b.spacing = 0.04;
    b.sizeMinRatio = 0.9;
    add(b);
    b = base("feltflat", "Flat felt pen", K::Paint, 18.0, 160.0);
    b.roundness = 0.22;
    b.angle = 0;
    b.hardness = 0.95;
    b.spacing = 0.04;
    b.sizeMinRatio = 0.85;
    add(b);
    b = base("gothic", "Gothic nib", K::Paint, 18.0, 160.0);
    b.roundness = 0.12;
    b.angle = 35;
    b.hardness = 0.99;
    b.spacing = 0.035;
    b.sizeMinRatio = 0.9;
    add(b);
    b = base("ruling", "Ruling pen", K::Paint, 6.0, 60.0);
    b.sizeMinRatio = 0.2;
    b.flowJitter = 0.2;
    b.hardness = 1.0;
    b.taperIn = 1.0;
    b.spacing = 0.05;
    add(b);

    // ================================================================ Spray cans
    set = QStringLiteral("Spray cans");
    b = stamp("spraypaint", "Spray paint", TipSpray, 70.0, 0.08);
    b.flow = 0.5;
    b.scatter = 0.1;
    b.sizeMinRatio = 0.6;
    b.angleJitter = 180;
    add(b);
    b = stamp("splatter", "Splatter", TipSplatter, 80.0, 1.5);
    b.sizeJitter = 0.5;
    b.angleJitter = 180;
    b.scatter = 0.6;
    add(b);
    b = base("mist", "Fine mist", K::Paint, 100.0, 500.0);
    b.hardness = 0.0;
    b.flow = 0.06;
    b.texture = TexStipple;
    b.grain = 0.5;
    b.grainPressure = 0.4;
    add(b);
    b = stamp("speckle", "Speckle", TipSpray, 120.0, 0.6);
    b.scatter = 0.8;
    b.angleJitter = 180;
    b.flow = 0.9;
    add(b);

    // ================================================================ Paint brushes 1: oils and acrylics
    set = QStringLiteral("Paint brushes 1 - oils");
    b = base("oil_round", "Round", K::Paint, 24.0);
    b.bristles = 0.3;
    b.roundness = 0.9;
    b.followDirection = 1;
    b.hardness = 0.85;
    b.pressureOpacity = 0.2;
    b.taperIn = 0.5;
    b.spacing = 0.05;
    b.sizeMinRatio = 0.4;
    add(b);
    b = base("oil_flat", "Flat", K::Paint, 30.0);
    b.roundness = 0.3;
    b.followDirection = 1;
    b.bristles = 0.45;
    b.hardness = 0.85;
    b.spacing = 0.04;
    b.sizeMinRatio = 0.6;
    add(b);
    b = base("oil_filbert", "Filbert", K::Paint, 28.0);
    b.roundness = 0.55;
    b.followDirection = 1;
    b.bristles = 0.4;
    b.hardness = 0.7;
    b.spacing = 0.05;
    b.sizeMinRatio = 0.45;
    add(b);
    b = base("oil_fan", "Fan", K::Paint, 50.0);
    b.roundness = 0.12;
    b.followDirection = 1;
    b.bristles = 1.0;
    b.bristleCount = 14;
    b.flow = 0.7;
    b.opacity = 0.8;
    b.spacing = 0.04;
    b.sizeMinRatio = 0.8;
    add(b);
    b = base("rigger", "Rigger", K::Paint, 5.0, 60.0);
    b.sizeMinRatio = 0.1;
    b.taperIn = 3.0;
    b.speedThin = 0.3;
    b.hardness = 0.95;
    b.spacing = 0.05;
    add(b);
    b = base("knife", "Palette knife", K::Paint, 30.0);
    b.roundness = 0.15;
    b.followDirection = 1;
    b.hardness = 1.0;
    b.grain = 0.35;
    b.texture = TexCanvas;
    b.spacing = 0.03;
    b.sizeMinRatio = 0.9;
    add(b);

    // ================================================================ Paint brushes 2: water media
    set = QStringLiteral("Paint brushes 2 - water");
    b = base("wc_wash", "Watercolour wash", K::Paint, 80.0, 500.0);
    b.hardness = 0.1;
    b.flow = 0.12;
    b.opacity = 0.55;
    b.grain = 0.3;
    b.grainPressure = 0.3;
    b.sizeMinRatio = 0.7;
    add(b);
    b = base("wc_round", "Watercolour round", K::Paint, 24.0);
    b.hardness = 0.5;
    b.flow = 0.3;
    b.opacity = 0.7;
    b.sizeMinRatio = 0.3;
    b.grain = 0.25;
    add(b);
    b = base("gouache", "Gouache", K::Paint, 26.0);
    b.roundness = 0.6;
    b.followDirection = 1;
    b.bristles = 0.25;
    b.hardness = 0.85;
    b.spacing = 0.05;
    b.sizeMinRatio = 0.45;
    add(b);
    b = base("inkwash", "Ink wash", K::Paint, 60.0, 400.0);
    b.hardness = 0.0;
    b.flow = 0.2;
    b.opacity = 0.45;
    b.sizeMinRatio = 0.6;
    add(b);
    b = stamp("sponge_dab", "Sponge dab", TipRough, 60.0, 0.5);
    b.texture = TexSponge;
    b.grain = 0.8;
    b.angleJitter = 180;
    b.sizeJitter = 0.2;
    add(b);

    // ================================================================ Texture pack
    set = QStringLiteral("Texture pack");
    b = pattern("tx_canvas", "Canvas", TexCanvas, 1.0, 60.0, 0.55);
    b.grain = 0.9;
    add(b);
    add(pattern("tx_sponge", "Sponge", TexSponge, 1.0, 60.0, 0.5));
    add(pattern("tx_stipple", "Stipple", TexStipple, 1.0, 60.0, 0.5));
    add(pattern("tx_grit", "Grit", TexPaper, 3.5, 60.0, 0.4));
    b = stamp("tx_chalk", "Rough chalk", TipRough, 24.0, 0.15);
    b.grain = 0.6;
    b.grainScale = 1.5;
    b.angleJitter = 180;
    b.sizeMinRatio = 0.7;
    add(b);
    add(pattern("tx_burlap", "Burlap", TexCanvas, 2.5, 80.0, 0.45));

    // ================================================================ Crosshatch: a light touch draws one
    // direction of lines, pressing harder adds the second and third
    const struct { const char *set, *prefix, *label; int texture; } hatches[] = {
        { "Crosshatch 1 - straight", "hatch", "Hatch", TexHatch },
        { "Crosshatch 2 - wavy", "whatch", "Wavy hatch", TexHatchWavy },
        { "Crosshatch 3 - curvy", "chatch", "Curvy hatch", TexHatchCurvy },
    };
    for (const auto &h : hatches) {
        set = QString::fromLatin1(h.set);
        const struct { const char *suffix, *name; double scale, size; } weights[] = {
            { "_fine", "fine", 0.6, 50.0 }, { "_medium", "medium", 1.0, 70.0 }, { "_bold", "bold", 1.7, 90.0 } };
        for (const auto &w : weights) {
            const QByteArray id = QByteArray(h.prefix) + w.suffix;
            b = pattern(id.constData(), "", h.texture, w.scale, w.size, 0.55);
            b.name = QStringLiteral("%1, %2").arg(QLatin1String(h.label), QLatin1String(w.name));
            add(b);
        }
    }

    // ================================================================ Nature
    set = QStringLiteral("Nature");
    b = pattern("water", "Water", TexWater, 1.0, 90.0, 0.5);
    b.hardness = 0.2;
    b.flow = 0.4;
    b.opacity = 0.8;
    add(b);
    b = base("wind", "Wind", K::Paint, 40.0);
    b.bristles = 1.0;
    b.bristleCount = 6;
    b.roundness = 0.35;
    b.followDirection = 1;
    b.flow = 0.6;
    b.opacity = 0.5;
    b.taperIn = 2.5;
    b.speedThin = 0.3;
    b.load = 30;
    b.pressureOpacity = 0.6;
    b.hardness = 0.5;
    b.spacing = 0.04;
    add(b);
    b = stamp("snow", "Snow", TipSnowflake, 22.0, 0.8);
    b.scatter = 2.0;
    b.sizeJitter = 0.6;
    b.angleJitter = 180;
    b.flowJitter = 0.4;
    add(b);
    b = pattern("frost", "Frost", TexFrost, 1.0, 70.0, 0.5);
    b.hardness = 0.3;
    b.flow = 0.5;
    add(b);
    b = stamp("ice", "Ice crystals", TipFrost, 40.0, 1.1);
    b.scatter = 1.2;
    b.sizeJitter = 0.5;
    b.angleJitter = 180;
    add(b);
    b = stamp("waterdrops", "Water drops", TipDroplet, 30.0, 1.0);
    b.scatter = 1.8;
    b.sizeJitter = 0.6;
    add(b);
    b = stamp("rain", "Rain", TipStreak, 40.0, 0.4);
    b.angle = 15;
    b.scatter = 1.5;
    b.sizeJitter = 0.4;
    b.flowJitter = 0.5;
    b.opacity = 0.8;
    b.sizeMinRatio = 0.8;
    add(b);
    b = stamp("raindrops", "Raindrops", TipTeardrop, 18.0, 0.9);
    b.scatter = 2.5;
    b.sizeJitter = 0.5;
    add(b);

    // ================================================================ Animal: fur and hair
    set = QStringLiteral("Animal");
    b = stamp("fur", "Fur", TipFur, 40.0, 0.35);
    b.followDirection = 1;
    b.angleJitter = 18;
    b.scatter = 0.25;
    b.sizeJitter = 0.25;
    b.flowJitter = 0.3;
    b.sizeMinRatio = 0.6;
    add(b);
    const struct { const char *id, *name; double count, grain; } hairs[] = {
        { "hair_fine", "Hair, fine", 48, 0.0 }, { "hair_medium", "Hair, medium", 22, 0.0 }, { "hair_coarse", "Hair, coarse", 10, 0.2 } };
    for (const auto &h : hairs) {
        b = base(h.id, h.name, K::Paint, 30.0);
        b.bristles = 1.0;
        b.bristleCount = h.count;
        b.grain = h.grain;
        b.roundness = 0.35;
        b.followDirection = 1;
        b.spacing = 0.04;
        b.sizeMinRatio = 0.7;
        b.taperIn = 2.0;
        b.speedThin = 0.2;
        b.pressureOpacity = 0.3;
        b.hardness = 0.8;
        add(b);
    }

    // ================================================================ Scales
    set = QStringLiteral("Scales");
    add(pattern("scales_fish", "Fish scales", TexScales, 1.0, 80.0, 0.55));
    add(pattern("scales_dragon", "Dragon scales", TexScales, 2.0, 120.0, 0.55));
    b = stamp("scale_stamp", "Scale stamp", TipScale, 40.0, 0.55);
    b.followDirection = 1;
    add(b);

    // ================================================================ Dimples
    set = QStringLiteral("Dimples");
    b = pattern("dimples", "Dimples", TexDimples, 1.0, 80.0, 0.5);
    b.hardness = 0.3;
    add(b);
    b = pattern("hammered", "Hammered metal", TexDimples, 2.0, 100.0, 0.5);
    b.hardness = 0.3;
    add(b);
    b = stamp("dimple_stamp", "Dimple stamp", TipDimple, 30.0, 1.2);
    b.scatter = 0.6;
    b.sizeJitter = 0.3;
    add(b);

    // ================================================================ Patterns
    set = QStringLiteral("Patterns");
    add(pattern("halftone", "Halftone dots", TexHalftone, 1.0, 70.0, 0.7));
    add(pattern("stripes", "Stripes", TexStripes, 1.0, 70.0, 0.6));
    add(pattern("grid", "Grid", TexGrid, 1.0, 70.0, 0.6));
    add(pattern("zigzag", "Zigzag", TexZigzag, 1.0, 70.0, 0.6));

    // ================================================================ Vector shapes, stamped along the stroke
    set = QStringLiteral("Vector shapes");
    b = stamp("shape_star", "Stars", TipStar, 40.0, 1.3);
    b.sizeJitter = 0.15;
    add(b);
    b = stamp("shape_heart", "Hearts", TipHeart, 40.0, 1.3);
    b.sizeJitter = 0.15;
    add(b);
    b = stamp("shape_leaf", "Leaves", TipLeaf, 40.0, 1.0);
    b.followDirection = 1;
    b.sizeJitter = 0.2;
    b.angleJitter = 15;
    add(b);
    b = stamp("shape_arrow", "Arrows", TipArrow, 40.0, 1.5);
    b.followDirection = 1;
    add(b);
    add(stamp("shape_ring", "Rings", TipRing, 40.0, 1.3));
    add(stamp("shape_square", "Squares", TipSquare, 30.0, 1.3));

    // ================================================================ More erasers
    set = QStringLiteral("Erasers");
    b = base("eraser_pencil", "Pencil eraser", K::Erase, 16.0, 200.0);
    b.grain = 0.5;
    b.hardness = 0.8;
    b.spacing = 0.06;
    b.sizeMinRatio = 0.7;
    add(b);
    b = base("eraser_kneaded", "Kneaded eraser", K::Erase, 40.0, 300.0);
    b.hardness = 0.2;
    b.flow = 0.15;
    b.sizeMinRatio = 0.6;
    add(b);
    b = stamp("eraser_block", "Block eraser", TipSquare, 30.0, 0.06);
    b.kind = K::Erase;
    b.followDirection = 0;
    b.sizeMinRatio = 0.9;
    add(b);
    // Finishing touches across the library:
    for (BrushPreset &brush : v) {
        // a line that starts with a point also ends with one
        if (brush.kind == K::Paint && brush.taperIn > 0.0 && brush.tip == 0)
            brush.taperOut = brush.taperIn;
        // stamps of things that are never twice the same (drops, flakes, splashes, tufts) vary
        // from dab to dab; the crisp shapes of the vector set stay exact
        const int t = int(brush.tip);
        const bool natural = t == TipSplatter || t == TipSpray || t == TipDroplet || t == TipTeardrop
                             || t == TipSnowflake || t == TipFrost || t == TipFur || t == TipRough || t == TipDimple
                             || t == TipStreak || t == TipLeaf || t == TipScale;
        if (natural && brush.set != QLatin1String("Vector shapes") && brush.tipVariety <= 0.0)
            brush.tipVariety = 0.65;
    }
    set = QStringLiteral("Clone");
    b = base("clone", "Clone Brush", K::Clone, 32.0, 500.0);
    b.hardness = 0.8;
    b.spacing = 0.08;
    b.opacity = 1.0;
    b.flow = 1.0;
    add(b);

    return v;
}

const QVector<BrushParam> &brushParams()
{
    using B = BrushPreset;
    static const QVector<BrushParam> params = {
        { "size", &B::size, 0.5, 1000.0 },          // further limited by the brush's own minSize / maxSize
        { "opacity", &B::opacity, 0.01, 1.0 },
        { "flow", &B::flow, 0.01, 1.0 },
        { "hardness", &B::hardness, 0.0, 1.0 },
        { "spacing", &B::spacing, 0.02, 4.0 },
        { "sizeMinRatio", &B::sizeMinRatio, 0.02, 1.0 },
        { "pressureOpacity", &B::pressureOpacity, 0.0, 1.0 },
        { "roundness", &B::roundness, 0.08, 1.0 },
        { "angle", &B::angle, -90.0, 90.0 },
        { "followDirection", &B::followDirection, 0.0, 1.0 },
        { "grain", &B::grain, 0.0, 1.0 },
        { "grainScale", &B::grainScale, 0.5, 4.0 },
        { "grainPressure", &B::grainPressure, 0.0, 1.0 },
        { "texture", &B::texture, 0.0, double(TexCount - 1) },
        { "tip", &B::tip, 0.0, double(TipCount - 1) },
        { "bristles", &B::bristles, 0.0, 1.0 },
        { "bristleCount", &B::bristleCount, 2.0, 64.0 },
        { "load", &B::load, 0.0, 60.0 },
        { "scatter", &B::scatter, 0.0, 3.0 },
        { "sizeJitter", &B::sizeJitter, 0.0, 1.0 },
        { "flowJitter", &B::flowJitter, 0.0, 1.0 },
        { "angleJitter", &B::angleJitter, 0.0, 180.0 },
        { "taperIn", &B::taperIn, 0.0, 6.0 },
        { "taperOut", &B::taperOut, 0.0, 6.0 },
        { "tipVariety", &B::tipVariety, 0.0, 1.0 },
        { "speedThin", &B::speedThin, 0.0, 0.9 },
    };
    return params;
}

const BrushParam *findBrushParam(const QString &key)
{
    for (const BrushParam &p : brushParams()) {
        if (key == QLatin1String(p.key))
            return &p;
    }
    return nullptr;
}

} // namespace draw1
