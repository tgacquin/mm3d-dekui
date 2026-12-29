// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/hd_font.h"
#include "mm3d/fan_text.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>
#include <QCryptographicHash>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>

namespace MM3D::HDFont {

namespace {
#include "hd_font_data.h"
constexpr unsigned CellWidth = 16, CellHeight = 18;
constexpr unsigned CellPixels = CellWidth * Scale, CellRows = CellHeight * Scale;
constexpr std::array<std::string_view, 3> Digests{
    "3dc23dcd4889ff87a0f29863463817f31dc99f1d34634cbf03316b9c1c9d306a",
    "98b53db929b681e545a54d4dbf5473deca46b76bd572cff205b3ffb5332de4fa",
    "c10f36f5115c729487bbcd47bb45abcaa8715659ee6815e87b5f885bb3554eb4",
};

// Unicode order in ltn16's extended Latin and punctuation cells. Other cells
// retain the pixels supplied by the running game.
constexpr std::u32string_view ExtendedLatin = U"ĀāĂăĄąĆćĊċČčĎďĒēĖėĘęĚěĞğ"
                                              U"ĠġĢģĦħĪīĮįİıĲĳĶķĹĺĻļĽľŁł"
                                              U"ŃńŅņŇňŐőŒœŔŕŘřŚśŞşŠšŤťŪū"
                                              U"ŮůŰűŲųŸŹźŻżŽžƒǅǆǲǳȚțˇ˘˙˛"
                                              U"˜";
constexpr std::u32string_view Punctuation = U"–—‘’‚‛“”„†‡•…‰′″‹›€№™";

char32_t Character(unsigned page, unsigned cell) {
    if (page == 0) {
        if (cell < 95)
            return cell + 32;
        if (cell >= 97 && cell <= 191)
            return cell + 64;
    } else if (page == 1 && cell < ExtendedLatin.size()) {
        return ExtendedLatin[cell];
    } else if (page == 2 && cell >= 12 && cell - 12 < Punctuation.size()) {
        return Punctuation[cell - 12];
    }
    return 0;
}

unsigned Morton(unsigned x, unsigned y) {
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) |
           ((y & 4) << 3);
}

// Follow the half-coverage edges of each native row, as in the browser proof.
std::pair<float, float> InkBounds(const std::uint8_t* cell) {
    float left = CellWidth, right = 0;
    for (unsigned y = 0; y < CellHeight; ++y) {
        int previous = 0;
        for (unsigned x = 0; x <= CellWidth; ++x) {
            const int next = x < CellWidth ? cell[y * Width + x] : 0;
            if ((previous >= 128) != (next >= 128)) {
                const float edge = x - .5f + (127.5f - previous) / (next - previous);
                left = std::min(left, edge);
                right = std::max(right, edge);
            }
            previous = next;
        }
    }
    return {left, right};
}

void FitGlyph(const stbtt_fontinfo& font, int glyph, float sy, float left, float right, float scale,
              std::uint8_t* output) {
    int xmin, ymin, xmax, ymax;
    if (right <= left || !stbtt_GetGlyphBox(&font, glyph, &xmin, &ymin, &xmax, &ymax) ||
        xmax <= xmin)
        return;
    const float sx = scale * (right - left) / (xmax - xmin);
    const float dx = scale * left - sx * xmin;
    const float baseline = 13 * scale;
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBoxSubpixel(&font, glyph, sx, sy, dx, baseline, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0)
        return;
    std::vector<std::uint8_t> ink(w * h);
    stbtt_MakeGlyphBitmapSubpixel(&font, ink.data(), w, h, w, sx, sy, dx, baseline, glyph);
    for (int y = 0; y < int(CellHeight * scale); ++y) {
        for (int x = 0; x < int(CellWidth * scale); ++x) {
            output[y * PixelBoundary(Width, scale) + x] =
                x >= x0 && x < x1 && y >= y0 && y < y1 ? ink[(y - y0) * w + x - x0] : 0;
        }
    }
}
} // namespace

std::span<const std::uint8_t> RocknRollData() {
    return RocknRollOne;
}

constexpr std::array JapaneseHeights{128u, 128u, 1024u, 256u, 128u};
constexpr std::array JapaneseHashes{
    "0c0d2201a9e945945071c65fbdb854608da3965dae4821bb6bbfec9b5dbe160e",
    "456b140ca7beb746f03248425632746ce4c6f81f28ef335f7e9981d56bc461e9",
    "4d7fa4e06098e993c2dd3f905945ea5ecf926ab3d984bf779fea097aad1cdc19",
    "6afb1c425a8c97703089eceda086dcf5550b85bb789747c6d73d86ca5f1a1105",
    "fc4a3663238fdc344bd62efe08388df0cb33d41e1d0292c030bd3d9eb1b2ddbb"};
