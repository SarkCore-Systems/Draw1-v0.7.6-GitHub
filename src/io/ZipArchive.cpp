// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ZipArchive.h"

#include <mz.h>
#include <mz_strm.h>
#include <mz_zip.h>
#include <mz_zip_rw.h>

#include <algorithm>
#include <limits>
#include <memory>
#include <new>

#include <QStringList>
#include <QSet>

namespace draw1 {
namespace {

struct ReaderDeleter {
    void operator()(void *zip) const noexcept
    {
        if (!zip)
            return;
        mz_zip_close(zip);
        void *toDelete = zip;
        mz_zip_delete(&toDelete);
    }
};

using ReaderPtr = std::unique_ptr<void, ReaderDeleter>;

struct DeviceStream {
    mz_stream stream{};
    QIODevice *device = nullptr;
    qint64 start = 0;
    qint64 size = 0;
    bool opened = false;
    bool hadError = false;
};

DeviceStream *asDeviceStream(void *stream)
{
    return reinterpret_cast<DeviceStream *>(stream);
}

int32_t deviceStreamOpen(void *stream, const char *, int32_t mode)
{
    auto *context = asDeviceStream(stream);
    if (!context || !context->device || (mode & MZ_OPEN_MODE_READ) == 0
        || !context->device->isOpen() || !context->device->isReadable()
        || !context->device->seek(context->start)) {
        if (context)
            context->hadError = true;
        return MZ_STREAM_ERROR;
    }
    context->opened = true;
    context->hadError = false;
    return MZ_OK;
}

int32_t deviceStreamIsOpen(void *stream)
{
    const auto *context = asDeviceStream(stream);
    return context && context->opened && context->device ? MZ_OK : MZ_STREAM_ERROR;
}

int32_t deviceStreamRead(void *stream, void *buffer, int32_t length)
{
    auto *context = asDeviceStream(stream);
    if (!context || !context->opened || !context->device || !buffer || length < 0)
        return MZ_PARAM_ERROR;
    const qint64 relativePosition = context->device->pos() - context->start;
    if (relativePosition < 0 || relativePosition > context->size) {
        context->hadError = true;
        return MZ_STREAM_ERROR;
    }
    const qint64 available = context->size - relativePosition;
    if (available == 0 || length == 0)
        return 0;
    const qint64 request = std::min<qint64>(available, length);
    const qint64 read = context->device->read(static_cast<char *>(buffer), request);
    if (read < 0 || read > request) {
        context->hadError = true;
        return MZ_STREAM_ERROR;
    }
    if (read == 0 && !context->device->atEnd()) {
        context->hadError = true;
        return MZ_STREAM_ERROR;
    }
    return int32_t(read);
}

int64_t deviceStreamTell(void *stream)
{
    const auto *context = asDeviceStream(stream);
    return context && context->device ? context->device->pos() - context->start : -1;
}

int32_t deviceStreamSeek(void *stream, int64_t offset, int32_t origin)
{
    auto *context = asDeviceStream(stream);
    if (!context || !context->opened || !context->device)
        return MZ_PARAM_ERROR;
    qint64 base = 0;
    if (origin == MZ_SEEK_SET) {
        base = 0;
    } else if (origin == MZ_SEEK_CUR) {
        base = context->device->pos() - context->start;
    } else if (origin == MZ_SEEK_END) {
        base = context->size;
    } else {
        return MZ_SEEK_ERROR;
    }
    if (offset > std::numeric_limits<qint64>::max() - base || offset < -base) {
        context->hadError = true;
        return MZ_SEEK_ERROR;
    }
    const qint64 target = base + offset;
    if (target < 0 || target > context->size || !context->device->seek(context->start + target)) {
        context->hadError = true;
        return MZ_SEEK_ERROR;
    }
    return MZ_OK;
}

int32_t deviceStreamClose(void *stream)
{
    auto *context = asDeviceStream(stream);
    if (!context)
        return MZ_PARAM_ERROR;
    context->opened = false;
    if (context->device && !context->device->seek(context->start)) {
        context->hadError = true;
        return MZ_STREAM_ERROR;
    }
    return MZ_OK;
}

int32_t deviceStreamError(void *stream)
{
    const auto *context = asDeviceStream(stream);
    return context && context->hadError ? MZ_STREAM_ERROR : MZ_OK;
}

void *deviceStreamCreate()
{
    auto *context = new (std::nothrow) DeviceStream;
    if (context)
        context->stream.vtbl = nullptr;
    return context;
}

void deviceStreamDestroy(void **stream)
{
    if (!stream || !*stream)
        return;
    delete asDeviceStream(*stream);
    *stream = nullptr;
}

int32_t deviceStreamGetProperty(void *stream, int32_t property, int64_t *value)
{
    const auto *context = asDeviceStream(stream);
    if (!context || !value)
        return MZ_PARAM_ERROR;
    if (property == MZ_STREAM_PROP_TOTAL_IN) {
        *value = context->device ? context->device->pos() - context->start : 0;
    } else if (property == MZ_STREAM_PROP_TOTAL_IN_MAX || property == MZ_STREAM_PROP_DISK_SIZE) {
        *value = context->size;
    } else {
        return MZ_EXIST_ERROR;
    }
    return MZ_OK;
}

int32_t deviceStreamSetProperty(void *, int32_t, int64_t)
{
    return MZ_EXIST_ERROR;
}

mz_stream_vtbl *deviceStreamVtable()
{
    static mz_stream_vtbl table = {
        deviceStreamOpen, deviceStreamIsOpen, deviceStreamRead, nullptr, deviceStreamTell, deviceStreamSeek,
        deviceStreamClose, deviceStreamError, deviceStreamCreate, deviceStreamDestroy,
        deviceStreamGetProperty, deviceStreamSetProperty
    };
    return &table;
}

struct ReaderBundle {
    void *stream = nullptr;
    ReaderPtr zip;

