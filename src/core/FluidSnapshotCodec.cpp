// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "FluidSnapshotCodec.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDataStream>
#include <QtGlobal>

namespace draw1 {
namespace {
constexpr quint32 magic = 0x46504431; // FPD1
constexpr quint32 version = 3;
constexpr quint64 headerBytes = 20;
constexpr quint64 recordBytes = 80;
constexpr quint64 checksumBytes = 32;

bool supportedSize(int width, int height, std::size_t maxTiles, quint64 count)
{
    return width > 0 && height > 0 && width <= 32768 && height <= 32768
        && maxTiles > 0 && maxTiles <= 64
        && count <= quint64(maxTiles) * FluidTile::side * FluidTile::side
        && count <= quint64(width) * quint64(height);
}

void configure(QDataStream &stream)
{
    stream.setVersion(QDataStream::Qt_6_0);
    stream.setByteOrder(QDataStream::BigEndian);
    stream.setFloatingPointPrecision(QDataStream::DoublePrecision);
}
}

bool encodeFluidSnapshot(const FluidSnapshot &input, std::size_t maxTiles, QByteArray &out)
{
    if (!supportedSize(input.width, input.height, maxTiles, input.cells.size()))
        return false;
    FluidSurface verifier(input.width, input.height, maxTiles);
    if (!verifier.restore(input))
        return false;
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly))
        return false;
    QDataStream stream(&buffer);
    configure(stream);
    stream << magic << version << qint32(input.width) << qint32(input.height) << quint32(input.cells.size());
    for (const auto &cell : input.cells)
        stream << qint32(cell.x) << qint32(cell.y) << cell.value.water << cell.value.pigment << cell.value.depositedPigment
               << cell.value.red << cell.value.green << cell.value.blue
               << cell.value.depositedRed << cell.value.depositedGreen << cell.value.depositedBlue;
    if (stream.status() != QDataStream::Ok)
        return false;
    buffer.close();
    bytes.append(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256));
    out = std::move(bytes);
    return true;
}

