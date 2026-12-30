// SPDX-License-Identifier: GPL-2.0-or-later
#include "n64_clock_draw.h"
#include "n64_clock_import.h"
#include <QDataStream>
#include <QDir>
#include <lodepng.h>
#include <QTemporaryDir>
#include <iostream>
#include <cstdlib>

using namespace MM3D::N64Clock;
static void Require(bool ok, const QString& reason) {
    if (!ok) {
        std::cerr << reason.toStdString() << '\n';
        std::exit(1);
    }
}

// Build a pack with nested paths and both stored and deflated members.
static void WritePack(const QString& path, const QString& source) {
    QByteArray zip, index;
    QDataStream body(&zip, QIODevice::WriteOnly), central(&index, QIODevice::WriteOnly);
    body.setByteOrder(QDataStream::LittleEndian);
    central.setByteOrder(QDataStream::LittleEndian);
    for (int i = 0; i < Art::Count; ++i) {
        const auto name = ("pack/UI/" + Art::Describe(i).name + ".png").toUtf8();
        QFile file(source + Art::RiceFile(i));
        Require(file.open(QIODevice::ReadOnly), "open fixture PNG");
        const auto png = file.readAll();
        const auto* data = reinterpret_cast<const unsigned char*>(png.constData());
        const auto crc = quint32(lodepng_crc32(data, png.size()));
        const quint16 method = i % 2 ? 8 : 0;
        QByteArray payload = png;
        if (method == 8) {
            unsigned char* compressed = nullptr;
            size_t size = 0;
            Require(!lodepng_deflate(&compressed, &size, data, png.size(),
                                     &lodepng_default_compress_settings), "deflate fixture");
            payload = QByteArray(reinterpret_cast<const char*>(compressed), size);
            std::free(compressed);
        }
        const auto offset = quint32(zip.size());
        body << quint32(0x04034b50);
        central << quint32(0x02014b50) << quint16(20);
        for (auto* stream : {&body, &central})
            *stream << quint16(20) << quint16(0) << method << quint32(0) << crc
                    << quint32(payload.size()) << quint32(png.size()) << quint16(name.size()) << quint16(0);
        central << quint16(0) << quint16(0) << quint16(0) << quint32(0) << offset;
        central.writeRawData(name.data(), name.size());
        body.writeRawData(name.data(), name.size());
        body.writeRawData(payload.data(), payload.size());
    }
    const auto offset = quint32(zip.size());
    body.writeRawData(index.data(), index.size());
    body << quint32(0x06054b50) << quint32(0) << quint16(Art::Count) << quint16(Art::Count)
         << quint32(index.size()) << offset << quint16(0);
    QFile file(path);
    Require(file.open(QIODevice::WriteOnly) && file.write(zip) == zip.size(), "write ZIP fixture");
}

static void TestHdImport(const QString& source, const QString& originals, const QString& external) {
    QTemporaryDir destination;
    Require(destination.isValid(), "HD test directory");
    const auto root = destination.path() + "/";
    const auto folder = root + TextureFolder + "/";
    const auto zip = root + "clock.zip";
    WritePack(zip, source);
    const auto install = [&](const QString& path) {
        const auto error = ImportHd(path, root);
        Require(error.isEmpty(), error);
        Require(QDir(folder).entryList(QDir::Files).size() == Art::Count, "only clock sprites installed");
        ImFontAtlas atlas;
        atlas.AddFontDefault();
        Art art;
        art.Load(atlas, originals, root);
        Require(art.Select(true) == &art.replacements && art.Select(false) == &art.originals,
                "imported clock switches with custom textures");
        for (int i = 0; i < Art::Count; ++i)
            Require(art.replacements[i].id != art.originals[i].id, "all HD sprites loaded");
    };
    install(zip);
    const auto diamond = folder + "diamond.png";
    const QImage before(diamond);
    const auto installed_moon = folder + "moon_hour.png";
    const QImage before_moon(installed_moon);
    const auto moon = source + Art::RiceFile(Art::Moon);
    Require(QFile::rename(moon, moon + ".bak"), "remove one source sprite");
    const auto missing = ImportHd(source, root);
    Require(missing.contains("moon_hour.png") && QImage(installed_moon) == before_moon,
            "missing sprite reported without replacing installed clock");
    QImage wrong_size(13, 13, QImage::Format_RGB32);
    wrong_size.fill(Qt::red);
    Require(wrong_size.save(moon) && !ImportHd(source, root).isEmpty() && QImage(diamond) == before, "reject wrong dimensions");
    Require(QFile::remove(moon) && QFile::rename(moon + ".bak", moon), "restore source");
    Require(QFile::remove(diamond), "simulate incomplete install");
    install(source);
    Require(QImage(diamond) == before, "folder import repairs the HD clock");
    if (!external.isEmpty())
        install(external);
}

