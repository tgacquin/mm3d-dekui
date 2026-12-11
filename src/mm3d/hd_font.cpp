// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/hd_font.h"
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
constexpr std::u32string_view ExtendedLatin =
    U"ĀāĂăĄąĆćĊċČčĎďĒēĖėĘęĚěĞğ"
    U"ĠġĢģĦħĪīĮįİıĲĳĶķĹĺĻļĽľŁł"
    U"ŃńŅņŇňŐőŒœŔŕŘřŚśŞşŠšŤťŪū"
    U"ŮůŰűŲųŸŹźŻżŽžƒǅǆǲǳȚțˇ˘˙˛"
    U"˜";
constexpr std::u32string_view Punctuation =
    U"–—‘’‚‛“”„†‡•…‰′″‹›€№™";

char32_t Character(unsigned page, unsigned cell) {
    if (page == 0) {
        if (cell < 95) return cell + 32;
        if (cell >= 97 && cell <= 191) return cell + 64;
    } else if (page == 1 && cell < ExtendedLatin.size()) {
        return ExtendedLatin[cell];
    } else if (page == 2 && cell >= 12 && cell - 12 < Punctuation.size()) {
        return Punctuation[cell - 12];
    }
    return 0;
}

unsigned Morton(unsigned x, unsigned y) {
    return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) |
           ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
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

void FitGlyph(const stbtt_fontinfo& font, int glyph, float sy, float left, float right,
              float scale, std::uint8_t* output) {
    int xmin, ymin, xmax, ymax;
    if (right <= left || !stbtt_GetGlyphBox(&font, glyph, &xmin, &ymin, &xmax, &ymax) ||
        xmax <= xmin) return;
    const float sx = scale * (right - left) / (xmax - xmin);
    const float dx = scale * left - sx * xmin;
    const float baseline = 13 * scale;
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBoxSubpixel(&font, glyph, sx, sy, dx, baseline, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return;
    std::vector<std::uint8_t> ink(w * h);
    stbtt_MakeGlyphBitmapSubpixel(&font, ink.data(), w, h, w, sx, sy, dx, baseline, glyph);
    for (int y = 0; y < int(CellHeight * scale); ++y) {
        for (int x = 0; x < int(CellWidth * scale); ++x) {
            output[y * PixelBoundary(Width, scale) + x] =
                x >= x0 && x < x1 && y >= y0 && y < y1 ? ink[(y-y0)*w + x-x0] : 0;
        }
    }
}
} // namespace

std::span<const std::uint8_t> RocknRollData() { return RocknRollOne; }

int Identify(std::span<const std::uint8_t> tiled) {
    if (tiled.size() != Width*256/2 && tiled.size() != Width*128/2) return -1;
    const auto hash = QCryptographicHash::hash(
        QByteArrayView(reinterpret_cast<const char*>(tiled.data()), tiled.size()),
        QCryptographicHash::Sha256).toHex();
    const auto it = std::find(Digests.begin(), Digests.end(), hash.toStdString());
    return it == Digests.end() ? -1 : int(it - Digests.begin());
}

static void DecodeSheet(std::span<const std::uint8_t> tiled, std::span<std::uint8_t> native, unsigned height) {
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < Width; ++x) {
            const unsigned index = (y / 8 * (Width / 8) + x / 8) * 64 + Morton(x, y);
            native[y*Width + x] = ((tiled[index/2] >> (4*(index%2))) & 15) * 17;
        }
    }
}

std::shared_ptr<const NativeFont> DecodeNativeFont(std::span<const std::uint8_t> file) {
    const auto word = [&](size_t i) -> unsigned { return file[i] | (unsigned(file[i+1]) << 8); };
    const auto dword = [&](size_t i) { return word(i) | (word(i+2) << 16); };
    constexpr unsigned pages = 3, table = 0x30, records = table + pages * 8;
    if (file.size() < records || std::memcmp(file.data(), "GZFX", 4) ||
        word(8) != table || word(10) != 8 || dword(12) != 12 || dword(16) != pages ||
        word(38) != CellWidth || word(40) != CellHeight) return {};
    const unsigned count = dword(20);
    if (!count || count > (file.size() - records) / 12) return {};
    auto font = std::make_shared<NativeFont>();
    for (unsigned page = 0; page < pages; ++page) {
        const unsigned record = table + page * 8, offset = dword(record);
        const unsigned height = Height(page), bytes = Width * height / 2;
        if (word(record+4) != Width || word(record+6) != height ||
            offset > file.size() || bytes > file.size()-offset) return {};
        DecodeSheet(file.subspan(offset, bytes), std::span(font->alpha).subspan(page * Width * 256), height);
    }
    for (unsigned n = 0; n < count; ++n) {
        const size_t at = records + size_t(n) * 12;
        const unsigned code = dword(at), advance = word(at+4), page = word(at+6);
        const unsigned left = word(at+8), x = file[at+10] * CellWidth, y = file[at+11] * CellHeight;
        if (page >= pages || x + CellWidth > Width || y + CellHeight > Height(page)) return {};
        if (code > 0xffff || advance > CellWidth || left > CellWidth) continue;
        font->glyphs.push_back({code, x, page * 256 + y, advance, left});
    }
    return font->glyphs.empty() ? nullptr : font;
}

