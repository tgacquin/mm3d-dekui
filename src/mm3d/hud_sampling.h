// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>

namespace MM3D::HudSampling {

enum class Mode { GameDefault, Linear, Nearest };
inline constexpr Mode DefaultMode = Mode::Linear;
inline std::atomic<Mode> active{DefaultMode};
// UpPlateDetail shares the file stone texture already drawn by the slot list.
inline std::atomic<unsigned> file_art_height{256};

constexpr Mode FromSetting(int value) {
    switch (value) {
    case int(Mode::Linear):
        return Mode::Linear;
    case int(Mode::Nearest):
        return Mode::Nearest;
    case int(Mode::GameDefault):
        return Mode::GameDefault;
    default:
        return DefaultMode;
    }
}

// XXH3 of each native atlas's tiled base level. Guest addresses change between scenes.
struct Atlas {
    unsigned width, height, format;
    std::uint64_t hash;
};

inline constexpr unsigned RGBA4 = 4, IA4 = 9, I4 = 10, A4 = 11, ETC1 = 12, ETC1A4 = 13;
inline constexpr std::array CountdownAtlases{
    // Minigame countdown numerals and Go! lettering.
    Atlas{128, 128, ETC1A4, 0x260063eb411c7535ULL}, // US English, EU English, Japanese
    Atlas{128, 128, ETC1A4, 0x9ca1cd9f6cb71d8cULL}, // US French
    Atlas{128, 128, ETC1A4, 0x15ce33172da35d47ULL}, // US Spanish, EU Spanish
    Atlas{128, 128, ETC1A4, 0x5bbbf56cbf580fe8ULL}, // EU Dutch
    Atlas{128, 128, ETC1A4, 0xf3951f849cdad4a9ULL}, // EU French
    Atlas{128, 128, ETC1A4, 0x6fe6602f4616a55bULL}, // EU German
    Atlas{128, 128, ETC1A4, 0xd193fbc65ea5171aULL}, // EU Italian
};

constexpr bool CountdownAtlas(unsigned w, unsigned h, unsigned format,
                              std::optional<std::uint64_t> hash = {}) {
    return w == 128 && h == 128 && format == ETC1A4 &&
           (!hash || std::ranges::any_of(CountdownAtlases,
                                         [&](const Atlas& atlas) { return atlas.hash == *hash; }));
}

inline constexpr std::array PerfectAtlases{
    // Minigame Perfect! lettering and highlights.
    Atlas{256, 64, ETC1A4, 0x7b034f013f4a589aULL}, // Japanese
    Atlas{256, 64, ETC1A4, 0xfd22c9a358343696ULL}, // US English, EU English
    Atlas{256, 64, ETC1A4, 0x6782c6edd45b436fULL}, // US French
    Atlas{256, 64, ETC1A4, 0xeb21f3da96182ae9ULL}, // US Spanish
    Atlas{256, 64, ETC1A4, 0xd6c4d7446a37fb29ULL}, // EU Dutch
    Atlas{256, 64, ETC1A4, 0x178820b96d3da32dULL}, // EU French
    Atlas{256, 64, ETC1A4, 0xffcc887702a7825cULL}, // EU German
    Atlas{256, 64, ETC1A4, 0x38f3f5766e3c0519ULL}, // EU Italian
    Atlas{256, 64, ETC1A4, 0xd53ccdbecc137c19ULL}, // EU Spanish
};

constexpr bool MinigameLettering(unsigned w, unsigned h, unsigned format,
                                 std::optional<std::uint64_t> hash = {}) {
    if (CountdownAtlas(w, h, format, hash))
        return true;
    return w == 256 && h == 64 && format == ETC1A4 &&
           (!hash || std::ranges::any_of(PerfectAtlases,
                                         [&](const Atlas& atlas) { return atlas.hash == *hash; }));
}

inline constexpr std::uint64_t RestorationHudHash = 0x6f6ee31171490e15ULL;

// The four score icons in Hud.mfl have dark outlines. Their ETC1A4 cells
// contain white RGB under zero alpha, which leaks into the outline with linear filtering.
template <class PixelAt>
void CleanMinigameIconEdges(unsigned left, unsigned top, unsigned width, unsigned height,
                            PixelAt pixel_at) {
    struct Cell {
        unsigned x, y, w, h;
    };

    constexpr std::array cells{Cell{136, 32, 24, 16}, Cell{168, 40, 24, 16}, // ring and log
                               Cell{168, 0, 24, 16}, Cell{176, 56, 16, 24}}; // target and torch
    for (const auto& cell : cells) {
        for (unsigned y = std::max(cell.y, top); y < std::min(cell.y + cell.h, top + height); ++y) {
            for (unsigned x = std::max(cell.x, left); x < std::min(cell.x + cell.w, left + width);
                 ++x) {
                auto* pixel = pixel_at(x - left, y - top);
                if (pixel[3] == 0)
                    pixel[0] = pixel[1] = pixel[2] = 0;
            }
        }
    }
}

inline constexpr std::array Atlases{
    Atlas{128, 64, ETC1A4, 0xf50f14fbd048f19dULL},  // Loading icon (act_indicator), USA and PAL
    Atlas{512, 512, ETC1A4, 0xae56b0c5732656cdULL}, // Equipped items and D-pad
    Atlas{128, 128, IA4, 0x49b32dbd747bc90fULL},    // Counter digits
    Atlas{256, 128, ETC1A4, 0xb9cc0a87ff840bd2ULL}, // Top-screen HUD parts
    // MenuStartup draws the title's Press Start prompt from menu_startup_parts00.
    Atlas{256, 128, ETC1A4, 0xd315d7baaa68afbcULL}, // English
    Atlas{256, 128, ETC1A4, 0x10de495e31d289f6ULL}, // French
    Atlas{256, 128, ETC1A4, 0xb61360959d0c8a2bULL}, // Spanish
    Atlas{256, 128, ETC1A4, 0xce82a06789b16a4bULL}, // EU Spanish
    Atlas{256, 128, ETC1A4, 0x7ebbc6c7ef163eadULL}, // EU German
    Atlas{256, 128, ETC1A4, 0x7a661efdda99eaabULL}, // EU Italian
    // SubMenuTitle also draws outside pause, including the Double Time title and sun/moon.
    Atlas{512, 128, ETC1A4, 0xc2808e0b81c12cbfULL}, // English menu_common_parts00
    Atlas{512, 128, ETC1A4, 0x1a5a1d31751df8f7ULL}, // French
    Atlas{512, 128, ETC1A4, 0x0df2cc5d0e3ee30bULL}, // Spanish
    Atlas{512, 128, ETC1A4, 0x4f3cfc42b9b13768ULL}, // EU French
    Atlas{512, 128, ETC1A4, 0x824dd41750895fa0ULL}, // EU German
    Atlas{512, 128, ETC1A4, 0x9ffc93c0e8b58630ULL}, // EU Italian
    // Song of Double Time uses menu_schedule_parts00 outside the pause layout.
    Atlas{512, 256, ETC1A4, 0x693cb80a533ec1dbULL}, // US English
    Atlas{512, 256, ETC1A4, 0xcfdf3139147097f8ULL}, // US French
    Atlas{512, 256, ETC1A4, 0x4b00753c930cecc8ULL}, // US Spanish
    Atlas{512, 256, ETC1A4, 0x0b700845bc41e94bULL}, // EU English
    Atlas{512, 256, ETC1A4, 0x26961428c1ce7eb8ULL}, // EU French
    Atlas{512, 256, ETC1A4, 0xd5ef21132e21e927ULL}, // EU German
    Atlas{512, 256, ETC1A4, 0x1cd7a33c38d76bc9ULL}, // EU Italian
    // Song of Double Time uses menu_popup_parts00 outside the pause layout.
    Atlas{256, 256, ETC1A4, 0x7e0dee71fadece1aULL}, // US English
    Atlas{256, 256, ETC1A4, 0x5d902b69cc23cf8bULL}, // US French
    Atlas{256, 256, ETC1A4, 0x40124bd6f3bb0a62ULL}, // US Spanish
    Atlas{256, 256, ETC1A4, 0xf7ad2d0c28ec8eb5ULL}, // EU French
    Atlas{256, 256, ETC1A4, 0x58e611250d39205cULL}, // EU Spanish
    Atlas{256, 256, ETC1A4, 0x27f81cd58c420ff2ULL}, // EU German
    Atlas{256, 256, ETC1A4, 0xa8ec9f369cb7c79eULL}, // EU Italian
    // Show Pictograph's "No Picture" label uses the localized menu_collect_parts00 sheet.
    Atlas{512, 256, ETC1A4, 0x9d2435d18300f1feULL}, // English
    Atlas{512, 256, ETC1A4, 0x93f92a31a8ee2ab4ULL}, // French
    Atlas{512, 256, ETC1A4, 0x0748114a3a0ccefeULL}, // Spanish
    Atlas{512, 256, ETC1A4, 0x7334a2ad3f7ba024ULL}, // EU French
    Atlas{512, 256, ETC1A4, 0xe1346f10ac6693b2ULL}, // EU German
    Atlas{512, 256, ETC1A4, 0x40b7d34ec56f6c96ULL}, // EU Italian
    Atlas{256, 256, ETC1A4,
          0x4aa3ee2ea44cfa67ULL}, // Ocarina song stones and staff box (menu_ocarina_parts00)
    Atlas{512, 256, ETC1A4, 0x14616c462fe7678aULL}, // Action prompts, English
    Atlas{512, 256, ETC1A4, 0xe086ff5bee3f6b2bULL}, // French
    Atlas{512, 256, ETC1A4, 0x2045cf0f5a4b6b39ULL}, // Spanish
    Atlas{512, 256, ETC1A4, 0x5ac9a8fa95092f61ULL}, // EU French
    Atlas{512, 256, ETC1A4, 0x9bb64335850b1f68ULL}, // EU Spanish
    Atlas{512, 256, ETC1A4, 0xdf798be0b9090aabULL}, // EU German
    Atlas{512, 256, ETC1A4, 0x8280cb165ad12d41ULL}, // EU Italian
    Atlas{512, 256, ETC1A4, RestorationHudHash},    // Restoration HUD
    Atlas{256, 256, ETC1A4, 0x516b392227c78bf7ULL}, // Common message plate
    Atlas{256, 256, ETC1A4,
          0x1ac7ba0e6ca03f98ULL}, // Shared English, French and Spanish message plate
    Atlas{256, 128, RGBA4,
          0x42092c380c6e1423ULL}, // Message pictograms, choice and wait cursors, English
    Atlas{256, 128, RGBA4, 0x2088fd70f434c1e5ULL}, // Japanese pictograms, including ocarina notes
    Atlas{256, 128, RGBA4, 0x774a9cf9eb023a2bULL}, // French
    Atlas{256, 128, RGBA4, 0x18e599335a28312dULL}, // Spanish
    Atlas{256, 128, RGBA4, 0x3f77d7eff24e29f8ULL}, // EU French
    Atlas{256, 128, RGBA4, 0xb6a473c07093c73bULL}, // EU Spanish
    Atlas{256, 128, RGBA4, 0x7edb701fa757277fULL}, // EU German
    Atlas{256, 128, RGBA4, 0x1564ac7b6c910ed3ULL}, // EU Italian
    // The three ltn16 font sheets can be bound as intensity or alpha.
    Atlas{256, 256, I4, 0x549aad8ec096d666ULL},
    Atlas{256, 256, A4, 0x549aad8ec096d666ULL},
    Atlas{256, 256, I4, 0x0bb42305d834f899ULL},
    Atlas{256, 256, A4, 0x0bb42305d834f899ULL},
    Atlas{256, 128, I4, 0xffe213ba2023b1ddULL},
    Atlas{256, 128, A4, 0xffe213ba2023b1ddULL},
};

// Room and overview meshes share each scene's scenes/*_info.ctxb sheet.
// These sorted XXH3 hashes identify the native tiled pixels before HD replacement.
inline constexpr std::array MinimapSheets{
    0x0053c8e2e892ac00ULL, 0x06db8ae1007421bcULL, 0x072f0b97264f8bc7ULL, 0x091653c6c2533730ULL,
    0x098b4dea79e179a3ULL, 0x0ba6d83f8fb03135ULL, 0x1045b1077d35dac4ULL, 0x104e816cd5b6c95eULL,
    0x1428ea37f0371ce8ULL, 0x158524c662ac99bbULL, 0x164a6b020ca085c1ULL, 0x166d1d5f0fda525fULL,
    0x1a9bf683297b912aULL, 0x1c26eb69a5a6c32dULL, 0x213ff8c99d7aa933ULL, 0x220832804bfb6c22ULL,
    0x274e95cb73f6fb1aULL, 0x29164a61ce2fe0b0ULL, 0x2aaa78c313ab7a6fULL, 0x2b0f8012ea138ce9ULL,
    0x2d08192e6cc47b88ULL, 0x2f4fa53a65658c1bULL, 0x3254e4019e58c402ULL, 0x378ecca17ce07c7dULL,
    0x38f2a807ba71c51fULL, 0x3b205e1382501419ULL, 0x3f38e1fa97167d5aULL, 0x3f8b74cf1358c141ULL,
    0x4159ca0d49d55ddaULL, 0x486f5a362649bcccULL, 0x487b8306f01098ddULL, 0x4a3014e93c619f0cULL,
    0x52e626065178fd07ULL, 0x565983a9ac46144fULL, 0x56dd1a253b9800cbULL, 0x572ab23421c6d624ULL,
    0x62d3e00555662295ULL, 0x672bcb14097bb97fULL, 0x6d398fb7c1783d68ULL, 0x6fd28db7e2bce1b7ULL,
    0x6ff2f6fe8438630dULL, 0x76c56951896db4caULL, 0x77430292d30fce56ULL, 0x7a30592aa53358f9ULL,
    0x7a99d4b44fe23085ULL, 0x824f7cc5abda4591ULL, 0x836d9dbac282d360ULL, 0x842bd4c51540c552ULL,
    0x86531ce159178c67ULL, 0x875956884430fcbcULL, 0x8bdfa39ccfb830bfULL, 0x8cc09221f13bc1b5ULL,
    0x8cd3d489ac4a062eULL, 0x8e4c744841fb064fULL, 0x8ec93ee9f0bba68aULL, 0x959c0ce39cded441ULL,
    0x9b55d2dbac6754fdULL, 0x9c0f1b86eca31f26ULL, 0x9d4966344513a8a0ULL, 0x9da584d331707da0ULL,
    0xa3deb47d040f7cd9ULL, 0xa629dfa8824caa78ULL, 0xa6b8f4a28fe32c4fULL, 0xa6cc7fe1d657a877ULL,
    0xa93c1c8d48528fefULL, 0xb0586b47e21a5c5dULL, 0xb17c0296f00058abULL, 0xba142223582e9b11ULL,
    0xbab27bdd8bdfc49cULL, 0xbcf7685f8450b5f0ULL, 0xc1043edea14eecbbULL, 0xc2c2cb871d1ad0b7ULL,
    0xc6bde41135bb9699ULL, 0xcbc2501d690f7f4aULL, 0xcefccd5692c95584ULL, 0xd16398f7efdd3ac1ULL,
    0xd348dfe24d0ae6eaULL, 0xd600518ba20cb7e2ULL, 0xdbed20ae2ab5e123ULL, 0xdd9e415fcc85bff3ULL,
    0xe05504ddce6443f7ULL, 0xe1b8cb10865bd2a2ULL, 0xe1dc8311b05586c0ULL, 0xe593e9a64dc7b6cbULL,
    0xe6cb9b378c9c8764ULL, 0xe6dca29da5aa734dULL, 0xe9edcad820c14aa9ULL, 0xeb600766e854e4b9ULL,
    0xef470f09f9f5bb3cULL, 0xf2b7329782cdf302ULL, 0xfbbe3d68007b3f35ULL, 0xfc8cf37497c6ccb7ULL,
};

constexpr bool MatchesMinimap(unsigned w, unsigned h, unsigned fmt,
                              std::optional<std::uint64_t> hash = {}) {
    if (w == 128 && h == 64 && fmt == RGBA4)
        return !hash || *hash == 0x2f88399d79abd32aULL; // menu/map/radar_icon.ctxb
    if (!((w == 512 && (h == 128 || h == 256 || h == 512 || h == 1024) && fmt == ETC1A4) ||
          (w == 256 && h == 256 && fmt == ETC1)))
        return false;
    return !hash || std::ranges::binary_search(MinimapSheets, *hash);
}

constexpr bool DialogueShape(unsigned w, unsigned h, unsigned fmt) {
    return w == 256 && ((h == 128 && fmt == RGBA4) || (h == 256 && fmt == ETC1A4) ||
                        ((h == 128 || h == 256) && (fmt == I4 || fmt == A4)));
}

constexpr bool DayCardShape(unsigned w, unsigned h, unsigned fmt) {
    return w == 256 && (h == 32 || h == 64) && fmt == ETC1;
}

// Localized day headings and hours-remaining lines in menu/daytelop.
inline constexpr std::array HoursRemaining{
    0x176a6d147680ec3aULL, 0xe2856bf990fc91c9ULL, 0x651e60816c98aee1ULL, // eu-de
    0xdc57c92774872bc4ULL, 0x8068d6c9d43ff694ULL, 0x1de631f60134d25dULL, // us-en
    0x4accfeee22445ab2ULL, 0x50078204eb62b1a9ULL, 0x03604210fa1a6d0cULL, // us-es
    0x518bd169af07851dULL, 0x092d7aeb810657f4ULL, 0x964bd817243fff0fULL, // us-fr
    0x62ce605e51785d0dULL, 0x69ec11e1dc3a1343ULL, 0x4d1bade4e6a7549aULL, // eu-it
    0x8ca94b1c3c017403ULL, 0xaca8f2231f5e5997ULL, 0x85a2712a2bddb0d5ULL, // jp-ja
};

inline constexpr std::array DayHeadings{
    0x10bfd5e9b59c83fdULL, 0x78028247acfa161fULL,
    0xb98f3acfc217b067ULL, 0x1d934a7c517d0132ULL, // eu-de
    0xd244cd7e123b1f69ULL, 0x460981645acc1da3ULL,
    0x5f167c4888fd7826ULL, 0x681402f9de8e03a0ULL, // us-en
    0x6d3968f4e1814af7ULL, 0x3192b61e5764b5aeULL,
    0xa398551d5bef4c34ULL, 0x09d47a06dfe5e3e0ULL, // us-es
    0x983696d5c4279facULL, 0x4e4e11c013298b88ULL,
    0x64394fcbc0968fd3ULL, 0x88e9c0c7bce22dd8ULL, // us-fr
    0x1b2ce797eee76ff9ULL, 0xee94d58832698cf8ULL,
    0xae41ed8700757eb8ULL, 0xc9111dcb0876ba2cULL, // eu-it
    0x84f17da773478f8cULL, 0x8bd7ac29514fe1b6ULL,
    0x7b883dbaaec08ef2ULL, 0xbd8f344f7022b632ULL, // jp-ja
};

constexpr bool MatchesAtlas(unsigned width, unsigned height, unsigned format,
                            std::optional<std::uint64_t> hash = {}) {
    if (DayCardShape(width, height, format)) {
        if (!hash)
            return true;
        if (height == 32)
            return std::ranges::find(HoursRemaining, *hash) != HoursRemaining.end();
        return std::ranges::find(DayHeadings, *hash) != DayHeadings.end();
    }
    if (MinigameLettering(width, height, format, hash))
        return true;
    for (const auto& atlas : Atlases) {
        if (width == atlas.width && height == atlas.height && format == atlas.format &&
            (!hash || *hash == atlas.hash))
            return true;
    }
    return false;
}

} // namespace MM3D::HudSampling