bool decodeFluidSnapshot(const QByteArray &input, std::size_t maxTiles, FluidSnapshot &out)
{
    if (input.size() < qsizetype(headerBytes + checksumBytes)
        || quint64(input.size()) > headerBytes + 64ull * FluidTile::side * FluidTile::side * recordBytes + checksumBytes)
        return false;
    const qsizetype payloadSize = input.size() - qsizetype(checksumBytes);
    if (QCryptographicHash::hash(QByteArrayView(input.constData(), payloadSize), QCryptographicHash::Sha256)
        != input.last(qsizetype(checksumBytes)))
        return false;
    QDataStream stream(input);
    configure(stream);
    quint32 actualMagic = 0, actualVersion = 0, count = 0;
    qint32 width = 0, height = 0;
    stream >> actualMagic >> actualVersion >> width >> height >> count;
    if (stream.status() != QDataStream::Ok || actualMagic != magic || actualVersion != version
        || !supportedSize(width, height, maxTiles, count)
        || quint64(payloadSize) != headerBytes + quint64(count) * recordBytes)
        return false;
    try {
        FluidSnapshot decoded;
        decoded.width = width;
        decoded.height = height;
        decoded.cells.reserve(count);
        for (quint32 i = 0; i < count; ++i) {
            qint32 x = 0, y = 0;
            FluidCell value;
            stream >> x >> y >> value.water >> value.pigment >> value.depositedPigment
                   >> value.red >> value.green >> value.blue
                   >> value.depositedRed >> value.depositedGreen >> value.depositedBlue;
            if (stream.status() != QDataStream::Ok)
                return false;
            decoded.cells.push_back({x, y, value});
        }
        FluidSurface verifier(width, height, maxTiles);
        if (stream.device()->pos() != payloadSize || !verifier.restore(decoded))
            return false;
        out = std::move(decoded);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool encodeFluidProfileSnapshot(const FluidProfileSnapshot &input, std::size_t maxTiles, QByteArray &out)
{
    try {
    if (!input.profile.isValid())
        return false;
    if (input.boundary) {
        if (!input.boundary->isValidFor(input.state.width, input.state.height)) return false;
        for (const auto &cell : input.state.cells)
            if (input.boundary->coverageAt(cell.x, cell.y) == 0) return false;
    }
    QByteArray nested;
    if (!encodeFluidSnapshot(input.state, maxTiles, nested))
        return false;
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly))
        return false;
    QDataStream stream(&buffer);
    configure(stream);
    stream << quint32(0x46505031) << quint32(3) << quint32(input.profile.material)
           << input.profile.settings.wetness << input.profile.settings.spread << input.profile.settings.dryingSeconds
           << quint64(input.elapsedTicks) << quint32(nested.size());
    if (stream.writeRawData(nested.constData(), int(nested.size())) != nested.size() || stream.status() != QDataStream::Ok)
        return false;
    const auto &boundary = input.boundary;
    stream << quint32(boundary ? 1 : 0);
    if (boundary) {
        stream << qint32(boundary->x()) << qint32(boundary->y()) << qint32(boundary->width()) << qint32(boundary->height());
        const auto &coverage = boundary->coverage();
        if (stream.writeRawData(reinterpret_cast<const char *>(coverage.data()), int(coverage.size())) != int(coverage.size()))
            return false;
    }
    if (stream.status() != QDataStream::Ok)
        return false;
    buffer.close();
    bytes.append(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256));
    out = std::move(bytes);
    return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool decodeFluidProfileSnapshot(const QByteArray &input, std::size_t maxTiles, FluidProfileSnapshot &out)
{
    try {
    constexpr quint64 profileHeader = 48;
    const quint64 maxNested = headerBytes + 64ull * FluidTile::side * FluidTile::side * recordBytes + checksumBytes;
    if (input.size() < qsizetype(profileHeader + checksumBytes)
        || quint64(input.size()) > profileHeader + maxNested + 20ull + 16ull * 1024 * 1024 + checksumBytes)
        return false;
    const qsizetype payloadSize = input.size() - qsizetype(checksumBytes);
    if (QCryptographicHash::hash(QByteArrayView(input.constData(), payloadSize), QCryptographicHash::Sha256)
        != input.last(qsizetype(checksumBytes)))
        return false;
    QDataStream stream(input);
    configure(stream);
    quint32 profileMagic = 0, profileVersion = 0, material = 0, nestedSize = 0;
    quint64 elapsedTicks = 0;
    FluidProfileSnapshot decoded;
    stream >> profileMagic >> profileVersion >> material >> decoded.profile.settings.wetness
           >> decoded.profile.settings.spread >> decoded.profile.settings.dryingSeconds >> elapsedTicks >> nestedSize;
    if (stream.status() != QDataStream::Ok || profileMagic != 0x46505031 || (profileVersion != 2 && profileVersion != 3)
        || material > quint32(FluidMaterial::Liquid) || quint64(nestedSize) > quint64(payloadSize) - profileHeader
        || (profileVersion == 2 && quint64(payloadSize) != profileHeader + quint64(nestedSize)))
        return false;
    decoded.profile.material = FluidMaterial(material);
    decoded.elapsedTicks = elapsedTicks;
    if (!decoded.profile.isValid())
        return false;
    const QByteArray nested = input.mid(qsizetype(profileHeader), qsizetype(nestedSize));
    if (!decodeFluidSnapshot(nested, maxTiles, decoded.state))
        return false;
    if (profileVersion == 3) {
        if (!stream.device()->seek(qint64(profileHeader + quint64(nestedSize))))
            return false;
        quint32 hasBoundary = 0;
        stream >> hasBoundary;
        if (stream.status() != QDataStream::Ok || hasBoundary > 1)
            return false;
        if (hasBoundary) {
            qint32 x = 0, y = 0, width = 0, height = 0;
            stream >> x >> y >> width >> height;
            if (stream.status() != QDataStream::Ok || width <= 0 || height <= 0
                || quint64(width) * quint64(height) > 16ull * 1024 * 1024
                || quint64(stream.device()->pos()) + quint64(width) * quint64(height) != quint64(payloadSize))
                return false;
            try {
                std::vector<std::uint8_t> coverage(std::size_t(width) * std::size_t(height));
                if (stream.readRawData(reinterpret_cast<char *>(coverage.data()), int(coverage.size())) != int(coverage.size()))
                    return false;
                decoded.boundary = FluidBoundary::masked(decoded.state.width, decoded.state.height, x, y, width, height, std::move(coverage));
            } catch (const std::bad_alloc &) { return false; }
        }
        if (stream.device()->pos() != payloadSize)
            return false;
    }
    // The nested decoder has already validated every cell and duplicate. Only
    // the added selection constraint remains to check here.
    if (decoded.boundary) {
        if (!decoded.boundary->isValidFor(decoded.state.width, decoded.state.height)) return false;
        for (const auto &cell : decoded.state.cells)
            if (decoded.boundary->coverageAt(cell.x, cell.y) == 0) return false;
    }
    out = std::move(decoded);
    return true;
    } catch (const std::bad_alloc &) { return false; }
}
bool encodeFluidTimedSnapshot(const FluidTimedSnapshot &input, std::size_t maxTiles, QByteArray &out)
{
    try {
        FluidClock clock;
        if (!clock.restore(input.clock)) return false;
        QByteArray nested;
        if (!encodeFluidProfileSnapshot(input.profile, maxTiles, nested)) return false;
        QByteArray bytes;
        QBuffer buffer(&bytes);
        if (!buffer.open(QIODevice::WriteOnly)) return false;
        QDataStream stream(&buffer);
        configure(stream);
        stream << quint32(0x4654494d) << quint32(1) << quint64(input.clock.pendingScaledUnits)
               << quint32(input.clock.paused ? 1 : 0) << quint32(nested.size());
        if (stream.writeRawData(nested.constData(), int(nested.size())) != nested.size()
            || stream.status() != QDataStream::Ok) return false;
        buffer.close();
        bytes.append(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256));
        out = std::move(bytes);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool decodeFluidTimedSnapshot(const QByteArray &input, std::size_t maxTiles, FluidTimedSnapshot &out)
{
    try {
        constexpr quint64 timedHeader = 24;
        constexpr quint64 maxProfile = 48ull + headerBytes + 64ull * FluidTile::side * FluidTile::side * recordBytes
            + checksumBytes + 20ull + 16ull * 1024 * 1024 + checksumBytes;
        if (input.size() < qsizetype(timedHeader + checksumBytes)
            || quint64(input.size()) > timedHeader + maxProfile + checksumBytes) return false;
        const qsizetype payloadSize = input.size() - qsizetype(checksumBytes);
        if (QCryptographicHash::hash(QByteArrayView(input.constData(), payloadSize), QCryptographicHash::Sha256)
            != input.last(qsizetype(checksumBytes))) return false;
        QDataStream stream(input);
        configure(stream);
        quint32 magicValue = 0, versionValue = 0, pausedValue = 0, size = 0;
        quint64 pending = 0;
        stream >> magicValue >> versionValue >> pending >> pausedValue >> size;
        if (stream.status() != QDataStream::Ok || magicValue != 0x4654494d || versionValue != 1
            || pausedValue > 1 || quint64(payloadSize) != timedHeader + quint64(size)) return false;
        FluidTimedSnapshot decoded;
        decoded.clock = {pending, pausedValue == 1};
        FluidClock clock;
        if (!clock.restore(decoded.clock)
            || !decodeFluidProfileSnapshot(input.mid(qsizetype(timedHeader), qsizetype(size)), maxTiles, decoded.profile))
            return false;
        out = std::move(decoded);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}
} // namespace draw1