    ~ReaderBundle()
    {
        zip.reset();
        if (stream)
            mz_stream_delete(&stream);
    }
};

std::unique_ptr<ReaderBundle> makeReader(QIODevice *device, qint64 start, qint64 size, QString *error)
{
    auto bundle = std::make_unique<ReaderBundle>();
    bundle->stream = mz_stream_create(deviceStreamVtable());
    if (!bundle->stream) {
        if (error)
            *error = QStringLiteral("Could not allocate a ZIP input stream.");
        return {};
    }
    auto *context = asDeviceStream(bundle->stream);
    context->device = device;
    context->start = start;
    context->size = size;
    context->stream.vtbl = deviceStreamVtable();

    bundle->zip.reset(mz_zip_create());
    if (!bundle->zip) {
        if (error)
            *error = QStringLiteral("Could not allocate a ZIP reader.");
        return {};
    }
    if (size <= 0 || mz_stream_open(bundle->stream, nullptr, MZ_OPEN_MODE_READ) != MZ_OK
        || mz_zip_open(bundle->zip.get(), bundle->stream, MZ_OPEN_MODE_READ) != MZ_OK) {
        if (error)
            *error = QStringLiteral("The archive is not a valid ZIP file.");
        return {};
    }
    return bundle;
}

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

} // namespace

bool ZipArchive::isSafeMemberName(const QString &name)
{
    if (name.isEmpty() || name.startsWith(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))
        || name.contains(QLatin1Char(':')) || name.contains(QChar::Null)) {
        return false;
    }

    for (const QChar character : name) {
        if (character.unicode() < 0x20 || character.unicode() == 0x7f)
            return false;
    }

    const QStringList components = name.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    for (const QString &component : components) {
        if (component.isEmpty() || component == QLatin1String(".") || component == QLatin1String(".."))
            return false;
    }

    return true;
}

