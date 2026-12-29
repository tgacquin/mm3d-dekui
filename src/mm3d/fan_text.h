// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>
#include "mm3d/player_settings.h"
#include "mm3d/region.h"

namespace MM3D::FanText {

enum Language : unsigned { Off, Portuguese, Russian, Polish, Arabic, Chinese, Count };

inline constexpr std::array<const char*, Count> Codes{"", "pt-BR", "ru", "pl", "ar", "zh-Hans"};
inline constexpr std::array<const char*, Count> Names{
    "English fallback", "Portuguese (Brazil)",
    "Russian",          "Polish",
    "Arabic",           "Simplified Chinese (experimental)"};
// Only mount-time code publishes a language. Do not follow pending Settings changes.
inline std::atomic<Language> mounted{Off};
inline std::atomic<unsigned> slots_mask{0};

inline Language ForSlot(unsigned slot) {
    return (slots_mask.load(std::memory_order_relaxed) & slot) ? mounted.load() : Off;
}

inline Language Current() {
    return ForSlot(PlayerSettings::boot_text_language.load());
}

inline float Scale(bool enabled, float saved) {
    return enabled ? saved : 1.f;
}

// Zero uses the cartridge texture. Imported names still need a translated card at 1×.
inline float BossScale(bool enabled, bool selected, float saved) {
    if (enabled && selected)
        return saved;
    return Current() ? 1.f : 0.f;
}

// The stock Japanese game never mounts a fan translation.
inline bool Japanese() {
#ifdef ANDROID
    return false;
#else
    return Region::active_title.load(std::memory_order_relaxed) == Region::Japan;
#endif
}

inline bool HasArtwork() {
    return Japanese() || Current();
}

using Pixels = std::span<std::uint8_t>;
#ifdef ANDROID
inline int JapaneseDawn(std::uint64_t, unsigned) {
    return -1;
}

inline int Boss(std::uint64_t) {
    return -1;
}

inline bool PaintBoss(int, Pixels, float) {
    return false;
}

inline bool PaintDawn(int, Pixels, float) {
    return false;
}
#else
bool Paint(const char* sheet, Pixels rgba, float scale, unsigned types = ~0u, int glow = 100);
bool Glyphs(unsigned page, unsigned height, Pixels alpha, float scale);
int JapaneseDawn(std::uint64_t hash, unsigned height);
int Boss(std::uint64_t hash);
bool PaintBoss(int index, Pixels rgba, float scale);
bool PaintDawn(int index, Pixels rgba, float scale);
#endif
} // namespace MM3D::FanText