int main(int argc, char** argv) {
    QTemporaryDir temp;
    Require(temp.isValid(), "temp");
    const auto dir = temp.filePath("n64-clock/");
    const auto root = temp.path() + "/";
    QFile bad(temp.filePath("bad.zip"));
    Require(bad.open(QIODevice::WriteOnly), "bad fixture");
    bad.write("PK\x03\x04truncated");
    bad.close();
    Require(!Import(bad.fileName(), dir).isEmpty() && !QDir(dir).exists(), "reject truncated ZIP");
    Require(!ImportHd(bad.fileName(), root).isEmpty(), "reject truncated HD ZIP");
    Require(bad.resize(32 * 1024 * 1024) && !Import(bad.fileName(), dir).isEmpty() &&
            !QDir(dir).exists(), "reject unrelated ROMs before writing files");

    ImGui::CreateContext();
    ImFontAtlas atlas;
    atlas.AddFontDefault();
    Art art;
    art.Load(atlas, dir, root);
    Require(!art.Select(false) && !art.Select(true), "keep native clock before import");
    unsigned char* pixels;
    int width, height;
    atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
    const auto count = atlas.CustomRects.Size;
    // Optionally verify a local ROM against an independent set of PNGs.
    if (argc >= 3) {
        const auto error = Import(QString::fromUtf8(argv[1]), dir);
        Require(error.isEmpty(), error);
        Require(QDir(dir).entryList(QDir::Files).size() == Art::Count, "only clock PNGs");
        for (int i = 0; i < Art::Count; ++i) {
            const QString file = Art::Describe(i).name + ".png";
            const QImage reference(QDir(QString::fromUtf8(argv[2])).filePath(file));
            Require(!reference.isNull() && reference.convertToFormat(QImage::Format_RGBA8888) ==
                    QImage(dir + file).convertToFormat(QImage::Format_RGBA8888), file);
        }
        Require(Import(QString::fromUtf8(argv[1]), dir).isEmpty(), "repeat import");
        Require(QFile::remove(dir + "diamond.png"), "simulate missing sprite");
        QFile custom(dir + "day_final.png");
        Require(custom.rename(dir + "preserved.png"), "keep original sprite");
        QFile occupied(dir + "day_final.png");
        Require(occupied.open(QIODevice::WriteOnly) && occupied.write("custom") == 6, "occupied path");
        occupied.close();
        Require(!Import(QString::fromUtf8(argv[1]), dir).isEmpty() &&
                !QFile::exists(dir + "diamond.png") && occupied.open(QIODevice::ReadOnly) &&
                occupied.readAll() == "custom", "no partial writes or replacements on conflict");
        occupied.close();
        Require(occupied.remove() && custom.rename(dir + "day_final.png") &&
                Import(QString::fromUtf8(argv[1]), dir).isEmpty(), "repair incomplete set");
    } else {
        Require(QDir().mkpath(dir), "make test directory");
        for (int i = 0; i < Art::Count; ++i) {
            const auto part = Art::Describe(i);
            QImage texture(part.w, part.h, QImage::Format_ARGB32);
            texture.fill(Qt::cyan);
            Require(texture.save(dir + part.name + ".png"), part.name);
        }
    }
    art.Load(atlas, dir, root);
    Require(art.Select(false) && art.Select(true) && atlas.CustomRects.Size == count && atlas.TexPixelsRGBA32 == (void*)pixels,
            "first import reuses existing atlas");
    // Run the same loader used by the HUD with either a user pack or
    // synthetic 8x replacements. No game assets are needed for CI.
    const QString pack = argc >= 4 ? QString::fromUtf8(argv[3]) + "/" : root;
    const QString folder = pack + TextureFolder + "/";
    if (argc < 4) {
        Require(QDir().mkpath(folder), "make texture directory");
        for (int id = 0; id < Art::Count; ++id) {
            const auto part = Art::Describe(id);
            QImage image(part.w * 8, id == Art::Border ? 400 : part.h * 8, QImage::Format_RGBA8888);
            image.fill(qRgb(id, 0, 0));
            Require(image.save(folder + Art::RiceFile(id)), part.name);
        }
    }
    ImFontAtlas hd;
    hd.AddFontDefault();
    Art loaded;
    loaded.Load(hd, temp.filePath("no-originals/"), pack);
    Require(!loaded.Select(false) && loaded.Select(true),
            "HD-only install falls back to MM3D when custom textures are disabled");
    const int slot_count = hd.CustomRects.Size;
    loaded.Load(hd, dir, pack);
    Require(loaded.Select(false) && loaded.Select(true) && hd.CustomRects.Size == slot_count,
            "import adds the originals alongside the HD clock without repacking");
    hd.GetTexDataAsRGBA32(&pixels, &width, &height);
    for (int id = 0; id < Art::Count; ++id) {
        const auto part = Art::Describe(id);
        const auto* rect = hd.GetCustomRectByIndex(loaded.Select(true)->at(id).id);
        const auto* original = hd.GetCustomRectByIndex(loaded.Select(false)->at(id).id);
        Require(original != rect && original->Width == part.w + 2 && original->Height == part.h + 2,
                "live switch to native resolution for " + part.name);
        const auto base = QImage(dir + part.name + ".png").convertToFormat(QImage::Format_RGBA8888);
        for (int row = 0; row < part.h; ++row)
            Require(!std::memcmp(pixels + ((original->Y + 1 + row) * width + original->X + 1) * 4,
                                 base.constScanLine(row), part.w * 4), "original pixels for " + part.name);
        Require(rect->Width == part.w * 8 + 2 && rect->Height == part.h * 8 + 2,
                "8x dimensions for " + part.name);
        const auto image = QImage(folder + Art::RiceFile(id)).convertToFormat(QImage::Format_RGBA8888);
        Require(image.width() == part.w * 8 && image.height() >= part.h * 8, part.name);
        for (int row = 0; row < part.h * 8; ++row)
            Require(!std::memcmp(pixels + ((rect->Y + 1 + row) * width + rect->X + 1) * 4,
                                 image.constScanLine(row), image.width() * 4), "loaded pixels for " + part.name);
    }
    if (argc < 4) {
        TestHdImport(folder, dir, argc == 2 ? QString::fromUtf8(argv[1]) : QString{});
        // Only remove fixtures generated in the temporary test directory.
        Require(QFile::remove(folder + Art::RiceFile(Art::Moon)), "simulate missing HD moon");
        loaded.Load(hd, dir, pack);
        const auto* native = loaded.Select(false);
        const auto* mixed = loaded.Select(true);
        Require(native && mixed && mixed->at(Art::Moon).id == native->at(Art::Moon).id &&
                mixed->at(Art::Sun).id != native->at(Art::Sun).id,
                "missing HD moon uses only the original moon");
        Require(QFile::remove(dir + Art::Describe(Art::Moon).name + ".png"), "simulate missing original moon");
        loaded.Load(hd, dir, pack);
        Require(!loaded.Select(true) && !loaded.Select(false),
                "missing both versions falls back to the MM3D clock");
    }
    loaded.Invalidate();
    Require(!loaded.Select(false) && !loaded.Select(true), "upload failure leaves MM3D clock visible");
    ImGui::DestroyContext();
}