bool ZipArchive::open(QIODevice *source, const Limits &limits, QString *error)
{
    m_source.clear();
    m_sourceStart = 0;
    m_sourceSize = 0;
    m_entries.clear();
    m_limits = {};
    if (error)
        error->clear();

    constexpr quint64 qByteArrayLimit = quint64(std::numeric_limits<int>::max());
    if (!source || !source->isOpen() || !source->isReadable())
        return fail(error, QStringLiteral("The archive source is not open for reading."));
    if (source->isSequential())
        return fail(error, QStringLiteral("The archive source must support seeking."));
    if (limits.maxArchiveBytes == 0 || limits.maxArchiveBytes > qByteArrayLimit
        || limits.maxExpandedBytes == 0 || limits.maxSingleEntryBytes == 0
        || limits.maxEntries == 0 || limits.maxSingleEntryBytes > limits.maxExpandedBytes
        || limits.maxSingleEntryBytes > qByteArrayLimit) {
        return fail(error, QStringLiteral("The archive limits are invalid."));
    }

    const qint64 start = source->pos();
    if (start < 0 || source->size() < start)
        return fail(error, QStringLiteral("The archive is empty or the source position is invalid."));
    const qint64 size = source->size() - start;
    if (size <= 0)
        return fail(error, QStringLiteral("The archive is empty or the source position is invalid."));
    if (quint64(size) > limits.maxArchiveBytes)
        return fail(error, QStringLiteral("The archive exceeds the compressed-size limit."));

    QString readerError;
    auto bundle = makeReader(source, start, size, &readerError);
    if (!bundle)
        return fail(error, readerError);

    QVector<Entry> entries;
    QSet<QString> names;
    quint64 totalExpanded = 0;
    quint64 totalCompressed = 0;
    uint64_t declaredEntryCount = 0;
    if (mz_zip_get_number_entry(bundle->zip.get(), &declaredEntryCount) != MZ_OK)
        return fail(error, QStringLiteral("The archive entry count could not be read."));
    if (declaredEntryCount == 0)
        return fail(error, QStringLiteral("The ZIP archive contains no entries."));
    if (declaredEntryCount > limits.maxEntries)
        return fail(error, QStringLiteral("The archive contains too many entries."));

    quint32 count = 0;
    int result = mz_zip_goto_first_entry(bundle->zip.get());
    if (result == MZ_END_OF_LIST)
        return fail(error, QStringLiteral("The ZIP archive contains no entries."));
    while (result == MZ_OK) {
        if (++count > limits.maxEntries)
            return fail(error, QStringLiteral("The archive contains too many entries."));

        mz_zip_file *info = nullptr;
        if (mz_zip_entry_get_info(bundle->zip.get(), &info) != MZ_OK || !info || !info->filename)
            return fail(error, QStringLiteral("The archive has an unreadable entry record."));
        if (info->filename_size == 0 || info->filename_size > 65535)
            return fail(error, QStringLiteral("The archive contains an invalid member name."));

        const QByteArray rawName(info->filename, int(info->filename_size));
        const QString name = QString::fromUtf8(rawName.constData(), rawName.size());
        if (name.toUtf8() != rawName)
            return fail(error, QStringLiteral("The archive contains a member name with invalid UTF-8."));
        if (name == QLatin1String("__cdcd__"))
            return fail(error, QStringLiteral("Compressed central directories are not supported."));

        const int directoryResult = mz_zip_entry_is_dir(bundle->zip.get());
        if (directoryResult != MZ_OK && directoryResult != MZ_EXIST_ERROR)
            return fail(error, QStringLiteral("The archive has an invalid directory entry."));
        const bool directory = directoryResult == MZ_OK;
        QString checkedName = name;
        if (directory && checkedName.endsWith(QLatin1Char('/')))
            checkedName.chop(1);
        if (!isSafeMemberName(checkedName))
            return fail(error, QStringLiteral("The archive contains an unsafe member path."));
        if (names.contains(name))
            return fail(error, QStringLiteral("The archive contains a duplicate member name."));
        names.insert(name);

        const int symlinkResult = mz_zip_attrib_is_symlink(info->external_fa, info->version_madeby);
        if (symlinkResult == MZ_OK)
            return fail(error, QStringLiteral("The archive contains a symbolic link."));
        if (symlinkResult != MZ_EXIST_ERROR)
            return fail(error, QStringLiteral("The archive has invalid file attributes."));
        if (info->flag & 0x0001u)
            return fail(error, QStringLiteral("Encrypted archive entries are not supported."));
        if (info->flag & (0x0040u | 0x2000u))
            return fail(error, QStringLiteral("Strong or header encryption is not supported."));
        if (info->compression_method != MZ_COMPRESS_METHOD_STORE
            && info->compression_method != MZ_COMPRESS_METHOD_DEFLATE) {
            return fail(error, QStringLiteral("The archive uses an unsupported compression method."));
        }
        if (info->disk_number != 0 || info->disk_offset < 0)
            return fail(error, QStringLiteral("Multi-disk archives are not supported."));
        if (info->compressed_size < 0 || info->uncompressed_size < 0)
            return fail(error, QStringLiteral("The archive contains an invalid entry size."));
        const quint64 compressedBytes = quint64(info->compressed_size);
        const quint64 expandedBytes = quint64(info->uncompressed_size);
        if (expandedBytes > limits.maxSingleEntryBytes)
            return fail(error, QStringLiteral("An archive entry exceeds the expanded-size limit."));
        if (expandedBytes > limits.maxExpandedBytes
            || totalExpanded > limits.maxExpandedBytes - expandedBytes)
            return fail(error, QStringLiteral("The archive exceeds the total expanded-size limit."));
        totalExpanded += expandedBytes;
        if (compressedBytes > quint64(size))
            return fail(error, QStringLiteral("An entry reports a compressed size larger than its archive."));
        if (totalCompressed > quint64(size) - compressedBytes)
            return fail(error, QStringLiteral("The archive reports compressed entries larger than the archive."));
        totalCompressed += compressedBytes;

        entries.append({name, compressedBytes, expandedBytes, directory,
                        quint16(info->compression_method), quint64(info->disk_offset)});
        result = mz_zip_goto_next_entry(bundle->zip.get());
    }
    if (result != MZ_END_OF_LIST)
        return fail(error, QStringLiteral("The archive directory could not be read completely."));

    m_source = source;
    m_sourceStart = start;
    m_sourceSize = size;
    m_entries = std::move(entries);
    m_limits = limits;
    return true;
}

