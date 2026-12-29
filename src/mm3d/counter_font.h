// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/hd_font.h"

#include <atomic>
#include <cstdint>
#include <span>
#include <mutex>

namespace MM3D::CounterFont {

enum class Sheet {
    Numbers,
    Timestamp,
    FileDetails,
    ItemFaces,
    Pictogram,
    HudClock,
    MenuTitle,
    MenuDay,
    WorldMap,
    NoPicture,
    PressStart,
    Countdown,
    Perfect
};
constexpr int LabelLocales = 5; // English, French, Spanish, German, Italian
constexpr int FileDetailFirst = 2;
constexpr int PalFileDetailFirst = FileDetailFirst + LabelLocales;
constexpr int PictogramFirst = PalFileDetailFirst + 2; // Separate English and French file sheets.
constexpr int PictogramVariants = LabelLocales + 2; // PAL French and Spanish use distinct sheets.
constexpr int HudClockFirst = PictogramFirst + PictogramVariants;
constexpr int NativeHud = HudClockFirst + LabelLocales;
constexpr int PalHudFirst = NativeHud + 1;
constexpr int RegionalLabelLocales = LabelLocales + 2; // Includes PAL French and Spanish.
constexpr int WorldMapFirst = PalHudFirst + 2;
constexpr int NoPictureFirst = WorldMapFirst + RegionalLabelLocales;
constexpr int MenuTitleFirst = NoPictureFirst + 6;
constexpr int MenuDayFirst = MenuTitleFirst + LabelLocales;
constexpr int PalEnglishDay = MenuDayFirst + LabelLocales;
constexpr int PressStartFirst = PalEnglishDay + 1;
constexpr int PressStartVariants = 6; // The two supported Spanish releases use different wording.
constexpr int CountdownFirst = PressStartFirst + PressStartVariants;
constexpr int PerfectFirst = CountdownFirst + 6;
constexpr int Variants = PerfectFirst + 7;
inline std::atomic_bool hd_hud_clock{true};
// One step adds one texel at the 4x artwork resolution.
constexpr int MaxExtraBorder = 8;
constexpr int MaxPressGlowPercent = 250;
inline std::atomic<int> press_glow_percent{100};
constexpr int MaxStrokeRadius = HDFont::BaseStrokeRadius + MaxExtraBorder;
inline std::atomic<int> extra_border{0};
inline std::atomic<int> prompt_digit_border{HDFont::BaseStrokeRadius};

inline int BorderRadius(Sheet sheet) {
    if (sheet == Sheet::Pictogram)
        return prompt_digit_border.load(std::memory_order_relaxed);
    if (sheet == Sheet::Countdown || sheet == Sheet::Perfect)
        return 0;
    if (sheet == Sheet::PressStart || sheet == Sheet::Timestamp || sheet == Sheet::HudClock ||
        sheet == Sheet::MenuTitle || sheet == Sheet::MenuDay || sheet == Sheet::WorldMap ||
        sheet == Sheet::NoPicture)
        return 0;
    return HDFont::BaseStrokeRadius + extra_border.load(std::memory_order_relaxed);
}

struct Pose {
    float x, y, scale;
};

struct Ammo {
    bool enabled = true, fishing_pass_enabled = true;
    Pose hud{-.2f, .8f, 1.38f}, menu{4.4f, 3.8f, 1.38f};
    float spacing = -3.6f, hud_spacing = -3.6f;
};

inline Ammo ammo;
inline std::mutex ammo_mutex;
inline std::atomic_bool ammo_enabled{true}, fishing_pass_enabled{true};

inline Ammo GetAmmo() {
    std::scoped_lock lock(ammo_mutex);
    return ammo;
}

inline void Apply(const Ammo& value) {
    std::scoped_lock lock(ammo_mutex);
    ammo = value;
    ammo_enabled.store(value.enabled);
    fishing_pass_enabled.store(value.fishing_pass_enabled);
}

struct Region {
    unsigned x, y, width, height; // Native pixels from the top left.
};

constexpr Region EventPeriod{120, 0, 8, 16}, EventComma{112, 8, 8, 16};
constexpr Region ItemDigits{0, 0, 110, 12};
constexpr Region CounterDigits{0, 30, 128, 42};
constexpr Region FileMasks{432, 152, 64, 16};

constexpr Region FileDay(unsigned day) {
    return {244 + 44 * day, 184, 44, 24};
}

constexpr Region NoMapLabel{344, 192, 96, 24};

// World map labels are stored column by column. The last column excludes
// the button icons beside Zoom Out, Zoom In and Select.
struct MapColumn {
    Region first;
    unsigned rows;
};

inline constexpr std::array WorldMapColumns{
    MapColumn{{0, 0, 144, 19}, 9},   MapColumn{{144, 0, 130, 19}, 9},
    MapColumn{{274, 0, 130, 19}, 6}, MapColumn{{404, 0, 108, 21}, 4},
    MapColumn{{0, 180, 192, 19}, 4}, MapColumn{{213, 208, 111, 16}, 3}};

constexpr Region NoPictureLabel{368, 232, 144, 24};
constexpr Region EventNotesPane{0, 80, 144, 24}, EventNotesText{28, 80, 116, 24};

constexpr bool SamplesCell(Region cell, float x, float y, float w, float h) {
    const auto near = [](float a, float b) { return a > b - .02f && a < b + .02f; };
    for (const float inset : {0.f, .5f}) {
        if (near(x, cell.x + inset) && near(y, cell.y + inset) && near(w, cell.width - 2 * inset) &&
            near(h, cell.height - 2 * inset))
            return true;
    }
    return false;
}

constexpr Region MenuClockInk{0, 50, 128, 22};

constexpr bool MenuClockCell(float x, float y, float w, float h) {
    if (SamplesCell({120, 52, 8, 20}, x, y, w, h))
        return true;
    for (unsigned digit = 0; digit < 10; ++digit)
        if (SamplesCell({12 * digit, 48, 12, 24}, x, y, w, h))
            return true;
    return false;
}

constexpr Region DoubleTimeTitle{0, 32, 144, 24};

constexpr bool MenuTitleCell(float x, float y, float w, float h) {
    for (const unsigned column : {0u, 144u, 288u}) {
        for (const unsigned row : {32u, 56u, 80u, 104u}) {
            if (column == 288 && row == 32)
                continue; // Navigation symbols.
            if (SamplesCell({column, row, 144, 24}, x, y, w, h))
                return true;
        }
    }
    return false;
}

constexpr Region MaskSuffix{264, 48, 32, 16}, SlotBadges{448, 176, 60, 20};

// Pictogram.mfl's number track selects ten adjacent 16x16 cells in parts.ctxb.
constexpr Region DoubleTimeCaptions{0, 96, 192, 32};
constexpr Region PictogramDigits{96, 64, 160, 16};
// Pictogram.mfl frames 5/6 and 45/46, shared by the pause menu and dialogue.
constexpr Region ShoulderLR{176, 0, 32, 16}, ShoulderZLZR{176, 80, 32, 16};

constexpr bool PictogramDigit(float x, float y, float w, float h) {
    for (float inset : {0.f, .5f}) {
        if (y != PictogramDigits.y + inset || w != 16 - 2 * inset || h != 16 - 2 * inset)
            continue;
        for (unsigned i = 0; i < 10; ++i)
            if (x == PictogramDigits.x + 16 * i + inset)
                return true;
    }
    return false;
}

// AActionIcon and BActionIcon share the same animated 64x18 text pane.
constexpr unsigned ActionRows = 9;

constexpr unsigned ActionColumns(unsigned row) {
    return row < 2 ? 5 : 4;
}

constexpr Region ActionRegion(unsigned col, unsigned row) {
    return {64 * col, 94 + 18 * row, 64, 18};
}

constexpr bool ActionPromptCell(float x, float y, float w, float h) {
    if (!(x >= -.02f && x <= 257 && y >= 93.98f && y <= 239))
        return false;
    const auto col = static_cast<unsigned>((x + .02f) / 64);
    const auto row = static_cast<unsigned>((y - 93.98f) / 18);
    return row < ActionRows && col < ActionColumns(row) &&
           SamplesCell(ActionRegion(col, row), x, y, w, h);
}

// Both button number tracks step through 1..8 on the bottom atlas row.
constexpr unsigned ActionDigitCount = 8;

constexpr Region ActionDigitRegion(unsigned index) {
    return {384 + index * 16, 240, 16, 16};
}

constexpr bool ActionDigitCell(float x, float y, float w, float h) {
    if (!(x >= 383.98f && x < 512 && y >= 237.98f && y < 241))
        return false;
    const auto index = static_cast<unsigned>((x - 383.98f) / 16);
    if (index >= ActionDigitCount)
        return false;
    const auto cell = ActionDigitRegion(index);
    // B's pane starts two texels above the 16x16 glyph sampled by A.
    return SamplesCell(cell, x, y, w, h) || SamplesCell({cell.x, 238, 16, 18}, x, y, w, h);
}

// last_counter_g samples ten adjacent digit cells and a narrow separator.
constexpr Region FinalHoursStrip{0, 72, 84, 16};

constexpr bool FinalHoursCell(float x, float y, float w, float h) {
    if (!(y >= 71.98f && y <= 72.02f && h >= 15.98f && h <= 16.02f && x >= -.02f && x <= 80.52f))
        return false;
    const unsigned index = static_cast<unsigned>((std::max(0.f, x) + .02f) / 8);
    const float left = float(index * 8), width = index == 10 ? 4.f : 8.f;
    const auto near = [](float a, float b) { return a > b - .02f && a < b + .02f; };
    return (near(x, left) && near(w, width)) || (near(x, left + .5f) && near(w, width - 1));
}

// Only these cells contain replacement ink. The ordinary clock separator is
// baked into its colored plate, so a texture pack supplies that whole pane.
template <class F>
void ForEachHudTextRegion(int variant, unsigned types, bool clock, F copy) {
    if (variant >= PictogramFirst && variant < HudClockFirst) {
        // The alarm batches the sun or moon with the time digits.
        if (types & HDFont::PromptNumbers)
            copy(PictogramDigits);
        if (types & HDFont::MenuDays)
            copy(DoubleTimeCaptions);
        return;
    }
    if (variant >= MenuTitleFirst && variant < MenuDayFirst) {
        if (types & HDFont::MenuTitles) {
            // Merge adjacent title cells, leaving the navigation symbols and
            // the first 28 pixels of the Schedule and Event Notes rows intact.
            copy(Region{0, 32, 288, 24});
            copy(Region{EventNotesText.x, 56, 432 - EventNotesText.x, 48});
            copy(Region{0, 104, 432, 24});
        }
        return;
    }
    if (variant >= FileDetailFirst && variant < PictogramFirst) {
        // File select batches the stones and prompt frame with the slot badges.
        // Keep the pack's artwork, including any disabled text categories.
        if (types & HDFont::FileLabels) {
            copy(FileMasks);
            for (unsigned day = 0; day < 3; ++day)
                copy(FileDay(day));
        }
        if (types & HDFont::FileNumbers) {
            copy(MaskSuffix);
            copy(SlotBadges);
        }
        return;
    }
    if (variant >= WorldMapFirst && variant < NoPictureFirst) {
        // Leave the parchment and map icons in the texture pack intact.
        if (types & HDFont::WorldMap) {
            for (auto [region, rows] : WorldMapColumns) {
                region.height *= rows;
                copy(region);
            }
        }
        return;
    }
    if (clock) {
        copy(Region{88, 80, 143, 11});
        copy(FinalHoursStrip);
    }
    if (variant != NativeHud) {
        if (types & HDFont::ActionLabels) {
            for (unsigned row = 0; row < ActionRows; ++row) {
                auto region = ActionRegion(0, row);
                region.width *= ActionColumns(row);
                copy(region);
            }
        }
        if (types & HDFont::WorldMap)
            copy(NoMapLabel);
    }
    if (types & HDFont::ActionNumbers) {
        auto region = ActionDigitRegion(0);
        region.width *= ActionDigitCount;
        copy(region);
    }
}

// Hud.mfl uses one cell per hour, including paired digits for 10 through 12.
// The minute panes sample the last eight texels of a single-digit hour cell.
constexpr bool HudClockCell(float x, float y, float w, float h) {
    // PICA's float24 uniforms can land just off integer texel boundaries.
    const auto near = [](float a, float b) { return a > b - .02f && a < b + .02f; };
    if (FinalHoursCell(x, y, w, h))
        return true;
    if (near(x, 200) && near(y, 56) && near(w, 49) && near(h, 16))
        return true;
    if (!near(y, 80) || !near(h, 11))
        return false;
    for (unsigned i = 0; i < 13; ++i) {
        if (near(w, 11) && near(x, 88 + 11 * i))
            return true;
        if (i < 10 && near(w, 8) && near(x, 91 + 11 * i))
            return true;
    }
    return false;
}

// The file-select linear filter moves both UV endpoints to texel centers.
constexpr bool FileDetailLabel(float x, float y, float w, float h) {
    if (SamplesCell(FileMasks, x, y, w, h))
        return true;
    for (unsigned day = 0; day < 3; ++day)
        if (SamplesCell(FileDay(day), x, y, w, h))
            return true;
    return false;
}

constexpr bool FileDetailCounter(float x, float y, float w, float h) {
    if (FileDetailLabel(x, y, w, h))
        return true;
    for (float inset : {0.f, .5f}) {
        const float left = x - inset, top = y - inset, width = w + 2 * inset,
                    height = h + 2 * inset;
        if (left == MaskSuffix.x && top == MaskSuffix.y && width == MaskSuffix.width &&
            height == MaskSuffix.height)
            return true;
        if (top == SlotBadges.y && width == 20 && height == SlotBadges.height &&
            (left == SlotBadges.x || left == SlotBadges.x + 20 || left == SlotBadges.x + 40))
            return true;
    }
    return false;
}

bool PaintArtwork(Sheet sheet, Region region, int border, std::span<std::uint8_t> bottom_up_rgba,
                  bool items_enabled = true, bool menu_clock = false, float scale = HDFont::Scale,
                  unsigned types = HDFont::AllTypes);
int IdentifyHudMapOrPhoto(std::span<const std::uint8_t> tiled);
int Identify(Sheet sheet, std::span<const std::uint8_t> tiled);
bool MakeImage(Sheet sheet, std::span<const std::uint8_t> tiled, bool linear,
               std::span<std::uint8_t> bottom_up_rgba, int border = HDFont::BaseStrokeRadius,
               bool items_enabled = true, bool menu_clock = false, bool hud_clock = true,
               float scale = HDFont::Scale, bool swap_shoulders = false, bool native_only = false,
               unsigned types = HDFont::AllTypes, int glow_percent = 100);
}
