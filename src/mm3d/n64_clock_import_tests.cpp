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

int main(int argc, char** argv) {
    QTemporaryDir temp;
    Require(temp.isValid(), "temp");
    const auto dir = temp.filePath(TextureFolder);
    const QDir installed(dir);
    QFile bad(temp.filePath("bad.zip"));
    Require(bad.open(QIODevice::WriteOnly), "bad fixture");
    bad.write("PK\x03\x04truncated");
    bad.close();
    Require(!Import(bad.fileName(), dir).isEmpty() && !installed.exists(), "reject truncated ZIP");
    Require(bad.resize(0) && bad.resize(32 * 1024 * 1024) && !Import(bad.fileName(), dir).isEmpty() &&
            !installed.exists(), "reject unrelated ROMs before writing files");

    const auto native = temp.filePath("native/");
    const auto pack = temp.filePath("pack/");
    const auto source = pack + "nested/UI/";
    Require(QDir().mkpath(native) && QDir().mkpath(source), "create test sources");
    for (int i = 0; i < Art::Count; ++i) {
        const auto part = Art::Describe(i);
        QImage base(part.w, part.h, QImage::Format_ARGB32);
        base.fill(Qt::cyan);
        Require(base.save(native + part.name + ".png"), part.name);
        QImage hd(part.w * 8, i == Art::Border ? 400 : part.h * 8, QImage::Format_RGBA8888);
        hd.fill(qRgb(i, 0, 0));
        Require(hd.save(source + Art::RiceFile(i)), part.name);
    }
    const auto zip = temp.filePath("clock.zip");
    WritePack(zip, source);

    ImGui::CreateContext();
    ImFontAtlas atlas;
    atlas.AddFontDefault();
    Art art;
    art.Load(atlas, dir);
    Require(!art.ready, "use MM3D clock before import");
    unsigned char* pixels;
    int width, height;
    atlas.GetTexDataAsRGBA32(&pixels, &width, &height);
    const auto count = atlas.CustomRects.Size;
    const auto install = [&](const QString& path, int scale = 0) {
        const auto error = Import(path, dir);
        Require(error.isEmpty(), error);
        Require(QDir(dir).entryList(QDir::Files).size() == Art::Count, "one complete set");
        art.Load(atlas, dir);
        Require(art.ready && atlas.CustomRects.Size == count && atlas.TexPixelsRGBA32 == (void*)pixels,
                "live import reuses the atlas");
        for (int i = 0; i < Art::Count; ++i) {
            const auto part = Art::Describe(i);
            const auto& tile = art.tiles[i];
            const auto* rect = atlas.GetCustomRectByIndex(tile.id);
            const auto image = QImage(installed.filePath(part.name + ".png")).convertToFormat(QImage::Format_RGBA8888);
            const int w = image.width(), h = part.h * (w / part.w);
            Require(w && (!scale || w == part.w * scale) && image.height() >= h, part.name);
            Require(std::lround((tile.uv1.x - tile.uv0.x) * width) == w &&
                    std::lround((tile.uv1.y - tile.uv0.y) * height) == h, "UVs for " + part.name);
            for (int row = 0; row < h; ++row)
                Require(!std::memcmp(pixels + ((rect->Y + 1 + row) * width + rect->X + 1) * 4,
                                     image.constScanLine(row), w * 4), "loaded pixels for " + part.name);
        }
    };
    install(zip, 8);
    install(native, 1);
    const auto diamond = installed.filePath("diamond.png");
    const QImage before(diamond);
    const auto moon = source + Art::RiceFile(Art::Moon);
    Require(QFile::rename(moon, moon + ".bak"), "remove one source sprite");
    Require(Import(pack, dir).contains("moon_hour.png") && QImage(diamond) == before,
            "report missing sprite without replacing installed clock");
    QImage invalid(13, 13, QImage::Format_RGB32);
    invalid.fill(Qt::red);
    Require(invalid.save(moon) && !Import(pack, dir).isEmpty() && QImage(diamond) == before,
            "reject wrong dimensions");
    Require(QFile::remove(moon) && QFile::rename(moon + ".bak", moon), "restore source");
    Require(QFile::copy(native + "diamond.png", pack + "diamond.png") &&
            !Import(pack, dir).isEmpty() && QImage(diamond) == before &&
            QFile::remove(pack + "diamond.png"), "reject ambiguous pack");
    const auto final = installed.filePath("day_final.png");
    Require(QFile::remove(final) && QDir().mkdir(final) && !Import(zip, dir).isEmpty() &&
            QImage(diamond) == before && QDir().rmdir(final), "preserve other files on conflict");
    art.Load(atlas, dir);
    Require(!art.ready, "incomplete install falls back to the MM3D clock");
    install(pack, 8);
    install(native, 1);
    install(zip, 8);

    // 2Ship splits the clock between two folders and includes other clock variants.
    const auto ship = temp.filePath("2Ship/");
    const auto face = ship + "parameter_static/";
    const auto days = ship + "week_static/";
    Require(QDir().mkpath(face) && QDir().mkpath(days), "create 2Ship folders");
    for (int i = 0; i < Art::Count; ++i) {
        const auto folder = i < Art::Day ? face : days;
        Require(QFile::copy(source + Art::RiceFile(i), folder + Art::TwoShipFile(i)), "2Ship fixture");
    }
    Require(QFile::exists(days + "gClockDay1stTex.png") &&
            QFile::exists(face + "gThreeDayClockHour12Tex.png") &&
            QFile::exists(face + "gFinalHoursClockDigit0Tex.png"), "2Ship clock names");
    Require(invalid.save(face + "gThreeDayClock3DSFinalHoursDigit0Tex.png") &&
            invalid.save(face + "gThreeDayClockHour13Tex.png"), "unrelated 2Ship art");
    install(native, 1);
    Require(Import(face, dir).contains("day_1st.png") && QImage(diamond) == before,
            "2Ship face alone leaves previous clock intact");
    install(ship, 8);

    // Optional local ROM and independent reference PNGs, then an external pack.
    if (argc >= 3) {
        install(QString::fromUtf8(argv[1]), 1);
        for (int i = 0; i < Art::Count; ++i) {
            const QString file = Art::Describe(i).name + ".png";
            const QImage reference(QDir(QString::fromUtf8(argv[2])).filePath(file));
            Require(!reference.isNull() && reference.convertToFormat(QImage::Format_RGBA8888) ==
                    QImage(installed.filePath(file)).convertToFormat(QImage::Format_RGBA8888), file);
        }
    }
    if (argc == 2 || argc >= 4)
        install(QString::fromUtf8(argv[argc == 2 ? 1 : 3]));
    art.Invalidate();
    Require(!art.ready, "upload failure leaves MM3D clock visible");
    ImGui::DestroyContext();
}
