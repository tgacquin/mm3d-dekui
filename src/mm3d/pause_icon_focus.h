// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/native_inventory.h"
#include "mm3d/ui_layout.h"

namespace MM3D::PauseIconFocus {

using namespace NativeInventory;
constexpr float DefaultSeconds = .045f; // SariaUI's shipped pause selection duration.
inline std::atomic<float> seconds{DefaultSeconds};

struct Transition {
    float from = 0;
    bool focused = false;
    std::int64_t start = 0;

    float Amount(std::int64_t now, float duration) const {
        if (duration <= 0)
            return float(focused);
        const float t = std::clamp(float(now - start) / (duration * 1e6f), 0.f, 1.f);
        return std::lerp(from, float(focused), t * t * (3 - 2 * t));
    }
};

struct Hook {
    static constexpr unsigned Slots = 28, None = Slots;
    std::array<Transition, Slots> transitions{};
    U32 owner = 0;
    std::int64_t last = 0;
    unsigned selected = None;

    void Track(U32 page, unsigned slot, std::int64_t now, float duration, bool opening) {
        if (opening || page != owner || now < last) {
            transitions = {};
            selected = slot;
            owner = page;
            last = now;
            if (slot < Slots)
                transitions[slot] = {1, true, now};
            return;
        }
        last = now;
        if (selected == slot)
            return;
        for (unsigned i : {selected, slot}) {
            if (i >= Slots)
                continue;
            auto& t = transitions[i];
            t = {t.Amount(now, duration), i == slot, now};
        }
        selected = slot;
    }

    // Edit only the textured icon's resolved draw matrix, after panel/strip
    // placement. Native input, cursor, quantity and model all use separate nodes.
    template <class Memory>
    void Face(Memory& memory, NativeInventory::Hook& inv, U32 pane, U32 parent, float amount,
              bool gear) {
        if (!pane || !parent)
            return;
        const U32 geo = memory.Read(pane + PaneField::Geometry).value_or(0);
        if (!Pointer(geo, RectField::Size) || (memory.Read(geo + 4).value_or(0) & 65535) != 6)
            return;
        const auto read = [&](U32 at) { return std::bit_cast<float>(memory.Read(at).value_or(0)); };
        const float axis = std::hypot(read(parent + PaneField::XX), read(parent + PaneField::YX));
        if (!(axis > .001f))
            return;
        const float native = std::hypot(read(pane + PaneField::XX), read(pane + PaneField::YX)) / axis;
        // ItemIcon's selected/activated tracks add .2 to unit scale. Keep
        // unrelated scales (for example an equip effect) under native control.
        if (!(std::abs(native - 1) < .001f || std::abs(native - 1.2f) < .001f))
            return;
        const float ratio = (1 + (gear ? 8.f / 42 : .2f) * amount) / native;
        if (std::abs(ratio - 1) < .00001f)
            return;
        const float x = read(geo + RectField::X) + read(geo + RectField::Width) * .5f;
        const float y = read(geo + RectField::Y) + read(geo + RectField::Height) * .5f;
        if (!std::isfinite(x) || !std::isfinite(y))
            return;
        auto& edits = inv.frames.back();
        for (U32 row : {pane + PaneField::XX, pane + PaneField::YX}) {
            const float xx = read(row), xy = read(row + 4), tx = read(row + 12);
            for (auto [at, value] : {std::pair{row, xx * ratio},
                                     {row + 4, xy * ratio},
                                     {row + 12, tx + (1 - ratio) * (xx * x + xy * y)}}) {
                const auto old = memory.Read(at);
                if (!old || !std::isfinite(value))
                    continue;
                const U32 after = std::bit_cast<U32>(value);
                if (*old != after) {
                    edits.push_back({at, *old, after});
                    memory.Write(at, after);
                }
            }
        }
    }

    template <class Memory>
    void Draw(Memory& memory, NativeInventory::Hook& inv, U32 layout, std::int64_t now) {
        // The rate sampler can still report the outgoing tab on the first draw.
        // Use the page that supplied the buttons and the native cursor coordinates.
        const bool gear = inv.gear_page != 0;
        const U32 page = gear ? inv.gear_page : inv.inventory_owner;
        if (!page || memory.Read(GuestAddress::CurrentPagePointer) != page) {
            owner = 0;
            return;
        }
        const float duration = seconds.load();
        if (!std::isfinite(duration) || duration <= 0) {
            owner = 0;
            return;
        }
        unsigned slot = None;
        bool opening = false;
        if (gear) {
            if (layout != inv.panel || !LayoutNamed(memory, layout, "MenuCollect"))
                return;
            const U32 state = memory.Read(page + 0x194).value_or(0);
            opening = (state & 255) <= 1;
            if (!opening && (state & 255) != 2) {
                owner = 0;
                return;
            }
            slot = (state >> 8) & 255;
        } else {
            const U32 state = memory.Read(page + 0x9c).value_or(0);
            opening = (state >> 24) == 1;
            if (!opening && (state >> 24) != 2) {
                owner = 0;
                return;
            }
            slot = inv.SelectionSlot(memory).value_or(None);
        }
        Track(page, slot < Slots ? slot : None, now, duration, opening);
        const auto draw = [&](U32 button, unsigned i) {
            const float amount = transitions[i].Amount(now, duration);
            if (i != selected && amount <= 0)
                return;
            const U32 icon = memory.Read(button + 0x1c0).value_or(0);
            if (!LayoutNamed(memory, icon, "ItemIcon"))
                return;
            const U32 all = VisiblePath(memory, icon + 8, {"all"});
            Face(memory, inv, VisiblePath(memory, all, {"item_icon", "item_icon_pane"}), all,
                 amount, gear);
        };
        if (gear) {
            constexpr U32 GearButtons = 0x134, HeartPieceButton = GearButtons + 20 * 4;
            // MenuCollect embeds the first twenty button instances. The final
            // heart-piece slot has its own pane rather than an ItemIcon.
            for (unsigned i = 0; i < 20; ++i) {
                if (i != selected && transitions[i].Amount(now, duration) <= 0)
                    continue;
                const U32 button = memory.Read(page + GearButtons + 4 * i).value_or(0);
                if (Pointer(button, 0x1c4))
                    draw(button, i);
            }
            const float heart = transitions[20].Amount(now, duration);
            if (selected == 20 || heart > 0) {
                const U32 button = memory.Read(page + HeartPieceButton).value_or(0);
                if (!Pointer(button, 0x144))
                    return;
                const U32 group = VisiblePath(memory, button + 4, {"idle", "heart_pieces"});
                Face(memory, inv, VisiblePath(memory, group, {"icon_heart_pieces_pane"}), group,
                     heart, true);
                const U32 pressed = VisiblePath(memory, button + 4, {"pressed"});
                Face(memory, inv, VisiblePath(memory, pressed, {"heart_pieces_n"}), pressed, heart,
                     true);
            }
        } else if (opening && layout == inv.panel && selected < Slots) {
            draw(selected < 24 ? inv.icons[selected] : inv.bar_icons[selected - 24], selected);
        } else {
            const auto grid = std::find(inv.icons.begin(), inv.icons.end(), layout);
            if (grid != inv.icons.end())
                draw(layout, unsigned(grid - inv.icons.begin()));
            else {
                const auto bar = std::find(inv.bar_icons.begin(), inv.bar_icons.end(), layout);
                if (bar != inv.bar_icons.end())
                    draw(layout, 24 + unsigned(bar - inv.bar_icons.begin()));
            }
        }
    }
};
}
