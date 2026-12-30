#include "app/ScratchDiskManager.h"

#include <QtTest>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QStandardPaths>

using namespace draw1;

class ScratchTest final : public QObject
{
    Q_OBJECT
private slots:
    void defaultConfigUsesUserCacheAndOnlyAnExplicitSecondaryRoot()
    {
#ifdef Q_OS_WIN
        const bool hadOverride = qEnvironmentVariableIsSet("DRAW1_SCRATCH_ROOT");
        const QByteArray previous = qgetenv("DRAW1_SCRATCH_ROOT");
        QTemporaryDir secondary;
        QVERIFY(secondary.isValid());
        qputenv("DRAW1_SCRATCH_ROOT", secondary.path().toUtf8());

        const ScratchDiskConfig config = ScratchDiskManager::defaultConfig();
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        const bool cacheIsPrimary = cache.isEmpty()
            || config.roots.value(0) == QDir(cache).filePath(QStringLiteral("scratch"));
        const bool secondaryIsPresent = config.roots.contains(secondary.path());
        const bool rootCountIsBounded = config.roots.size() <= 2;

        if (hadOverride) qputenv("DRAW1_SCRATCH_ROOT", previous);
        else qunsetenv("DRAW1_SCRATCH_ROOT");

        QVERIFY(cacheIsPrimary);
        QVERIFY(secondaryIsPresent);
        QVERIFY(rootCountIsBounded);
#else
        QSKIP("Windows alternate-volume configuration");
#endif
    }

    void roundTripsVerifiedBlob()
    {
        QTemporaryDir first;
        QTemporaryDir second;
        QVERIFY(first.isValid());
        QVERIFY(second.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {first.path(), second.path()};
        config.minimumFreeBytes = 0;
        config.quotaBytes = 1024 * 1024;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());

        static const char payloadData[] = "A pixel undo payload with alpha\0bytes";
        const QByteArray payload(payloadData, qsizetype(sizeof(payloadData) - 1));
        ScratchBlobRef ref;
        QVERIFY2(store.writeBlob(payload, &ref), "scratch blob write failed");
        QByteArray restored;
        QString error;
        QVERIFY2(store.readBlob(ref, &restored, &error), qPrintable(error));
        QCOMPARE(restored, payload);
        QCOMPARE(ref.payloadBytes, quint64(payload.size()));
    }

    void fallsBackToSecondRoot()
    {
        QTemporaryDir fallback;
        QVERIFY(fallback.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {QStringLiteral("Z:/draw1-missing-scratch-root"), fallback.path()};
        config.minimumFreeBytes = 0;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef ref;
        QVERIFY(store.writeBlob(QByteArrayLiteral("fallback"), &ref));
        QCOMPARE(ref.rootIndex, 1);
    }

    void rejectsPathTraversalReference()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {root.path()};
        config.minimumFreeBytes = 0;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef ref;
        ref.sessionId = store.sessionId();
        ref.rootIndex = 0;
        ref.fileName = QStringLiteral("..\\outside.bin");
        ref.payloadBytes = 1;
        ref.sha256 = QCryptographicHash::hash(QByteArrayLiteral("x"), QCryptographicHash::Sha256);
        QByteArray data;
        QVERIFY(!store.readBlob(ref, &data));
    }

    void rejectsTamperedPayload()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {root.path()};
        config.minimumFreeBytes = 0;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef ref;
        QVERIFY(store.writeBlob(QByteArrayLiteral("valid payload"), &ref));
        const QString filePath = QDir(store.sessionDirectory(ref.rootIndex)).filePath(ref.fileName);
        QFile file(filePath);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.seek(file.size() - 1));
        QCOMPARE(file.write("!", 1), qint64(1));
        file.close();
        QByteArray data;
        QVERIFY(!store.readBlob(ref, &data));
    }

    void rejectsOversizeBeforeWrite()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {root.path()};
        config.minimumFreeBytes = 0;
        config.maximumBlobBytes = 3;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef ref;
        QVERIFY(!store.writeBlob(QByteArrayLiteral("four"), &ref));
    }

    void refusesDriveRootAsCleanupRoot()
    {
        ScratchDiskManager store;
        ScratchDiskConfig config;
#ifdef Q_OS_WIN
        config.roots = {QStringLiteral("C:/")};
#else
        config.roots = {QStringLiteral("/")};
#endif
        QString error;
        QVERIFY(!store.configure(config, &error));
        QVERIFY(!error.isEmpty());
    }

    void enforcesSessionQuota()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {root.path()};
        config.minimumFreeBytes = 0;
        config.quotaBytes = 8;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef first;
        QVERIFY(store.writeBlob(QByteArrayLiteral("12345678"), &first));
        ScratchBlobRef second;
        QVERIFY(!store.writeBlob(QByteArrayLiteral("x"), &second));
        QCOMPARE(store.scratchBytes(), quint64(8));
    }

    void cleanupLeavesUnrelatedFilesAlone()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString unrelated = QDir(root.path()).filePath(QStringLiteral("artwork.draw1"));
        QFile artwork(unrelated);
        QVERIFY(artwork.open(QIODevice::WriteOnly));
        artwork.write("keep");
        artwork.close();
        ScratchDiskManager store;
        ScratchDiskConfig config;
        config.roots = {root.path()};
        config.minimumFreeBytes = 0;
        QVERIFY(store.configure(config));
        QVERIFY(store.createSession());
        ScratchBlobRef ref;
        QVERIFY(store.writeBlob(QByteArrayLiteral("discard"), &ref));
        const QString sessionPath = store.sessionDirectory(ref.rootIndex);
        store.cleanupSession();
        QVERIFY(QFile::exists(unrelated));
        const QStringList leftovers = QDir(sessionPath).entryList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::Hidden | QDir::System);
        QVERIFY2(leftovers.isEmpty(), qPrintable(leftovers.join(QLatin1Char(','))));
    }
};

QTEST_GUILESS_MAIN(ScratchTest)
#include "tst_scratch.moc"
