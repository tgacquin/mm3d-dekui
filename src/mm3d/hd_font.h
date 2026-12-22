// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <span>
#include <memory>
#include <vector>

namespace MM3D::HDFont {
enum Type : unsigned {
    Basic = 1u << 0, Keyboard = 1u << 1, Counters = 1u << 2, Timestamp = 1u << 3,
    FileLabels = 1u << 4, FileNumbers = 1u << 5, PromptNumbers = 1u << 6,
    ActionLabels = 1u << 7, ActionNumbers = 1u << 8, MenuTitles = 1u << 9,
    MenuDays = 1u << 10, MenuClock = 1u << 11, WorldMap = 1u << 12,
    BossTitles = 1u << 13, MinigameLettering = 1u << 14, NoPicture = 1u << 15,
};
struct Choice { Type type; const char* key; const char* label; };
inline constexpr std::array Choices{
    Choice{Basic, "basic", "Basic text and dialogue"}, Choice{Keyboard, "keyboard", "Name keyboard"},
    Choice{Counters, "counters", "Rupee, key and Skulltula counters"},
    Choice{Timestamp, "timestamps", "File-select timestamps"},
    Choice{FileLabels, "file_labels", "File-select labels and days"},
    Choice{FileNumbers, "file_numbers", "File slot and mask-total numbers"},
    Choice{PromptNumbers, "prompt_numbers", "Bank, dialogue and menu prompt numbers"},
    Choice{ActionLabels, "actions", "Action button text"},
    Choice{ActionNumbers, "action_numbers", "Action button numbers"},
    Choice{MenuTitles, "menu_titles", "Menu and notebook headers"},
    Choice{MenuDays, "menu_days", "Banner day labels"}, Choice{MenuClock, "menu_clock", "Banner clock"},
    Choice{BossTitles, "boss_titles", "Boss titles"},
    Choice{MinigameLettering, "minigame_lettering", "Minigame countdown, Go! and Perfect!"},
    Choice{NoPicture, "no_picture", "Pictograph No Picture label"},
    Choice{WorldMap, "world_map", "World map labels and prompts"},
};
inline constexpr unsigned AllTypes = [] {
    unsigned mask = 0;
    for (const auto& choice : Choices) mask |= choice.type;
    return mask;
}();
namespace Group {
constexpr unsigned Standard = Basic | Keyboard;
constexpr unsigned Banner = MenuTitles | MenuDays | MenuClock;
constexpr unsigned Map = WorldMap | NoPicture;
constexpr unsigned Counts = Counters | PromptNumbers;
constexpr unsigned Actions = ActionLabels | ActionNumbers;
constexpr unsigned Files = Timestamp | FileLabels | FileNumbers;
static_assert((Standard | Banner | Map | Counts | Actions | Files | BossTitles | MinigameLettering) == AllTypes);
}
inline std::atomic<unsigned> types{AllTypes};
inline std::atomic_bool custom_overrides{true};
inline std::atomic_bool enabled{true};
inline std::atomic_bool smooth_file_names{true};
constexpr unsigned Scale = 4;
constexpr std::array TextScales{1.f, 1.5f, 2.f, 3.f, 4.f};
inline std::atomic<float> text_scale{Scale};
constexpr int ScaleIndex(float scale) {
    const auto it = std::ranges::find(TextScales, scale);
    return it == TextScales.end() ? int(TextScales.size() - 1) : int(it - TextScales.begin());
}
// Round adjacent atlas regions at their shared boundary, including half texels.
constexpr unsigned PixelBoundary(unsigned position, float scale) {
    return static_cast<unsigned>(position * scale + .5f);
}
constexpr unsigned Width = 256;
// Five host texels per original sheet pixel leave a clear margin around
// the four-texel face. Native cell UVs are shared by both atlases.
constexpr unsigned OutlineScale = 5;
constexpr unsigned LatinPages = 3, FontPages = LatinPages + 5;
struct GlyphLayout {
    unsigned width, cell_width, cell_height;
    constexpr float CellU() const { return float(cell_width) / width; }
};
constexpr GlyphLayout Latin{256,16,18}, JapaneseBody{1024,16,23}, Furigana{256,8,8};
constexpr GlyphLayout Layout(unsigned page) {
    return page < LatinPages ? Latin : page == FontPages-1 ? Furigana : JapaneseBody;
}
inline std::array<std::atomic<const void*>,FontPages> outline_sources{};
inline bool HasOutline(const void* source) {
    if (!source) return false;
    for (const auto& page : outline_sources)
        if (page.load(std::memory_order_relaxed)==source) return true;
    return false;
}
// Top-down 4x coverage. Face and outline share a single glyph cell.
constexpr int BaseStrokeRadius = 5;
void StrokeGlyph(std::span<const std::uint8_t> face, unsigned width,
                 std::span<std::uint8_t> outline, int radius = BaseStrokeRadius);
bool MakeNameOutline(unsigned page, std::span<const std::uint8_t> alpha,
                     std::span<std::uint8_t> rgba, float scale = Scale);
// Copy a full-detail intensity/alpha tile into RGBA rows at the selected resolution.
void CopyInk(std::span<const std::uint8_t> ia, unsigned width, unsigned height, float scale,
             std::uint8_t* output, std::ptrdiff_t row_stride, unsigned origin_x = 0, unsigned origin_y = 0);
constexpr unsigned Height(unsigned page) { return page == 2 ? 128 : 256; }

std::span<const std::uint8_t> RocknRollData();

// The keyboard reads the character map, advances and original alpha sheets together.
struct NativeFont {
    static constexpr unsigned Width = 256, Height = 640, CellWidth = 16, CellHeight = 18;
    struct Glyph { unsigned code, x, y, advance, left; };
    std::vector<Glyph> glyphs;
    std::array<std::uint8_t, Width * Height> alpha;
};
inline std::shared_ptr<const NativeFont> keyboard_source;
std::shared_ptr<const NativeFont> DecodeNativeFont(std::span<const std::uint8_t> file);

// Latin pages 0..2, Japanese body pages 3..6, furigana page 7.
int Identify(std::span<const std::uint8_t> tiled, unsigned width = Width);
std::vector<std::uint8_t> MakeAlpha(unsigned page, std::span<const std::uint8_t> tiled,
                                    float scale = Scale);
}
