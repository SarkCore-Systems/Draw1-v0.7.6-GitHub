#include "io/OpenRasterAdapter.h"
#include "io/ZipArchive.h"

#include <QtTest>

#include <QBuffer>

using namespace draw1;

namespace {

struct StoredMember { QByteArray name; QByteArray data; };

void appendU16(QByteArray &bytes, quint16 value)
{
    bytes.append(char(value & 0xff));
    bytes.append(char((value >> 8) & 0xff));
}

void appendU32(QByteArray &bytes, quint32 value)
{
    appendU16(bytes, quint16(value & 0xffff));
    appendU16(bytes, quint16(value >> 16));
}

quint32 crc32Bytes(const QByteArray &bytes)
{
    quint32 crc = 0xffffffffu;
    for (const unsigned char byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

QByteArray makeStoredZip(const QVector<StoredMember> &members)
{
    QByteArray local;
    QByteArray central;
    for (const StoredMember &member : members) {
        const quint32 offset = quint32(local.size());
        const quint32 size = quint32(member.data.size());
        const quint32 crc = crc32Bytes(member.data);
        appendU32(local, 0x04034b50u); appendU16(local, 20); appendU16(local, 0); appendU16(local, 0);
        appendU16(local, 0); appendU16(local, 0); appendU32(local, crc); appendU32(local, size);
        appendU32(local, size); appendU16(local, quint16(member.name.size())); appendU16(local, 0);
        local.append(member.name); local.append(member.data);

        appendU32(central, 0x02014b50u); appendU16(central, 20); appendU16(central, 20);
        appendU16(central, 0); appendU16(central, 0); appendU16(central, 0); appendU16(central, 0);
        appendU32(central, crc); appendU32(central, size); appendU32(central, size);
        appendU16(central, quint16(member.name.size())); appendU16(central, 0); appendU16(central, 0);
        appendU16(central, 0); appendU16(central, 0); appendU32(central, 0); appendU32(central, offset);
        central.append(member.name);
    }
    QByteArray archive = local;
    const quint32 centralOffset = quint32(archive.size());
    archive.append(central);
    appendU32(archive, 0x06054b50u); appendU16(archive, 0); appendU16(archive, 0);
    appendU16(archive, quint16(members.size())); appendU16(archive, quint16(members.size()));
    appendU32(archive, quint32(central.size())); appendU32(archive, centralOffset); appendU16(archive, 0);
    return archive;
}

QByteArray makePng(const QSize &size, const QColor &colour)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(colour);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return {};
    return bytes;
}

} // namespace

class OpenRasterTest final : public QObject
{
    Q_OBJECT

private slots:
    void parsesLayersAndReversesOraTopDownOrder()
    {
        const QByteArray xml = R"xml(<?xml version="1.0"?>
<image version="0.0.1" w="64" h="48" name="Test">
  <stack>
    <layer name="Top" src="data/layer1.png" opacity="0.5" visibility="visible" composite-op="svg:src-over"/>
    <layer name="Bottom" src="data/layer0.png" opacity="1" visibility="hidden" composite-op="svg:src-over"/>
  </stack>
</image>)xml";
        OraStackMetadata result;
        QString error;
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/layer0.png"),
                                 QStringLiteral("data/layer1.png")};
        QVERIFY2(OpenRasterAdapter::parseStackXml(xml, members, {}, &result, &error), qPrintable(error));
        QCOMPARE(result.canvasSize, QSize(64, 48));
        QCOMPARE(result.layers.size(), 2);
        QCOMPARE(result.layers[0].name, QStringLiteral("Bottom"));
        QVERIFY(!result.layers[0].visible);
        QCOMPARE(result.layers[1].name, QStringLiteral("Top"));
        QCOMPARE(result.layers[1].opacity, 0.5);
        QCOMPARE(result.layers[1].blend, BlendMode::Normal);
    }

    void rejectsBadDimensionsAndLayerValues()
    {
        const QList<QByteArray> invalid{
            QByteArrayLiteral("<image version=\"0.0.1\" w=\"0\" h=\"4\"><stack/></image>"),
            QByteArrayLiteral("<image version=\"0.0.1\" w=\"8193\" h=\"4\"><stack/></image>"),
            QByteArrayLiteral("<image version=\"0.0.1\" w=\"4\" h=\"4\"><stack><layer name=\"x\" src=\"data/x.png\" opacity=\"NaN\"/></stack></image>"),
            QByteArrayLiteral("<image version=\"0.0.1\" w=\"4\" h=\"4\"><stack><layer name=\"x\" src=\"data/x.png\" visibility=\"maybe\"/></stack></image>")
        };
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/x.png")};
        for (const QByteArray &xml : invalid) {
            OraStackMetadata result;
            QString error;
            QVERIFY(!OpenRasterAdapter::parseStackXml(xml, members, {}, &result, &error));
            QVERIFY(!error.isEmpty());
        }
    }

    void rejectsUnsafeOrMissingLayerMember()
    {
        const QByteArray templateXml = R"xml(<image version="0.0.1" w="2" h="2"><stack><layer name="x" src="%1"/></stack></image>)xml";
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/x.png")};
        for (const QByteArray source : {QByteArrayLiteral("../outside.png"), QByteArrayLiteral("/data/x.png"),
                                        QByteArrayLiteral("data/missing.png")}) {
            OraStackMetadata result;
            QString error;
            QVERIFY(!OpenRasterAdapter::parseStackXml(QString::fromUtf8(templateXml).arg(QString::fromUtf8(source)).toUtf8(),
                                                      members, {}, &result, &error));
            QVERIFY(!error.isEmpty());
        }
    }

    void rejectsDtdAndGroupedLayers()
    {
        const QList<QByteArray> invalid{
            QByteArrayLiteral("<!DOCTYPE image [<!ENTITY x SYSTEM 'file:///secret'>]><image version=\"0.0.1\" w=\"2\" h=\"2\"><stack/></image>"),
            QByteArrayLiteral("<image version=\"0.0.1\" w=\"2\" h=\"2\"><stack><stack><layer name=\"x\" src=\"data/x.png\"/></stack></stack></image>")
        };
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/x.png")};
        for (const QByteArray &xml : invalid) {
            OraStackMetadata result;
            QString error;
            QVERIFY(!OpenRasterAdapter::parseStackXml(xml, members, {}, &result, &error));
            QVERIFY(!error.isEmpty());
        }
    }

    void reportsUnknownBlendInsteadOfSilentlyMapping()
    {
        const QByteArray xml = R"xml(<image version="0.0.1" w="2" h="2"><stack><layer name="x" src="data/x.png" composite-op="svg:unsupported"/></stack></image>)xml";
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/x.png")};
        OraStackMetadata result;
        QString error;
        QVERIFY2(OpenRasterAdapter::parseStackXml(xml, members, {}, &result, &error), qPrintable(error));
        QCOMPARE(result.layers.size(), 1);
        QVERIFY(!result.warnings.isEmpty());
        QVERIFY(result.warnings.join(QLatin1Char(' ')).contains(QStringLiteral("blend"), Qt::CaseInsensitive));
    }

    void enforcesXmlAndLayerLimitsAndRejectsTopStackLoss()
    {
        const QByteArray xml = R"xml(<image version="0.0.1" w="2" h="2"><stack>
          <layer name="one" src="data/one.png"/>
          <layer name="two" src="data/two.png"/>
        </stack></image>)xml";
        const QStringList members{QStringLiteral("stack.xml"), QStringLiteral("data/one.png"),
                                  QStringLiteral("data/two.png")};
        OraStackMetadata result;
        QString error;
        OraImportLimits smallXml;
        smallXml.maxStackXmlBytes = 16;
        QVERIFY(!OpenRasterAdapter::parseStackXml(xml, members, smallXml, &result, &error));
        OraImportLimits oneLayer;
        oneLayer.maxLayers = 1;
        QVERIFY(!OpenRasterAdapter::parseStackXml(xml, members, oneLayer, &result, &error));

        const QByteArray hiddenStack = R"xml(<image version="0.0.1" w="2" h="2"><stack visibility="hidden"><layer name="one" src="data/one.png"/></stack></image>)xml";
        const QStringList oneMember{QStringLiteral("stack.xml"), QStringLiteral("data/one.png")};
        QVERIFY(!OpenRasterAdapter::parseStackXml(hiddenStack, oneMember, {}, &result, &error));
        QVERIFY(!error.isEmpty());
    }

    void decodesOnlyBoundedPngLayerImages()
    {
        QImage source(8, 6, QImage::Format_ARGB32_Premultiplied);
        source.fill(QColor(25, 100, 200, 128));
        QByteArray encoded;
        QBuffer buffer(&encoded);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(source.save(&buffer, "PNG"));
        buffer.close();

        QImage decoded;
        QString error;
        QVERIFY2(OpenRasterAdapter::decodePngLayer(encoded, QSize(8, 6), 576, &decoded, &error), qPrintable(error));
        QCOMPARE(decoded.size(), QSize(8, 6));
        QCOMPARE(decoded.format(), QImage::Format_ARGB32_Premultiplied);
        QVERIFY(qAbs(decoded.pixelColor(0, 0).alpha() - 128) <= 1);

        QVERIFY(!OpenRasterAdapter::decodePngLayer(encoded, QSize(8, 6), 575, &decoded, &error));
        QVERIFY(!OpenRasterAdapter::decodePngLayer(encoded, QSize(8, 6), 576, &decoded, &error,
                                                   quint64(encoded.size() - 1)));
        QVERIFY(!error.isEmpty());
        QVERIFY(!OpenRasterAdapter::decodePngLayer(encoded, QSize(7, 6), 576, &decoded, &error));
        QVERIFY(!OpenRasterAdapter::decodePngLayer(QByteArrayLiteral("not a png"), QSize(8, 6), 576, &decoded, &error));
        QByteArray corruptCrc = encoded;
        corruptCrc[29] = char(uchar(corruptCrc.at(29)) ^ 1u);
        QVERIFY(!OpenRasterAdapter::decodePngLayer(corruptCrc, QSize(8, 6), 576, &decoded, &error));

        QImage highDepth(2, 2, QImage::Format_RGBA64);
        highDepth.fill(QColor(90, 120, 170, 200));
        QByteArray highDepthPng;
        QBuffer highDepthBuffer(&highDepthPng);
        QVERIFY(highDepthBuffer.open(QIODevice::WriteOnly));
        QVERIFY(highDepth.save(&highDepthBuffer, "PNG"));
        QCOMPARE(uchar(highDepthPng.at(24)), uchar(16));
        QVERIFY2(OpenRasterAdapter::decodePngLayer(highDepthPng, QSize(2, 2), 48, &decoded, &error), qPrintable(error));
        QCOMPARE(decoded.format(), QImage::Format_ARGB32_Premultiplied);
    }

    void readsArchiveIntoUncommittedDocumentSnapshot()
    {
        const QByteArray xml = R"xml(<image version="0.0.1" w="8" h="6" name="Sample"><stack>
          <layer name="Paint" src="data/layer0.png" opacity="0.75" visibility="visible"/>
        </stack></image>)xml";
        QBuffer archive;
        archive.setData(makeStoredZip({
            {QByteArrayLiteral("mimetype"), QByteArrayLiteral("image/openraster")},
            {QByteArrayLiteral("stack.xml"), xml},
            {QByteArrayLiteral("data/layer0.png"), makePng(QSize(8, 6), QColor(40, 120, 210, 255))}
        }));
        QVERIFY(archive.open(QIODevice::ReadOnly));
        const OraImportResult result = OpenRasterAdapter::readArchive(&archive, {}, {}, {});
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QVERIFY(!result.cancelled);
        QCOMPARE(result.document.size, QSize(8, 6));
        QCOMPARE(result.document.layers.size(), size_t(1));
        QCOMPARE(result.document.layers[0].name, QStringLiteral("Paint"));
        QCOMPARE(result.document.layers[0].opacity, 0.75);
        QCOMPARE(result.document.layers[0].image.size(), QSize(8, 6));
        QCOMPARE(result.document.layers[0].image.pixelColor(0, 0), QColor(40, 120, 210, 255));
    }

    void exportsAndReopensDocumentWithLayerOrderAndMetadata()
    {
        DocumentSnapshot source;
        source.backgroundVisible = false;
        source.size = QSize(8, 6);
        LayerSnapshot bottom;
        bottom.id = 1;
        bottom.name = QStringLiteral("Bottom & base");
        bottom.image = QImage(source.size, QImage::Format_ARGB32_Premultiplied);
        bottom.image.fill(QColor(240, 40, 20, 255));
        LayerSnapshot top;
        top.id = 2;
        top.name = QStringLiteral("Top layer");
        top.image = QImage(source.size, QImage::Format_ARGB32_Premultiplied);
        top.image.fill(QColor(20, 40, 240, 128));
        top.opacity = 0.65;
        top.visible = false;
        top.blend = BlendMode::Multiply;
        source.layers = {bottom, top};
        QImage merged(source.size, QImage::Format_ARGB32_Premultiplied);
        merged.fill(Qt::white);

        const OraExportResult exported = OpenRasterAdapter::writeArchive(source, merged, false);
        QVERIFY2(exported.error.isEmpty(), qPrintable(exported.error));
        QVERIFY(!exported.archive.isEmpty());
        QBuffer buffer;
        buffer.setData(exported.archive);
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        ZipArchive zip;
        QVERIFY2(zip.open(&buffer, {}), "Exported archive should be a valid ZIP archive.");
        QCOMPARE(zip.entries().first().name, QStringLiteral("mimetype"));
        QCOMPARE(zip.entries().first().compressionMethod, quint16(0));
        QStringList exportedNames;
        for (const ZipArchive::Entry &entry : zip.entries())
            exportedNames.append(entry.name);
        QVERIFY(exportedNames.contains(QStringLiteral("stack.xml")));
        QVERIFY(exportedNames.contains(QStringLiteral("mergedimage.png")));
        QVERIFY(exportedNames.contains(QStringLiteral("Thumbnails/thumbnail.png")));
        buffer.seek(0);
        const OraImportResult imported = OpenRasterAdapter::readArchive(&buffer);
        QVERIFY2(imported.error.isEmpty(), qPrintable(imported.error));
        QCOMPARE(imported.document.layers.size(), size_t(2));
        QCOMPARE(imported.document.layers[0].name, QStringLiteral("Bottom & base"));
        QCOMPARE(imported.document.layers[1].name, QStringLiteral("Top layer"));
        QCOMPARE(imported.document.layers[1].opacity, 0.65);
        QVERIFY(!imported.document.layers[1].visible);
        QCOMPARE(imported.document.layers[1].blend, BlendMode::Multiply);
        QCOMPARE(imported.document.layers[0].image.pixelColor(0, 0), QColor(240, 40, 20, 255));
        const QColor reopenedTopPixel = imported.document.layers[1].image.pixelColor(0, 0);
        QCOMPARE(reopenedTopPixel.red(), 20);
        QCOMPARE(reopenedTopPixel.green(), 40);
        QCOMPARE(reopenedTopPixel.blue(), 239);
        QCOMPARE(reopenedTopPixel.alpha(), 128);
    }

    void exportPreservesVisibleBackgroundInLayerStack()
    {
        DocumentSnapshot source;
        source.size = QSize(8, 6);
        source.background = QColor(30, 140, 220);
        source.backgroundVisible = true;
        LayerSnapshot layer;
        layer.id = 1; layer.name = QStringLiteral("Paint");
        layer.image = QImage(source.size, QImage::Format_ARGB32_Premultiplied);
        layer.image.fill(Qt::transparent);
        source.layers = {layer};
        QImage merged(source.size, QImage::Format_ARGB32_Premultiplied);
        merged.fill(source.background);
        const OraExportResult out = OpenRasterAdapter::writeArchive(source, merged, false);
        QVERIFY2(out.error.isEmpty(), qPrintable(out.error));
        QBuffer buffer;
        buffer.setData(out.archive);
        QVERIFY(buffer.open(QIODevice::ReadOnly));
        const OraImportResult reopened = OpenRasterAdapter::readArchive(&buffer);
        QVERIFY2(reopened.error.isEmpty(), qPrintable(reopened.error));
        QCOMPARE(reopened.document.layers.size(), size_t(2));
        QCOMPARE(reopened.document.layers[0].image.pixelColor(0, 0), source.background);
        QCOMPARE(reopened.document.layers[1].name, QStringLiteral("Paint"));
        OraImportLimits limits;
        limits.maxLayers = 1;
        const OraExportResult refused = OpenRasterAdapter::writeArchive(source, merged, false, limits);
        QVERIFY(!refused.error.isEmpty());
        QVERIFY(refused.archive.isEmpty());
    }

    void exportRejectsAnExpandedLimitSmallerThanOnePng()
    {
        DocumentSnapshot source;
        source.size = QSize(8, 6); source.backgroundVisible = false;
        LayerSnapshot layer; layer.name = QStringLiteral("Paint");
        layer.image = QImage(source.size, QImage::Format_ARGB32_Premultiplied);
        layer.image.fill(Qt::red); source.layers = {layer};
        OraImportLimits limits; limits.maxExpandedBytes = 1;
        const OraExportResult result = OpenRasterAdapter::writeArchive(source, layer.image, false, limits);
        QVERIFY(!result.error.isEmpty());
    }

    void refusesLossyFeaturesUnlessConfirmedAndHonoursCancellation()
    {
        DocumentSnapshot source;
        source.size = QSize(8, 6);
        LayerSnapshot layer;
        layer.id = 1;
        layer.name = QStringLiteral("Masked");
        layer.image = QImage(source.size, QImage::Format_ARGB32_Premultiplied);
        layer.image.fill(Qt::black);
        layer.mask = QImage(source.size, QImage::Format_Grayscale8);
        layer.mask.fill(255);
        source.layers = {layer};
        QImage merged(source.size, QImage::Format_ARGB32_Premultiplied);
        merged.fill(Qt::white);
        const OraExportResult refused = OpenRasterAdapter::writeArchive(source, merged, false);
        QVERIFY(!refused.error.isEmpty());
        QVERIFY(refused.archive.isEmpty());
        const OraExportResult accepted = OpenRasterAdapter::writeArchive(source, merged, true);
        QVERIFY2(accepted.error.isEmpty(), qPrintable(accepted.error));
        QVERIFY(!accepted.warnings.isEmpty());
        int calls = 0;
        const OraExportResult cancelled = OpenRasterAdapter::writeArchive(
            source, merged, true, {}, [&calls]() { return ++calls > 1; });
        QVERIFY(cancelled.cancelled);
        QVERIFY(!cancelled.error.isEmpty());
    }

    void rejectsWrongMimeAndHonoursCancellationAndMemoryLimits()
    {
        const QByteArray xml = R"xml(<image version="0.0.1" w="8" h="6"><stack><layer name="Paint" src="data/layer0.png"/></stack></image>)xml";
        const QByteArray png = makePng(QSize(8, 6), Qt::red);
        const QByteArray mime = QByteArrayLiteral("image/openraster");
        const QByteArray badMime = QByteArrayLiteral("image/notora");
        const QVector<StoredMember> goodMembers{
            {QByteArrayLiteral("mimetype"), mime}, {QByteArrayLiteral("stack.xml"), xml},
            {QByteArrayLiteral("data/layer0.png"), png}
        };

        QBuffer wrongMime;
        wrongMime.setData(makeStoredZip({{QByteArrayLiteral("mimetype"), badMime},
                                        {QByteArrayLiteral("stack.xml"), xml}}));
        QVERIFY(wrongMime.open(QIODevice::ReadOnly));
        QVERIFY(!OpenRasterAdapter::readArchive(&wrongMime).error.isEmpty());

        QBuffer wrongOrder;
        wrongOrder.setData(makeStoredZip({{QByteArrayLiteral("stack.xml"), xml},
                                         {QByteArrayLiteral("mimetype"), mime}}));
        QVERIFY(wrongOrder.open(QIODevice::ReadOnly));
        QVERIFY(!OpenRasterAdapter::readArchive(&wrongOrder).error.isEmpty());

        QBuffer cancelledArchive;
        cancelledArchive.setData(makeStoredZip(goodMembers));
        QVERIFY(cancelledArchive.open(QIODevice::ReadOnly));
        int cancelChecks = 0;
        const OraImportResult cancelled = OpenRasterAdapter::readArchive(
            &cancelledArchive, {}, [&cancelChecks]() { return ++cancelChecks >= 3; }, {});
        QVERIFY(cancelled.cancelled);
        QVERIFY(cancelled.document.layers.empty());
        QVERIFY(cancelled.document.size.isEmpty());

        QBuffer overBudget;
        overBudget.setData(makeStoredZip(goodMembers));
        QVERIFY(overBudget.open(QIODevice::ReadOnly));
        OraImportLimits limits;
        limits.maxDecodedWorkingBytes = 50;
        const OraImportResult refused = OpenRasterAdapter::readArchive(&overBudget, limits);
        QVERIFY(!refused.error.isEmpty());
        QVERIFY(refused.document.layers.empty());
    }
};

QTEST_GUILESS_MAIN(OpenRasterTest)
#include "tst_openraster.moc"
