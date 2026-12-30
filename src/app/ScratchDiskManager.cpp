// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ScratchDiskManager.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUuid>

#include <algorithm>

namespace draw1 {
namespace {

constexpr quint16 kBlobVersion = 1;
constexpr quint64 kHeaderBytes = 4 + 2 + 8 + 32;
constexpr quint64 kHardMaximumBlobBytes = quint64(1024) * 1024 * 1024;
const QString kOwnedPath = QStringLiteral("SarkCore/Draw1/Scratch");

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

bool removeTreeWithoutFollowingLinks(const QString &path)
{
    const QFileInfo rootInfo(path);
    if (!rootInfo.exists() && !rootInfo.isSymLink())
        return true;
    if (rootInfo.isSymLink() || !rootInfo.isDir())
        return QFile::remove(path);

    QDir directory(path);
    const QFileInfoList entries = directory.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::Hidden | QDir::System);
    for (const QFileInfo &entry : entries) {
        if (entry.isSymLink() || !entry.isDir()) {
            if (!QFile::remove(entry.absoluteFilePath()))
                return false;
        } else if (!removeTreeWithoutFollowingLinks(entry.absoluteFilePath())) {
            return false;
        }
    }
    const QFileInfo info(path);
    return QDir(info.absolutePath()).rmdir(info.fileName());
}

QString sessionRoot(const QString &root, const QString &sessionId)
{
    return QDir(root).filePath(sessionId);
}

} // namespace

ScratchDiskManager::~ScratchDiskManager()
{
    cleanupSession();
}

ScratchDiskConfig ScratchDiskManager::defaultConfig()
{
    ScratchDiskConfig config;
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (!cache.isEmpty())
        config.roots.push_back(QDir(cache).filePath(QStringLiteral("scratch")));
#ifdef Q_OS_WIN
    // An optional second volume is explicit. Do not guess a Windows profile
    // path from USERNAME: profiles may be moved, redirected, or renamed.
    const QString secondary = qEnvironmentVariable("DRAW1_SCRATCH_ROOT").trimmed();
    if (!secondary.isEmpty() && !config.roots.contains(secondary))
        config.roots.push_back(secondary);
#endif
    return config;
}

bool ScratchDiskManager::configure(const ScratchDiskConfig &config, QString *error)
{
    if (config.roots.isEmpty() || config.roots.size() > 2) {
        setError(error, QStringLiteral("Choose one or two scratch folders."));
        return false;
    }
    if (config.quotaBytes == 0 || config.maximumBlobBytes == 0
        || config.maximumBlobBytes > kHardMaximumBlobBytes || config.minimumFreeBytes > config.quotaBytes) {
        setError(error, QStringLiteral("The scratch size limits are invalid."));
        return false;
    }

    QStringList roots;
    for (const QString &root : config.roots) {
        if (root.trimmed().isEmpty()) {
            setError(error, QStringLiteral("A scratch folder path is empty."));
            return false;
        }
        const QString absolute = QDir::cleanPath(QFileInfo(root).absoluteFilePath());
        const QStorageInfo storage(absolute);
        if (storage.isValid() && QDir::cleanPath(storage.rootPath()).compare(absolute, Qt::CaseInsensitive) == 0) {
            setError(error, QStringLiteral("Choose a folder below the drive root for scratch storage."));
            return false;
        }
        roots.push_back(absolute);
    }

    QMutexLocker lock(&m_mutex);
    if (!m_sessionId.isEmpty()) {
        setError(error, QStringLiteral("Scratch settings cannot change while a session is active."));
        return false;
    }
    m_config = config;
    m_roots = std::move(roots);
    return true;
}

bool ScratchDiskManager::createSession(QString *error)
{
    QMutexLocker lock(&m_mutex);
    if (!m_sessionId.isEmpty())
        return true;
    if (m_roots.isEmpty()) {
        setError(error, QStringLiteral("Scratch storage has not been configured."));
        return false;
    }

    m_sessionId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QStringList readyRoots;
    bool anyReady = false;
    for (const QString &configuredRoot : m_roots) {
        const QString ownedRoot = QDir(configuredRoot).filePath(kOwnedPath);
        QDir().mkpath(ownedRoot);
        const QString canonical = QFileInfo(ownedRoot).canonicalFilePath();
        if (canonical.isEmpty()) {
            readyRoots.push_back({});
            continue;
        }
        const QFileDevice::Permissions privateDirectory = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
        if (!QFile::setPermissions(canonical, privateDirectory)) {
            readyRoots.push_back({});
            continue;
        }
        const QString path = sessionRoot(canonical, m_sessionId);
        if (!QDir().mkpath(path)) {
            readyRoots.push_back({});
            continue;
        }
        const QString canonicalSession = QFileInfo(path).canonicalFilePath();
        if (canonicalSession.isEmpty() || QFileInfo(canonicalSession).isSymLink()) {
            readyRoots.push_back({});
            continue;
        }
        if (!QFile::setPermissions(canonicalSession, privateDirectory)) {
            removeTreeWithoutFollowingLinks(canonicalSession);
            readyRoots.push_back({});
            continue;
        }
        QSaveFile ownerFile(QDir(canonicalSession).filePath(QStringLiteral(".draw1-session")));
        if (!ownerFile.open(QIODevice::WriteOnly) || ownerFile.write(m_sessionId.toUtf8()) != m_sessionId.size()
            || !ownerFile.commit()) {
            removeTreeWithoutFollowingLinks(canonicalSession);
            readyRoots.push_back({});
            continue;
        }
        readyRoots.push_back(canonical);
        anyReady = true;
    }
    m_roots = std::move(readyRoots);
    if (!anyReady) {
        m_sessionId.clear();
        setError(error, QStringLiteral("No scratch folder is available. Check folder access and free space."));
        return false;
    }
    return true;
}

