// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/project_restoration.h"
#include "mm3d/region.h"
#include "mm3d/resource_bytes.h"

namespace MM3D::ProjectRestoration {
using ResourceBytes::Bytes;
using ResourceBytes::U32;
inline constexpr U32 Base = 0x100000;

// The bundled BPS normalizes all three revisions to the Japanese layout.
// Save the overwritten words from the player's own executable before BPS.
// Some western BL displacements and one function pointer need relocation.
static_assert(FixedControls < 32);

struct Range {
    Feature feature;
    U32 address;
    U32 western_address;
    unsigned words;
    U32 western_first_word_delta = 0;
};
inline constexpr Range Ranges[] = {
    // Validate the transformation input mask but always retain the bundled
    // A/B/X/Y + D-pad mapping, including when every option is disabled.
    {VerifyOnly, 0x1eb660, 0x1eb450, 1},
    {Goron, 0x1f7a38, 0x1f7828, 2},
    {Goron, 0x1f7dcc, 0x1f7bbc, 2},
    {Zora, 0x220f60, 0x220d50, 1},
    {Zora, 0x2210dc, 0x220ecc, 1},
    {Zora, 0x1ffdbc, 0x1ffbac, 1},
    {Zora, 0x220efc, 0x220cec, 2},
    {Zora, 0x220f2c, 0x220d1c, 2},
    {Zora, 0x1ffd74, 0x1ffb64, 4},
    {Zora, 0x1ffa84, 0x1ff874, 4},
    {Zora, 0x1f0c78, 0x1f0a68, 1},
    {Ice, 0x31874c, 0x318698, 1},
    {Notebook, 0x5b1758, 0x5b18c8, 1},
    {Notebook, 0x5b1780, 0x5b18f0, 1},
    {Notebook, 0x5b1a7c, 0x5b1bec, 2},
    {Notebook, 0x5b1a8c, 0x5b1bfc, 2},
    {Notebook, 0x5b183c, 0x5b19ac, 1},
    // Use the native equipped arrow even when a trigger is held.
    {FixedControls, 0x22f7b0, 0x22f5bc, 1},
    {Elegy, 0x1e9fb8, 0x1e9da8, 1},
    {Elegy, 0x5187a4, 0x518914, 1, 0x6},
    {Elegy, 0x5187d0, 0x518940, 1},
    // Stone Tower block movement and delay accompany the faster Elegy.
    {Elegy, 0x2ac634, 0x2ac4e8, 1},
    {Elegy, 0x2d0c0c, 0x2d0b54, 1},
    {Elegy, 0x416ddc, 0x416f34, 1, 0x14c},
    {Twinmold, 0x28e540, 0x28e3dc, 1},
    {Gyorg, 0x2a06c8, 0x2a057c, 1},
    {Gyorg, 0x2a06d0, 0x2a0584, 1},
    {Gyorg, 0x2803fc, 0x280298, 3, 0x24},
    {Goht, 0x4c17f4, 0x4c193c, 3},
    {Goht, 0x469d60, 0x469eb8, 1},
    {Goht, 0x469f24, 0x46a07c, 1},
    {Odolwa, 0x29e5e0, 0x29e494, 3},
    {Odolwa, 0x65e52c, 0x65e52c, 1},
    {Odolwa, 0x349368, 0x349330, 1},
    {Odolwa, 0x572a60, 0x572bd0, 3},
    {Odolwa, 0x572c08, 0x572d78, 5},
    {Odolwa, 0x30c5cc, 0x30c518, 3},
    {Odolwa, 0x572d74, 0x572ee4, 1},
    {Odolwa, 0x572a90, 0x572c00, 1},
    {Odolwa, 0x572a54, 0x572bc4, 1},
    {Odolwa, 0x30c654, 0x30c5a0, 2},
    {Odolwa, 0x335c70, 0x335c38, 5},
    {Odolwa, 0x572bd4, 0x572d44, 1}, // Spin eligibility below 8 HP (5 in MM3D).
    {Odolwa, 0x29e028, 0x29dedc, 1},
    {Odolwa, 0x30890c, 0x308858, 1, 0x25},
    {Odolwa, 0x3087ec, 0x308738, 1, 0x57},
    {Inverted, 0x3168fc, 0x316848, 1},
    {Keeta, 0x3052c4, 0x305210, 1},
    {Glitches, 0x1d32e0, 0x1d30b0, 1},
    {Glitches, 0x1dbea4, 0x1dbc94, 1},
    {Glitches, 0x1e1f0c, 0x1e1cfc, 1},
    {HeartSound, 0x231184, 0x230f90, 1},
    // Keep the training door unlocked in every preset. The expert timer is separate.
    {VerifyOnly, 0x589c4c, 0x589dbc, 1},
    // Always follow the emulated 3DS sound setting.
    {VerifyOnly, 0x1404e8, 0x1404c0, 1},
};

// Other changes run in shared Project Restoration callbacks. Bypass just
// the feature-specific instructions, leaving the HUD, camera and single-screen input intact.
struct Edit {
    Feature feature;
    U32 address;
    U32 expected;
    U32 replacement;
    bool when_enabled = false;

