// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/fan_text.h"
#include "mm3d/boss_titles.h"
#include "mm3d/hd_font.h"
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstring>
#include <cmath>

namespace MM3D::FanText {

namespace {
QImage Load(const QString& name) {
    return QImage(QString(":/mm3d/fan/%1/%2.png").arg(Japanese() ? "jp" : Codes[Current()], name));
}

bool Copy(const QImage& source, Pixels rgba, float scale, unsigned master,
          const QJsonArray& cells = {}, unsigned types = ~0u) {
    if (source.isNull())
        return false;
    const auto at = [scale](int n) { return int(HDFont::PixelBoundary(n, scale)); };
    const int w = at(source.width() / master), h = at(source.height() / master);
    if (rgba.size() != size_t(w) * h * 4)
        return false;
    const auto scaled = source.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_RGBA8888);
    if (scaled.isNull())
        return false;
    const auto copy = [&](int x, int y, int right, int bottom) {
        if (x < 0 || y < 0 || right > w || bottom > h || right <= x || bottom <= y)
            return false;
        for (int row = y; row < bottom; ++row)
            std::memcpy(rgba.data() + 4 * ((h - 1 - row) * w + x),
                        scaled.constScanLine(row) + 4 * x, 4 * (right - x));
        return true;
    };
    if (cells.isEmpty())
        return copy(0, 0, w, h);
    for (const auto& item : cells) {
        const auto rect = item.toArray();
        const int x = rect.at(0).toInt(), y = rect.at(1).toInt();
        if (types != ~0u &&
            !(types & (x == 344 && y == 192 ? HDFont::WorldMap : HDFont::ActionLabels)))
            continue;
        if (!copy(at(x), at(y), at(x + rect.at(2).toInt()), at(y + rect.at(3).toInt())))
            return false;
    }
    return true;
}
} // namespace

bool Paint(const char* sheet, Pixels rgba, float scale, unsigned types, int glow) {
    static const auto boxes = [] {
        QFile file(":/mm3d/fan/cells.json");
        if (!file.open(QIODevice::ReadOnly))
            return QJsonObject{};
        return QJsonDocument::fromJson(file.readAll()).object();
    }();
    auto image = Load(sheet);
    const auto cells = boxes.value(sheet).toArray();
    if (cells.isEmpty() || image.isNull())
        return false;
    if (std::string_view(sheet) == "PressStart" && glow != 100) {
        const auto end = Load(glow < 100 ? "StartFace" : "StartGlow");
        if (end.size() != QSize(832, 128) || image.size() != QSize(1024, 512))
            return false;
        const auto t = std::clamp((glow - 100) / (glow < 100 ? -100.f : 150.f), 0.f, 1.f);
        for (int y = 0; y < end.height(); ++y)
            for (int x = 0; x < end.width(); ++x) {
                auto color = image.pixelColor(x, y + 128);
                color.setAlpha(
                    qRound(std::lerp(float(color.alpha()), float(qAlpha(end.pixel(x, y))), t)));
                image.setPixelColor(x, y + 128, color);
            }
    }
    return Copy(image, rgba, scale, 4, cells, std::string_view(sheet) == "HudClock" ? types : ~0u);
}

bool Glyphs(unsigned page, unsigned height, Pixels alpha, float scale) {
    const auto image = Load(QString("page-%1").arg(page, 2, 10, QChar('0')));
    const bool jp = Japanese(), ruby = jp && page == 4;
    const int width = jp && !ruby ? 1024 : 256;
    if (image.size() != QSize(width * 4, height * 4))
        return false;
    const int w = HDFont::PixelBoundary(width, scale), h = HDFont::PixelBoundary(height, scale);
    if (alpha.size() != size_t(w) * h)
        return false;
    const auto face = image.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                          .convertToFormat(QImage::Format_Alpha8);
    if (face.isNull())
        return false;
    // Preserve game icons and symbols in unpainted slots, including transparent padding.
    const int cw = int((ruby ? 8 : 16) * scale);
    const unsigned cell_height = ruby ? 8 : jp ? 23 : 18;
    // Japanese rows are 34.5 pixels tall at 1.5x. Round shared boundaries
    // independently to keep the last row aligned with the game's UVs.
    for (unsigned top = 0; top + cell_height <= height; top += cell_height) {
        const int y = HDFont::PixelBoundary(top, scale);
        const int ch = HDFont::PixelBoundary(top + cell_height, scale) - y;
        for (int x = 0; x + cw <= w; x += cw) {
            bool ink = false;
            for (int row = y; row < y + ch && !ink; ++row) {
                auto p = face.constScanLine(row) + x;
                ink = std::any_of(p, p + cw, [](auto a) { return a != 0; });
            }
            if (ink)
                for (int row = y; row < y + ch; ++row)
                    std::memcpy(alpha.data() + w * row + x, face.constScanLine(row) + x, cw);
        }
    }
    return true;
}

int JapaneseDawn(std::uint64_t hash, unsigned height) {
    constexpr std::array hashes{0x84f17da773478f8cULL, 0xbd8f344f7022b632ULL, 0x8bd7ac29514fe1b6ULL,
                                0x7b883dbaaec08ef2ULL, 0x85a2712a2bddb0d5ULL, 0xaca8f2231f5e5997ULL,
                                0x8ca94b1c3c017403ULL};
    for (unsigned i = 0; i < hashes.size(); ++i)
        if (hash == hashes[i] && height == (i < 4 ? 64u : 32u))
            return int(i);
    return -1;
}

int Boss(std::uint64_t hash) {
    // Keep regional variants separate in the texture cache, even for the same boss.
    for (size_t i = 0; i < BossTitles::Cards.size(); ++i)
        if (BossTitles::Cards[i].hash == hash)
            return int(i);
    return -1;
}

bool PaintBoss(int index, Pixels rgba, float scale) {
    if (size_t(index) >= BossTitles::Cards.size())
        return false;
    const auto& card = BossTitles::Cards[index];
    if (!HasArtwork()) {
        const auto path = QStringLiteral(":/mm3d/fan/boss/%1.png")
                              .arg(qulonglong(card.hash), 16, 16, QLatin1Char('0'));
        return Copy(QImage(path), rgba, scale, 4);
    }

    constexpr std::array names{"odoruwa",     "goat",          "gujorg",      "twinmold",
                               "majora_mask", "majora_avatar", "majora_demon"};
    return Copy(Load(names[card.index]), rgba, scale, 4);
}

bool PaintDawn(int index, Pixels rgba, float scale) {
    constexpr std::array names{"Dawn1", "Dawn2", "Dawn3", "Dawn4", "Hours72", "Hours48", "Hours24"};
    if (size_t(index) >= names.size())
        return false;
    auto image = Load(names[index]).convertToFormat(QImage::Format_RGBA8888);
    if (image.isNull())
        return false;
    const unsigned bg = index == 3 ? 255 : 0;
    for (int y = 0; y < image.height(); ++y) {
        auto* p = image.scanLine(y);
        for (int x = 0; x < image.width(); ++x, p += 4) {
            for (int c = 0; c < 3; ++c)
                p[c] = (p[c] * p[3] + bg * (255 - p[3]) + 127) / 255;
            p[3] = 255;
        }
    }
    return Copy(image, rgba, scale, 8);
}
} // namespace MM3D::FanText