bool ZipArchive::readMember(const QString &name, QByteArray *output, QString *error) const
{
    if (error)
        error->clear();
    if (!output)
        return fail(error, QStringLiteral("No output buffer was provided."));
    output->clear();

    const auto entry = std::find_if(m_entries.cbegin(), m_entries.cend(), [&name](const Entry &candidate) {
        return candidate.name == name;
    });
    if (entry == m_entries.cend() || entry->directory)
        return fail(error, QStringLiteral("The requested archive member is not a file."));

    QIODevice *source = m_source.data();
    if (!source || !source->isOpen() || source->isSequential()
        || source->size() - m_sourceStart != m_sourceSize)
        return fail(error, QStringLiteral("The archive source is no longer available."));

    QString readerError;
    auto bundle = makeReader(source, m_sourceStart, m_sourceSize, &readerError);
    if (!bundle)
        return fail(error, readerError);
    const QByteArray encodedName = name.toUtf8();
    if (mz_zip_locate_entry(bundle->zip.get(), encodedName.constData(), 0) != MZ_OK)
        return fail(error, QStringLiteral("The requested archive member could not be located."));
    if (mz_zip_entry_read_open(bundle->zip.get(), 0, nullptr) != MZ_OK)
        return fail(error, QStringLiteral("The requested archive member could not be opened."));

    QByteArray data;
    char buffer[64 * 1024];
    bool readOk = true;
    while (true) {
        const int count = mz_zip_entry_read(bundle->zip.get(), buffer, sizeof(buffer));
        if (count < 0) {
            readOk = false;
            readerError = QStringLiteral("The archive member is corrupt or could not be decompressed.");
            break;
        }
        if (count == 0)
            break;
        const quint64 chunkBytes = quint64(count);
        if (chunkBytes > m_limits.maxSingleEntryBytes || chunkBytes > m_limits.maxExpandedBytes
            || quint64(data.size()) > m_limits.maxSingleEntryBytes - chunkBytes
            || quint64(data.size()) > m_limits.maxExpandedBytes - chunkBytes) {
            readOk = false;
            readerError = QStringLiteral("The archive member expanded beyond its configured limit.");
            break;
        }
        data.append(buffer, count);
    }
    const int closeResult = mz_zip_entry_read_close(bundle->zip.get(), nullptr, nullptr, nullptr);
    if (!readOk)
        return fail(error, readerError);
    if (closeResult != MZ_OK || quint64(data.size()) != entry->expandedBytes)
        return fail(error, QStringLiteral("The archive member size or checksum is invalid."));

    *output = std::move(data);
    return true;
}

} // namespace draw1
