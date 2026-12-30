// SPDX-License-Identifier: GPL-2.0-or-later
#include "n64_clock_import.h"
#include "n64_clock.h"
#include "n64_clock_sprites.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QHash>
#include <QImage>
#include <QTemporaryDir>
#include <QtEndian>
#include <lodepng.h>

namespace MM3D::N64Clock {
namespace {
constexpr int RomSize = 32 * 1024 * 1024;

// Visit central-directory entries without unpacking paths or inflating unrelated
// textures. The ROM importer and the HD pack importer share this ZIP reader.
bool VisitZip(QByteArrayView zip, auto visit) {
    const auto u16 = [&](qsizetype p) { return qFromLittleEndian<quint16>(zip.data() + p); };
    const auto u32 = [&](qsizetype p) { return qFromLittleEndian<quint32>(zip.data() + p); };
    const auto end = zip.lastIndexOf("PK\x05\x06");
    if (end < 0 || end + 22 > zip.size() || u32(end + 4) != 0 ||
        u16(end + 8) != u16(end + 10) || u32(end + 16) == 0xffffffff)
        return false;
    qsizetype pos = u32(end + 16);
    for (int i = 0; i < u16(end + 10); ++i) {
        if (pos + 46 > end || u32(pos) != 0x02014b50)
            return false;
        const auto next = pos + 46 + u16(pos + 28) + u16(pos + 30) + u16(pos + 32);
        if (next > end)
            return false;
        const auto name = zip.sliced(pos + 46, u16(pos + 28));
        const qsizetype length = u32(pos + 24);
        const auto read = [&]() -> QByteArray {
            const qsizetype header = u32(pos + 42);
            if ((u16(pos + 8) & 1) || header + 30 > pos || u32(header) != 0x04034b50)
                return {};
            const auto start = header + 30 + u16(header + 26) + u16(header + 28);
            const qsizetype size = u32(pos + 20);
            if (start + size > pos)
                return {};
            auto* data = reinterpret_cast<const unsigned char*>(zip.data() + start);
            std::unique_ptr<unsigned char, decltype(&std::free)> buffer(nullptr, std::free);
            if (u16(pos + 10) == 8) {
                auto options = lodepng_default_decompress_settings;
                options.max_output_size = length;
                unsigned char* raw = nullptr;
                size_t written = 0;
                const auto error = lodepng_inflate(&raw, &written, data, size, &options);
                buffer.reset(raw);
                if (error || written != size_t(length))
                    return {};
                data = raw;
            } else if (u16(pos + 10) != 0 || size != length) {
                return {};
            }
            if (lodepng_crc32(data, length) != u32(pos + 16))
                return {};
            return QByteArray(reinterpret_cast<const char*>(data), length);
        };
        if (!visit(name, length, read))
            break;
        pos = next;
    }
    return true;
}

// The HUD bank is Yaz0-compressed. Copy overlapping runs one byte at a time.
QByteArray DecodeHud(QByteArrayView data) {
    constexpr int size = 0xbb20;
    if (data.size() < 16 || !data.startsWith("Yaz0") ||
        qFromBigEndian<quint32>(data.data() + 4) != size)
        return {};
    QByteArray out;
    out.reserve(size);
    qsizetype pos = 16;
    while (out.size() < size && pos < data.size()) {
        const auto bits = data[pos++];
        for (int mask = 128; mask && out.size() < size; mask >>= 1) {
            if (pos >= data.size())
                return {};
            if (bits & mask) {
                out.append(data[pos++]);
                continue;
            }
            if (pos + 2 > data.size())
                return {};
            const auto pair = qFromBigEndian<quint16>(data.data() + pos);
            pos += 2;
            const int distance = (pair & 0xfff) + 1;
            int count = pair >> 12;
            if (count) {
                count += 2;
            } else {
                if (pos >= data.size())
                    return {};
                count = 18 + static_cast<unsigned char>(data[pos++]);
            }
            if (distance > out.size() || count > size - out.size())
                return {};
            while (count--)
                out.append(out.at(out.size() - distance));
        }
    }
    return out.size() == size ? out : QByteArray{};
}

QImage DecodeSprite(int id, QByteArrayView hud, QByteArrayView days) {
    using S = Sprites;
    enum Format { I4, I8, IA4, IA8 };
    int offset;
    Format format;
    switch (id) {
    case S::Diamond: offset = 0x4fe0; format = IA8; break;
    case S::Moon: offset = 0x54e0; format = IA8; break;
    case S::Sun: offset = 0x5720; format = IA8; break;
    case S::Border: offset = 0x5960; format = I4; break;
    case S::Lines: offset = 0x5f60; format = I4; break;
    case S::Star: offset = 0x63c0; format = I4; break;
    case S::Frame: offset = 0x6b20; format = IA4; break;
    default:
        if (id < S::Digit) {
            offset = 0x6440 + (id - S::Hour) * 88;
            format = I4;
        } else if (id <= S::Colon) {
            offset = 0x6860 + (id - S::Digit) * 64;
            format = I8;
        } else {
            offset = (id - S::Day) * 0x510;
            format = IA8;
        }
    }
    const auto source = id >= S::Day ? days : hud;
    const auto part = S::Describe(id);
    const bool packed = format == I4 || format == IA4;
    if (offset + part.w * part.h / (packed ? 2 : 1) > source.size())
        return {};
    QImage image(part.w, part.h, QImage::Format_ARGB32);
    if (image.isNull())
        return {};
    auto* pixels = reinterpret_cast<QRgb*>(image.bits());
    for (int i = 0; i < part.w * part.h; ++i) {
        const auto byte = static_cast<unsigned char>(source[offset + (packed ? i / 2 : i)]);
        const int nibble = (i & 1) ? byte & 15 : byte >> 4;
        int gray = 255, alpha = byte;
        switch (format) {
        case I4: alpha = nibble * 17; break;
        case I8: break;
        case IA4: gray = ((nibble >> 1) * 255 + 3) / 7; alpha = (nibble & 1) * 255; break;
        case IA8: gray = (byte >> 4) * 17; alpha = (byte & 15) * 17; break;
        }
        pixels[i] = qRgba(gray, gray, gray, alpha);
    }
    return image;
}
} // namespace

QString Import(const QString& path, const QString& directory) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return "Could not open the selected file.";
    if (file.size() > 2 * RomSize)
        return "Select a US Majora's Mask N64 ROM or a ZIP containing just that ROM.";
    auto rom = file.read(2 * RomSize);
    if (rom.startsWith("PK\x03\x04")) {
        QByteArray zip;
        zip.swap(rom);
        VisitZip(zip, [&](QByteArrayView, qsizetype length, auto read) {
            if (length != RomSize)
                return true;
            rom = read();
            return false;
        });
    }
    if (rom.size() != RomSize)
        return "Select a 32 MiB US Majora's Mask N64 ROM. For unsupported ZIPs, unzip it first.";
    // Normalize byte-swapped .v64 and little-endian .n64 copies in memory.
    const auto magic = qFromBigEndian<quint32>(rom.constData());
    const int unit = magic == 0x37804012 ? 2 : magic == 0x40123780 ? 4 : 1;
    if (unit > 1) {
        auto* bytes = rom.data();
        for (int i = 0; i < RomSize; i += unit)
            std::reverse(bytes + i, bytes + i + unit);
    }
    // The offsets below are specific to the unmodified US cartridge.
    if (QCryptographicHash::hash(rom, QCryptographicHash::Sha256).toHex() !=
        "efb1365b3ae362604514c0f9a1a2d11f5dc8688ba5be660a37debf5e3be43f2b")
        return "This version isn't supported. Select an unmodified US Majora's Mask N64 ROM.";
    const auto hud = DecodeHud(QByteArrayView(rom).sliced(0x163ffc0, 0x3d90));
    const auto days = QByteArrayView(rom).sliced(0x1643d50, 0xf30);
    if (hud.isEmpty())
        return "Could not read the N64 HUD.";

