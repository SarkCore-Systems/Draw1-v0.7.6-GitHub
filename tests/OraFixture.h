#pragma once

#include <QBuffer>
#include <QImage>
#include <QVector>

namespace ora_test {

struct Member { QByteArray name; QByteArray data; };

inline void u16(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xff));
    out.append(char((v >> 8) & 0xff));
}

inline void u32(QByteArray &out, quint32 v)
{
    u16(out, quint16(v & 0xffff));
    u16(out, quint16(v >> 16));
}

inline quint32 crc32(const QByteArray &bytes)
{
    quint32 crc = 0xffffffffu;
    for (const unsigned char byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

inline QByteArray storedZip(const QVector<Member> &members)
{
    QByteArray local;
    QByteArray central;
    for (const Member &member : members) {
        const quint32 offset = quint32(local.size());
        const quint32 size = quint32(member.data.size());
        const quint32 checksum = crc32(member.data);
        u32(local, 0x04034b50u); u16(local, 20); u16(local, 0); u16(local, 0);
        u16(local, 0); u16(local, 0); u32(local, checksum); u32(local, size);
        u32(local, size); u16(local, quint16(member.name.size())); u16(local, 0);
        local.append(member.name); local.append(member.data);

        u32(central, 0x02014b50u); u16(central, 20); u16(central, 20);
        u16(central, 0); u16(central, 0); u16(central, 0); u16(central, 0);
        u32(central, checksum); u32(central, size); u32(central, size);
        u16(central, quint16(member.name.size())); u16(central, 0); u16(central, 0);
        u16(central, 0); u16(central, 0); u32(central, 0); u32(central, offset);
        central.append(member.name);
    }
    QByteArray archive = local;
    const quint32 centralOffset = quint32(archive.size());
    archive.append(central);
    u32(archive, 0x06054b50u); u16(archive, 0); u16(archive, 0);
    u16(archive, quint16(members.size())); u16(archive, quint16(members.size()));
    u32(archive, quint32(central.size())); u32(archive, centralOffset); u16(archive, 0);
    return archive;
}

inline QByteArray oneLayerArchive()
{
    QImage image(8, 6, QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(40, 120, 210, 255));
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return {};
    const QByteArray xml = QByteArrayLiteral(
        "<image version=\"0.0.1\" w=\"8\" h=\"6\"><stack>"
        "<layer name=\"Imported paint\" src=\"data/layer0.png\"/>"
        "</stack></image>");
    return storedZip({
        {QByteArrayLiteral("mimetype"), QByteArrayLiteral("image/openraster")},
        {QByteArrayLiteral("stack.xml"), xml},
        {QByteArrayLiteral("data/layer0.png"), png}
    });
}

} // namespace ora_test
