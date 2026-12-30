// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include <QString>

namespace draw1 {

// ---------------------------------------------------------------------------
// Surfaces: what the brush meets on the paper.
//
// A *texture* is a 512 x 512 tiling height map (0..1) in picture space. Colour
// lands on the high parts first; pressing harder lets it into the low parts.
// Paper tooth is texture 0; hatching, scales, dimples, halftone and the other
// pattern brushes are the same idea with a drawn pattern instead of noise.
//
// A *tip* is the shape of one dab. Tip 0 is the round tip worked out exactly
// in Document::stampDab; the others are pictures (star, snowflake, splatter...),
// made once in code and kept at several sizes so small dabs stay smooth.
// ---------------------------------------------------------------------------

constexpr int kTextureSize = 512;
constexpr int kTextureMask = kTextureSize - 1;

enum TextureId {
    TexPaper = 0, TexCanvas, TexHatch, TexHatchWavy, TexHatchCurvy, TexScales, TexDimples, TexSponge,
    TexFrost, TexWater, TexStipple, TexHalftone, TexStripes, TexGrid, TexZigzag, TexCount
};

enum TipId {
    TipRound = 0, TipSplatter, TipSpray, TipScale, TipDroplet, TipTeardrop, TipStreak, TipSnowflake, TipStar,
    TipHeart, TipLeaf, TipArrow, TipRing, TipSquare, TipFur, TipDimple, TipRough, TipFrost, TipCount
};

struct Texture {
    const float *data = nullptr; // kTextureSize * kTextureSize values
    bool crisp = false;          // a drawn pattern: sharp threshold instead of a soft one
};

// Always valid: an unknown id gives paper.
Texture surfaceTexture(int id);
QString textureName(int id);

struct TipImage {
    static constexpr int kLevels = 5;  // 256, 128, 64, 32, 16 pixels
    const float *level[kLevels] = {};
    int size[kLevels] = {};
};

// Each picture tip comes in a few versions (0 = the tip as designed, the others slightly
// different shapes of the same thing) so a stroke of drops or flakes never repeats itself.
constexpr int kTipVariants = 6;
// nullptr for the round tip (and unknown ids).
const TipImage *tipImage(int id, int variant = 0);
QString tipName(int id);

// Bilinear sample of one size of a tip. (fx, fy) run 0..1 across the tip; outside is 0.
double sampleTip(const TipImage &tip, int level, double fx, double fy);
// The smallest stored size that still has at least one texel per screen pixel.
int tipLevelFor(const TipImage &tip, double diameterPixels);

} // namespace draw1