    constexpr bool Applies(U32 disabled) const {
        const bool enabled = (disabled & (1u << feature)) == 0;
        return enabled == when_enabled;
    }
};
inline constexpr U32 Nop = 0xe320f000;
inline constexpr U32 ReturnFalse = 0xe3a00000; // mov r0, #0
inline constexpr U32 Return = 0xe12fff1e;      // bx lr
inline constexpr Edit Edits[] = {
    {Deku, 0x7d4afc, 0xe1c320b0, Nop},       // Leave the game's hop acceleration alone.
    {Ice, 0x7d0440, 0xeb000d24, Nop},        // Keep ice target sparkles.
    {Platforms, 0x7d0444, 0xeb000d33, Nop},  // Skip FixDekuMovingPlatforms.
    // Return false from ShouldSlowTime for both clock copies and NPC schedules.
    {Inverted, 0x7d321c, 0xe92d4070, ReturnFalse},
    {Inverted, 0x7d3220, 0xebfff6ac, Return},
    // The ZR branch in HandleFastTransform is solely for Fierce Deity.
    // Return with the same register set as the routine's other early exits.
    {FixedControls, 0x7d4b5c, 0xe1a03323, 0xe8bd8070},
    // ShouldUseZoraFastSwim reads held buttons into r3. Return the A bit
    // directly, before the speed toggle and shoulder overrides. With Zora
    // disabled the native swim checks replace all calls to this helper.
    {FixedControls, 0x7d4cb4, 0xe3130001, 0xe2030001}, // and r0, r3, #1
    {FixedControls, 0x7d4cb8, 0x0a00000f, 0xe8bd8010}, // pop {r4, pc}
    {FixedControls, 0x7d5104, 0xebffff01, Nop},     // Leave the following ocarina call in place.
    {Elegy, 0x7d30d4, 0x0affffd3, 0xeaffffd3}, // Take the normal song path at 0x7d3028.
    // Deku Nut stun lasts 40 ticks at 20 Hz on N64. Keep MOVNE so a second
    // nut cannot restart the timer while Odolwa is already weakened.
    {Odolwa, 0x7cf5a4, 0x13a00069, 0x13a0003c, true}, // 105 -> 60 ticks at 30 Hz
    // Once below 8 HP, compare the nonnegative random float's bits with
    // 0.75f instead of 0.5f. The earlier attack selection uses a separate roll.
    {Odolwa, 0x572be4, 0xe350043f, 0xe35005fd, true}, // cmp r0, #0x3f400000
    {Odolwa, 0x7d2f74, 0xebfffec9, Nop},
    {Odolwa, 0x7d07a0, 0x0a000000, Nop},     // Use the game's Tatl message.
    {Goht, 0x7d2f78, 0xebffff20, Nop},
    {Gyorg, 0x7d2f7c, 0xebffff33, Nop},      // Entire fight including recovery fixes.
    {Twinmold, 0x7d2f84, 0xeaffff93, Return}, // Tail call after the register restore.
    {Twinmold, 0x7d4b0c, 0xe1c020b0, Nop},
    {Twinmold, 0x7d4b10, 0xe1c031b6, Nop},
    {Soaring, 0x7d3064, 0x0affffef, 0xeaffffef}, // Same normal song path as Elegy.
    {Hints, 0x7d0448, 0xeb000d47, Nop},       // Bomber cutscene suppression.
    {Hints, 0x7d044c, 0xeb000db0, Nop},       // Hint Stone glow suppression.
};

// FNV over little-endian words in Ranges order, after relocation. Check
// both layouts and every shared callback before changing a single word.
inline constexpr auto SourceSignature = 0x2d63d0e15e7626a4ULL;
inline constexpr auto PatchedSignature = 0xc0676f804fb4cd24ULL;
inline constexpr std::size_t WordCount = [] {
    std::size_t count = 0;
    for (const auto& range : Ranges)
        count += range.words;
    return count;
}();

class Snapshot {
public:
    Snapshot(std::uint64_t title, const Bytes& source, U32 mask)
        : disabled(Region::Supported(title) ? (mask | (1u << FixedControls)) : 0) {
        if (!disabled)
            return;
        valid = Signature(source, title != Region::Japan, &original) == SourceSignature;
    }

