// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "Types.h"

#include <QStringList>
#include <QVector>

namespace draw1 {

// One brush = one set of numbers for the stamp ("dab") engine.
struct BrushPreset {
    QString id;
    QString name;
    QString set;                // which set of the brush library it belongs to
    bool user = false;          // a preset the user saved
    StrokeKind kind = StrokeKind::Paint;

    // ---- size and colour amount ------------------------------------------------
    double size = 8.0;          // tip width in canvas pixels at full pressure
    double minSize = 1.0;       // slider range
    double maxSize = 200.0;
    double sizeMinRatio = 1.0;  // size at zero pressure, as a fraction of size
    double hardness = 0.9;      // 0 = fully soft, 1 = hard edge
    double spacing = 0.1;       // dab spacing as a fraction of the tip width
    double flow = 1.0;          // how fast colour is laid down at full pressure
    double flowMinRatio = 1.0;  // flow at zero pressure, as a fraction of flow
    double opacity = 1.0;       // per-stroke ceiling
    double pressureOpacity = 0.0; // how much a light touch pales the line, 0..1
    double pressureGamma = 1.0; // >1 = needs a firmer press

    // ---- tip shape ---------------------------------------------------------------
    double roundness = 1.0;     // short side / long side, 0.05..1  (1 = round)
    double angle = 0.0;         // direction of the long side, degrees
    double followDirection = 0.0; // 1 = the tip turns with the stroke (bristle brushes), 0 = fixed (nibs, chisels)

    // ---- surface -----------------------------------------------------------------
    double grain = 0.0;         // paper tooth (or the pattern chosen by `texture`), 0..1
    double grainScale = 1.0;    // size of the paper tooth
    double grainPressure = 0.55;// how far a firm press fills the tooth, 0..1
    double texture = 0;         // TextureId (Surfaces.h): 0 = paper, else hatching, scales, dots ...
    double tip = 0;             // TipId (Surfaces.h): 0 = round, else a picture tip
    double bristles = 0.0;      // bristle streaks, 0..1
    double bristleCount = 48;   // how many hairs across the tip, 2..64
    double load = 0.0;          // 0 = never runs dry, otherwise how many tip widths the paint lasts

    // ---- liveliness --------------------------------------------------------------
    double scatter = 0.0;       // dabs wander off the line, fraction of the tip width
    double sizeJitter = 0.0;    // random size change per dab, 0..1
    double flowJitter = 0.0;    // random strength change per dab, 0..1
    double angleJitter = 0.0;   // random turn per dab, degrees
    double taperIn = 0.0;       // the stroke starts thin and swells over this many tip widths
    double taperOut = 0.0;      // ... and ends in a point over this many tip widths (drawn when the pen lifts)
    double tipVariety = 0.0;    // picture tips: how different each dab is (shape, size, angle, strength), 0..1
    double speedThin = 0.0;     // fast strokes get thinner, 0..1

    double smudgeLength = 0.7;  // how far colour is dragged (smudge only)
};

// A setting the user can change, by name. Used by the brush sliders and for saving.
struct BrushParam {
    const char *key;
    double BrushPreset::*field;
    double min;
    double max;
};

QVector<BrushPreset> defaultBrushes();   // the whole library; the first twelve are the starting panel
QStringList brushSetOrder();             // the library's sets, in the order they are shown
QStringList defaultKit();                // the 10 brushes + 2 erasers the panel starts with (ids)
const QVector<BrushParam> &brushParams();
const BrushParam *findBrushParam(const QString &key);

} // namespace draw1