std::vector<std::uint8_t> MakeAlpha(unsigned page, std::span<const std::uint8_t> tiled,
                                    float scale) {
    if (!std::ranges::count(TextScales, scale) || page >= Digests.size() || tiled.size() != Width * Height(page) / 2) return {};
    stbtt_fontinfo font{};
    if (!stbtt_InitFont(&font, RocknRollOne, 0)) return {};
    int capTop;
    stbtt_GetCodepointBox(&font, 'H', nullptr, nullptr, nullptr, &capTop);
    const float sy = 10.f * scale / capTop;
    const unsigned height = Height(page);
    std::vector<std::uint8_t> native(Width * height);
    const unsigned stride = PixelBoundary(Width, scale), rows = PixelBoundary(height, scale);
    std::vector<std::uint8_t> alpha(stride * rows);
    DecodeSheet(tiled, native, height);
    // Keep symbols, accents absent from the chosen typeface, and unused cells
    // from the original sheet. Only substitute glyphs supplied by Fontworks.
    for (unsigned y = 0; y < rows; ++y) {
        for (unsigned x = 0; x < stride; ++x) {
            alpha[y * stride + x] = native[unsigned((y + .5f) / scale) * Width + unsigned((x + .5f) / scale)];
        }
    }
    for (unsigned y = 0; y + CellHeight <= height; y += CellHeight) {
        for (unsigned x = 0; x < Width; x += CellWidth) {
            const auto code = Character(page, y / CellHeight * (Width / CellWidth) + x / CellWidth);
            const int glyph = code ? stbtt_FindGlyphIndex(&font, code) : 0;
            if (!glyph) continue;
            const auto [left, right] = InkBounds(native.data() + y * Width + x);
            FitGlyph(font, glyph, sy, left, right, scale, alpha.data() + PixelBoundary(y, scale)*stride + PixelBoundary(x, scale));
        }
    }
    return alpha;
}
void StrokeGlyph(std::span<const std::uint8_t> face, unsigned width,
                 std::span<std::uint8_t> outline, int radius) {
    const int w=int(width), h=int(face.size()/width);
    std::ranges::copy(face,outline.begin());
    if (radius == 0) return;
    constexpr int offset = 1;
    // Offset one HD texel down and right. Clip the brush to this glyph and
    // leave the outermost texel clear for linear sampling of adjacent cells.
    for(int dy=offset-radius;dy<=offset+radius;++dy) {
        const int reach=int(std::sqrt(radius*radius-(dy-offset)*(dy-offset)));
        for(int y=std::max(0,1-dy);y<std::min(h,h-1-dy);++y) {
            auto* row=outline.data()+(y+dy)*w;
            for(int x=0;x<w;++x) {
                const auto ink=face[y*w+x];
                if(!ink)continue;
                const int left=std::max(1,x+offset-reach), right=std::min(w-2,x+offset+reach);
                for(int i=left;i<=right;++i)row[i]=std::max(row[i],ink);
            }
        }
    }
}
void CopyInk(std::span<const std::uint8_t> ia, unsigned width, unsigned height, float scale,
             std::uint8_t* output, std::ptrdiff_t row_stride, unsigned origin_x, unsigned origin_y) {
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
                    const unsigned dx = std::min(right, (sx + 1) * texel) - std::max(left, sx * texel);
                    const auto* src = ia.data() + 2 * (std::min(sy, height-1) * width + std::min(sx, width-1));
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
    if (page>=3 || !std::ranges::count(TextScales, scale)) return false;
    const unsigned width=Width*OutlineScale, height=Height(page)*OutlineScale;
    const unsigned output_width = width * scale / Scale, output_height = height * scale / Scale;
    if (alpha.size()!=Width*Height(page)*Scale*Scale || rgba.size()!=output_width*output_height*4) return false;
    std::vector<std::uint8_t> ink(width * height * 2);
    constexpr int pad_x=CellWidth*(OutlineScale-Scale)/2, pad_y=CellHeight*(OutlineScale-Scale)/2;
    for (unsigned row=0;row<Height(page)/CellHeight;++row) {
        for (unsigned col=0;col<Width/CellWidth;++col) {
            const unsigned src=row*CellRows*Width*Scale+col*CellPixels;
            constexpr unsigned w=CellWidth*OutlineScale,h=CellHeight*OutlineScale;
            std::array<std::uint8_t,w*h> face{}, outline;
            for(unsigned y=0;y<CellRows;++y)
                std::copy_n(alpha.data()+src+y*Width*Scale,CellPixels,face.data()+(y+pad_y)*w+pad_x);
            StrokeGlyph(face,w,outline);
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
                // The guest requests mirrored UVs. The host upload is bottom-up.
                auto* pixel=&ink[2*((height-1-row*h-y)*width+col*w+w-1-x)];
                const unsigned a=outline[y*w+x];
                pixel[0]=a?(255u*face[y*w+x]+a/2)/a:0;
                pixel[1]=a;
            }
        }
    }
    CopyInk(ink, width, height, scale, rgba.data(), output_width * 4);
    return true;
}
} // namespace MM3D::HDFont
