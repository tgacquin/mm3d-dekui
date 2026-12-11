// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/diagnostics.h"
#include "mm3d/input_latency.h"
#include "mm3d/menu_backdrop.h"
#include "mm3d/player_hud.h"
#include "mm3d/widescreen.h"

namespace MM3D::PauseOpenTrace {
using NativeInventory::U32;

// Observe backdrop preparation for each pause page and the Items/Masks grid entrance.
struct Hook {
    U32 page{}, game{};
    InputLatency::U64 session{};
    const char* page_name{};
    bool grid_page{}, masks{}, notebook{}, ready{}, panel_seen{}, automatic{};
    unsigned automatic_openings{};
    bool hud_skipped{},backdrop_seen{},panel_submitted{},bounds_seen{};
    std::optional<U32> browse_slot;

    bool Active() const {
        return automatic || (session == InputLatency::session.load() && InputLatency::Active());
    }
    void Mark(const char* event, int slot = -1) const {
        LOG_INFO(Core_ARM11, "MM3D pause timing session={} t={} event={} page={} slot={} guest_frame={} latest_hid={}",
                 session, InputLatency::Now(), event, page_name, slot,
                 guest_frames.load(), InputLatency::hid.load());
    }
    template<class M> void Prepare(M& m, U32 ctx, U32 target,bool notebook_open=false) {
        page = 0;
        if (ctx != MenuBackdrop::ScreenContext) return;
        const bool manual = InputLatency::Active();
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (!manual && automatic_openings >= 8) return;
#else
        if (!manual) return;
#endif
        if (m.Read(ctx + 12) != target) return;
        const U32 type = MenuBackdrop::Hook::PendingCapturePage(m);
        notebook=notebook_open;
        if(notebook)page_name="Notebook";
        else switch (type) {
        case MenuPageSwitch::ItemsVtable: page_name = "Items"; break;
        case MenuPageSwitch::MasksVtable: page_name = "Masks"; break;
        case MenuPageSwitch::GearVtable: page_name = "Gear"; break;
        case MenuPageSwitch::MapVtable: page_name = "Map"; break;
        default: return;
        }
        masks = type == MenuPageSwitch::MasksVtable;
        grid_page = type == MenuPageSwitch::ItemsVtable || masks;
        game = MenuBackdrop::Hook::Game(m, ctx);
        page = target;
        ready = panel_seen = false;
        hud_skipped = backdrop_seen = panel_submitted = bounds_seen = false;
        browse_slot.reset();
        automatic = !manual;
        if (automatic) ++automatic_openings;
        session = manual ? InputLatency::session.load() : 0;
        Mark("prepare_open");
    }
    template<class M> void PollReady(M& m, U32 ctx) {
        if (!page || notebook || ready || ctx != MenuBackdrop::ScreenContext || !Active() ||
            m.Read(ctx + 12) != page) return;
        if (MenuBackdrop::Hook::Ready(m, game) && MenuPageSwitch::Byte(m, ctx + 16) == 1) {
            ready = true;
            Mark("backdrop_ready");
            if (!grid_page) page = 0;
        }
    }
    template<class M> void Draw(M& m, NativeInventory::Hook& inv, PlayerHud::Hook& hud, U32 layout) {
        if(page && notebook && inv.pass==3 && m.Read(MenuBackdrop::ScreenContext+8)==page &&
           (NativeInventory::LayoutNamed(m,layout,"MenuQuestlist") || NativeInventory::LayoutNamed(m,layout,"MenuSchedule"))) {
            if(Active())Mark("first_panel_layout_draw");
            page=0;
        }
        if (!page || !grid_page) return;
        if (!backdrop_seen && inv.pass == 0 && Active() &&
            m.Read(0x6b7ba0) == layout && NativeInventory::LayoutNamed(m,layout,"UpCommonBG")) {
            const U32 pane=NativeInventory::VisiblePath(m,layout+8,{"all","picture_left_g","picture_left_pane"});
            if (pane && std::bit_cast<float>(m.Read(pane+0x134).value_or(0))>0) {
                const auto picture=MenuBackdrop::Hook::Source(m,game);
                if (picture && picture->layout==layout &&
                    m.Read(picture->geometry[0]+0x10)==picture->textures) {
                    backdrop_seen=true;
                    Mark("backdrop_pane_draw");
                }
            }
        }
        if (inv.pass != 3 || layout != inv.panel || inv.inventory_owner != page) return;
        if (!Active() || m.Read(MenuBackdrop::ScreenContext + 8) != page) {
            page = 0;
            return;
        }
        if (!panel_submitted) {
            panel_submitted=true;
            Mark("first_panel_layout_draw");
        }
        if (!panel_seen) {
            const U32 group = NativeInventory::VisiblePath(m, layout + 8,
                {"all", masks ? "mask_panel_g" : "item_panel_g"});
            const float margin = Widescreen::Active() ? (240.f * Widescreen::Aspect - 400.f) / 2 : 0;
            for (const char* name : masks ? std::array{"mask_panel_pane00", "mask_panel_pane01"} :
                                            std::array{"item_panel_pane00", "item_panel_pane01"}) {
                const U32 pane = NativeInventory::VisiblePath(m, group, {name});
                if (!pane || !(std::bit_cast<float>(m.Read(pane + 0x134).value_or(0)) > 0)) continue;
                PlayerHud::Bounds bounds;
                if (!hud.Measure(m,pane,bounds)) continue;
                if (!bounds_seen) {
                    LOG_INFO(Core_ARM11,"MM3D pause first panel bounds page={} pane={} left={} right={} viewport_left={} slide_x={} remaining={} guest_frame={}",
                             page_name,name,bounds.left,bounds.right,-margin,inv.slide_x,inv.slide_remaining,guest_frames.load());
                    bounds_seen=true;
                }
                if (std::max(bounds.left, -margin) < std::min(bounds.right, 400.f + margin) &&
                    std::max(bounds.top, 0.f) < std::min(bounds.bottom, 240.f)) {
                    panel_seen = true;
                    Mark("panel_in_view_draw");
                    break;
                }
            }
        }
        if (MenuPageSwitch::Byte(m, page + 0x9f) != 2) return;
        const auto pos = m.Read(page + 0x18);
        if (!pos) return;
        const unsigned columns = masks ? 6 : 5, col = *pos & 255, row = (*pos >> 8) & 255;
        if (row >= 4 || col > columns) return;
        const U32 slot = col == columns ? 24 + row : row * columns + col;
        if (!browse_slot) {
            browse_slot = slot;
            Mark("browsing_draw", slot);
            if (automatic) page = 0;
        } else if (*browse_slot != slot) {
            Mark("cursor_changed_draw", slot);
            page = 0;
        }
    }
};
}
