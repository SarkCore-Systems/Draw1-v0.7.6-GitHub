// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ZipWriter.h"

#include "ZipArchive.h"

#include <mz.h>
#include <mz_strm.h>
#include <mz_zip.h>
#include <mz_zip_rw.h>

#include <algorithm>
#include <ctime>
#include <limits>
#include <memory>
#include <new>

namespace draw1 {
namespace {

struct DeviceStream {
    mz_stream stream{};
    QPointer<QIODevice> device;
    qint64 start = 0;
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
    if (!context || !context->device || (mode & MZ_OPEN_MODE_WRITE) == 0
        || !context->device->isOpen() || !context->device->isWritable()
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

int32_t deviceStreamWrite(void *stream, const void *buffer, int32_t length)
{
    auto *context = asDeviceStream(stream);
    if (!context || !context->opened || !context->device || (!buffer && length != 0) || length < 0)
        return MZ_PARAM_ERROR;
    const auto *bytes = static_cast<const char *>(buffer);
    qint64 remaining = length;
    while (remaining > 0) {
        const qint64 written = context->device->write(bytes, remaining);
        if (written <= 0 || written > remaining) {
            context->hadError = true;
            return MZ_STREAM_ERROR;
        }
        bytes += written;
        remaining -= written;
    }
    return length;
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
        base = context->device->size() - context->start;
    } else {
        return MZ_SEEK_ERROR;
    }
    if (base < 0 || offset > std::numeric_limits<qint64>::max() - base || offset < -base) {
        context->hadError = true;
        return MZ_SEEK_ERROR;
    }
    const qint64 target = base + offset;
    if (target < 0 || !context->device->seek(context->start + target)) {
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
    return context->hadError ? MZ_STREAM_ERROR : MZ_OK;
}

int32_t deviceStreamError(void *stream)
{
    const auto *context = asDeviceStream(stream);
    return context && context->hadError ? MZ_STREAM_ERROR : MZ_OK;
}

void *deviceStreamCreate()
{
    auto *context = new (std::nothrow) DeviceStream;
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
    if (property == MZ_STREAM_PROP_TOTAL_OUT) {
        *value = context->device ? context->device->pos() - context->start : 0;
    } else if (property == MZ_STREAM_PROP_DISK_SIZE) {
        *value = context->device ? context->device->size() - context->start : 0;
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
        deviceStreamOpen, deviceStreamIsOpen, nullptr, deviceStreamWrite, deviceStreamTell, deviceStreamSeek,
        deviceStreamClose, deviceStreamError, deviceStreamCreate, deviceStreamDestroy,
        deviceStreamGetProperty, deviceStreamSetProperty
    };
    return &table;
}

struct WriterDeleter {
    void operator()(void *handle) const noexcept
    {
        if (!handle)
            return;
        void *value = handle;
        mz_zip_writer_delete(&value);
    }
};

QString zipError()
{
    return QStringLiteral("The ZIP writer could not complete the output archive.");
}

} // namespace

ZipWriter::~ZipWriter()
{
    release();
}

bool ZipWriter::open(QIODevice *target, QString *error)
{
    if (m_writer)
        return error ? (*error = QStringLiteral("The ZIP writer is already open."), false) : false;
    if (!target || !target->isOpen() || !target->isWritable() || target->isSequential()
        || target->pos() != 0 || target->size() != 0) {
        if (error)
            *error = QStringLiteral("ZIP output requires an open, empty, seekable device at position zero.");
        return false;
    }
    m_target = target;
    m_start = target->pos();
    m_streamError = false;
    m_failed = false;
    m_names.clear();
    m_stream = mz_stream_create(deviceStreamVtable());
    if (!m_stream) {
        if (error)
            *error = QStringLiteral("Could not allocate the ZIP output stream.");
        release();
        return false;
    }
    auto *streamContext = asDeviceStream(m_stream);
    streamContext->device = target;
    streamContext->start = m_start;
    streamContext->stream.vtbl = deviceStreamVtable();
    if (mz_stream_open(m_stream, nullptr, MZ_OPEN_MODE_WRITE | MZ_OPEN_MODE_CREATE) != MZ_OK) {
        if (error)
            *error = QStringLiteral("Could not open the ZIP output device.");
        release();
        return false;
    }

    std::unique_ptr<void, WriterDeleter> writer(mz_zip_writer_create());
    if (!writer || mz_zip_writer_open(writer.get(), m_stream, 0) != MZ_OK) {
        if (error)
            *error = QStringLiteral("Could not open the ZIP output writer.");
        release();
        return false;
    }
    m_writer = writer.release();
    if (error)
        error->clear();
    return true;
}

bool ZipWriter::addMember(const QString &name, const QByteArray &data, Compression compression, QString *error)
{
    if (!m_writer || m_failed) {
        if (error)
            *error = QStringLiteral("The ZIP writer is not ready for another member.");
        return false;
    }
    const QByteArray utf8 = name.toUtf8();
    if (!ZipArchive::isSafeMemberName(name) || utf8.isEmpty() || utf8.size() > 4096
        || data.size() > std::numeric_limits<int32_t>::max() || m_names.contains(name)) {
        if (error)
            *error = QStringLiteral("The ZIP member name, size or uniqueness is invalid.");
        return false;
    }

    mz_zip_file info{};
    info.version_madeby = 20;
    info.version_needed = 20;
    info.flag = MZ_ZIP_FLAG_UTF8;
    info.compression_method = compression == Compression::Store ? MZ_COMPRESS_METHOD_STORE
                                                                 : MZ_COMPRESS_METHOD_DEFLATE;
    info.modified_date = std::time(nullptr);
    info.filename = utf8.constData();
    info.filename_size = uint16_t(utf8.size());
    mz_zip_writer_set_compress_method(m_writer, info.compression_method);
    mz_zip_writer_set_compress_level(m_writer, compression == Compression::Store ? 0 : 6);
    const int32_t openResult = mz_zip_writer_entry_open(m_writer, &info);
    if (openResult != MZ_OK) {
        m_failed = true;
        if (error)
            *error = QStringLiteral("The ZIP writer could not open member '%1' (error %2).")
                         .arg(name).arg(openResult);
        return false;
    }

    qint64 offset = 0;
    constexpr qint64 chunkSize = 1024 * 1024;
    bool written = true;
    while (offset < data.size()) {
        const qint64 count = std::min(chunkSize, qint64(data.size()) - offset);
        if (mz_zip_writer_entry_write(m_writer, data.constData() + offset, int32_t(count)) != count) {
            written = false;
            break;
        }
        offset += count;
    }
    const bool closedEntry = mz_zip_writer_entry_close(m_writer) == MZ_OK;
    if (!written || !closedEntry) {
        m_failed = true;
        if (error)
            *error = !written ? QStringLiteral("The ZIP writer could not write member '%1'.").arg(name)
                              : QStringLiteral("The ZIP writer could not close member '%1'.").arg(name);
        return false;
    }
    m_names.insert(name);
    if (error)
        error->clear();
    return true;
}

bool ZipWriter::close(QString *error)
{
    if (!m_writer) {
        if (error)
            *error = QStringLiteral("The ZIP writer is not open.");
        return false;
    }
    const bool okay = mz_zip_writer_close(m_writer) == MZ_OK
        && (!m_stream || !asDeviceStream(m_stream)->hadError) && !m_failed;
    release();
    if (!okay && error)
        *error = zipError();
    else if (error)
        error->clear();
    return okay;
}

void ZipWriter::release() noexcept
{
    if (m_writer) {
        if (m_stream && mz_zip_writer_is_open(m_writer))
            mz_zip_writer_close(m_writer);
        void *writer = m_writer;
        mz_zip_writer_delete(&writer);
        m_writer = nullptr;
    }
    if (m_stream) {
        mz_stream_close(m_stream);
        mz_stream_delete(&m_stream);
    }
    m_target.clear();
    m_names.clear();
}

} // namespace draw1
