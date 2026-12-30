// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#pragma once

#include "FluidProfiledSurface.h"
#include "FluidTimedSurface.h"
#include <QByteArray>

namespace draw1 {
// Internal experimental payload only. It is not the Draw1 document format.
bool encodeFluidSnapshot(const FluidSnapshot &input, std::size_t maxTiles, QByteArray &out);
bool decodeFluidSnapshot(const QByteArray &input, std::size_t maxTiles, FluidSnapshot &out);
bool encodeFluidProfileSnapshot(const FluidProfileSnapshot &input, std::size_t maxTiles, QByteArray &out);
bool decodeFluidProfileSnapshot(const QByteArray &input, std::size_t maxTiles, FluidProfileSnapshot &out);
bool encodeFluidTimedSnapshot(const FluidTimedSnapshot &input, std::size_t maxTiles, QByteArray &out);
bool decodeFluidTimedSnapshot(const QByteArray &input, std::size_t maxTiles, FluidTimedSnapshot &out);
}