bool ScratchDiskManager::writeBlob(const QByteArray &payload, ScratchBlobRef *out, QString *error)
{
    if (!out) {
        setError(error, QStringLiteral("A scratch blob output reference is required."));
        return false;
    }
    QMutexLocker lock(&m_mutex);
    if (m_sessionId.isEmpty() || payload.isEmpty() || quint64(payload.size()) > m_config.maximumBlobBytes) {
        setError(error, QStringLiteral("The scratch payload is empty or exceeds the configured limit."));
        return false;
    }
    if (quint64(payload.size()) > m_config.quotaBytes - std::min(m_scratchBytes, m_config.quotaBytes)) {
        setError(error, QStringLiteral("The scratch quota has been reached."));
        return false;
    }

    const QByteArray digest = QCryptographicHash::hash(payload, QCryptographicHash::Sha256);
    const QString fileName = QStringLiteral("blob-%1.bin").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    for (int index = 0; index < m_roots.size(); ++index) {
        const QString root = m_roots[index];
        if (root.isEmpty())
            continue;
        QStorageInfo storage(root);
        storage.refresh();
        if (!storage.isValid() || !storage.isReady() || storage.isReadOnly())
            continue;
        const quint64 needed = quint64(payload.size()) + kHeaderBytes;
        const qint64 availableSigned = storage.bytesAvailable();
        if (availableSigned < 0 || quint64(availableSigned) < needed
            || quint64(availableSigned) - needed < m_config.minimumFreeBytes)
            continue;

        const QString directory = sessionDirectory(int(index));
        if (directory.isEmpty())
            continue;
        QSaveFile file(QDir(directory).filePath(fileName));
        if (!file.open(QIODevice::WriteOnly))
            continue;
        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::BigEndian);
        stream.writeRawData("D1SC", 4);
        stream << kBlobVersion << quint64(payload.size());
        if (stream.writeRawData(digest.constData(), digest.size()) != digest.size()
            || file.write(payload) != payload.size() || !file.commit()) {
            file.cancelWriting();
            continue;
        }
        out->sessionId = m_sessionId;
        out->fileName = fileName;
        out->rootIndex = int(index);
        out->payloadBytes = quint64(payload.size());
        out->sha256 = digest;
        m_scratchBytes += quint64(payload.size());
        return true;
    }
    setError(error, QStringLiteral("Scratch storage is unavailable or has insufficient free space."));
    return false;
}

bool ScratchDiskManager::readBlob(const ScratchBlobRef &ref, QByteArray *out, QString *error) const
{
    if (!out) {
        setError(error, QStringLiteral("A scratch blob output buffer is required."));
        return false;
    }
    QString path;
    if (!validRef(ref, &path, error))
        return false;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || quint64(file.size()) < kHeaderBytes
        || quint64(file.size()) > kHeaderBytes + m_config.maximumBlobBytes) {
        setError(error, QStringLiteral("The scratch payload is missing or has an invalid size."));
        return false;
    }
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::BigEndian);
    char magic[4] = {};
    quint16 version = 0;
    quint64 payloadBytes = 0;
    QByteArray digest(32, Qt::Uninitialized);
    if (stream.readRawData(magic, 4) != 4) {
        setError(error, QStringLiteral("The scratch payload header is truncated."));
        return false;
    }
    stream >> version >> payloadBytes;
    if (stream.readRawData(digest.data(), digest.size()) != digest.size() || stream.status() != QDataStream::Ok
        || QByteArray(magic, 4) != QByteArrayLiteral("D1SC") || version != kBlobVersion
        || payloadBytes != ref.payloadBytes || payloadBytes > m_config.maximumBlobBytes
        || quint64(file.size()) != kHeaderBytes + payloadBytes || digest != ref.sha256) {
        setError(error, QStringLiteral("The scratch payload header or integrity data is invalid."));
        return false;
    }

    QByteArray payload = file.read(qsizetype(payloadBytes));
    if (quint64(payload.size()) != payloadBytes
        || QCryptographicHash::hash(payload, QCryptographicHash::Sha256) != digest) {
        setError(error, QStringLiteral("The scratch payload checksum does not match."));
        return false;
    }
    *out = std::move(payload);
    return true;
}