    bool Apply(Bytes& code) const {
        if (!disabled)
            return true;
        if (!valid || Signature(code, false, nullptr) != PatchedSignature)
            return false;
        // Verify the stack frame and ZR branch before installing the early return.
        if (code.size() < 0x7d4b5c - Base ||
            ResourceBytes::Read(code, 0x7d4b1c - Base) != 0xe92d4070 ||
            ResourceBytes::Read(code, 0x7d4b4c - Base) != 0xe3100902 ||
            ResourceBytes::Read(code, 0x7d4b58 - Base) != 0x0a000021)
            return false;
        // The swim return must match the saved registers and held-button load.
        if (code.size() < 0x7d4cb4 - Base ||
            ResourceBytes::Read(code, 0x7d4ca4 - Base) != 0xe92d4010 ||
            ResourceBytes::Read(code, 0x7d4cb0 - Base) != 0xe5943030)
            return false;
        for (const auto& edit : Edits) {
            const auto offset = edit.address - Base;
            if (offset + 4 > code.size() || ResourceBytes::Read(code, offset) != edit.expected)
                return false;
        }
        std::size_t index = 0;
        for (const auto& range : Ranges) {
            if (range.feature != VerifyOnly && (disabled & (1u << range.feature))) {
                for (unsigned i = 0; i < range.words; ++i)
                    ResourceBytes::Put(code, range.address - Base + 4 * i, original[index + i]);
            }
            index += range.words;
        }
        for (const auto& edit : Edits)
            if (edit.Applies(disabled))
                ResourceBytes::Put(code, edit.address - Base, edit.replacement);
        return true;
    }

private:
    using Words = std::array<U32, WordCount>;
    static std::uint64_t Signature(const Bytes& code, bool western, Words* capture) {
        std::uint64_t hash = 14695981039346656037ULL;
        std::size_t index = 0;
        for (const auto& range : Ranges) {
            const auto offset = (western ? range.western_address : range.address) - Base;
            if (offset + 4 * range.words > code.size())
                return 0;
            for (unsigned i = 0; i < range.words; ++i) {
                auto word = ResourceBytes::Read(code, offset + 4 * i);
                if (western && i == 0)
                    word += range.western_first_word_delta;
                if (capture)
                    (*capture)[index++] = word;
                hash = (hash ^ word) * 1099511628211ULL;
            }
        }
        return hash;
    }

    U32 disabled;
    bool valid = false;
    Words original{};
};
} // namespace MM3D::ProjectRestoration