static_assert(JapaneseHashes.size() + LatinPages == FontPages);

int Identify(std::span<const std::uint8_t> tiled, unsigned width) {
    if (width == Width) {
        if (tiled.size() != Width * 256 / 2 && tiled.size() != Width * 128 / 2)
            return -1;
    } else if (!FanText::Japanese() || width != 1024 || tiled.size() > 1024 * 1024 / 2) {
        return -1;
    }
    const auto hash = QCryptographicHash::hash(
                          QByteArrayView(reinterpret_cast<const char*>(tiled.data()), tiled.size()),
                          QCryptographicHash::Sha256)
                          .toHex();
    if (FanText::Japanese()) {
        for (unsigned i = 0; i < JapaneseHashes.size(); ++i)
            if (width == (i == 4 ? 256u : 1024u) &&
                tiled.size() == width * JapaneseHeights[i] / 2 && hash == JapaneseHashes[i])
                return int(LatinPages + i);
    }
    if (width != Width)
        return -1;
    // Only the verified page layouts have matching artwork. Other fonts retain native glyphs.
    const auto language = FanText::Current();
    if (language == FanText::Russian) {
        if (hash == "c5503c733141080a43cfe7c721ec89b3ae01a9fea3d7ad340c0fbb138e488206")
            return 1;
        if (hash == "574880a8cb9726b5ddae92661467a47434aba331ea0c79d8424a9cb8aacd2e2b")
            return 2;
    }
    if (language == FanText::Polish &&
        hash == "aaf4b5c970c8cf335e0504c40d4d2263445f4db87ee95f10021782506a3a8c0c")
        return 1;
    if (language == FanText::Arabic &&
        hash == "142516dedd181e67412c78ed2e49e5132a431fa813007500aae07f371285aa60")
        return 2;
    const auto it = std::find(Digests.begin(), Digests.end(), hash.toStdString());
    return it == Digests.end() ? -1 : int(it - Digests.begin());
}

static void DecodeSheet(std::span<const std::uint8_t> tiled, std::span<std::uint8_t> native,
                        unsigned height, unsigned width = Width) {
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            const unsigned index = (y / 8 * (width / 8) + x / 8) * 64 + Morton(x, y);
            native[y * width + x] = ((tiled[index / 2] >> (4 * (index % 2))) & 15) * 17;
        }
    }
}

std::shared_ptr<const NativeFont> DecodeNativeFont(std::span<const std::uint8_t> file) {
    const auto word = [&](size_t i) -> unsigned { return file[i] | (unsigned(file[i + 1]) << 8); };
    const auto dword = [&](size_t i) { return word(i) | (word(i + 2) << 16); };
    constexpr unsigned pages = 3, table = 0x30, records = table + pages * 8;
    if (file.size() < records || std::memcmp(file.data(), "GZFX", 4) || word(8) != table ||
        word(10) != 8 || dword(12) != 12 || dword(16) != pages || word(38) != CellWidth ||
        word(40) != CellHeight)
        return {};
    const unsigned count = dword(20);
    if (!count || count > (file.size() - records) / 12)
        return {};
    auto font = std::make_shared<NativeFont>();
    for (unsigned page = 0; page < pages; ++page) {
        const unsigned record = table + page * 8, offset = dword(record);
        const unsigned height = Height(page), bytes = Width * height / 2;
        if (word(record + 4) != Width || word(record + 6) != height || offset > file.size() ||
            bytes > file.size() - offset)
            return {};
        DecodeSheet(file.subspan(offset, bytes), std::span(font->alpha).subspan(page * Width * 256),
                    height);
    }
    for (unsigned n = 0; n < count; ++n) {
        const size_t at = records + size_t(n) * 12;
        const unsigned code = dword(at), advance = word(at + 4), page = word(at + 6);
        const unsigned left = word(at + 8), x = file[at + 10] * CellWidth,
                       y = file[at + 11] * CellHeight;
        if (page >= pages || x + CellWidth > Width || y + CellHeight > Height(page))
            return {};
        if (code > 0xffff || advance > CellWidth || left > CellWidth)
            continue;
        font->glyphs.push_back({code, x, page * 256 + y, advance, left});
    }
    return font->glyphs.empty() ? nullptr : font;
}