    QDir target(directory);
    if (!QDir().mkpath(target.absolutePath()))
        return "Could not create the clock folder.";
    QTemporaryDir stage(target.filePath(".import-XXXXXX"));
    if (!stage.isValid())
        return "Could not write to the clock folder.";
    QStringList missing;
    for (int i = 0; i < Sprites::Count; ++i) {
        const QString name = Sprites::Describe(i).name + ".png";
        if (target.exists(name)) {
            if (QImage(target.filePath(name)) != DecodeSprite(i, hud, days))
                return "A different " + name + " already exists in n64-clock. Move it aside and retry.";
            continue;
        }
        if (!DecodeSprite(i, hud, days).save(stage.filePath(name)))
            return "Could not save the clock textures.";
        missing.append(name);
    }
    QStringList installed;
    for (const auto& name : missing) {
        if (!QFile::rename(stage.filePath(name), target.filePath(name))) {
            for (const auto& created : installed)
                QFile::remove(target.filePath(created));
            return "Could not install the clock textures.";
        }
        installed.append(name);
    }
    return {};
}

QString ImportHd(const QString& path, const QString& texture_directory) {
    constexpr int MaxPng = 2 * 1024 * 1024;
    QHash<QString, int> names;
    for (int i = 0; i < Sprites::Count; ++i) {
        names.insert(Sprites::Describe(i).name + ".png", i);
        names.insert(Sprites::RiceFile(i).toLower(), i);
    }

    std::array<QByteArray, Sprites::Count> images;
    QString error;
    const auto collect = [&](const QString& name, qint64 size, auto read) {
        const int id = names.value(name.toLower(), -1);
        if (id < 0)
            return true;
        QByteArray data;
        if (size > 0 && size <= MaxPng)
            data = read();
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "png");
        reader.setAutoDetectImageFormat(false);
        if (data.isEmpty() || Sprites::ReadPng(id, reader).isNull()) {
            error = "Invalid or unsupported HD clock texture: " + name;
            return false;
        }
        if (!images[id].isEmpty() && images[id] != data) {
            error = "Multiple versions of " + Sprites::Describe(id).name +
                    ".png found. Select a folder with just one clock set.";
            return false;
        }
        images[id] = std::move(data);
        return true;
    };

    if (QFileInfo(path).isDir()) {
        QDirIterator files(path, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const auto info = files.nextFileInfo();
            if (!collect(info.fileName(), info.size(), [&] {
                    QFile file(info.filePath());
                    return file.open(QIODevice::ReadOnly) ? file.read(MaxPng) : QByteArray{};
                }))
                break;
        }
    } else {
        // Packs can be gigabytes. Map the archive read-only so only the directory
        // and the selected PNGs need to be paged in.
        QFile zip(path);
        if (!zip.open(QIODevice::ReadOnly))
            return "Could not open the HD texture pack.";
        const auto size = zip.size();
        const auto* data = size >= 22 ? zip.map(0, size) : nullptr;
        if (!data || !VisitZip(QByteArrayView(reinterpret_cast<const char*>(data), size),
                               [&](QByteArrayView entry, qsizetype length, auto read) {
            const auto name = QString::fromUtf8(entry).replace('\\', '/').section('/', -1);
            return collect(name, length, read);
        }))
            return "Could not read the ZIP. Extract it and select the texture pack folder.";
    }
    if (!error.isEmpty())
        return error;
    QStringList missing;
    for (int i = 0; i < Sprites::Count; ++i)
        if (images[i].isEmpty())
            missing.append(Sprites::Describe(i).name + ".png");
    if (missing.size() == Sprites::Count)
        return "No HD clock PNGs found. Select the full texture pack ZIP or folder.";
    if (!missing.isEmpty())
        return QString("Missing %1 of %2 HD clock textures: %3. Select the full texture pack.")
            .arg(missing.size()).arg(Sprites::Count).arg(missing.join(", "));

    // Use only known basenames. Stage the complete set before touching existing
    // files, and keep rollback copies until every rename succeeds.
    QDir target(QDir(texture_directory).filePath(TextureFolder));
    if (QFileInfo(target.absolutePath()).isSymLink())
        return "The HD clock folder is a symbolic link. Install the textures manually.";
    if (!QDir().mkpath(target.absolutePath()))
        return "Could not create the HD clock folder.";
    QTemporaryDir stage(target.filePath(".import-XXXXXX"));
    if (!stage.isValid())
        return "Could not write to the HD clock folder.";
    QStringList files;
    for (int i = 0; i < Sprites::Count; ++i) {
        const QString name = Sprites::Describe(i).name + ".png";
        const QFileInfo existing(target.filePath(name));
        if (existing.isSymLink() || (existing.exists() && !existing.isFile()))
            return "Cannot replace " + name + " in the HD clock folder.";
        QFile file(stage.filePath(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(images[i]) != images[i].size() || !file.flush())
            return "Could not save the HD clock textures.";
        files.append(name);
    }
    QStringList installed, previous;
    for (const auto& name : files) {
        const auto dest = target.filePath(name);
        if (target.exists(name) && QFile::rename(dest, stage.filePath(name + ".bak")))
            previous.append(name);
        if (QFile::rename(stage.filePath(name), dest)) {
            installed.append(name);
            continue;
        }
        for (const auto& created : installed)
            QFile::remove(target.filePath(created));
        for (const auto& old : previous)
            if (!QFile::rename(stage.filePath(old + ".bak"), target.filePath(old)))
                stage.setAutoRemove(false);
        if (!stage.autoRemove())
            return "Could not restore all HD clock textures. Backups are in " + stage.path();
        return "Could not install the HD clock textures.";
    }
    return {};
}
} // namespace MM3D::N64Clock
