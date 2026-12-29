// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/dawn_cards.h"
#include <array>
#include <cmath>
#include <string_view>
#include <vector>
#include <QByteArray>
#include <QtEndian>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include <imstb_truetype.h>

namespace MM3D::DawnCards {

namespace {
#include "dawn_font_data.h"
enum class Kind { Heading, FinalDay, NewDay, Hours };

struct Line {
    std::u32string_view text;
    int left, top, right, bottom;
};

struct Card {
    std::uint64_t hash;
    Kind kind;
    std::array<Line, 2> lines;
};

// Layout measurements are in native pixels. Identify the actual image so a
// language override or custom translation never receives another locale's text.
constexpr std::array Cards{
    Card{0xd244cd7e123b1f69ULL,
         Kind::Heading,
         {Line{U"Dawn of", 79, 4, 178, 26}, Line{U"The First Day", 46, 35, 208, 60}}},
    Card{0x681402f9de8e03a0ULL,
         Kind::Heading,
         {Line{U"Dawn of", 73, 3, 184, 26}, Line{U"The Second Day", 18, 33, 236, 62}}},
    Card{0x460981645acc1da3ULL,
         Kind::FinalDay,
         {Line{U"Dawn of", 57, 1, 202, 28}, Line{U"The Final Day", 9, 32, 245, 64}}},
    Card{0x5f167c4888fd7826ULL,
         Kind::NewDay,
         {Line{U"Dawn of", 61, 2, 197, 26}, Line{U"A New Day", 39, 33, 216, 62}}},
    Card{0x1de631f60134d25dULL, Kind::Hours, {Line{U"- 72 Hours Remain -", 46, 8, 211, 23}, {}}},
    Card{0x8068d6c9d43ff694ULL, Kind::Hours, {Line{U"- 48 Hours Remain -", 45, 8, 211, 23}, {}}},
    Card{0xdc57c92774872bc4ULL, Kind::Hours, {Line{U"- 24 Hours Remain -", 45, 8, 211, 23}, {}}},
    Card{0x983696d5c4279facULL,
         Kind::Heading,
         {Line{U"Aube du", 76, 5, 177, 26}, Line{U"premier jour", 55, 35, 201, 60}}},
    Card{0x88e9c0c7bce22dd8ULL,
         Kind::Heading,
         {Line{U"Aube du", 71, 4, 183, 27}, Line{U"deuxième jour", 33, 33, 223, 62}}},
    Card{0x4e4e11c013298b88ULL,
         Kind::FinalDay,
         {Line{U"Aube du", 53, 1, 199, 27}, Line{U"dernier jour", 21, 31, 234, 63}}},
    Card{0x64394fcbc0968fd3ULL,
         Kind::NewDay,
         {Line{U"Aube d'un", 41, 3, 212, 26}, Line{U"nouveau jour", 17, 33, 238, 62}}},
    Card{
        0x964bd817243fff0fULL, Kind::Hours, {Line{U"- 72 heures restantes -", 37, 8, 219, 23}, {}}},
    Card{
        0x092d7aeb810657f4ULL, Kind::Hours, {Line{U"- 48 heures restantes -", 37, 8, 219, 23}, {}}},
    Card{
        0x518bd169af07851dULL, Kind::Hours, {Line{U"- 24 heures restantes -", 37, 8, 219, 23}, {}}},
    Card{0x6d3968f4e1814af7ULL,
         Kind::Heading,
         {Line{U"Amanecer del", 43, 5, 210, 26}, Line{U"primer día", 66, 33, 189, 60}}},
    Card{0x09d47a06dfe5e3e0ULL,
         Kind::Heading,
         {Line{U"Amanecer del", 27, 2, 226, 27}, Line{U"segundo día", 39, 31, 217, 62}}},
    Card{0x3192b61e5764b5aeULL,
         Kind::FinalDay,
         {Line{U"Amanecer del", 2, 1, 252, 30}, Line{U"día final", 54, 33, 201, 64}}},
    Card{0xa398551d5bef4c34ULL,
         Kind::NewDay,
         {Line{U"Amanecer de", 24, 4, 229, 29}, Line{U"un nuevo día", 28, 33, 229, 60}}},
    Card{0x03604210fa1a6d0cULL, Kind::Hours, {Line{U"- Quedan 72 horas -", 45, 8, 211, 25}, {}}},
    Card{0x50078204eb62b1a9ULL, Kind::Hours, {Line{U"- Quedan 48 horas -", 45, 8, 212, 25}, {}}},
    Card{0x4accfeee22445ab2ULL, Kind::Hours, {Line{U"- Quedan 24 horas -", 45, 8, 211, 25}, {}}},
    Card{0x10bfd5e9b59c83fdULL,
         Kind::Heading,
         {Line{U"Dämmerung", 54, 3, 202, 30}, Line{U"Des Ersten Tages", 23, 35, 233, 60}}},
    Card{0x1d934a7c517d0132ULL,
         Kind::Heading,
         {Line{U"Dämmerung", 46, 3, 210, 32}, Line{U"Des Zweiten Tages", 3, 34, 253, 62}}},
    Card{0x78028247acfa161fULL,
         Kind::FinalDay,
         {Line{U"Dämmerung", 42, 0, 213, 31}, Line{U"Des Letzten Tages", 1, 31, 255, 64}}},
    Card{0xb98f3acfc217b067ULL,
         Kind::NewDay,
         {Line{U"Dämmerung", 46, 3, 210, 32}, Line{U"Eines Neuen Tages", 3, 34, 254, 62}}},
    Card{0x651e60816c98aee1ULL,
         Kind::Hours,
         {Line{U"- Es verbleiben 72 Stunden -", 14, 8, 242, 23}, {}}},
    Card{0xe2856bf990fc91c9ULL,
         Kind::Hours,
         {Line{U"- Es verbleiben 48 Stunden -", 14, 8, 243, 23}, {}}},
    Card{0x176a6d147680ec3aULL,
         Kind::Hours,
         {Line{U"- Es verbleiben 24 Stunden -", 14, 8, 242, 23}, {}}},
    Card{0x1b2ce797eee76ff9ULL,
         Kind::Heading,
         {Line{U"Alba del", 78, 5, 175, 26}, Line{U"primo giorno", 51, 35, 205, 60}}},
    Card{0xc9111dcb0876ba2cULL,
         Kind::Heading,
         {Line{U"Alba del", 69, 2, 184, 27}, Line{U"secondo giorno", 16, 32, 239, 62}}},
    Card{0xee94d58832698cf8ULL,
         Kind::FinalDay,
         {Line{U"Alba del", 52, 1, 202, 29}, Line{U"terzo giorno", 14, 29, 242, 63}}},
    Card{0xae41ed8700757eb8ULL,
         Kind::NewDay,
         {Line{U"Alba di un", 45, 3, 208, 28}, Line{U"nuovo giorno", 22, 30, 233, 61}}},
    Card{0x4d1bade4e6a7549aULL, Kind::Hours, {Line{U"- 72 ore alla fine -", 52, 8, 205, 23}, {}}},
    Card{0x69ec11e1dc3a1343ULL, Kind::Hours, {Line{U"- 48 ore alla fine -", 51, 8, 205, 23}, {}}},
    Card{0x62ce605e51785d0dULL, Kind::Hours, {Line{U"- 24 ore alla fine -", 51, 8, 205, 23}, {}}},
};

bool LoadFont(int family, int weight, stbtt_fontinfo& font) {
    static const QByteArray bytes = qUncompress(DawnFonts, sizeof(DawnFonts));
    constexpr int instances = 13, count = 4 * instances;
    if (bytes.size() < (count + 1) * 4 || family < 0 || family >= 4)
        return false;
    const int index = family * instances +
                      std::clamp((weight - (family < 2 ? 600 : 400) + 12) / 25, 0, instances - 1);
    const auto offset = qFromLittleEndian<quint32>(bytes.constData() + index * 4);
    const auto end = qFromLittleEndian<quint32>(bytes.constData() + (index + 1) * 4);
    if (end > bytes.size() || offset >= end)
        return false;
    return stbtt_InitFont(&font, reinterpret_cast<const unsigned char*>(bytes.constData()) + offset,
                          0);
}

struct PairAdjustment {
    std::u32string_view pair;
    float offset;
};

struct HeadingStyle {
    float spacing = 0, stroke = 0, title_width = 1, line_gap = 0;
    std::span<const PairAdjustment> pairs{};
};

constexpr PairAdjustment first_pairs[] = {
    {U"Da", -.8f}, {U"aw", -1.2f}, {U"Th", -1.1f}, {U"ay", -.8f}, {U"wn", -.6f}};

constexpr PairAdjustment final_pairs[] = {{U"Th", -.6f}};
// First, Second, Final and New. Each locale in Cards has these four headings
// followed by its three hours-remaining captions.
constexpr HeadingStyle day_styles[] = {{-.4f, -.25f, 1.035f, 0, first_pairs},
                                       {-.7f, .05f, 1.035f},
                                       {-.7f, .05f, 1.04f, -.25f, final_pairs},
                                       {-2.2f, .15f}};

struct Glyph {
    int id;
    float pen, offset;
};

void DrawLine(const stbtt_fontinfo& font, const Line& line, float width, float spacing, int height,
              int scale, std::span<std::uint8_t> mask, const HeadingStyle& style = {},
              bool title_line = false) {
    std::vector<Glyph> glyphs;
    float pen = 0, left = 0, right = 0;
    int asc = 0, desc = 0, previous = 0;
    float offset = 0;
    for (size_t i = 0; i < line.text.size(); ++i) {
        const auto ch = line.text[i];
        if (i) {
            offset += spacing;
            for (const auto& adjustment : style.pairs)
                if (line.text.substr(i - 1, 2) == adjustment.pair)
                    offset += adjustment.offset;
        }
        const int id = stbtt_FindGlyphIndex(&font, ch);
        if (previous)
            pen += stbtt_GetGlyphKernAdvance(&font, previous, id);
        int x0, y0, x1, y1, advance;
        if (stbtt_GetGlyphBox(&font, id, &x0, &y0, &x1, &y1)) {
            left = glyphs.empty() ? pen + x0 : std::min(left, pen + x0);
            right = std::max(right, pen + x1);
            asc = std::max(asc, y1);
            desc = std::min(desc, y0);
        }
        glyphs.push_back({id, pen, offset});
        stbtt_GetGlyphHMetrics(&font, id, &advance, nullptr);
        pen += advance;
        previous = id;
    }
    if (glyphs.size() < 2 || right <= left || asc <= desc)
        return;
    const float gaps = float(glyphs.size() - 1), native_width = float(line.right - line.left);
    const float sx = native_width / (right - left),
                sy = float(line.bottom - line.top) / (asc - desc);
    // Fit the widened first and last glyphs to the same endpoints, then apply
    // independent tracking about the line center, as in the interactive proof.
    const float origin = -left * width;
    const float last_pen = glyphs.back().pen;
    const float tracking = ((right - left) - origin - last_pen - (right - last_pen) * width) / gaps;
    const float center = (line.left + line.right) * .5f;
    const float tracked_width = native_width + offset;
    const float limit = 2.f * std::min(center, Width - center);
    const float line_width = title_line ? style.title_width : 1.f;
    const float fit = std::min(line_width, limit / std::max(tracked_width, 1.f));
    const float gx = sx * width * scale * fit, gy = sy * scale;
    const float baseline = (line.top + (title_line ? style.line_gap : 0.f) + asc * sy) * scale;
    std::vector<unsigned char> bitmap;
    for (size_t i = 0; i < glyphs.size(); ++i) {
        const auto [id, position, extra] = glyphs[i];
        const float x = line.left + (origin + position + i * tracking) * sx + extra - offset * .5f;
        const float px = (center + (x - center) * fit) * scale;
        const int ix = int(std::floor(px)), iy = int(std::floor(baseline));
        int x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBoxSubpixel(&font, id, gx, gy, px - ix, baseline - iy, &x0, &y0, &x1,
                                        &y1);
        const int w = x1 - x0, h = y1 - y0;
        if (w <= 0 || h <= 0)
            continue;
        bitmap.resize(size_t(w) * h);
        stbtt_MakeGlyphBitmapSubpixel(&font, bitmap.data(), w, h, w, gx, gy, px - ix, baseline - iy,
                                      id);
        for (int y = std::max(0, -iy - y0); y < std::min(h, height - iy - y0); ++y) {
            for (int j = std::max(0, -ix - x0); j < std::min(w, Width * scale - ix - x0); ++j) {
                auto& value = mask[(iy + y0 + y) * Width * scale + ix + x0 + j];
                value = std::max(value, bitmap[y * w + j]);
            }
        }
    }
}

// The chosen stroke adjustments are at most two output pixels at 8x.
// Interpolate coverage between adjacent disk radii to retain fractional strokes.
void AdjustStroke(std::vector<std::uint8_t>& mask, int stride, float radius) {
    if (radius == 0)
        return;
    const auto source = mask;
    const int reach = int(std::ceil(std::abs(radius))), height = int(mask.size()) / stride;
    const bool expand = radius > 0;
    for (int dy = -reach; dy <= reach; ++dy)
        for (int dx = -reach; dx <= reach; ++dx) {
            if (dx == 0 && dy == 0)
                continue;
            const float fraction =
                std::clamp(std::abs(radius) + 1.f - std::hypot(float(dx), float(dy)), 0.f, 1.f);
            const int weight = int(std::lround(256 * fraction));
            if (!weight)
                continue;
            for (int y = std::max(0, -dy); y < std::min(height, height - dy); ++y) {
                for (int x = std::max(0, -dx); x < std::min(stride, stride - dx); ++x) {
                    const int at = y * stride + x;
                    const int neighbor = source[at + dy * stride + dx];
                    const auto sample =
                        std::uint8_t((source[at] * (256 - weight) + neighbor * weight + 128) / 256);
                    mask[at] = expand ? std::max(mask[at], sample) : std::min(mask[at], sample);
                }
            }
        }
}

}

int Identify(std::uint64_t hash, unsigned height) {
    for (size_t i = 0; i < Cards.size(); ++i)
        if (Cards[i].hash == hash && height == (Cards[i].kind == Kind::Hours ? 32u : 64u))
            return int(i);
    return -1;
}

bool Render(int card, const Options& options, std::span<std::uint8_t> rgba, int scale) {
    if (scale < 1 || scale > Scale || card < 0 || size_t(card) >= Cards.size())
        return false;
    const auto& spec = Cards[card];
    const bool hours = spec.kind == Kind::Hours, light = spec.kind == Kind::NewDay;
    const int height = (hours ? 32 : 64) * scale, stride = Width * scale;
    if (rgba.size() != size_t(height * stride * 4))
        return false;
    stbtt_fontinfo font{};
    const bool archivo = !hours && options.archivo_headings;
    if (archivo) {
        if (!stbtt_InitFont(&font, ArchivoBlack, 0))
            return false;
    } else if (!LoadFont(hours ? 2 + options.hours_face : options.heading_face,
                         hours ? options.hours_weight : options.heading_weight, font))
        return false;
    const auto style = archivo ? day_styles[card % 7] : HeadingStyle{};
    std::vector<std::uint8_t> mask(height * stride);
    for (size_t i = 0; i < spec.lines.size(); ++i) {
        auto line = spec.lines[i];
        if (line.text.empty())
            continue;
        if (archivo && card < 4) {
            // English proof uses the original artwork's half-coverage ink bounds.
            constexpr int boxes[4][2][4] = {{{79, 4, 178, 25}, {46, 35, 208, 60}},
                                            {{74, 4, 184, 26}, {18, 34, 236, 62}},
                                            {{57, 1, 202, 27}, {10, 32, 245, 63}},
                                            {{61, 2, 197, 27}, {39, 32, 216, 62}}};
            const auto& box = boxes[card][i];
            line = {line.text, box[0], box[1], box[2], box[3]};
        }
        DrawLine(font, line, hours || archivo ? 1.f : options.heading_width * .01f,
                 archivo ? style.spacing : (hours ? 0.f : options.heading_spacing), height, scale,
                 mask, style, i == 1);
    }
    AdjustStroke(mask, stride, style.stroke * scale);
    const int ink = spec.kind == Kind::FinalDay ? 255 : 225;
    for (int y = 0; y < height; ++y) {
        auto* dst = rgba.data() + size_t(height - 1 - y) * stride * 4;
        for (int x = 0; x < stride; ++x, dst += 4) {
            const int i = y * stride + x, face = mask[i];
            if (light) {
                int rim = face;
                if (x)
                    rim = std::max<int>(rim, mask[i - 1]);
                if (x + 1 < stride)
                    rim = std::max<int>(rim, mask[i + 1]);
                if (y)
                    rim = std::max<int>(rim, mask[i - stride]);
                if (y + 1 < height)
                    rim = std::max<int>(rim, mask[i + stride]);
                rim = face + (rim - face) * scale / Scale;
                for (int c = 0; c < 3; ++c) {
                    constexpr std::array edge{226, 217, 147};
                    const int bg = 255 - (255 - edge[c]) * rim / 255;
                    dst[c] = bg + (5 - bg) * face / 255;
                }
            } else
                dst[0] = dst[1] = dst[2] = (ink * face + 127) / 255;
            dst[3] = 255;
        }
    }
    return true;
}
}