std::vector<std::uint8_t> MakeAlpha(unsigned page, std::span<const std::uint8_t> tiled,
                                    float scale) {
    if (!std::ranges::count(TextScales, scale) || page >= FontPages)
        return {};
    if (page >= LatinPages) {
#ifndef ANDROID
        const auto index = page - LatinPages;
        const unsigned width = index == 4 ? 256 : 1024, height = JapaneseHeights[index];
        if (!FanText::Japanese() || tiled.size() != width * height / 2)
            return {};
        std::vector<std::uint8_t> native(width * height);
        DecodeSheet(tiled, native, height, width);
        const auto stride = PixelBoundary(width, scale), rows = PixelBoundary(height, scale);
        std::vector<std::uint8_t> alpha(stride * rows);
        for (unsigned y = 0; y < rows; ++y)
            for (unsigned x = 0; x < stride; ++x)
                alpha[y * stride + x] =
                    native[unsigned((y + .5f) / scale) * width + unsigned((x + .5f) / scale)];
        if (FanText::Glyphs(index, height, alpha, scale))
            return alpha;
#endif
        return {};
    }
    const unsigned height = page == 2 && FanText::Current() == FanText::Arabic ? 256 : Height(page);
    if (tiled.size() != Width * height / 2)
        return {};
    stbtt_fontinfo font{};
    if (!stbtt_InitFont(&font, RocknRollOne, 0))
        return {};
    int capTop;
    stbtt_GetCodepointBox(&font, 'H', nullptr, nullptr, nullptr, &capTop);
    const float sy = 10.f * scale / capTop;
    std::vector<std::uint8_t> native(Width * height);
    const unsigned stride = PixelBoundary(Width, scale), rows = PixelBoundary(height, scale);
    std::vector<std::uint8_t> alpha(stride * rows);
    DecodeSheet(tiled, native, height);
    // Keep symbols, accents absent from the chosen typeface, and unused cells
    // from the original sheet. Only substitute glyphs supplied by Fontworks.
    for (unsigned y = 0; y < rows; ++y) {
        for (unsigned x = 0; x < stride; ++x) {
            alpha[y * stride + x] =
                native[unsigned((y + .5f) / scale) * Width + unsigned((x + .5f) / scale)];
        }
    }
#ifndef ANDROID
    if (FanText::Current() && FanText::Glyphs(page, height, alpha, scale))
        return alpha;
#endif
    for (unsigned y = 0; y + CellHeight <= height; y += CellHeight) {
        for (unsigned x = 0; x < Width; x += CellWidth) {
            const auto code = Character(page, y / CellHeight * (Width / CellWidth) + x / CellWidth);
            const int glyph = code ? stbtt_FindGlyphIndex(&font, code) : 0;
            if (!glyph)
                continue;
            const auto [left, right] = InkBounds(native.data() + y * Width + x);
            FitGlyph(font, glyph, sy, left, right, scale,
                     alpha.data() + PixelBoundary(y, scale) * stride + PixelBoundary(x, scale));
        }
    }
    return alpha;
}

void StrokeGlyph(std::span<const std::uint8_t> face, unsigned width,
                 std::span<std::uint8_t> outline, int radius) {
    const int w = int(width), h = int(face.size() / width);
    std::ranges::copy(face, outline.begin());
    if (radius == 0)
        return;
    constexpr int offset = 1;
    // Offset one HD texel down and right. Clip the brush to this glyph and
    // leave the outermost texel clear for linear sampling of adjacent cells.
    for (int dy = offset - radius; dy <= offset + radius; ++dy) {
        const int reach = int(std::sqrt(radius * radius - (dy - offset) * (dy - offset)));
        for (int y = std::max(0, 1 - dy); y < std::min(h, h - 1 - dy); ++y) {
            auto* row = outline.data() + (y + dy) * w;
            for (int x = 0; x < w; ++x) {
                const auto ink = face[y * w + x];
                if (!ink)
                    continue;
                const int left = std::max(1, x + offset - reach),
                          right = std::min(w - 2, x + offset + reach);
                for (int i = left; i <= right; ++i)
                    row[i] = std::max(row[i], ink);
            }
        }
    }
}

