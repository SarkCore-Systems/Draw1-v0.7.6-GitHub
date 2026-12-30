#include "io/ZipArchive.h"
#include "io/ZipWriter.h"

#include <QBuffer>
#include <QtTest>

#include <zlib.h>

#include <limits>

using namespace draw1;

namespace {

struct FixtureMember {
    QByteArray name;
    QByteArray data;
    QByteArray compressedData;
    quint16 flags = 0;
    quint16 method = 0;
    quint32 declaredSize = std::numeric_limits<quint32>::max();
    quint32 externalAttributes = 0;
    quint16 diskNumber = 0;
};

class SequentialDevice final : public QIODevice
{
public:
    bool isSequential() const override { return true; }

protected:
    qint64 readData(char *, qint64) override { return 0; }
    qint64 writeData(const char *, qint64) override { return -1; }
};

void appendU16(QByteArray &out, quint16 value)
{
    out.append(char(value & 0xff));
    out.append(char((value >> 8) & 0xff));
}

void appendU32(QByteArray &out, quint32 value)
{
    appendU16(out, quint16(value & 0xffff));
    appendU16(out, quint16(value >> 16));
}

quint32 crc32(const QByteArray &bytes)
{
    quint32 crc = 0xffffffffu;
    for (const unsigned char byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

QByteArray deflateRaw(const QByteArray &input)
{
    z_stream stream{};
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return {};
    QByteArray output(int(compressBound(uLong(input.size()))), Qt::Uninitialized);
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    stream.avail_in = uInt(input.size());
    stream.next_out = reinterpret_cast<Bytef *>(output.data());
    stream.avail_out = uInt(output.size());
    const int result = deflate(&stream, Z_FINISH);
    const int written = int(stream.total_out);
    deflateEnd(&stream);
    if (result != Z_STREAM_END)
        return {};
    output.resize(written);
    return output;
}

QByteArray makeZip(const QVector<FixtureMember> &members)
{
    QByteArray localRecords;
    QByteArray centralRecords;
    for (const FixtureMember &member : members) {
        const quint32 offset = quint32(localRecords.size());
        const quint32 checksum = crc32(member.data);
        const quint32 actualSize = quint32(member.data.size());
        const QByteArray payload = member.method == 8 ? member.compressedData : member.data;
        const quint32 compressedSize = quint32(payload.size());
        const quint32 declaredSize = member.declaredSize == std::numeric_limits<quint32>::max()
            ? actualSize : member.declaredSize;

        appendU32(localRecords, 0x04034b50u);
        appendU16(localRecords, 20);
        appendU16(localRecords, member.flags);
        appendU16(localRecords, member.method);
        appendU16(localRecords, 0);
        appendU16(localRecords, 0);
        appendU32(localRecords, checksum);
        appendU32(localRecords, compressedSize);
        appendU32(localRecords, actualSize);
        appendU16(localRecords, quint16(member.name.size()));
        appendU16(localRecords, 0);
        localRecords.append(member.name);
        localRecords.append(payload);

        appendU32(centralRecords, 0x02014b50u);
        appendU16(centralRecords, 0x0314);
        appendU16(centralRecords, 20);
        appendU16(centralRecords, member.flags);
        appendU16(centralRecords, member.method);
        appendU16(centralRecords, 0);
        appendU16(centralRecords, 0);
        appendU32(centralRecords, checksum);
        appendU32(centralRecords, compressedSize);
        appendU32(centralRecords, declaredSize);
        appendU16(centralRecords, quint16(member.name.size()));
        appendU16(centralRecords, 0);
        appendU16(centralRecords, 0);
        appendU16(centralRecords, member.diskNumber);
        appendU16(centralRecords, 0);
        appendU32(centralRecords, member.externalAttributes);
        appendU32(centralRecords, offset);
        centralRecords.append(member.name);
    }

    QByteArray archive = localRecords;
    const quint32 centralOffset = quint32(archive.size());
    archive.append(centralRecords);
    appendU32(archive, 0x06054b50u);
    appendU16(archive, 0);
    appendU16(archive, 0);
    appendU16(archive, quint16(members.size()));
    appendU16(archive, quint16(members.size()));
    appendU32(archive, quint32(centralRecords.size()));
    appendU32(archive, centralOffset);
    appendU16(archive, 0);
    return archive;
}

ZipArchive::Limits smallLimits()
{
    ZipArchive::Limits limits;
    limits.maxArchiveBytes = 4096;
    limits.maxExpandedBytes = 128;
    limits.maxSingleEntryBytes = 64;
    limits.maxEntries = 8;
    return limits;
}

} // namespace

class ZipArchiveTest final : public QObject
{
    Q_OBJECT
private slots:
    void writesStoredFirstEntryAndReadableMembers()
    {
        QBuffer output;
        QVERIFY(output.open(QIODevice::ReadWrite));
        ZipWriter writer;
        QString error;
        QVERIFY2(writer.open(&output, &error), qPrintable(error));
        QVERIFY2(writer.addMember(QStringLiteral("mimetype"), QByteArrayLiteral("image/openraster"),
                                  ZipWriter::Compression::Store, &error), qPrintable(error));
        const QByteArray payload(48, 'A');
        QVERIFY2(writer.addMember(QStringLiteral("stack.xml"), payload,
                                  ZipWriter::Compression::Deflate, &error), qPrintable(error));
        QVERIFY2(writer.close(&error), qPrintable(error));

        QVERIFY(output.seek(0));
        ZipArchive archive;
        QVERIFY2(archive.open(&output, smallLimits(), &error), qPrintable(error));
        QCOMPARE(archive.entries().size(), 2);
        QCOMPARE(archive.entries().front().name, QStringLiteral("mimetype"));
        QCOMPARE(archive.entries().front().localHeaderOffset, quint64(0));
        QCOMPARE(archive.entries().front().compressionMethod, quint16(0));
        QByteArray restored;
        QVERIFY2(archive.readMember(QStringLiteral("stack.xml"), &restored, &error), qPrintable(error));
        QCOMPARE(restored, payload);
    }

    void rejectsUnsafeAndDuplicateOutputMembers()
    {
        QBuffer output;
        QVERIFY(output.open(QIODevice::ReadWrite));
        ZipWriter writer;
        QString error;
        QVERIFY(writer.open(&output, &error));
        QVERIFY(!writer.addMember(QStringLiteral("../outside"), QByteArrayLiteral("x"),
                                  ZipWriter::Compression::Store, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(writer.addMember(QStringLiteral("safe"), QByteArrayLiteral("x"),
                                 ZipWriter::Compression::Store, &error));
        QVERIFY(!writer.addMember(QStringLiteral("safe"), QByteArrayLiteral("y"),
                                  ZipWriter::Compression::Store, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(writer.close(&error));
    }

    void acceptsOnlySafeRelativeMemberNames()
    {
        QVERIFY(ZipArchive::isSafeMemberName(QStringLiteral("stack.xml")));
        QVERIFY(ZipArchive::isSafeMemberName(QStringLiteral("data/layer0.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("../outside.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("data/../../outside.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("/absolute.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("C:/absolute.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("//server/share.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("data\\outside.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("data//layer.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("data/")));
        QVERIFY(!ZipArchive::isSafeMemberName(QStringLiteral("data/./layer.png")));
        QVERIFY(!ZipArchive::isSafeMemberName(QString{}));
    }

    void opensAndReadsBoundedStoredMembers()
    {
        QBuffer source;
        source.setData(makeZip({{QByteArrayLiteral("mimetype"), QByteArrayLiteral("image/openraster")},
                                {QByteArrayLiteral("data/"), QByteArray{}},
                                {QByteArrayLiteral("data/layer0.png"), QByteArrayLiteral("png-bytes")}}));
        QVERIFY(source.open(QIODevice::ReadOnly));

        ZipArchive archive;
        QString error;
        QVERIFY2(archive.open(&source, smallLimits(), &error), qPrintable(error));
        QCOMPARE(archive.entries().size(), 3);
        QVERIFY(archive.entries().at(1).directory);
        QByteArray data;
        QVERIFY2(archive.readMember(QStringLiteral("data/layer0.png"), &data, &error), qPrintable(error));
        QCOMPARE(data, QByteArrayLiteral("png-bytes"));
        QVERIFY(!archive.readMember(QStringLiteral("data/"), &data, &error));
    }

    void opensAndReadsDeflatedMembers()
    {
        FixtureMember member{QByteArrayLiteral("data/layer.png"), QByteArray(200, 'p')};
        member.method = 8;
        member.compressedData = deflateRaw(member.data);
        QVERIFY(!member.compressedData.isEmpty());
        QBuffer source;
        source.setData(makeZip({member}));
        QVERIFY(source.open(QIODevice::ReadOnly));

        ZipArchive::Limits limits = smallLimits();
        limits.maxExpandedBytes = 256;
        limits.maxSingleEntryBytes = 256;
        ZipArchive archive;
        QString error;
        QVERIFY2(archive.open(&source, limits, &error), qPrintable(error));
        QByteArray data;
        QVERIFY2(archive.readMember(QStringLiteral("data/layer.png"), &data, &error), qPrintable(error));
        QCOMPARE(data, member.data);
    }

    void rejectsArchiveByteLimitBeforeReadingPastLimit()
    {
        QBuffer source;
        source.setData(makeZip({{QByteArrayLiteral("entry"), QByteArray(30, 'x')}}));
        QVERIFY(source.open(QIODevice::ReadOnly));

        ZipArchive::Limits limits = smallLimits();
        limits.maxArchiveBytes = 12;
        ZipArchive archive;
        QString error;
        QVERIFY(!archive.open(&source, limits, &error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsSequentialInputBecauseZipNeedsRandomAccess()
    {
        SequentialDevice source;
        QVERIFY(source.open(QIODevice::ReadOnly));
        ZipArchive archive;
        QString error;
        QVERIFY(!archive.open(&source, smallLimits(), &error));
        QVERIFY(error.contains(QStringLiteral("seeking"), Qt::CaseInsensitive));
    }

    void rejectsTooManyEntriesAndExpandedSizeDeclarations()
    {
        QVector<FixtureMember> members;
        for (int i = 0; i < 3; ++i)
            members.append({QByteArray("file") + QByteArray::number(i), QByteArrayLiteral("x")});

        QBuffer tooMany;
        tooMany.setData(makeZip(members));
        QVERIFY(tooMany.open(QIODevice::ReadOnly));
        ZipArchive::Limits limits = smallLimits();
        limits.maxEntries = 2;
        ZipArchive archive;
        QString error;
        QVERIFY(!archive.open(&tooMany, limits, &error));

        FixtureMember bomb{QByteArrayLiteral("bomb"), QByteArrayLiteral("x")};
        bomb.declaredSize = 129;
        QBuffer tooLarge;
        tooLarge.setData(makeZip({bomb}));
        QVERIFY(tooLarge.open(QIODevice::ReadOnly));
        QVERIFY(!archive.open(&tooLarge, smallLimits(), &error));

        QBuffer expandedTotal;
        expandedTotal.setData(makeZip({{QByteArrayLiteral("first"), QByteArray(65, 'a')},
                                       {QByteArrayLiteral("second"), QByteArray(65, 'b')}}));
        QVERIFY(expandedTotal.open(QIODevice::ReadOnly));
        limits = smallLimits();
        limits.maxSingleEntryBytes = 100;
        QVERIFY(!archive.open(&expandedTotal, limits, &error));
    }

    void rejectsUnsafeDuplicateEncryptedAndUnsupportedMembers()
    {
        FixtureMember symlink{QByteArrayLiteral("link"), QByteArrayLiteral("target")};
        symlink.externalAttributes = quint32(0120777u) << 16;
        FixtureMember encrypted{QByteArrayLiteral("encrypted"), QByteArrayLiteral("x")};
        encrypted.flags = 1;
        FixtureMember strongEncrypted{QByteArrayLiteral("strong"), QByteArrayLiteral("x")};
        strongEncrypted.flags = 0x0040u;
        FixtureMember unsupported{QByteArrayLiteral("unsupported"), QByteArrayLiteral("x")};
        unsupported.method = 99;
        FixtureMember multiDisk{QByteArrayLiteral("multi-disk"), QByteArrayLiteral("x")};
        multiDisk.diskNumber = 1;
        const QVector<QVector<FixtureMember>> invalidArchives = {
            {FixtureMember{QByteArrayLiteral("../outside"), QByteArrayLiteral("x")}},
            {FixtureMember{QByteArrayLiteral("dup"), QByteArrayLiteral("x")},
             FixtureMember{QByteArrayLiteral("dup"), QByteArrayLiteral("y")}},
            {encrypted},
            {strongEncrypted},
            {unsupported},
            {symlink},
            {multiDisk},
            {FixtureMember{QByteArrayLiteral("__cdcd__"), QByteArrayLiteral("hidden central directory")}},
        };

        for (int index = 0; index < invalidArchives.size(); ++index) {
            const auto &members = invalidArchives.at(index);
            QBuffer source;
            source.setData(makeZip(members));
            QVERIFY(source.open(QIODevice::ReadOnly));
            ZipArchive archive;
            QString error;
            const bool opened = archive.open(&source, smallLimits(), &error);
            QVERIFY2(!opened, qPrintable(QStringLiteral("Invalid fixture %1 was accepted.").arg(index)));
            QVERIFY(!error.isEmpty());
        }
    }

    void rejectsMalformedArchivesAndMissingMembers()
    {
        QBuffer malformed;
        malformed.setData(QByteArrayLiteral("not a zip archive"));
        QVERIFY(malformed.open(QIODevice::ReadOnly));
        ZipArchive archive;
        QString error;
        QVERIFY(!archive.open(&malformed, smallLimits(), &error));

        QBuffer valid;
        valid.setData(makeZip({{QByteArrayLiteral("present"), QByteArrayLiteral("x")}}));
        QVERIFY(valid.open(QIODevice::ReadOnly));
        QVERIFY2(archive.open(&valid, smallLimits(), &error), qPrintable(error));
        QByteArray data;
        QVERIFY(!archive.readMember(QStringLiteral("missing"), &data, &error));
    }

    void rejectsMemberWhosePayloadDoesNotMatchItsChecksum()
    {
        QByteArray bytes = makeZip({{QByteArrayLiteral("file"), QByteArrayLiteral("original")}});
        bytes[30 + 4] = char(bytes.at(30 + 4) ^ 0x20);
        QBuffer source;
        source.setData(bytes);
        QVERIFY(source.open(QIODevice::ReadOnly));
        ZipArchive archive;
        QString error;
        QVERIFY2(archive.open(&source, smallLimits(), &error), qPrintable(error));
        QByteArray output;
        QVERIFY(!archive.readMember(QStringLiteral("file"), &output, &error));
        QVERIFY(output.isEmpty());
    }
};

QTEST_GUILESS_MAIN(ZipArchiveTest)
#include "tst_ziparchive.moc"