bool ScratchDiskManager::removeBlob(const ScratchBlobRef &ref, QString *error)
{
    QString path;
    if (!validRef(ref, &path, error))
        return false;
    if (!QFile::remove(path)) {
        setError(error, QStringLiteral("The scratch payload could not be removed."));
        return false;
    }
    QMutexLocker lock(&m_mutex);
    m_scratchBytes = ref.payloadBytes > m_scratchBytes ? 0 : m_scratchBytes - ref.payloadBytes;
    return true;
}

void ScratchDiskManager::cleanupSession()
{
    QMutexLocker lock(&m_mutex);
    if (m_sessionId.isEmpty())
        return;
    for (int index = 0; index < m_roots.size(); ++index) {
        if (m_roots[index].isEmpty())
            continue;
        const QString path = sessionRoot(m_roots[index], m_sessionId);
        QFile ownerFile(QDir(path).filePath(QStringLiteral(".draw1-session")));
        if (!ownerFile.open(QIODevice::ReadOnly) || ownerFile.readAll() != m_sessionId.toUtf8())
            continue;
        ownerFile.close();
        const QString canonicalRoot = QDir::cleanPath(QFileInfo(m_roots[index]).canonicalFilePath());
        const QString canonicalSession = QDir::cleanPath(QFileInfo(path).canonicalFilePath());
        if (canonicalRoot.isEmpty() || canonicalSession.isEmpty()
            || !canonicalSession.startsWith(canonicalRoot + QLatin1Char('/'), Qt::CaseInsensitive))
            continue;
        removeTreeWithoutFollowingLinks(canonicalSession);
    }
    m_sessionId.clear();
    m_scratchBytes = 0;
}

QString ScratchDiskManager::sessionDirectory(int rootIndex) const
{
    if (m_sessionId.isEmpty() || rootIndex < 0 || rootIndex >= m_roots.size() || m_roots[rootIndex].isEmpty())
        return {};
    const QString base = m_roots[rootIndex];
    const QString path = sessionRoot(base, m_sessionId);
    if (QFileInfo(path).isSymLink())
        return {};
    const QString canonicalBase = QDir::cleanPath(QFileInfo(base).canonicalFilePath());
    const QString canonicalSession = QDir::cleanPath(QFileInfo(path).canonicalFilePath());
    if (canonicalBase.isEmpty() || canonicalSession.isEmpty()
        || !canonicalSession.startsWith(canonicalBase + QLatin1Char('/'), Qt::CaseInsensitive))
        return {};
    return canonicalSession;
}

quint64 ScratchDiskManager::scratchBytes() const noexcept
{
    QMutexLocker lock(&m_mutex);
    return m_scratchBytes;
}

QStringList ScratchDiskManager::configuredRoots() const
{
    QMutexLocker lock(&m_mutex);
    return m_config.roots;
}

bool ScratchDiskManager::validRef(const ScratchBlobRef &ref, QString *path, QString *error) const
{
    QMutexLocker lock(&m_mutex);
    if (ref.sessionId != m_sessionId || ref.rootIndex < 0 || ref.rootIndex >= m_roots.size()
        || m_roots[ref.rootIndex].isEmpty() || ref.payloadBytes == 0
        || ref.payloadBytes > m_config.maximumBlobBytes || ref.sha256.size() != 32
        || !ref.fileName.startsWith(QStringLiteral("blob-")) || !ref.fileName.endsWith(QStringLiteral(".bin"))
        || ref.fileName.contains(QLatin1Char('/')) || ref.fileName.contains(QLatin1Char('\\'))
        || ref.fileName.contains(QStringLiteral(".."))) {
        setError(error, QStringLiteral("The scratch payload reference is invalid."));
        return false;
    }
    const QString directory = sessionDirectory(ref.rootIndex);
    const QString candidate = QDir(directory).filePath(ref.fileName);
    const QFileInfo info(candidate);
    if (info.isSymLink()) {
        setError(error, QStringLiteral("The scratch payload path is not a regular file."));
        return false;
    }
    const QString canonicalDirectory = QDir::cleanPath(QFileInfo(directory).canonicalFilePath());
    const QString canonicalFile = QDir::cleanPath(info.canonicalFilePath());
    if (canonicalDirectory.isEmpty() || canonicalFile.isEmpty()
        || !canonicalFile.startsWith(canonicalDirectory + QLatin1Char('/'), Qt::CaseInsensitive)) {
        setError(error, QStringLiteral("The scratch payload is outside its owned session folder."));
        return false;
    }
    if (path)
        *path = canonicalFile;
    return true;
}

} // namespace draw1