void CopyInk(std::span<const std::uint8_t> ia, unsigned width, unsigned height, float scale,
             std::uint8_t* output, std::ptrdiff_t row_stride, unsigned origin_x,
             unsigned origin_y) {
    // Use eighths of an output pixel so 1.5x gives an exact 3:8 area filter.
    constexpr unsigned pixel = 2 * Scale;
    const unsigned texel = unsigned(2 * scale);
    const unsigned phase_x = PixelBoundary(origin_x, scale) * pixel - origin_x * Scale * texel;
    const unsigned phase_y = PixelBoundary(origin_y, scale) * pixel - origin_y * Scale * texel;
    const unsigned out_width = (width * texel + pixel / 2 - phase_x) / pixel;
    const unsigned out_height = (height * texel + pixel / 2 - phase_y) / pixel;
    for (unsigned y = 0; y < out_height; ++y) {
        auto* dst = output + std::ptrdiff_t(y) * row_stride;
        if (scale == Scale) {
            const auto* src = ia.data() + 2 * y * width;
            for (unsigned x = 0; x < width; ++x, dst += 4, src += 2) {
                dst[0] = dst[1] = dst[2] = src[0];
                dst[3] = src[1];
            }
            continue;
        }
        const unsigned top = y * pixel + phase_y, bottom = top + pixel;
        for (unsigned x = 0; x < out_width; ++x, dst += 4) {
            const unsigned left = x * pixel + phase_x, right = left + pixel;
            unsigned alpha = 0, ink = 0;
            for (unsigned sy = top / texel; sy * texel < bottom; ++sy) {
                const unsigned dy = std::min(bottom, (sy + 1) * texel) - std::max(top, sy * texel);
                for (unsigned sx = left / texel; sx * texel < right; ++sx) {
                    const unsigned dx =
                        std::min(right, (sx + 1) * texel) - std::max(left, sx * texel);
                    const auto* src = ia.data() + 2 * (std::min(sy, height - 1) * width +
                                                       std::min(sx, width - 1));
                    const unsigned coverage = dx * dy * src[1];
                    alpha += coverage;
                    ink += coverage * src[0];
                }
            }
            dst[0] = dst[1] = dst[2] = alpha ? (ink + alpha / 2) / alpha : 0;
            dst[3] = (alpha + pixel * pixel / 2) / (pixel * pixel);
        }
    }
}

bool MakeNameOutline(unsigned page, std::span<const std::uint8_t> alpha,
                     std::span<std::uint8_t> rgba, float scale) {
    if (page >= FontPages || !std::ranges::count(TextScales, scale))
        return false;
    const auto layout = Layout(page);
    const unsigned page_height = page >= LatinPages ? JapaneseHeights[page - LatinPages]
                                 : page == 2 && FanText::Current() == FanText::Arabic
                                     ? 256
                                     : Height(page);
    const unsigned width = layout.width * OutlineScale, height = page_height * OutlineScale;
    const unsigned output_width = width * scale / Scale, output_height = height * scale / Scale;
    if (alpha.size() != layout.width * page_height * Scale * Scale ||
        rgba.size() != output_width * output_height * 4)
        return false;
    const unsigned w = layout.cell_width * OutlineScale, h = layout.cell_height * OutlineScale;
    const unsigned cw = layout.cell_width * Scale, ch = layout.cell_height * Scale;
    const unsigned pad_x = (w - cw) / 2, pad_y = (h - ch) / 2;
    // At 4x, write straight to the staging buffer. A full Japanese kanji page
    // would otherwise need another 50 MiB just to resample it at the same size.
    const bool direct = scale == Scale;
    std::vector<std::uint8_t> ink(direct ? 0 : width * height * 2);
    if (direct)
        std::ranges::fill(rgba, 0);
    std::vector<std::uint8_t> face(w * h), outline(w * h);
    for (unsigned row = 0; row < page_height / layout.cell_height; ++row) {
        for (unsigned col = 0; col < layout.width / layout.cell_width; ++col) {
            const unsigned src = row * ch * layout.width * Scale + col * cw;
            for (unsigned y = 0; y < ch; ++y)
                std::copy_n(alpha.data() + src + y * layout.width * Scale, cw,
                            face.data() + (y + pad_y) * w + pad_x);
            StrokeGlyph(face, w, outline, layout.cell_width == 8 ? 3 : BaseStrokeRadius);
            for (unsigned y = 0; y < h; ++y)
                for (unsigned x = 0; x < w; ++x) {
                    // The guest requests mirrored UVs. The host upload is bottom-up.
                    const unsigned at = (height - 1 - row * h - y) * width + col * w + w - 1 - x;
                    const unsigned a = outline[y * w + x];
                    const auto value = a ? (255u * face[y * w + x] + a / 2) / a : 0;
                    if (direct) {
                        rgba[4 * at] = rgba[4 * at + 1] = rgba[4 * at + 2] = value;
                        rgba[4 * at + 3] = a;
                    } else {
                        ink[2 * at] = value;
                        ink[2 * at + 1] = a;
                    }
                }
        }
    }
    if (!direct)
        CopyInk(ink, width, height, scale, rgba.data(), output_width * 4);
    return true;
}
} // namespace MM3D::HDFont
