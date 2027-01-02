// Copyright 2016-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#ifdef ENABLE_MM3D_PRESENTATION
#include "mm3d/guest_layout.h"
#include "mm3d/region.h"
#include "mm3d/interpolation_performance.h"
#include "mm3d/rumble_observer.h"

#include "mm3d/classic_double_time.h"
#include "mm3d/classic_fairy_save.h"
#include "mm3d/classic_koume_text.h"
#include "mm3d/defense_text.h"
#include "mm3d/doggy_racetrack.h"
#include "mm3d/doggy_racetrack_text.h"
#include "mm3d/fan_text.h"
#include "mm3d/classic_bomber_glide.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/classic_soaring.h"
#include "mm3d/classic_stone_mask.h"
#include "mm3d/notebook_popup_bridge.h"
#include "mm3d/notebook_popup_plate.h"
#include "mm3d/notebook_inspector.h"
#include "mm3d/camera_instruction_probe.h"
#include "mm3d/form_camera.h"
#include "mm3d/camera_distance.h"
#include "mm3d/camera_response.h"
#include "mm3d/first_person_aim.h"
#include "mm3d/third_person_aim.h"
#include "mm3d/target_recenter.h"
#include "mm3d/submenu_header.h"
#include "mm3d/shop_cursor.h"
#include "mm3d/fast_time.h"
#include "mm3d/camera_live.h"
#include "mm3d/camera_midpoint.h"
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
#include <cstdlib>
#include <fstream>
#include "mm3d/beaver_timing.h"
#include "common/file_util.h"
#include "mm3d/hold_up_preview.h"
#include "mm3d/ocarina_preview.h"
#endif
#include "mm3d/link_pose_capture.h"
#include "mm3d/diagnostics.h"
#include "mm3d/minimap.h"
#include "mm3d/native_minimap.h"
#include "mm3d/minimap_parchment.h"
#include "mm3d/minimap_shortcut.h"
#include "mm3d/native_inventory.h"
#include "mm3d/dungeon_map.h"
#include "mm3d/effect_capture.h"
#include "mm3d/deku_playground.h"
#include "mm3d/honey_darling.h"
#include "mm3d/koume_targets.h"
#include "mm3d/town_shooting_gallery.h"
#include "mm3d/swamp_shooting_gallery.h"
#include "mm3d/spirit_house.h"
#include "mm3d/treasure_chest_shop.h"
#include "mm3d/romani_ranch.h"
#include "mm3d/beaver_race.h"
#include "mm3d/beaver_race_text.h"
#include "mm3d/fisherman.h"
#include "mm3d/fisherman_text.h"
#include "mm3d/swordsman_school.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_spider_house.h"
#include "mm3d/classic_boss_warps.h"
#include "mm3d/classic_deku_shrine.h"
#include "mm3d/classic_octoroks.h"
#include "mm3d/difficulty.h"
#include "mm3d/actor_draw_distance.h"
#include "mm3d/prop_draw_distance.h"
#include "mm3d/vegetation_draw_distance.h"
#include "mm3d/death_penalties.h"
#include "mm3d/classic_save_hooks.h"
#include "mm3d/bottle_healing.h"
#include "mm3d/inventory_shadow.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/menu_help.h"
#include "mm3d/world_map_prompt.h"
#include "mm3d/menu_tabs.h"
#include "mm3d/pause_capture.h"
#include "mm3d/pause_texture_upload.h"
#include "mm3d/photo_capture.h"
#include "mm3d/visibility_depth.h"
#include "mm3d/native_notebook.h"
#include "mm3d/native_file_select.h"
#include "mm3d/native_menu_rate.h"
#include "mm3d/file_select_interpolation.h"
#include "mm3d/file_select_input.h"
#include "mm3d/file_select_prompt.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/magic_border.h"
#include "mm3d/item_shadow.h"
#include "mm3d/item_numbers.h"
#include "common/settings.h"
#include "video_core/custom_textures/custom_tex_manager.h"
#include "mm3d/pause_icon_focus.h"
#include "mm3d/pause_cursor_layers.h"
#include "mm3d/minigame_hud.h"
#include "mm3d/player_hud.h"
#include "mm3d/pause_open_trace.h"
#include "mm3d/song_list.h"
#include "mm3d/double_time.h"
#include "mm3d/song_reset.h"
#include "mm3d/hud_buttons.h"
#include "mm3d/hud_item_background.h"
#include "mm3d/banners.h"
#include "mm3d/banner_interpolation.h"
#include "mm3d/song_effect.h"
#include "mm3d/native_item_present.h"
#include "mm3d/show_pictograph.h"
#include "mm3d/inventory_interpolation.h"
#include "mm3d/inventory_navigation.h"
#include "mm3d/menu_page_switch.h"
#include "mm3d/menu_memory.h"
#include "mm3d/menu_backdrop.h"
#include "mm3d/screen_shrink.h"
#include "mm3d/single_screen_text.h"
#include "mm3d/stick_controls.h"
#include "mm3d/simple_cheats.h"
#include "mm3d/prices.h"
#include "mm3d/menu_sound.h"
#include "mm3d/native_pause_quit.h"
#include "mm3d/music.h"
#include "mm3d/tatl_reminders.h"
#include "mm3d/owl_sword.h"
#include "mm3d/owl_intro.h"
#include "mm3d/bomber_approach.h"
#include "mm3d/menu_close.h"
#include "mm3d/menu_shortcuts.h"
#include "mm3d/options_menu.h"
#include "mm3d/game_controls.h"
#include "mm3d/native_startup.h"
#include "mm3d/item_preview.h"
#include "mm3d/dialogue_scale.h"
#include "mm3d/message_layout.h"
#include "mm3d/cursor_interpolation.h"
#include "mm3d/classic_owl_draw.h"
#include "mm3d/classic_file_marker.h"
#include "mm3d/widescreen.h"
#include "core/hle/kernel/kernel.h"
#include "core/hle/kernel/process.h"
#endif
#include <csignal>
#include <cstring>
#include <dynarmic/interface/A32/a32.h>
#include <dynarmic/interface/optimization_flags.h>
#include "common/assert.h"
#include "common/microprofile.h"
#include "core/arm/dynarmic/arm_dynarmic.h"
#include "core/arm/dynarmic/arm_dynarmic_cp15.h"
#include "core/arm/dynarmic/arm_exclusive_monitor.h"
#include "core/arm/dynarmic/arm_tick_counts.h"
#include "core/arm/exception_handler.h"
#include "core/core.h"
#include "core/core_timing.h"
#ifdef ENABLE_GDBSTUB
#include "core/gdbstub/gdbstub.h"
#endif
#include "core/hle/kernel/svc.h"
#include "core/memory.h"

#ifndef SIGILL
constexpr u32 SIGILL = 4;
#endif

#ifndef SIGTRAP
constexpr u32 SIGTRAP = 5;
#endif

namespace Core {

class DynarmicUserCallbacks final : public Dynarmic::A32::UserCallbacks {
public:
    explicit DynarmicUserCallbacks(ARM_Dynarmic& parent)
        : parent(parent), svc_context(parent.system), memory(parent.memory) {}
    ~DynarmicUserCallbacks() = default;

#ifdef ENABLE_MM3D_PRESENTATION
    MM3D::FirstPersonAim::State first_person_aim;
    MM3D::CameraDistance::FormOffset form_offset;
    MM3D::CameraDistance::AimView aim_view;
    MM3D::CameraDistance::GameplayViewHandoff view_handoff;
    MM3D::CameraLive::ProjectionHandoff projection_handoff;
    MM3D::CameraDistance::WallRecovery orbit_wall, scaled_wall;
    MM3D::CameraDistance::GameplayOrbitReturn gameplay_orbit_return;
    MM3D::FormCamera::Hook form_camera;
    MM3D::FormCamera::ArrivalLens arrival_lens;
    MM3D::FormCamera::ArrivalOrbit arrival_orbit;
    MM3D::FormCamera::PullbackReturnAim pullback_return_aim;
    MM3D::FormCamera::ScriptedViewReturn scripted_view_return;
    MM3D::FormCamera::DekuFreeCamera deku_free_camera;
    MM3D::FormCamera::EntryRecoveryOrbit entry_recovery_orbit;
    unsigned form_trace_count=0,form_projection_count=0;
    float form_last_native=-1.f,form_last_output=-1.f,form_last_radius=-1.f;
    u32 form_last_mode=~0u;
    std::array<u32,6> form_last_pose{};
    bool form_trace_was_active=false;
    MM3D::NativeMinimap::Hook minimap_hook;
    MM3D::MinimapParchment::Hook parchment_hook;
    MM3D::DungeonMap::Hook dungeon_map_hook;
    MM3D::InventoryShadow::Hook inventory_shadow_hook;
    MM3D::ItemsMapPrompt::Hook items_map_prompt_hook,map_items_prompt_hook;
    MM3D::MenuHelp::Hook menu_help_hook,select_help_hook;
    MM3D::WorldMapPrompt::Hook world_map_prompt_hook;
    MM3D::MenuTabs::Hook menu_tabs_hook;
    MM3D::NativeInventory::Hook inventory_hook;
    MM3D::OptionsMenu::Hook options_hook;
    MM3D::MenuPageSwitch::Hook menu_page_switch;
    MM3D::MenuMemory::Hook menu_memory;
    MM3D::PauseOpenTrace::Hook pause_open_trace;
    MM3D::MenuBackdrop::Hook menu_backdrop;
    // Temporary editor-only observation of pause ownership and capture lifetime.
    // Never stop the emulator or write guest state; log only bounded changes.
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    std::array<std::array<u32,18>,3> backdrop_trace_previous{};
    std::array<unsigned,3> backdrop_trace_count{};
#endif
    template<class M> void TraceMenuBackdrop(M& m,unsigned phase) {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if(phase>=backdrop_trace_count.size()||backdrop_trace_count[phase]>=128)return;
        using H=MM3D::MenuBackdrop::Hook;
        using MM3D::NativeInventory::Pointer;
        constexpr u32 ctx=MM3D::MenuBackdrop::ScreenContext;
        const u32 g=H::Game(m,ctx),current=m.Read(ctx+8).value_or(0);
        if(!g)return;
        const bool menu=H::Page(m,current)||m.Read(0x656b10)==current||m.Read(0x656b18)==current;
        if(!menu&&!menu_backdrop.owner)return;
        const u32 capture=m.Read(0x66889c).value_or(0),graphics=m.Read(g+0x100).value_or(0);
        const auto picture=H::Source(m,g,false);
        auto state=[&](u32 p){return Pointer(p,0x188)?MM3D::MenuPageSwitch::Byte(m,p+0x186).value_or(~0u):~0u;};
        const std::array<u32,18> now{
            g,current,m.Read(ctx+12).value_or(0),m.Read(g+0xaac).value_or(~0u),
            menu_backdrop.owner,menu_backdrop.page,capture,state(capture),graphics,state(graphics),
            m.Read(g+0x11018).value_or(0),u32(H::Ready(m,g)),u32(picture.has_value()),
            u32(menu_backdrop.Active(m)),
            picture?picture->geometry[0]:0,picture?picture->geometry[1]:0,
            picture?m.Read(picture->geometry[0]+0x10).value_or(0):0,
            picture?m.Read(picture->geometry[1]+0x10).value_or(0):0};
        if(backdrop_trace_count[phase]&&now==backdrop_trace_previous[phase])return;
        backdrop_trace_previous[phase]=now;++backdrop_trace_count[phase];
        LOG_INFO(Core_ARM11,"MM3D pause trace: phase={} frame={} game={:08X} current={:08X} pending={:08X} flags={:08X} owner={:08X} owned_page={:08X} capture={:08X}/{} graphics={:08X}/{} textures={:08X} ready={} source={} active={} geometry={:08X},{:08X} bound={:08X},{:08X}",
            phase,MM3D::guest_frames.load(),now[0],now[1],now[2],now[3],now[4],now[5],
            now[6],now[7],now[8],now[9],now[10],now[11],now[12],now[13],now[14],now[15],now[16],now[17]);
#endif
    }
    bool MappedImage(u32 address,u32 bytes) const {
        const auto table=memory.GetCurrentPageTable();
        if(!table || !MM3D::NativeInventory::Pointer(address,bytes))return false;
        for(u32 page=address>>Memory::CITRA_PAGE_BITS;page<=((address+bytes-1)>>Memory::CITRA_PAGE_BITS);++page) {
            const auto type=table->attributes[page];
            if(type!=Memory::PageType::Memory && type!=Memory::PageType::RasterizerCachedMemory)return false;
        }
        return true;
    }
    struct PauseWorldRequest {
        u64 frame{};
        u32 capture{},target{};
        std::unique_ptr<MM3D::PauseCapture::Display> display;
        bool converting{};
    } pause_world;

    template<class M,class R> bool AdvancePauseWorld(M& m,R& r) {
        using namespace MM3D;
        constexpr u32 manager=0x6b7b6c, poll=MenuMemory::PCs[3];
        if(!pause_world.capture || r[4]!=MenuBackdrop::ScreenContext)return false;
        const auto g=MenuBackdrop::Hook::Game(m,r[4]);
        const auto frame=guest_frames.load();
        const auto graphics=m.Read(0x66889c).value_or(0);
        if(r[0]!=pause_world.target || frame<pause_world.frame || frame-pause_world.frame>1 ||
           g+0x11010!=pause_world.capture || m.Read(pause_world.capture+8)!=0 ||
           !MenuBackdrop::Hook::PendingCapturePage(m) ||
           !NativeInventory::Pointer(graphics,0x188) || m.Read(manager)!=0x63a210) {
            pause_world={};
            return false;
        }
        const u32 stage=m.Read(graphics+0x184).value_or(0)>>16;
        if(stage==1 && frame==pause_world.frame) {
            if(auto* backend=PauseCapture::backend.load())backend->RequestPauseWorld(frame);
            return false;
        }
        if((m.Read(pause_world.capture+0x18).value_or(~0u)&0xffff)!=0) {
            pause_world={};
            return false;
        }
        const u32 transfer=m.Read(manager+0x1c).value_or(~0u)&0xffffff;
        if(stage==3 && !pause_world.display && (transfer==0 || transfer==0x10000)) {
            auto* backend=PauseCapture::backend.load();
            auto display=std::make_unique_for_overwrite<PauseCapture::Display>();
            if(backend && backend->TakePauseWorld(pause_world.frame,*display)) {
                pause_world.display=std::move(display);
                // Enter the retail dispatcher so the game acquires its normal capture resources.
                r[0]=pause_world.capture;r[1]=g;r[14]=poll;r[15]=0x17fb94;
                return true;
            }
        } else if(stage==4 && (transfer==2 || transfer==0x102) && pause_world.display &&
                  !pause_world.converting && m.Read(manager+4)==0 && m.Read(manager+8)==0) {
            // Stage 3 released the previous images. The worker advances its own
            // phase, then allocates, converts and publishes both new images.
            pause_world.converting=transfer==0x102;
            r[0]=manager;r[1]=0;r[14]=poll;r[15]=0x112358;
            return true;
        }
        pause_world={};
        return false;
    }
    template<class M,class R> void ConvertPauseBackdrop(M& m,R& r) {
        using namespace MM3D::PauseTextureUpload;
        constexpr u32 manager=0x6b7b6c;
        const u32 eye=r[4],index=r[8];
        if(r[5]!=1 || r[7]!=manager || index>1 || eye>1 || r[6]!=manager+4*eye ||
           m.Read(manager)!=0x63a210 || (m.Read(manager+0x1c).value_or(0)&0xffffff)!=0x102 ||
           (!pause_world.converting && MM3D::MenuBackdrop::Hook::PendingCapturePage(m)!=MM3D::MenuPageSwitch::ItemsVtable) ||
           !ConversionMatches(m))return;
        const auto src=m.Read(r[0]+(eye?0x14:0xc)).value_or(0);
        const auto dst=m.Read(r[6]+4).value_or(0);
        if(!MappedImage(src,DisplayBytes) || !MappedImage(dst,Bytes) ||
           (src<dst+Bytes && dst<src+DisplayBytes))return;
        std::unique_ptr<MM3D::PauseCapture::Display> native;
        const auto* image=pause_world.converting?pause_world.display.get():nullptr;
        if(!image) {
            native=std::make_unique_for_overwrite<MM3D::PauseCapture::Display>();
            memory.RasterizerFlushVirtualRegion(src,DisplayBytes,Memory::FlushMode::Flush);
            memory.ReadBlock(src,native->data(),native->size());
            image=native.get();
        }
        std::array<u16,DisplayWidth> row;
        for(u32 y=0;y<DisplayHeight;++y) {
            ConvertRow(*image,y,row);
            memory.WriteBlock(dst+2*Width*y,row.data(),sizeof(row));
        }
        // Resume at the callee-saved register pop with the loop's exact scratch
        // registers and the final CMP 240,240 flags.
        r[0]=dst+2*(Width*(DisplayHeight-1)+DisplayWidth);
        r[1]=src+DisplayBytes+3*(DisplayHeight-1);
        r[2]=r[1]+1;r[3]=r[1]+2;r[12]=0;r[15]=ConvertEnd;
        parent.jit->SetCpsr((parent.jit->Cpsr()&0x0fffffffu)|0x60000000u);
    }
    u32 menu_sound_context=0;
    MM3D::MenuSound::CloseCue menu_close_cue;
    MM3D::PauseQuit::NativePopup pause_popup;
    MM3D::PauseCapture::Hook pause_capture_hook;
    MM3D::PhotoCapture::Hook photo_capture_hook;
    MM3D::VisibilityDepth::Hook visibility_depth_hook;
    MM3D::NativeNotebook::Hook notebook_hook;
    MM3D::NativeFileSelect::Hook file_select_hook;
    MM3D::FileSelectPrompt::Hook file_select_prompt_hook;
    MM3D::ShowPictograph::Hook pictograph_hook;
    MM3D::ShowPictograph::Shutter shutter;
    MM3D::SubmenuHeader::ClockMotion header_clock;
    MM3D::OcarinaPrompt::Hook ocarina_hook;
    MM3D::MagicBorder::Hook magic_hook;
    MM3D::ItemShadow::Hook item_shadow_hook;
    MM3D::ItemNumbers::Hook item_numbers_hook;
    MM3D::PauseIconFocus::Hook pause_icon_focus;
    MM3D::MinigameHud::Hook minigame_hook;
    MM3D::PlayerHud::Hook player_hud_hook;
    MM3D::ThirdPersonAim::Motion aim_motion;
    MM3D::SongList::Hook song_hook;
    MM3D::DoubleTime::Hook double_time_hook;
    MM3D::ClassicDoubleTime::Hook classic_double_time_hook;
    MM3D::ClassicFairies::Hook classic_fairy_hook;
    MM3D::ClassicKoume::Hook classic_koume_hook;
    MM3D::ClassicKoume::Text classic_koume_text;
    MM3D::DefenseText::Hook defense_text;
    MM3D::Fisherman::Jump fisherman_jump;
    MM3D::DoggyRacetrack::Hook dog_race;
    MM3D::BeaverRace::Hook beaver_race;
    MM3D::BeaverRaceText::Hook beaver_race_text;
    MM3D::DoggyRacetrackText::Hook dog_race_text;
    MM3D::SongReset::Hook song_reset_hook;
    MM3D::HudButtons::Hook hud_buttons_hook;
    MM3D::HudItemBackground::Hook hud_item_background_hook;
    MM3D::Banners::Hook banner_hook;
    MM3D::NativeItemPresent::Hook item_present_hook;
    MM3D::NativeStartup::Hook startup_hook;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    MM3D::BeaverRace::Timing::Run beaver_timing;
    std::ofstream beaver_report = [] {
        const char* sd = std::getenv("DEKUI_BEAVER_TIMING_SD");
        if (sd && *sd && sd == FileUtil::GetUserPath(FileUtil::UserPath::SDMCDir))
            return std::ofstream(FileUtil::GetUserPath(FileUtil::UserPath::UserDir) +
                                 "beaver-races.txt", std::ios::app);
        return std::ofstream{};
    }();
    MM3D::HoldUpPreview::Hook hold_up_preview;
    bool ocarina_preview = [] {
        const char* sd = std::getenv("DEKUI_OCARINA_PREVIEW_SD");
        return sd && *sd && sd == FileUtil::GetUserPath(FileUtil::UserPath::SDMCDir);
    }();
#endif
    MM3D::LinkPoseCapture::Hook link_pose_hook;
    MM3D::NativeStartup::PressHook press_hook;
    MM3D::NativeStartup::LoadingIconHook loading_icon_hook;
    MM3D::ItemPreview::Hook item_preview_hook;
    MM3D::StickControls::Hook stick_controls_hook;
    MM3D::Difficulty::ScriptedHit scripted_hit;
    MM3D::MagicConsumption::Drain magic_drain;
    MM3D::TownShootingGallery::Hook town_gallery_hook;
    MM3D::KoumeTargets::Hook koume_targets_hook;
    MM3D::ClassicSaving::Hook classic_save_hook;
    MM3D::DeathPenalties::RespawnSound death_respawn_sound;
    MM3D::ClassicSaving::OwlDraw classic_owl_draw;
    MM3D::ClassicSaving::FileMarker classic_file_marker;
    // Bounded observation for the unresolved sword-activation movement hold.
    u32 owl_trace_actor=0,owl_trace_play=0,owl_trace_ticks=0;
    void TraceOwlState(const char* stage) {
        if(!owl_trace_actor||!owl_trace_play)return;
        const u32 player=memory.Read32OrNullopt(owl_trace_play + MM3D::PlayField::Player).value_or(0);
        const auto read=[&](u32 at){return memory.Read32OrNullopt(at).value_or(0xffffffff);};
        LOG_INFO(Core_ARM11,"Owl activation trace: stage={} tick={} owl={:08x} play={:08x} player={:08x} owl_state={:08x} owl_action={:08x} actor_flags={:08x} player_action={:08x} talk_actor={:08x} talk_state={:08x} player_flags={:08x}/{:08x} cs={:08x}/{:08x}/{:08x} message={:08x}",
            stage,owl_trace_ticks,owl_trace_actor,owl_trace_play,player,
            read(owl_trace_actor+0x264),read(owl_trace_actor+0x268),read(owl_trace_actor+4),
            player?read(player+0x92c):0,player?read(player+0x930):0,player?read(player+0x950):0,
            player?read(player + MM3D::LinkField::Flags1):0,player?read(player + MM3D::LinkField::Flags2):0,
            read(0x687c14),read(0x687c18),read(0x687c20),read(owl_trace_play+0x825c));
    }

    MM3D::DialogueScale::Hook dialogue_hook;
    MM3D::CameraWriter::Instruction camera_instruction;
    void TraceCameraWrite(VAddr address, std::uint32_t value) {
        if(!parent.camera_tracing || !MM3D::CameraWriter::active.load() ||
           !MM3D::CameraWriter::Matches(value)) return;
        MM3D::CameraWriter::Hit hit;
        hit.instruction = camera_instruction; hit.address = address; hit.value = value;
        hit.core = parent.GetID();
        const auto process = parent.system.Kernel().GetCurrentProcess();
        if(!process) return;
        hit.process = process->process_id;
        hit.instruction_word = memory.Read32OrNullopt(hit.instruction.pc & ~3u).value_or(0);
        for(unsigned i=0; i<hit.stack.size(); ++i) {
            const std::uint64_t at = std::uint64_t(hit.instruction.sp) + i*4;
            if(at > 0xffffffffULL) break;
            const auto word = memory.Read32OrNullopt(static_cast<VAddr>(at));
            if(word) { hit.stack[i] = *word; hit.stack_valid |= 1u << i; }
        }
        MM3D::CameraWriter::Observe(hit);
    }
#endif
#ifdef ENABLE_MM3D_PRESENTATION
    void PreCodeTranslationHook(bool thumb, VAddr pc, Dynarmic::A32::IREmitter& ir) override {
        if (thumb) return;
        const auto* site = MM3D::Rumble::FindSite(pc);
        if (!site) return;
        const auto process = parent.system.Kernel().GetCurrentProcess();
        if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
            MM3D::Rumble::Matches(*site, memory))
            MM3D::Rumble::Emit(*site, memory, ir);
    }
#endif
    std::optional<std::uint32_t> MemoryReadCode(VAddr vaddr) override {
        const auto instruction=memory.Read32OrNullopt(vaddr);
#ifdef ENABLE_MM3D_PRESENTATION
        if (instruction && vaddr >= MM3D::NativeMenuRate::MinPC && vaddr <= MM3D::NativeMenuRate::MaxPC) {
            using namespace MM3D::NativeMenuRate;
            for (unsigned i = 0; i < Sites.size(); ++i) {
                if (vaddr != Sites[i].pc || *instruction != Sites[i].word) continue;
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                    Matches(memory)) return 0xef000000u | (FirstSVC + i);
            }
        }
        if(instruction && MM3D::ShopCursor::Instruction(vaddr,*instruction)!=*instruction) {
            struct Code {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::ShopCursor::Matches(code))return MM3D::ShopCursor::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::ScreenShrink::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::ScreenShrink::CodeMatches(code))
                return MM3D::ScreenShrink::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::ClassicSaving::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::ClassicSaving::CodeMatches(code))
                return MM3D::ClassicSaving::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::StickControls::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::StickControls::CodeMatches(code,vaddr))
                return MM3D::StickControls::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MinimapShortcut::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::MinimapShortcut::CodeMatches(code))
                return MM3D::MinimapShortcut::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::BottleHealing::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::BottleHealing::CodeMatches(code, vaddr))
                return MM3D::BottleHealing::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::DeathPenalties::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::DeathPenalties::CodeMatches(code))
                return MM3D::DeathPenalties::Instruction(vaddr,*instruction);
        }
        if (instruction && MM3D::DekuPlayground::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::DekuPlayground::CodeMatches(code))
                return MM3D::DekuPlayground::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::KoumeTargets::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::KoumeTargets::CodeMatches(code))
                return MM3D::KoumeTargets::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::HoneyDarling::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::HoneyDarling::CodeMatches(code))
                return MM3D::HoneyDarling::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::TownShootingGallery::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::TownShootingGallery::CodeMatches(code))
                return MM3D::TownShootingGallery::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::ClassicSpiderHouse::enabled &&
            MM3D::ClassicSpiderHouse::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicSpiderHouse::CodeMatches(code))
                return MM3D::ClassicSpiderHouse::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::ClassicTatl::enabled &&
            MM3D::ClassicTatl::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicTatl::CodeMatches(code))
                return MM3D::ClassicTatl::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::ClassicDekuShrine::Instruction(vaddr, *instruction) != *instruction &&
            MM3D::ClassicDekuShrine::enabled) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id))
                return MM3D::ClassicDekuShrine::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::ClassicBossWarps::IsLoad(vaddr, *instruction)) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicBossWarps::CodeMatches(memory))
                return 0xef000000u | MM3D::ClassicBossWarps::SVC;
        }
        if (instruction && MM3D::ClassicOctoroks::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicOctoroks::CodeMatches(code))
                return MM3D::ClassicOctoroks::Instruction(vaddr, *instruction);
        }
        if (vaddr == MM3D::SwordsmanSchool::PC && instruction == MM3D::SwordsmanSchool::Word) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::SwordsmanSchool::CodeMatches(code))
                return 0xef000000 | MM3D::SwordsmanSchool::SVC;
        }
        if (instruction && MM3D::SwampShootingGallery::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::SwampShootingGallery::CodeMatches(code))
                return MM3D::SwampShootingGallery::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::SpiritHouse::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::SpiritHouse::CodeMatches(code))
                return MM3D::SpiritHouse::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::DoggyRacetrack::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::DoggyRacetrack::CodeMatches(code))
                return MM3D::DoggyRacetrack::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::TreasureChestShop::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::TreasureChestShop::CodeMatches(code))
                return MM3D::TreasureChestShop::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::RomaniRanch::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::RomaniRanch::CodeMatches(code, vaddr))
                return MM3D::RomaniRanch::Instruction(vaddr, *instruction);
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (instruction && beaver_report.is_open() &&
            MM3D::BeaverRace::Timing::Instruction(vaddr, *instruction) != *instruction) {
            struct Code {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::BeaverRace::Timing::Matches(code, vaddr))
                return MM3D::BeaverRace::Timing::Instruction(vaddr, *instruction);
        }
#endif
        if (instruction && MM3D::BeaverRace::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::BeaverRace::CodeMatches(code, vaddr))
                return MM3D::BeaverRace::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::Fisherman::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::Fisherman::CodeMatches(code, vaddr))
                return MM3D::Fisherman::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::ClassicBomberGlide::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicBomberGlide::CodeMatches(code) && MM3D::ClassicSaving::CodeMatches(code))
                return MM3D::ClassicBomberGlide::Instruction(vaddr, *instruction);
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (instruction && MM3D::HoldUpPreview::Instruction(vaddr, *instruction) != *instruction) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::HoldUpPreview::CodeMatches(memory))
                return MM3D::HoldUpPreview::Instruction(vaddr, *instruction);
        }
#endif
        if (instruction && MM3D::ClassicKoume::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicKoume::CodeMatches(code) && MM3D::ClassicSaving::CodeMatches(code))
                return MM3D::ClassicKoume::Instruction(vaddr, *instruction);
        }
        if (instruction && MM3D::RepeatChests::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::RepeatChests::CodeMatches(code) && MM3D::ClassicSaving::CodeMatches(code))
                return MM3D::RepeatChests::Instruction(vaddr, *instruction);
        }
        if(instruction&&MM3D::Difficulty::SpawnInstruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::Difficulty::SpawnCodeMatches(code,vaddr))
                return MM3D::Difficulty::SpawnInstruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::PropDrawDistance::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::PropDrawDistance::CodeMatches(code,vaddr))
                return MM3D::PropDrawDistance::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::VegetationDrawDistance::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::VegetationDrawDistance::CodeMatches(code,vaddr))
                return MM3D::VegetationDrawDistance::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::ActorDrawDistance::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::ActorDrawDistance::CodeMatches(code,vaddr))
                return MM3D::ActorDrawDistance::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::Difficulty::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::Difficulty::CodeMatches(code,vaddr))
                return MM3D::Difficulty::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::FastTime::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::FastTime::CodeMatches(code))
                return MM3D::FastTime::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::NativeStartup::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::NativeStartup::CodeMatches(code))
                return MM3D::NativeStartup::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::ScheduleRows::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::ScheduleRows::CodeMatches(code))
                return MM3D::ScheduleRows::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::NotebookRows::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::NotebookRows::CodeMatches(code,vaddr))
                return MM3D::NotebookRows::Instruction(vaddr,*instruction);
        }
        if(instruction && MM3D::NativeNotebook::MapInstruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory { Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) {return memory.Read32OrNullopt(at);} } code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::NativeNotebook::MapCodeMatches(code))
                return MM3D::NativeNotebook::MapInstruction(vaddr,*instruction);
        }
        if(instruction && MM3D::NativeNotebook::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory { Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) {return memory.Read32OrNullopt(at);} } code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::NativeNotebook::CodeMatches(code))
                return MM3D::NativeNotebook::Instruction(vaddr,*instruction);
        }
        if(instruction && MM3D::ItemPreview::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::ItemPreview::CodeMatches(code))
                return MM3D::ItemPreview::Instruction(vaddr,*instruction);
        }
        if(instruction && *instruction==MM3D::PlayerHud::ActionOpacityWord &&
           (vaddr==MM3D::PlayerHud::ActionOpacityA || vaddr==MM3D::PlayerHud::ActionOpacityB)) {
            using namespace MM3D::PlayerHud;
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               ActionOpacityCodeMatches(code,vaddr))
                return 0xef000000u | (vaddr==ActionOpacityA?ActionOpacityASVC:ActionOpacityBSVC);
        }
        if(instruction && vaddr==MM3D::PlayerHud::RupeeWalletPC && *instruction==MM3D::PlayerHud::RupeeWalletWord) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::PlayerHud::RupeeWalletCodeMatches(code))return 0xef000000u|MM3D::PlayerHud::RupeeWalletSVC;
        }
        if(instruction && vaddr==MM3D::PlayerHud::CarrotVisibilityPC && *instruction==MM3D::PlayerHud::CarrotVisibilityWord) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::PlayerHud::CarrotVisibilityCodeMatches(code))return 0xef000000u|MM3D::PlayerHud::CarrotVisibilitySVC;
        }
        if(instruction && vaddr==MM3D::PlayerHud::FadeStepPC && *instruction==MM3D::PlayerHud::FadeStepWord) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::PlayerHud::FadeStepCodeMatches(code))return 0xef000000|MM3D::PlayerHud::FadeStepSVC;
        }
        if(instruction&&MM3D::HudButtons::VisibilityInstruction(vaddr,*instruction)!=*instruction){
            struct ReadMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::HudButtons::VisibilityCodeMatches(code))
                return MM3D::HudButtons::VisibilityInstruction(vaddr,*instruction);
        }
        if(instruction&&vaddr==MM3D::SongList::NavPC&&*instruction==MM3D::SongList::NavWord) {
            struct ReadMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::SongList::CodeMatches(code))return 0xef000000|MM3D::SongList::NavSVC;
        }
        if(instruction&&MM3D::DungeonMap::Instruction(vaddr,*instruction)!=*instruction) {
            struct ReadMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::DungeonMap::CodeMatches(code))
                return MM3D::DungeonMap::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::OptionsMenu::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::OptionsMenu::CodeMatches(code))
                return MM3D::OptionsMenu::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuShortcuts::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::MenuShortcuts::CodeMatches(code))
                return MM3D::MenuShortcuts::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuClose::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::MenuClose::CodeMatches(code))
                return MM3D::MenuClose::Instruction(vaddr,*instruction);
        }
        namespace Butler = MM3D::SimpleCheats::DekuButler;
        if (vaddr == Butler::PC && instruction == Butler::Word) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                Butler::Matches(memory))
                return 0xef000000 | Butler::SVC;
        }
        namespace Rewards = MM3D::SimpleCheats::RewardTests;
        if ((vaddr == Rewards::BoatPC && instruction == Rewards::BoatWord) ||
            (vaddr == Rewards::ChestPC && instruction == Rewards::ChestWord)) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                Rewards::Matches(code))
                return 0xef000000 | (vaddr == Rewards::BoatPC ? Rewards::BoatSVC : Rewards::ChestSVC);
        }
        if (vaddr == MM3D::SimpleCheats::SpiderToken::PC &&
            instruction == MM3D::SimpleCheats::SpiderToken::Word) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::SimpleCheats::SpiderToken::Matches(code))
                return 0xef000000 | MM3D::SimpleCheats::SpiderToken::SVC;
        }
        if (vaddr == MM3D::SimpleCheats::BomberCatch::PC &&
            instruction == MM3D::SimpleCheats::BomberCatch::Word) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::SimpleCheats::BomberCatch::Matches(code))
                return 0xef000000 | MM3D::SimpleCheats::BomberCatch::SVC;
        }
        if(instruction&&MM3D::BomberApproach::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::BomberApproach::CodeMatches(code))
                return MM3D::BomberApproach::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::OwlIntro::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::OwlIntro::CodeMatches(code))
                return MM3D::OwlIntro::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::OwlSword::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::OwlSword::CodeMatches(code,vaddr))
                return MM3D::OwlSword::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::TatlReminders::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::TatlReminders::CodeMatches(code))
                return MM3D::TatlReminders::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::Music::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::Music::CodeMatches(code))
                return MM3D::Music::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuSound::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&
               (vaddr==MM3D::MenuSound::ReturnPanelOpen ? MM3D::MenuSound::ReturnPanelCodeMatches(code) :
                vaddr==MM3D::MenuSound::ActiveCloseVoice ? MM3D::MenuSound::CloseVoiceCodeMatches(code) :
                vaddr==MM3D::MenuSound::PC ? MM3D::MenuSound::CodeMatches(code) : MM3D::MenuSound::CloseCodeMatches(code)))
                return MM3D::MenuSound::Instruction(vaddr,*instruction);
        }
        if (instruction && MM3D::NotebookPopups::enabled) {
            if (const auto hook = MM3D::NotebookPopups::Site(vaddr, *instruction)) {
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                    MM3D::NotebookPopups::CodeMatches(memory))
                    return hook;
            }
        }
        if (instruction && MM3D::ClassicSoaring::enabled) {
            const auto patched = MM3D::ClassicSoaring::Instruction(memory, vaddr, *instruction);
            if (patched != *instruction) {
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id))
                    return patched;
            }
        }
        if (instruction) {
            const auto patched = MM3D::ClassicStoneMask::Instruction(memory, vaddr, *instruction);
            if (patched != *instruction) {
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id))
                    return patched;
            }
        }
        if (instruction && MM3D::ClassicBombers::NeedsDialogue()) {
            namespace Bombers = MM3D::ClassicBombers;
            const auto patched = Bombers::Instruction(vaddr, *instruction, !Bombers::requested);
            if (patched != *instruction) {
                const auto process = parent.system.Kernel().GetCurrentProcess();
                struct CodeMemory {
                    Memory::MemorySystem& memory;
                    std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                } code{memory};
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                    Bombers::CodeMatches(code) && MM3D::SingleScreenText::CodeMatches(code))
                    return patched;
            }
        }
        if (instruction && MM3D::ClassicFairies::Instruction(vaddr, *instruction) != *instruction) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ClassicFairies::CodeMatches(code) && MM3D::ClassicSaving::CodeMatches(code) &&
                MM3D::SingleScreenText::CodeMatches(code)) {
                return MM3D::ClassicFairies::Instruction(vaddr, *instruction);
            }
        }
        if(instruction&&MM3D::ClassicDoubleTime::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::ClassicDoubleTime::CodeMatches(code))
                return MM3D::ClassicDoubleTime::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::Prices::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::Prices::CodeMatches(code))
                return MM3D::Prices::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::SingleScreenText::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::SingleScreenText::CodeMatches(code))
                return MM3D::SingleScreenText::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuBackdrop::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::MenuBackdrop::CodeMatches(code))
                return MM3D::MenuBackdrop::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuMemory::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&
               (vaddr==MM3D::MenuMemory::PCs[3] ? MM3D::MenuBackdrop::ReadyPollCodeMatches(code) : MM3D::MenuMemory::CodeMatches(code)))
                return MM3D::MenuMemory::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::MenuPageSwitch::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::MenuPageSwitch::CodeMatches(code))
                return MM3D::MenuPageSwitch::Instruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::InventoryNavigation::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::InventoryNavigation::CodeMatches(code))
                return MM3D::InventoryNavigation::Instruction(vaddr,*instruction);
        }
        if(instruction && (vaddr==MM3D::ShowPictograph::AcknowledgePC || vaddr==MM3D::ShowPictograph::PhotoStepPC)) {
            struct CodeMemory { Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
            } code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)) {
                if(MM3D::ShowPictograph::IsAcknowledgement(code,vaddr,*instruction))return 0xe3a00001;
                if(MM3D::ShowPictograph::IsPhotoStep(code,vaddr,*instruction))
                    return 0x1f000000|MM3D::ShowPictograph::PhotoStepSVC; // SVCNE
            }
        }
        if (instruction && (vaddr == MM3D::NativeItemPresent::MaskIntroBranch ||
                            vaddr == MM3D::NativeItemPresent::ShiroIntroPC)) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id)) {
                if (vaddr == MM3D::NativeItemPresent::ShiroIntroPC)
                    return MM3D::NativeItemPresent::ShiroIntroInstruction(code, vaddr, *instruction);
                return MM3D::NativeItemPresent::MaskIntroInstruction(code,vaddr,*instruction);
            }
        }
        if(instruction&&MM3D::NativeItemPresent::IntroInstruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::NativeItemPresent::IntroCodeMatches(code))
                return MM3D::NativeItemPresent::IntroInstruction(vaddr,*instruction);
        }
        if (instruction && MM3D::VisibilityDepth::Instruction(vaddr, *instruction) != *instruction) {
            struct CodeMemory { Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::VisibilityDepth::CodeMatches(code))
                return MM3D::VisibilityDepth::Instruction(vaddr, *instruction);
        }
        if(instruction&&MM3D::PhotoCapture::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::PhotoCapture::CodeMatches(code))
                return MM3D::PhotoCapture::Instruction(vaddr,*instruction);
        }
        if(vaddr==MM3D::PauseTextureUpload::PC && instruction==MM3D::PauseTextureUpload::Word) {
            struct Code {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::PauseTextureUpload::CodeMatches(code))return 0xef000000|MM3D::PauseTextureUpload::SVC;
        }
        if(instruction&&MM3D::PauseCapture::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::PauseCapture::CodeMatches(code))
                return MM3D::PauseCapture::Instruction(vaddr,*instruction);
        }
        if(instruction && MM3D::NativeInventory::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::NativeInventory::CodeMatches(code,vaddr))
                return MM3D::NativeInventory::Instruction(vaddr,*instruction);
        }
        if(instruction && (vaddr!=MM3D::DialogueScale::GlyphSnap || parent.intercept_glyph_snap) &&
           (vaddr!=MM3D::DialogueScale::PromptSpriteSnap || parent.intercept_prompt_sprites) &&
           MM3D::DialogueScale::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::DialogueScale::CodeMatches(code,vaddr))
                return MM3D::DialogueScale::Instruction(vaddr,*instruction);
        }
        if (instruction && MM3D::NativeMinimap::Instruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::NativeMinimap::CodeMatches(code))
                return MM3D::NativeMinimap::Instruction(vaddr,*instruction);
        }
        if ((vaddr == MM3D::TargetRecenter::Retail || vaddr == MM3D::TargetRecenter::Restoration) &&
            instruction == MM3D::TargetRecenter::Store) {
            struct CodeMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::TargetRecenter::Matches(code, vaddr))
                return 0xef000000u | MM3D::TargetRecenter::SVC;
        }
        if (vaddr == MM3D::AimReticle::ReleasePC && instruction) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            auto read = [&](u32 at) { return memory.Read32OrNullopt(at); };
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ThirdPersonAim::Matches(read) && MM3D::AimReticle::Matches(read))
                return 0xef000000u | MM3D::AimReticle::ReleaseSVC;
        }
        if (const auto svc = MM3D::ThirdPersonAim::ServiceFor(vaddr); instruction && svc) {
            const auto process = parent.system.Kernel().GetCurrentProcess();
            const auto read = [&](u32 at) { return memory.Read32OrNullopt(at); };
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                MM3D::ThirdPersonAim::Matches(read) &&
                (svc != MM3D::ThirdPersonAim::MountedGyroSVC ||
                 MM3D::ThirdPersonAim::MountedGyroMatches(read)) &&
                (svc != MM3D::ThirdPersonAim::TargetSVC || MM3D::ThirdPersonAim::TargetMatches(read)))
                return 0xef000000u | svc;
        }
        if (instruction) {
            const auto aim_hook = MM3D::FirstPersonAim::Hook(
                [&](u32 at) { return memory.Read32OrNullopt(at); }, vaddr, *instruction);
            if (aim_hook) {
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id))
                    return 0xef000000u | *aim_hook;
            }
        }
        if (instruction == MM3D::CameraResponse::Word) {
            if (const auto* sites = MM3D::CameraResponse::SitesAt(vaddr)) {
                struct CodeMemory {
                    Memory::MemorySystem& memory;
                    auto Read(u32 at) { return memory.Read32OrNullopt(at); }
                } code{memory};
                const auto process = parent.system.Kernel().GetCurrentProcess();
                if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                    MM3D::CameraResponse::Matches(code, *sites))
                    return 0xef000000u | MM3D::CameraResponse::SVC;
            }
        }
        if (instruction && (vaddr==MM3D::CameraDistance::QueryPC || vaddr==MM3D::CameraDistance::ResultPC)) {
            using namespace MM3D::CameraDistance;
            struct CodeMemory { Memory::MemorySystem& memory; std::optional<u32> Read(u32 at) {return memory.Read32OrNullopt(at);} } code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) && OrbitQueryMatches(code))
                return 0xef000000u | (vaddr==QueryPC?QuerySVC:ResultSVC);
        }
        if (instruction && (vaddr == MM3D::CameraDistance::Restoration.publish ||
                            vaddr == MM3D::CameraDistance::Retail.publish)) {
            using namespace MM3D::CameraDistance;
            const bool restored = vaddr == Restoration.publish;
            struct CodeMemory { Memory::MemorySystem& memory; std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); } } code{memory};
            const auto process = parent.system.Kernel().GetCurrentProcess();
            if (process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
                Matches(code, restored ? Restoration : Retail))
                return 0xef000000u | (FirstSVC + unsigned(restored));
        }
        if(instruction&&MM3D::FormCamera::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)) {
                using namespace MM3D::FormCamera;
                const bool follow_store=vaddr==Normal1Store||vaddr==Normal3Store;
                if(follow_store?FollowStoreMatches(code,vaddr):CodeMatches(code))
                    return Instruction(vaddr,*instruction);
            }
        }
        if(instruction&&MM3D::CameraLive::ChangeModeInstruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::CameraLive::ChangeModeCodeMatches(code))
                return MM3D::CameraLive::ChangeModeInstruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::CameraLive::DialogueCameraInstruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::CameraLive::DialogueCameraCodeMatches(code))
                return MM3D::CameraLive::DialogueCameraInstruction(vaddr,*instruction);
        }
        if(instruction&&MM3D::SongEffect::Instruction(vaddr,*instruction)!=*instruction) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} code{memory};
            const auto process=parent.system.Kernel().GetCurrentProcess();
            if(process&&process->codeset&&MM3D::Region::Supported(process->codeset->program_id)&&MM3D::SongEffect::CodeMatches(code))
                return MM3D::SongEffect::Instruction(vaddr,*instruction);
        }
        if(instruction && MM3D::CameraLive::ProjectionInstruction(vaddr,*instruction)!=*instruction) {
            const auto process=parent.system.Kernel().GetCurrentProcess();
            struct CodeMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } code{memory};
            if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id) &&
               MM3D::CameraLive::CodeMatches(code,vaddr))
                return MM3D::CameraLive::ProjectionInstruction(vaddr,*instruction);
        }
#endif
        return instruction;
    }

    std::uint8_t MemoryRead8(VAddr vaddr) override {
        return memory.Read8(vaddr);
    }
    std::uint16_t MemoryRead16(VAddr vaddr) override {
        return memory.Read16(vaddr);
    }
    std::uint32_t MemoryRead32(VAddr vaddr) override {
#ifdef ENABLE_MM3D_PRESENTATION
        if(vaddr>=Memory::VRAM_VADDR && vaddr<Memory::VRAM_VADDR_END &&
           MM3D::InterpolationPerformance::pending.load(std::memory_order_relaxed)) {
            const auto& regs=parent.jit->Regs();
            MM3D::InterpolationPerformance::GuestReadScope origin{vaddr,regs[15],regs[14]};
            return memory.Read32(vaddr);
        }
#endif
        return memory.Read32(vaddr);
    }
    std::uint64_t MemoryRead64(VAddr vaddr) override { return memory.Read64(vaddr); }

    void MemoryWrite8(VAddr vaddr, std::uint8_t value) override {
        memory.Write8(vaddr, value);
    }
    void MemoryWrite16(VAddr vaddr, std::uint16_t value) override {
        memory.Write16(vaddr, value);
    }
    void MemoryWrite32(VAddr vaddr, std::uint32_t value) override {
        memory.Write32(vaddr, value);
#ifdef ENABLE_MM3D_PRESENTATION
        TraceCameraWrite(vaddr, value);
#endif
    }
    void MemoryWrite64(VAddr vaddr, std::uint64_t value) override {
        memory.Write64(vaddr, value);
#ifdef ENABLE_MM3D_PRESENTATION
        TraceCameraWrite(vaddr, std::uint32_t(value));
        TraceCameraWrite(vaddr + 4, std::uint32_t(value >> 32));
#endif
    }

    bool MemoryWriteExclusive8(u32 vaddr, u8 value, u8 expected) override {
        return memory.WriteExclusive8(vaddr, value, expected);
    }
    bool MemoryWriteExclusive16(u32 vaddr, u16 value, u16 expected) override {
        return memory.WriteExclusive16(vaddr, value, expected);
    }
    bool MemoryWriteExclusive32(u32 vaddr, u32 value, u32 expected) override {
        const bool written = memory.WriteExclusive32(vaddr, value, expected);
#ifdef ENABLE_MM3D_PRESENTATION
        if(written) {
            TraceCameraWrite(vaddr, std::uint32_t(value));
        }
#endif
        return written;
    }
    bool MemoryWriteExclusive64(u32 vaddr, u64 value, u64 expected) override {
        const bool written = memory.WriteExclusive64(vaddr, value, expected);
#ifdef ENABLE_MM3D_PRESENTATION
        if(written) {
            TraceCameraWrite(vaddr, std::uint32_t(value));
            TraceCameraWrite(vaddr + 4, std::uint32_t(value >> 32));
        }
#endif
        return written;
    }

    void InterpreterFallback(VAddr pc, std::size_t num_instructions) override {
        // Should never happen.
        UNREACHABLE_MSG("InterpeterFallback reached with pc = 0x{:08x}, code = 0x{:08x}, num = {}",
                        pc, MemoryReadCode(pc).value(), num_instructions);
    }

    void CallSVC(std::uint32_t swi) override {
#ifdef ENABLE_MM3D_PRESENTATION
        if (swi >= MM3D::NotebookPopups::SVC &&
            swi < MM3D::NotebookPopups::SVC + MM3D::NotebookPopups::sites.size() &&
            MM3D::NotebookPopups::enabled) {
            MM3D::NotebookPopups::Dispatch(memory, parent.jit->Regs(), parent.jit->ExtRegs(),
                                          swi - MM3D::NotebookPopups::SVC,
                                          parent.system.CoreTiming().GetGlobalTimeUs().count());
            return;
        }
        static_assert(MM3D::NativeMenuRate::FirstSVC + MM3D::NativeMenuRate::Sites.size() <=
                      MM3D::ShopCursor::FirstSVC);
        // ScreenShrink's guard redirects the guest PC. It must never handle knockback.
        static_assert(MM3D::Difficulty::QuickSpinSVC < MM3D::Difficulty::KnockbackSVC &&
                      MM3D::Difficulty::KnockbackSVC < MM3D::ScreenShrink::SVC &&
                      MM3D::ScreenShrink::GuardSVC < MM3D::Difficulty::DefenseSVC);
        static_assert(MM3D::ThirdPersonAim::MoveSVC < MM3D::ThirdPersonAim::TargetSVC &&
                      MM3D::ThirdPersonAim::TargetSVC < MM3D::ThirdPersonAim::RecenterSVC &&
                      MM3D::ThirdPersonAim::RecenterSVC < MM3D::AimReticle::ReleaseSVC);
        static_assert(MM3D::BottleHealing::FirstSVC + MM3D::BottleHealing::PCs.size() <=
                      MM3D::StickControls::PadSVC && MM3D::StickControls::PadSVC < MM3D::StickControls::MapSVC);
        if (swi >= MM3D::NativeMenuRate::FirstSVC &&
            swi < MM3D::NativeMenuRate::FirstSVC + MM3D::NativeMenuRate::Sites.size()) {
            if(swi==MM3D::NativeMenuRate::FirstSVC+MM3D::NativeMenuRate::Deadline) {
                MM3D::GameControls::Update(memory);
                // DayTelop can leave gameplay without another Play_Draw or HUD pass.
                if (MM3D::ScreenShrink::presentation_scale.load() == 0.f) {
                    struct Guest {
                        Memory::MemorySystem& memory;
                        auto Read(u32 at) { return memory.Read32OrNullopt(at); }
                    } guest{memory};
                    MM3D::ScreenShrink::Update(guest);
                }
            }
            MM3D::NativeMenuRate::Execute(swi - MM3D::NativeMenuRate::FirstSVC, memory,
                                          parent.jit->Regs(), parent.jit->ExtRegs(), file_select_hook.active);
            return;
        }
        if(swi==MM3D::PlayerHud::ActionOpacityASVC || swi==MM3D::PlayerHud::ActionOpacityBSVC) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            MM3D::PlayerHud::ApplyActionOpacity(guest,swi==MM3D::PlayerHud::ActionOpacityASVC,
                                                parent.jit->Regs(),parent.jit->ExtRegs());
            return;
        }
        if(swi==MM3D::PlayerHud::RupeeWalletSVC) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            const auto& regs=parent.jit->Regs();
            parent.jit->ExtRegs()[0]=regs[1]; // displaced VMOV s0,r1
            MM3D::PlayerHud::UpdateRupeeColumns(guest,regs[5],regs[1],MM3D::PlayerHud::rupee_leading_zeros.load());
            return;
        }
        if(swi==MM3D::PlayerHud::CarrotVisibilitySVC) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            MM3D::PlayerHud::UpdateCarrotVisibility(guest,parent.jit->Regs());
            return;
        }
        if(swi==MM3D::PlayerHud::FadeStepSVC) {
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& regs=parent.jit->Regs();
            regs[11]=0; // displaced MOV fp,#0
            const float map_step=MM3D::PlayerHud::ApplyFadeSteps(guest,regs[6],regs[5]!=0,parent.jit->ExtRegs());
            minimap_hook.UpdateNoticeFade(regs[6],map_step);
            return;
        }
        if(swi==MM3D::ShowPictograph::PhotoStepSVC) {
            struct Guest {Memory::MemorySystem& memory;
                auto Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}
            } guest{memory};
            const auto& regs=parent.jit->Regs();
            auto& fp=parent.jit->ExtRegs();
            fp[0]=pictograph_hook.LayoutStep(guest,regs[5],regs[0],fp[16],
                parent.system.CoreTiming().GetGlobalTimeUs().count());
            return;
        }
        if (swi == MM3D::VisibilityDepth::FirstSVC || swi == MM3D::VisibilityDepth::FirstSVC + 1) {
            auto& regs = parent.jit->Regs();
            const bool enabled = MM3D::CameraMidpoint::enabled.load();
            const auto generation = MM3D::CameraMidpoint::generation.load();
            if (swi == MM3D::VisibilityDepth::FirstSVC) {
                struct CodeMemory { Memory::MemorySystem& memory;
                    std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                } code{memory};
                visibility_depth_hook.Begin(code, enabled, MM3D::guest_frames.load(), generation);
                regs[0] = 0; // displaced MOV r0,#0; flags unchanged
            } else {
                const auto cached = visibility_depth_hook.Read(regs[2], regs[0], enabled, generation);
                if (cached) regs[0] = *cached;
                else {
                    const u32 address = regs[2] + (regs[0] << 2);
                    MM3D::InterpolationPerformance::GuestReadScope origin{
                        address, MM3D::VisibilityDepth::LoadPC, regs[14]};
                    regs[0] = memory.Read32(address); // exact displaced LDR on every fallback
                }
            }
            return;
        }
        if(swi==MM3D::ScreenShrink::GuardSVC) {
            auto& regs=parent.jit->Regs();
            regs[15]=MM3D::ScreenShrink::Guard(regs[5],regs[0],parent.jit->Cpsr(),regs[3]);
            return;
        }
        if(swi==MM3D::ScreenShrink::SVC) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}
            } guest{memory};
            MM3D::ScreenShrink::Store(guest,parent.jit->Regs()[0],parent.jit->ExtRegs()[0],
                MM3D::Widescreen::supported_layout.load());
            return;
        }

        if(swi>=MM3D::ClassicSaving::FirstSVC&&swi<MM3D::ClassicSaving::FirstSVC+MM3D::ClassicSaving::Sites.size()) {
            struct GuestMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            struct Service {
                GuestMemory& guest;
                MM3D::RewardHistory LoadRewards(unsigned slot) {
                    return MM3D::ClassicSaving::LoadRewards(slot);
                }
                void SaveRewards(const MM3D::RewardHistory& history) {
                    if (!MM3D::ClassicSaving::SaveRewards(history))
                        LOG_WARNING(Core_ARM11, "Could not store reward history for slot {}", history.slot);
                }
                void PrefetchPictograph(u32 save){MM3D::PhotoCapture::PreloadSavedPhoto(guest,save);}
                bool Begin(unsigned slot,MM3D::ClassicSaving::Kind kind){return MM3D::ClassicSaving::BeginWrite(slot,kind);}
                bool Finish(unsigned slot,MM3D::ClassicSaving::Kind kind){return MM3D::ClassicSaving::FinishWrite(slot,kind);}
                void Copy(unsigned source,unsigned destination) {
                    if (!MM3D::ClassicSaving::CopySlot(source,destination))
                        LOG_ERROR(Core_ARM11, "Classic save copy failed: {}", MM3D::ClassicSaving::Status());
                }
                void Load(unsigned slot,std::span<const std::uint8_t> bytes){MM3D::ClassicSaving::Resume(slot,bytes);}
            } service{guest};
            const bool trace_return=swi==MM3D::ClassicSaving::FirstSVC+17&&MM3D::ClassicSaving::ResumeNoticeArmed();
            const bool trace_return_finish=swi==MM3D::ClassicSaving::FirstSVC+16&&classic_save_hook.returning.player&&parent.jit->Regs()[0]==2;
            if(swi==MM3D::ClassicSaving::FirstSVC+19&&
               (MM3D::ClassicSaving::ResumeNoticeArmed()||classic_save_hook.returning.player)) {
                const auto& r=parent.jit->Regs();
                const u32 height=(guest.Read(r[0]).value_or(0)>>8)&255;
                const bool hidden=classic_save_hook.returning.HideFocusBars(guest);
                const u32 state=height|(hidden?0x100:0)|(MM3D::ClassicSaving::ResumeNoticeArmed()?0x200:0);
                static u32 last_state=~0u;
                if(state!=last_state) {
                    last_state=state;
                    LOG_INFO(Core_ARM11,"Classic owl return bars: height={} hidden={} pending={}",
                             height,hidden,MM3D::ClassicSaving::ResumeNoticeArmed());
                }
            }
            if (swi == MM3D::ClassicSaving::FirstSVC + 2) {
                MM3D::ClassicFairies::PrepareSave(guest, parent.jit->Regs()[0]);
            }
            classic_save_hook.Handle(guest,parent.jit->Regs(),swi-MM3D::ClassicSaving::FirstSVC,
                                     service, &parent.jit->ExtRegs()[0]);
            if(trace_return&&!MM3D::ClassicSaving::ResumeNoticeArmed())
                LOG_INFO(Core_ARM11,"Classic owl return: {}",classic_save_hook.returning.player?"native conversation started before idle input":"unsupported message resource; notice skipped");
            if(trace_return_finish)LOG_INFO(Core_ARM11,"Classic owl return: native conversation finished; movement released");
            if(MM3D::ClassicSaving::enabled && swi<=MM3D::ClassicSaving::FirstSVC+1) {
                const auto& regs=parent.jit->Regs();
                const u32 ctx=regs[4];
                const u32 status=guest.Read(ctx+0x180).value_or(~0u);
                static u32 last_ctx=0,last_status=~0u;
                if(ctx!=last_ctx||status!=last_status) {
                    last_ctx=ctx;last_status=status;
                    LOG_INFO(Core_ARM11,"Classic cycle trace: ctx={:08x} state={:08x} status={} window={:08x} captured={:08x}",
                        ctx,guest.Read(ctx+0x13c).value_or(0),status,
                        guest.Read(ctx+0x174).value_or(0),classic_save_hook.cycle);
                }
            }
            return;
        }
        if(swi>=MM3D::ShopCursor::FirstSVC && swi<=MM3D::ShopCursor::FirstSVC+9) {
            namespace Shop=MM3D::ShopCursor;
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            const auto site=swi-Shop::FirstSVC;
            const auto frame=MM3D::guest_frames.load();
            if(site==9) {
                Shop::CaptureMatrix(guest,r[7],r[4],r[13],frame);
                r[0]=memory.Read32(r[7]+4*r[4]);
            } else {
                std::scoped_lock lock(Shop::input_mutex);
                const auto tick=parent.system.CoreTiming().GetTicks();
                if(site==0) {
                    Shop::input.Drawn(guest,r,frame,MM3D::LinkPoseCapture::interpolation_generation.load(),tick);
                    // Displaced CMP r3,#0 sets C, clears V, and derives N/Z from r3.
                    parent.jit->SetCpsr((parent.jit->Cpsr()&0x0fffffff)|0x20000000|
                        (r[3]&0x80000000)|(r[3]?0:0x40000000));
                } else {
                    const unsigned owner=(site-1)/2;
                    parent.jit->ExtRegs()[0]=Shop::input.Axis(guest,owner,(site-1)%2,r[4],
                        r[Shop::Shelves[owner].play_reg],frame);
                }
            }
            return;
        }
        if(swi==MM3D::StickControls::PadSVC || swi==MM3D::StickControls::MapSVC ||
           swi==MM3D::StickControls::FireSVC || swi==MM3D::StickControls::DeadzoneSVC ||
           swi==MM3D::StickControls::FinTargetSVC || swi==MM3D::StickControls::FinCatchSVC ||
           swi==MM3D::StickControls::FinHoldSVC) {
            struct GuestMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            if(swi==MM3D::StickControls::PadSVC) {
                stick_controls_hook.Pad(guest,r);
                MM3D::SimpleCheats::MoonJump(guest);
            }
            else if(swi==MM3D::StickControls::FinTargetSVC) stick_controls_hook.fins.TargetInput(guest,r);
            else if(swi==MM3D::StickControls::FinHoldSVC) stick_controls_hook.fins.HoldInput(r);
            else if(swi==MM3D::StickControls::FinCatchSVC) stick_controls_hook.fins.CatchInput(guest,r);
            else if(swi==MM3D::StickControls::FireSVC) stick_controls_hook.Fire(guest,r);
            else if(swi==MM3D::StickControls::DeadzoneSVC) MM3D::StickControls::ApplyDeadzones(guest,r);
            else stick_controls_hook.Map(guest,r);
            return;
        }
        if(swi==MM3D::MinimapShortcut::SVC) {
            struct GuestMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            MM3D::MinimapShortcut::Handle(guest,parent.jit->Regs());
            return;
        }
        if (swi == MM3D::BottleHealing::TempleSVC ||
            (swi >= MM3D::BottleHealing::FirstSVC &&
             swi < MM3D::BottleHealing::FirstSVC + MM3D::BottleHealing::PCs.size())) {
            struct GuestMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            if (swi == MM3D::BottleHealing::TempleSVC) {
                MM3D::BottleHealing::ApplyTemple(guest, parent.jit->Regs(),
                                                MM3D::BottleHealing::temple_fairy_hearts.load());
                return;
            }
            MM3D::BottleHealing::Apply(guest,parent.jit->Regs(),swi-MM3D::BottleHealing::FirstSVC,
                MM3D::BottleHealing::red_hearts.load(),MM3D::BottleHealing::blue_hearts.load(),
                MM3D::BottleHealing::fairy_hearts.load());
            return;
        }
        if(swi==MM3D::DeathPenalties::FirstSVC||swi==MM3D::DeathPenalties::FirstSVC+1||
           swi==MM3D::DeathPenalties::SceneSoundSVC) {
            struct GuestMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            if(swi==MM3D::DeathPenalties::FirstSVC)
                MM3D::DeathPenalties::Death(guest,parent.jit->Regs(),MM3D::DeathPenalties::lose_rupees.load());
            else if(swi==MM3D::DeathPenalties::FirstSVC+1)
                MM3D::DeathPenalties::Continue(guest,parent.jit->Regs(),MM3D::DeathPenalties::world_ends.load(),
                    MM3D::DeathPenalties::hours_lost.load(),&death_respawn_sound);
            else
                death_respawn_sound.SceneInit(guest,parent.jit->Regs());
            return;
        }
        if(swi>=MM3D::FastTime::FirstSVC&&swi<MM3D::FastTime::FirstSVC+MM3D::FastTime::Hooks.size()) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            MM3D::FastTime::Update(guest,parent.jit->Regs(),swi,MM3D::FastTime::enabled.load(),
                                   MM3D::FastTime::stop_in_dungeons.load());
            return;
        }
        if (swi == MM3D::TownShootingGallery::StartSVC || swi == MM3D::TownShootingGallery::WaveSVC ||
            swi == MM3D::TownShootingGallery::LayoutSVC) {
            struct Guest {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
                void Write16(u32 at, u16 value) { memory.Write16(at, value); }
            } guest{memory};
            town_gallery_hook.Handle(guest, parent.jit->Regs(), swi, MM3D::SimpleCheats::one_town_hit);
            return;
        }
        if (swi >= MM3D::ClassicSpiderHouse::SelectSVC && swi <= MM3D::ClassicSpiderHouse::DetailIconSVC &&
            MM3D::ClassicSpiderHouse::enabled) {
            MM3D::ClassicSpiderHouse::Handle(memory, parent.jit->Regs(), swi, classic_save_hook.rewards);
            return;
        }
        if ((swi == MM3D::ClassicTatl::PromptSVC || swi == MM3D::ClassicTatl::QueueSVC) &&
            MM3D::ClassicTatl::enabled) {
            MM3D::ClassicTatl::Handle(memory, parent.jit->Regs(), swi);
            return;
        }
        if (swi >= MM3D::ClassicDekuShrine::FirstSVC &&
            swi < MM3D::ClassicDekuShrine::FirstSVC + MM3D::ClassicDekuShrine::Count) {
            MM3D::ClassicDekuShrine::Handle(memory, parent.jit->Regs(), parent.jit->ExtRegs(),
                                          swi - MM3D::ClassicDekuShrine::FirstSVC);
            return;
        }
        if (swi == MM3D::ClassicBossWarps::SVC) {
            MM3D::ClassicBossWarps::Handle(memory, parent.jit->Regs());
            return;
        }
        if (swi == MM3D::ClassicOctoroks::ModelSVC || swi == MM3D::ClassicOctoroks::SparklesSVC) {
            MM3D::ClassicOctoroks::Handle(memory, parent.jit->Regs(), swi);
            return;
        }
        if (swi == MM3D::SwordsmanSchool::SVC) {
            MM3D::SwordsmanSchool::Handle(memory, parent.jit->Regs());
            return;
        }
        if (swi == MM3D::SwampShootingGallery::SVC) {
            MM3D::SwampShootingGallery::Handle(parent.jit->Regs());
            return;
        }
        if (swi == MM3D::SpiritHouse::SVC) {
            MM3D::SpiritHouse::Handle(parent.jit->Regs());
            return;
        }
        if (swi >= MM3D::DoggyRacetrack::FirstSVC &&
            swi < MM3D::DoggyRacetrack::FirstSVC + MM3D::DoggyRacetrack::Sites.size()) {
            struct GuestMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } guest{memory};
            dog_race.Handle(guest, parent.jit->Regs(), swi - MM3D::DoggyRacetrack::FirstSVC);
            return;
        }
        if (swi == MM3D::TreasureChestShop::SVC) {
            MM3D::TreasureChestShop::Handle(parent.jit->Regs());
            return;
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (swi == MM3D::BeaverRace::Timing::FinishSVC ||
            swi == MM3D::BeaverRace::Timing::TimeoutSVC) {
            auto& regs = parent.jit->Regs();
            const bool won = (regs[0] & 1) != 0;
            regs[0] = memory.Read16(regs[5] + 232); // displaced LDRH
            beaver_timing.Record(beaver_report, memory.Read32(MM3D::BeaverRace::Limit),
                                 memory.Read32(MM3D::BeaverRace::Remaining), swi, won);
            return;
        }
#endif
        if (swi == MM3D::BeaverRace::TimerSVC) {
            auto& regs = parent.jit->Regs();
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            const auto standard = regs[1];
#endif
            beaver_race.StartRace(regs, memory.Read16(MM3D::BeaverRace::RingCount));
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (beaver_report.is_open())
                beaver_timing.Begin(beaver_report, beaver_race.rings, standard, beaver_race.initial != 0);
#endif
            return;
        }
        if (swi == MM3D::BeaverRace::RingSVC) {
            struct Guest {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (beaver_timing.target &&
                guest.Read(MM3D::BeaverRace::Entrance) == MM3D::BeaverRace::RaceStart &&
                (guest.Read(MM3D::BeaverRace::State).value_or(0) & 255) == 4)
                beaver_timing.Record(beaver_report, memory.Read32(MM3D::BeaverRace::Limit),
                                     memory.Read32(MM3D::BeaverRace::Remaining));
#endif
            beaver_race.PassRing(guest, parent.jit->Regs());
            return;
        }
        if (swi == MM3D::Fisherman::ScoreSVC) {
            MM3D::Fisherman::HandleScore(parent.jit->Regs());
            return;
        }
        if (swi == MM3D::Fisherman::AirSVC) {
            fisherman_jump.Update(parent.jit->Regs(),
                [&](u32 at) { return memory.Read32OrNullopt(at); }, MM3D::Fisherman::Roll);
            return;
        }
        if (swi == MM3D::Fisherman::TimerSVC) {
            fisherman_jump = {};
            parent.jit->Regs()[1] = MM3D::Fisherman::enabled.load() ? 60 : 120;
            return;
        }
        if (swi == MM3D::Fisherman::LandingSVC) {
            MM3D::Fisherman::HandleLanding(parent.jit->Regs(),
                [&](u32 at) { return memory.Read32OrNullopt(at); }, MM3D::Fisherman::Roll);
            return;
        }
        if (swi == MM3D::RomaniRanch::MarkerSVC) {
            auto& regs = parent.jit->Regs();
            const bool hard = MM3D::RomaniRanch::enabled.load();
            const u32 params = hard ? memory.Read32OrNullopt(regs[4] + 0x1c).value_or(0) : 0;
            regs[15] = MM3D::RomaniRanch::MarkerTarget(regs[15], params, hard);
            return;
        }
        if (swi == MM3D::RomaniRanch::RateSVC) {
            parent.jit->ExtRegs()[1] = MM3D::RomaniRanch::ProgressRate(MM3D::RomaniRanch::enabled.load());
            return;
        }
        if (swi == MM3D::RomaniRanch::DeadlineSVC) {
            auto& regs = parent.jit->Regs();
            regs[0] = MM3D::RomaniRanch::ArrivalDeadline(regs[1], MM3D::RomaniRanch::enabled.load());
            return;
        }
        if (swi >= MM3D::HoneyDarling::FirstSVC &&
            swi < MM3D::HoneyDarling::FirstSVC + MM3D::HoneyDarling::Sites.size()) {
            MM3D::HoneyDarling::Handle(parent.jit->Regs(), swi - MM3D::HoneyDarling::FirstSVC);
            return;
        }
        if (swi >= MM3D::KoumeTargets::FirstSVC &&
            swi < MM3D::KoumeTargets::FirstSVC + MM3D::KoumeTargets::Sites.size()) {
            struct GuestMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
            koume_targets_hook.Handle(guest, parent.jit->Regs(), swi - MM3D::KoumeTargets::FirstSVC);
            return;
        }
        if (swi >= MM3D::DekuPlayground::FirstSVC &&
            swi < MM3D::DekuPlayground::FirstSVC + MM3D::DekuPlayground::Sites.size()) {
            struct GuestMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
            MM3D::DekuPlayground::Handle(guest, parent.jit->Regs(), parent.jit->ExtRegs(),
                                         swi - MM3D::DekuPlayground::FirstSVC);
            return;
        }
        if (swi >= MM3D::ClassicBomberGlide::FirstSVC &&
            swi < MM3D::ClassicBomberGlide::FirstSVC + std::size(MM3D::ClassicBomberGlide::Sites)) {
            MM3D::ClassicBomberGlide::Handle(memory, parent.jit->Regs(), parent.jit->ExtRegs(),
                                             swi - MM3D::ClassicBomberGlide::FirstSVC);
            return;
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (swi >= MM3D::HoldUpPreview::FirstSVC &&
            swi < MM3D::HoldUpPreview::FirstSVC + MM3D::HoldUpPreview::Sites.size()) {
            if (ocarina_preview && swi == MM3D::HoldUpPreview::FirstSVC &&
                MM3D::OcarinaPreview::Start(memory, parent.jit->Regs())) {
                ocarina_preview = false;
                return;
            }
            namespace Preview = MM3D::HoldUpPreview;
            const auto site = swi - Preview::FirstSVC;
            const auto frame = MM3D::guest_frames.load();
            const auto* item = hold_up_preview.item;
            const auto start = hold_up_preview.started;
            const bool textbox = hold_up_preview.textbox;
            hold_up_preview.Handle(memory, parent.jit->Regs(), parent.jit->ExtRegs(), site, frame);
            if (!textbox && hold_up_preview.textbox) {
                LOG_INFO(Core_ARM11, "Item preview '{}' opened pickup text after {} frames",
                         hold_up_preview.item->name, frame - start);
            }
            if (item && !hold_up_preview.item) {
                const auto result = Preview::phase.load();
                if (result == Preview::Phase::Blocked || result == Preview::Phase::NoModel) {
                    LOG_WARNING(Core_ARM11, "Item preview '{}' ended after {} frames ({})",
                                item->name, frame - start,
                                result == Preview::Phase::Blocked ? "returned to idle" :
                                textbox ? "no model" : "no textbox");
                }
            }
            return;
        }
#endif
        if (swi >= MM3D::ClassicKoume::FirstSVC &&
            swi < MM3D::ClassicKoume::FirstSVC + std::size(MM3D::ClassicKoume::Sites)) {
            classic_koume_hook.Handle(memory, parent.jit->Regs(), swi - MM3D::ClassicKoume::FirstSVC,
                                      classic_save_hook.rewards);
            return;
        }
        if (swi == MM3D::RepeatChests::OfferSVC || swi == MM3D::RepeatChests::OpenSVC) {
            struct GuestMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            MM3D::RepeatChests::Handle(guest, parent.jit->Regs(), swi, classic_save_hook.rewards);
            return;
        }
        if (swi == MM3D::Difficulty::LightArrowSVC) {
            parent.jit->Regs()[4] = MM3D::Difficulty::LightArrowDrop();
            return;
        }
        if (swi == MM3D::Difficulty::SpawnSVC || swi == MM3D::CuriosityShop::OfferSVC ||
            swi == MM3D::CuriosityShop::DialogueSVC || swi == MM3D::CuriosityShop::AcceptSVC) {
            struct GuestMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            if (swi == MM3D::Difficulty::SpawnSVC)
                MM3D::Difficulty::Spawn(guest, parent.jit->Regs());
            else
                MM3D::CuriosityShop::Handle(guest, parent.jit->Regs(), swi);
            return;
        }
        if(swi>=MM3D::VegetationDrawDistance::FirstSVC&&swi<MM3D::VegetationDrawDistance::FirstSVC+MM3D::VegetationDrawDistance::Hooks.size()) {
            struct GuestMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            MM3D::VegetationDrawDistance::Load(guest,swi-MM3D::VegetationDrawDistance::FirstSVC,
                parent.jit->Regs(),parent.jit->ExtRegs(),MM3D::PropDrawDistance::multiplier.load());
            return;
        }
        if(swi>=MM3D::PropDrawDistance::FirstSVC&&swi<MM3D::PropDrawDistance::FirstSVC+MM3D::PropDrawDistance::Hooks.size()) {
            MM3D::PropDrawDistance::Load(swi-MM3D::PropDrawDistance::FirstSVC,parent.jit->Regs(),
                parent.jit->ExtRegs(),MM3D::PropDrawDistance::multiplier.load());
            return;
        }
        if(swi==MM3D::ActorDrawDistance::SVC) {
            struct GuestMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& ext=parent.jit->ExtRegs();
            ext[0]=MM3D::ActorDrawDistance::Apply(guest,parent.jit->Regs()[4],ext[16],
                                               MM3D::ActorDrawDistance::multiplier.load());
            ext[0]=MM3D::PropDrawDistance::Apply(guest,parent.jit->Regs()[4],ext[0],
                                              MM3D::PropDrawDistance::multiplier.load());
            return;
        }
        if (swi >= MM3D::MagicConsumption::FirstSVC && swi < MM3D::MagicConsumption::EndSVC) {
            const auto& site = MM3D::MagicConsumption::Sites[swi - MM3D::MagicConsumption::FirstSVC];
            const bool infinite = MM3D::SimpleCheats::continuous.load() & MM3D::SimpleCheats::InfiniteMagicMask;
            magic_drain.Apply(site.op, memory, parent.jit->Regs(),
                              MM3D::MagicConsumption::multiplier.load(), infinite);
            return;
        }
        if (swi >= MM3D::SwordDamage::FirstSVC &&
            swi < MM3D::SwordDamage::FirstSVC + MM3D::SwordDamage::Sites.size()) {
            MM3D::SwordDamage::Handle(memory, parent.jit->Regs(), swi - MM3D::SwordDamage::FirstSVC);
            return;
        }
        if (swi == MM3D::Difficulty::QuickSpinSVC) {
            auto& regs = parent.jit->Regs();
            regs[0] = MM3D::Difficulty::SpinParameters(
                regs[0], regs[7], regs[6] != 0, MM3D::Difficulty::quick_spin_magic_units.load());
            return;
        }
        if(swi==MM3D::Difficulty::DefenseSVC) {
            auto& regs=parent.jit->Regs();
            regs[4]=MM3D::Difficulty::DefenseDelta(regs[4],regs[1],parent.jit->Cpsr(),
                MM3D::Difficulty::weaker_enhanced_defense.load());
            return; // MOV without S: preserve CPSR and all other registers.
        }
        if(swi==MM3D::Difficulty::KnockbackSVC || swi==MM3D::Difficulty::SVC) {
            auto& regs=parent.jit->Regs();
            struct GuestMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            const auto frame = MM3D::guest_frames.load();
            if (swi == MM3D::Difficulty::KnockbackSVC) {
                scripted_hit.Observe(guest,regs,frame);
                return;
            }
            const int multiplier = MM3D::Difficulty::DamageMultiplier(guest, regs[13], regs[4], &scripted_hit, frame);
            regs[2] = MM3D::Difficulty::ApplyDamage(regs[2], regs[4], multiplier);
            return; // displaced ADD does not alter CPSR or the other registers
        }
        if(swi==MM3D::NativeStartup::FirstSVC||swi==MM3D::NativeStartup::FirstSVC+1) {
            struct TitleMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            if(swi==MM3D::NativeStartup::FirstSVC) {
                startup_hook.Enter(guest,regs[0]);
                link_pose_hook.Enter(guest,regs[0]);regs[5]=regs[0];
            } else {
                startup_hook.Matrix(guest,regs[5],regs[4]);
                link_pose_hook.MatrixBuilt(guest,regs[5],regs[4],MM3D::guest_frames.load());
                regs[0]=memory.Read32(regs[5]+0xc);
            }
            return;
        }
        if(swi>=MM3D::ItemPreview::FirstSVC && swi<MM3D::ItemPreview::FirstSVC+MM3D::ItemPreview::PCs.size()) {
            struct PreviewMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at,u32 value) { memory.Write32(at,value); }
            } guest{memory};
            auto& regs=parent.jit->Regs();
            switch(swi-MM3D::ItemPreview::FirstSVC) {
            case 0:
                item_preview_hook.Enter(guest,regs[0],regs[1]);
                // Shared Items/Masks entry runs after the complete icon array is built.
                inventory_hook.Capture(guest,regs[0]);
                regs[4]=regs[0]; break;
            case 1: item_preview_hook.Leave(regs[0]); regs[4]=regs[0]; break;
            case 2: item_preview_hook.ModelFrame(regs[0]); dungeon_map_hook.ModelFrame(guest,regs[0]); regs[4]=regs[0]; break;
            case 3: item_preview_hook.ModelBegin(guest,regs[4],regs[6]); dungeon_map_hook.preview.ModelBegin(guest,regs[4],regs[6]); regs[1]=regs[6]; break;
            case 4:
                dungeon_map_hook.preview.ModelEnd(guest); item_preview_hook.ModelEnd(guest);
                if(MM3D::DungeonMap::HideWorldItemModel(guest,regs[4]))
                    regs[15]=MM3D::ItemPreview::NextModel; // continue native slot loop
                break; // displaced NOP
            case 5:
                item_preview_hook.EnterGear(guest,regs[0],regs[1]);
                inventory_hook.CaptureGear(guest,regs[0]);
                regs[4]=regs[0]; break;
            case 6:
                // This shared Gear Close instruction is dispatched through
                // ItemPreview first; release the backdrop's owned pause bit too.
                menu_backdrop.Release(guest);
                item_preview_hook.Leave(regs[0]);
                if(inventory_hook.gear_page==regs[0]) inventory_hook.Capture(guest,0);
                regs[5]=regs[0]; break;
            }
            return;
        }
        if(swi>=MM3D::ScheduleRows::FirstSVC && swi<=MM3D::ScheduleRows::FirstSVC+2) {
            struct RowMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            if(swi==MM3D::ScheduleRows::FirstSVC) {
                notebook_hook.schedule_rows.Enter(guest,regs[0]);regs[4]=regs[0];
            } else if(swi==MM3D::ScheduleRows::FirstSVC+2) {
                if(!notebook_hook.schedule_rows.PlaceAlarm(regs[4],static_cast<int32_t>(regs[0]),
                        static_cast<int32_t>(regs[5]),MM3D::NativeNotebook::enabled))
                    regs[15]=0x5ac124;
            } else {
                regs[1]=0; // Native stop/reset path for Schedule vertical scrolling.
                regs[2]=0; // Displaced MOV r2,#0.
            }
            return;
        }
        if(swi==MM3D::NotebookRows::RefreshPageSVC || swi==MM3D::NotebookRows::CloseStartSVC) {
            struct RowMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            if(swi==MM3D::NotebookRows::CloseStartSVC) {
                auto& fp=parent.jit->ExtRegs();
                fp[0]=MM3D::NotebookRows::CloseStartFrame(guest,parent.jit->Regs()[0],fp[16]);
                return;
            }
            notebook_hook.row_window.RefreshPage(guest,parent.jit->Regs(),parent.jit->ExtRegs()[0],
                MM3D::NativeNotebook::enabled && MM3D::NotebookRows::enabled);
            return;
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (swi == MM3D::NotebookRows::IdleSVC || swi == MM3D::NotebookRows::AcknowledgeSVC) {
            struct RowMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
            } guest{memory};
            auto& regs = parent.jit->Regs();
            auto& rows = notebook_hook.row_window;
            if (swi == MM3D::NotebookRows::IdleSVC)
                rows.ReplayIdle(guest, regs, MM3D::NativeNotebook::enabled, MM3D::NotebookRows::Now());
            else
                rows.Acknowledge(guest, regs);
            return;
        }
#endif
        if(swi==MM3D::NotebookRows::SyncSVC) {
            struct RowMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            if(!(MM3D::NativeNotebook::enabled && MM3D::NotebookRows::Hook::SyncVerticalSelection(guest,regs)) &&
               notebook_hook.row_window.ImmediateScroll(guest,regs[0],regs[2],regs[3])) {
                regs[2]|=8; // Populate the changed window now.
                regs[3]=0; // Native reset path, without the deferred scroll animation.
            }
            regs[4]=regs[0];return;
        }
        if(swi==MM3D::NotebookRows::FirstSVC||swi==MM3D::NotebookRows::FirstSVC+1||
           swi==MM3D::NotebookRows::BindEndSVC||swi==MM3D::NotebookRows::MarkSVC) {
            struct RowMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            auto& rows=notebook_hook.row_window;
            if(swi==MM3D::NotebookRows::FirstSVC)rows.Bind(guest,regs,MM3D::NativeNotebook::enabled.load());
            else if(swi==MM3D::NotebookRows::BindEndSVC)rows.FinishBind(guest,regs,parent.jit->ExtRegs()[0]);
            else if(swi==MM3D::NotebookRows::MarkSVC) {
                // Inspecting the extra row must not acknowledge a quest.
                if (rows.CanMark(guest, regs[13])) {
                    regs[14]=MM3D::NotebookRows::MarkPC+4;regs[15]=0x5b4f9c;
                }
            }
            else {notebook_hook.row_window.Leave(guest);regs[0]=regs[4];}
            return;
        }
        if(swi==MM3D::NativeNotebook::MapInputSVC||swi==0xffffd3) {
            struct NotebookMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);} } guest{memory};
            auto& regs=parent.jit->Regs();
            parent.jit->SetCpsr(swi==0xffffd3 ?
                MM3D::NativeNotebook::ScheduleInputFlags(guest,regs[4],regs[3],parent.jit->Cpsr()) :
                MM3D::NativeNotebook::MapInputFlags(guest,regs[4],regs[3],parent.jit->Cpsr(),regs[15]));
            return;
        }
        if(swi==MM3D::NativeNotebook::SVC) {
            struct NotebookMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);} } guest{memory};
            auto& regs=parent.jit->Regs();notebook_hook.Capture(guest,regs[0]);regs[4]=regs[0];return;
        }
        if(swi==MM3D::SongList::NavSVC){
            auto& r=parent.jit->Regs();
            if(MM3D::SongList::enabled&&song_hook.panel&&memory.Read32OrNullopt(r[4]+0x14)==std::optional<u32>(song_hook.panel)){
                auto context=memory.Read32OrNullopt(r[7]+4);
                auto input=context?memory.Read32OrNullopt(*context+0x16c):std::optional<u32>{};
                auto a=input?memory.Read32OrNullopt(*input+0x34):std::optional<u32>{};
                auto b=input?memory.Read32OrNullopt(*input+0x8c):std::optional<u32>{};
                auto flags=memory.Read32OrNullopt(r[5]+0x1f8),mask=memory.Read32OrNullopt(r[6]+0x1c);
                if(a&&b&&flags&&mask)r[2]=MM3D::SongList::Selection(r[1],*a|*b,(*flags&*mask)!=0,song_hook.return_column,song_hook.learned_scarecrow);
            }
            const u32 a=r[1],b=r[2],d=a-b;
            const u32 flags=(d&0x80000000u)|(d==0?0x40000000u:0)|(a>=b?0x20000000u:0)|(((a^b)&(a^d)&0x80000000u)>>3);
            parent.jit->SetCpsr((parent.jit->Cpsr()&0x0fffffffu)|flags);return;
        }
        if (swi == MM3D::SimpleCheats::DekuButler::SVC) {
            MM3D::SimpleCheats::DekuButler::Handle(memory, parent.jit->Regs());
            return;
        }
        if (swi == MM3D::SimpleCheats::RewardTests::BoatSVC ||
            swi == MM3D::SimpleCheats::RewardTests::ChestSVC) {
            MM3D::SimpleCheats::RewardTests::Handle(memory, parent.jit->Regs(), swi);
            return;
        }
        if (swi == MM3D::SimpleCheats::SpiderToken::SVC) {
            MM3D::SimpleCheats::SpiderToken::Handle(memory, parent.jit->Regs());
            return;
        }
        if (swi == MM3D::SimpleCheats::BomberCatch::SVC) {
            namespace Catch = MM3D::SimpleCheats::BomberCatch;
            auto& r = parent.jit->Regs();
            if (MM3D::SimpleCheats::one_bomber && r[4] == Catch::FlagsBase &&
                r[7] == Catch::OrderBase && r[5] == r[8] + 0xb00) {
                struct Guest {
                    Memory::MemorySystem& memory;
                    auto Read(u32 at) { return memory.Read32OrNullopt(at); }
                    void Write(u32 at, u32 value) { memory.Write32(at, value); }
                } guest{memory};
                Catch::PrepareLastCatch(guest, memory.Read8(Catch::Caught), memory.Read16(r[5] + 0xa4));
            }
            // Replay the displaced LDRSB even when the cheat is off.
            r[0] = static_cast<s8>(memory.Read8(r[7] + 0x7a));
            return;
        }
        if(swi==MM3D::BomberApproach::FirstSVC||swi==MM3D::BomberApproach::FirstSVC+1) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& r=parent.jit->Regs();
            const bool suppress = MM3D::BomberApproach::Suppress(guest, r[4]);
            if(swi==MM3D::BomberApproach::FirstSVC) {
                const auto original=static_cast<u32>(static_cast<s32>(static_cast<s16>(memory.Read16(r[5]+0x8c))));
                r[0]=MM3D::BomberApproach::State(original,suppress);
            } else if(suppress)r[15]=MM3D::BomberApproach::ResetPC;
            else r[1]=0xf;
            return;
        }
        if(swi==MM3D::OwlIntro::FirstSVC||swi==MM3D::OwlIntro::FirstSVC+1) {
            auto& r=parent.jit->Regs();
            if(swi==MM3D::OwlIntro::FirstSVC) {
                struct Guest {Memory::MemorySystem& memory;
                    auto Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
                MM3D::OwlIntro::Enter(r,MM3D::OwlSword::FeatherBlocked(guest,r[0],MM3D::ClassicSaving::enabled.load()));
            } else {
                r[0] = MM3D::OwlIntro::TatlFlags(memory.Read8(r[0] + 0x2d3),
                                                 MM3D::ClassicTatl::enabled.load());
            }
            return;
        }
        if(swi==MM3D::OwlSword::FirstSVC||swi==MM3D::OwlSword::FirstSVC+1||
           swi==MM3D::OwlSword::TriggerSVC||swi==MM3D::OwlSword::SpawnSVC||
           swi==MM3D::OwlSword::AcceptedSVC) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            if(swi==MM3D::OwlSword::SpawnSVC) {
                MM3D::OwlSword::Spawn(guest,r,MM3D::ClassicSaving::enabled.load());
            }
            else if(swi==MM3D::OwlSword::TriggerSVC) {
                MM3D::OwlSword::StrikeTrigger(guest,r,MM3D::ClassicSaving::enabled.load());
            }
            else if(swi==MM3D::OwlSword::FirstSVC) {
                r[4]=r[0];
                const auto before=guest.Read(r[4]+0x28c);
                MM3D::OwlSword::Update(guest,r[4]);
                if(before!=guest.Read(r[4]+0x28c)) {
                    owl_trace_actor=r[4];owl_trace_play=r[1];owl_trace_ticks=0;
                    TraceOwlState("sword-hit");
                }
                if(owl_trace_actor==r[4]&&owl_trace_play==r[1]&&owl_trace_ticks<180) {
                    ++owl_trace_ticks;
                    if(owl_trace_ticks<=3||owl_trace_ticks%30==0)TraceOwlState("actor-update");
                }
            }
            else if (swi == MM3D::OwlSword::AcceptedSVC) {
                if (const auto pc = MM3D::OwlSword::AcceptedDestination(guest, r[4]))
                    r[15] = pc;
                else
                    r[0] = static_cast<u32>(static_cast<s16>(memory.Read16(r[4] + 0x1c))); // LDRSH
            }
            else if (!MM3D::OwlSword::PrepareOffer(guest, r[0], MM3D::ClassicSaving::enabled.load()))
                r[0] = 0;
            else {r[14]=MM3D::OwlSword::OfferPC+4;r[15]=0x3c322c;}
            return;
        }
        if(swi==MM3D::TatlReminders::SVC) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            r[4]=MM3D::TatlReminders::Request(guest,r[0],r[1]);return;
        }
        if(swi==MM3D::Music::SVC) {
            struct SoundMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 word){memory.Write32(at,word);}} guest{memory};
            const auto& regs=parent.jit->Regs();
            MM3D::Music::Store(guest,regs[4],regs[5],parent.jit->ExtRegs()[16]);return;
        }
        if(swi==MM3D::MenuSound::SVC || swi==MM3D::MenuSound::UpdateSVC || swi==MM3D::MenuSound::InventorySVC ||
           swi==MM3D::MenuSound::StartSVC || swi==MM3D::MenuSound::TextSVC || swi==MM3D::MenuSound::CloseVoiceSVC) {
            struct SoundMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            if(swi==MM3D::MenuSound::UpdateSVC) {
                if (!pause_popup.Update(guest,r,parent.jit->ExtRegs()))
                    menu_close_cue.AfterUpdate(guest,r);
            }
            else if(swi==MM3D::MenuSound::CloseVoiceSVC)MM3D::MenuSound::ResolveCloseVoice(guest,r);
            else if(swi==MM3D::MenuSound::TextSVC) {
                auto& rewind = classic_save_hook.popup;
                if (rewind.step == MM3D::ClassicSaving::RewindPopup::Step::Bound &&
                    rewind.page != MM3D::ClassicSaving::RewindPopup::Page::Saving)
                    rewind.message.TextArgument(guest, r);
                else
                    pause_popup.TextArgument(guest,r);
            }
            else if(swi==MM3D::MenuSound::InventorySVC)menu_close_cue.InventoryCall(guest,r);
            else if (swi == MM3D::MenuSound::StartSVC) {
                if (MM3D::NotebookPopups::enabled)
                    MM3D::NotebookPopups::Sound(r[6], r[1],
                        parent.system.CoreTiming().GetGlobalTimeUs().count());
                MM3D::MenuSound::StartOptionsForCue(guest, r);
            }
            else MM3D::MenuSound::Store(guest,menu_sound_context,r[4],r[0],r[13]);
            return;
        }
        if (swi >= MM3D::ClassicBombers::FirstSVC &&
            swi < MM3D::ClassicBombers::FirstSVC + std::size(MM3D::ClassicBombers::Sites)) {
            struct Guest {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                u8 Read8(u32 at) { return memory.Read8(at); }
                u16 Read16(u32 at) { return memory.Read16(at); }
                void Write8(u32 at, u8 value) { memory.Write8(at, value); }
                void Write16(u32 at, u16 value) { memory.Write16(at, value); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
            MM3D::ClassicBombers::Handle(guest, parent.jit->Regs(), parent.jit->ExtRegs(),
                                        swi - MM3D::ClassicBombers::FirstSVC);
            return;
        }
        if (swi >= MM3D::ClassicFairies::FirstSVC &&
            swi < MM3D::ClassicFairies::FirstSVC + std::size(MM3D::ClassicFairies::Sites)) {
            struct Guest {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
            classic_fairy_hook.Handle(guest, parent.jit->Regs(), swi - MM3D::ClassicFairies::FirstSVC);
            return;
        }
        if(swi>=MM3D::ClassicDoubleTime::FirstSVC&&swi<MM3D::ClassicDoubleTime::FirstSVC+MM3D::ClassicDoubleTime::Sites.size()) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            const auto site=swi-MM3D::ClassicDoubleTime::FirstSVC;
            const bool owned=classic_double_time_hook.target.has_value();
            auto& r=parent.jit->Regs();
            classic_double_time_hook.Handle(guest,r,site);
            if(site==0&&MM3D::ClassicDoubleTime::enabled.load())
                LOG_INFO(Core_ARM11,"Classic Double Time: dispatch PC={:08X}, question={}, message_data={:08X}",
                    r[15],classic_double_time_hook.target?int(classic_double_time_hook.target->question):-1,
                    classic_double_time_hook.message_data);
            else if(owned&&(site==2||site==3))
                LOG_INFO(Core_ARM11,"Classic Double Time: choice site={}, continuation={:08X}",site,r[15]);
            return;
        }
        if(swi>=MM3D::Prices::FirstSVC&&swi<MM3D::Prices::FirstSVC+MM3D::Prices::Sites.size()) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            MM3D::Prices::Execute(guest,parent.jit->Regs(),swi-MM3D::Prices::FirstSVC,MM3D::Prices::multiplier.load());
            return;
        }
        if(swi==MM3D::SingleScreenText::SVC) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            if (MM3D::ClassicBombers::status == MM3D::ClassicBombers::Status::Waiting || r[1] == 0x71c)
                MM3D::ClassicBombers::Message(
                    guest, r[0], r[1], MM3D::Translation::IncompatibleBomberPack(guest, r[0]));
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (MM3D::ClassicBombers::status == MM3D::ClassicBombers::Status::On &&
                (r[1] == MM3D::ClassicBombers::NotebookPickup || r[1] == 0x2163 ||
                 (r[1] >= 0x715 && r[1] <= 0x718) || r[1] == 0x735)) {
                LOG_INFO(Core_ARM11, "Classic Bombers handoff message lookup {:04X}", r[1]);
            }
#endif
            classic_fairy_hook.Message(guest, r[0]);
            const bool reward_note = r[1] == MM3D::ClassicKoume::CruiseText ||
                                     r[1] == MM3D::ClassicKoume::GraveText;
            const auto reward_language = reward_note && MM3D::Translation::Owns(guest, r[0])
                                             ? MM3D::FanText::mounted.load()
                                             : MM3D::FanText::Off;
            classic_koume_text.Message(guest, r[0], r[1], classic_save_hook.rewards, reward_language);
            if (MM3D::BeaverRaceText::IsRule(r[1])) {
                const auto fan = MM3D::Translation::Owns(guest, r[0])
                                     ? MM3D::FanText::mounted.load()
                                     : MM3D::FanText::Off;
                beaver_race_text.Message(guest, r[0], MM3D::BeaverRace::enabled.load(), fan);
            }
            if (r[1] == MM3D::DoggyRacetrackText::Sign || r[1] == MM3D::DoggyRacetrackText::Rules) {
                const auto fan = MM3D::Translation::Owns(guest, r[0])
                                     ? MM3D::FanText::mounted.load()
                                     : MM3D::FanText::Off;
                dog_race_text.Message(guest, r[0], MM3D::DoggyRacetrack::enabled.load(), fan);
            }
            if (r[1] == MM3D::DefenseText::Reward || r[1] == MM3D::DefenseText::Note) {
                const bool chinese = MM3D::FanText::mounted == MM3D::FanText::Chinese &&
                                     MM3D::Translation::Owns(guest, r[0]);
                defense_text.Message(guest, r[0], r[1], MM3D::Difficulty::weaker_enhanced_defense, chinese);
            }
            classic_double_time_hook.Message(guest,r[0],r[1]);
            MM3D::ClassicSaving::ObserveMessage(r[1]);
            r[1] = MM3D::ClassicBombers::LookupId(guest, r[0], r[1]);
            // Price selection recognizes exact original/translated message bytes.
            // Restore the score before selection, then edit the selected variant.
            if (r[1] == MM3D::FishermanText::Rules)
                MM3D::FishermanText::Message(guest, r[0], r[1], false);
            MM3D::SingleScreenText::Apply(guest,r[0],r[1]);
            if(MM3D::Prices::CodeMatches(guest))MM3D::Prices::Message(guest,r[0],r[1],MM3D::Prices::multiplier.load());
            if (r[1] == MM3D::FishermanText::Rules || r[1] == MM3D::FishermanText::Note)
                MM3D::FishermanText::Message(guest, r[0], r[1], MM3D::Fisherman::enabled.load());
            r[3]=memory.Read32(r[0]+4); // original LDR r3,[r0,#4]
            return;
        }
        if(swi>=MM3D::MenuBackdrop::FirstSVC&&swi<MM3D::MenuBackdrop::FirstSVC+MM3D::MenuBackdrop::PCs.size()) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}
                void Write8(u32 at,u8 value){memory.Write8(at,value);}
                void Write16(u32 at,u16 value){memory.Write16(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            switch(swi-MM3D::MenuBackdrop::FirstSVC) {
            case 0:
                menu_backdrop.Pause(guest,r[7],r[4],r[1],r[6]);
                LOG_INFO(Core_ARM11,"MM3D Gear backdrop: full_pause={} captured_scene={}",
                    (guest.Read(r[7]+0xaac).value_or(0)&0xffff)==3,menu_backdrop.Active(guest));
                break;
            case 1: case 2: menu_backdrop.Pause(guest,r[5],r[4],r[1],r[0]);break;
            case 3: menu_backdrop.Release(guest);r[5]=r[0];break;
            case 4: menu_backdrop.CloseMap(guest,r,menu_page_switch.KeepCapture(guest,MM3D::MenuBackdrop::Hook::Game(guest,r[1])+0x11010));break;
            case 5: menu_backdrop.GearImageImport(guest,r);break;
            case 6: menu_backdrop.FinishGearPhoto(guest,r);break;
            case 7: MM3D::MenuBackdrop::Hook::FinishCaptureSetup(guest,r[0],r[4],r[5]);break;
            }
            return;
        }
        if(swi>=MM3D::MenuMemory::FirstSVC&&swi<MM3D::MenuMemory::FirstSVC+MM3D::MenuMemory::PCs.size()) {
            struct Guest {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            if(swi==MM3D::MenuMemory::FirstSVC) {
                const bool notebook_open=MM3D::MenuBackdrop::Hook::PrepareNotebook(guest,r[1],r[0],r[2]);
                const u32 opening_page=r[1]==MM3D::MenuBackdrop::ScreenContext ?
                    MM3D::MenuBackdrop::Hook::PendingCapturePage(guest) : 0;
                inventory_hook.gameplay_items_open=opening_page==MM3D::MenuPageSwitch::ItemsVtable ? r[0] : 0;
                pause_world={};
                if(opening_page && !menu_backdrop.HasRetainedCapture() && MM3D::PauseCapture::backend.load() &&
                   MM3D::MenuBackdrop::ReadyPollCodeMatches(guest) && MM3D::PauseTextureUpload::CaptureWorkerMatches(guest)) {
                    pause_world.frame=MM3D::guest_frames.load();
                    pause_world.capture=MM3D::MenuBackdrop::Hook::Game(guest,r[1])+0x11010;
                    pause_world.target=r[0];
                }
                pause_open_trace.Prepare(guest,r[1],r[0],notebook_open);
                if(!menu_memory.Prepare(guest,r)&&
                   !(MM3D::MenuBackdrop::CodeMatches(guest)&&menu_backdrop.Prepare(guest,r))) {
                    r[15]=r[2]&~1u;
                    parent.jit->SetCpsr((parent.jit->Cpsr()&~0x20u)|((r[2]&1u)<<5));
                }
            } else if(swi==MM3D::MenuMemory::FirstSVC+1) {
                menu_memory.Ready(guest,r[4],menu_backdrop.PreparedReady(guest,r[4],r[0]));
                pause_open_trace.PollReady(guest,r[4]);
            } else if(swi==MM3D::MenuMemory::FirstSVC+3) {
                r[0]=memory.Read32(r[4]+12); // Original pending-page load.
                if(!AdvancePauseWorld(guest,r))MM3D::MenuBackdrop::Hook::FinishAtReadyPoll(guest,r);
            } else if(!(MM3D::MenuBackdrop::CodeMatches(guest)&&menu_backdrop.KeepGearCapture(guest,r[0],r[4],r[7])))
                menu_memory.GearOpenCapture(guest,r[0],r[6],r[4],r[7]);
            return;
        }
        if(swi>=MM3D::MenuPageSwitch::FirstSVC&&swi<MM3D::MenuPageSwitch::FirstSVC+MM3D::MenuPageSwitch::PCs.size()) {
            struct PageMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& r=parent.jit->Regs();
            switch(swi-MM3D::MenuPageSwitch::FirstSVC) {
            case 0:
                menu_sound_context=r[0];
                TraceMenuBackdrop(guest,0);
                menu_backdrop.Tick(guest);
                TraceMenuBackdrop(guest,1);
                if(MM3D::MenuMemory::CodeMatches(guest))menu_memory.Tick(guest,r[0]);
                menu_page_switch.Tick(guest,r[0],menu_backdrop.HasRetainedCapture()&&menu_backdrop.Active(guest));r[4]=r[0];break;
            case 1:
                r[14]=MM3D::MenuPageSwitch::PCs[1]+4;
                if(menu_page_switch.PairPending(guest,r[1]))r[0]=1;
                else {r[15]=r[2]&~1u;parent.jit->SetCpsr((parent.jit->Cpsr()&~0x20u)|((r[2]&1u)<<5));}
                break;
            case 2:
                if(menu_page_switch.FinishLayout(guest,r[0]))parent.jit->ExtRegs()[0]=std::bit_cast<u32>(10.f);
                r[4]=r[0];break;
            case 6: parent.jit->ExtRegs()[1]=MM3D::MenuBackdrop::CodeMatches(guest)&&menu_backdrop.Active(guest)?0:MM3D::MenuPageSwitch::GearBackdropAlpha();break;
            case 7:
                menu_page_switch.MapCloseSound(guest,r);
                if(r[0]==MM3D::MenuSound::CloseEffect && menu_close_cue.AlreadyPlayed(guest,r[7]))r[15]=r[14];
                break;
            default:
                if(swi==MM3D::MenuPageSwitch::FirstSVC+5&&
                   menu_backdrop.CloseGearPhoto(guest,r,menu_page_switch.KeepCapture(guest,r[0])))break;
                menu_page_switch.CaptureCall(guest,r,swi-MM3D::MenuPageSwitch::FirstSVC);break;
            }
            return;
        }
        if(swi>=MM3D::InventoryNavigation::FirstSVC&&swi<=MM3D::InventoryNavigation::FirstSVC+2) {
            struct NavMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();const bool vertical=swi==MM3D::InventoryNavigation::FirstSVC;
            if(swi==MM3D::InventoryNavigation::FirstSVC+2) {
                regs[2]|=regs[12];
                if(auto next=MM3D::InventoryNavigation::GearMove(guest,regs[0],regs[2])) {
                    const auto current=memory.Read8(regs[0]+0x195);
                    regs[2]=*next;regs[15]=*next==current?0x5a56e0:0x5a574c;
                }
                return;
            }
            if(MM3D::InventoryNavigation::PresentMove(guest,regs[4],regs[13],vertical,regs[5])||
               MM3D::InventoryNavigation::Move(guest,regs[4],regs[13],vertical,regs[5]))
                regs[15]=vertical?0x5a0eb0:0x5a14c0;
            else regs[1]=memory.Read8(regs[4]+(vertical?0x19:0x18));
            return;
        }
        if(swi==MM3D::NativeItemPresent::IntroSVC) {
            struct ReadMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& regs=parent.jit->Regs();
            regs[14]=MM3D::NativeItemPresent::IntroPC+4;
            if(MM3D::NativeItemPresent::SkipIntro(guest,regs[5])) {
                regs[0]=1;regs[15]=regs[14]; // Native caller closes the message and advances focus.
            } else regs[15]=0x1adb90; // Replay the original BL for unsupported/disabled cases.
            return;
        }
        if(swi>=MM3D::PhotoCapture::FirstSVC&&swi<MM3D::PhotoCapture::FirstSVC+MM3D::PhotoCapture::PCs.size()) {
            struct ReadMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& r=parent.jit->Regs();
            switch(swi-MM3D::PhotoCapture::FirstSVC) {
            case 0: shutter={};shutter.owner=r[6];MM3D::ShowPictograph::ResetSamples();photo_capture_hook.Begin(r[6]);r[3]=memory.Read32(r[13]+4);break;
            case 1: photo_capture_hook.Keep(guest);r[0]=memory.Read32(r[13]+12);break;
            case 2: photo_capture_hook.Import(guest,r[4],r[5],r[6]);r[2]=r[4]+12;break;
            case 3:
                if(shutter.owner && !shutter.layout && MM3D::NativeInventory::LayoutNamed(guest,r[0],"UpCollect"))shutter.layout=r[0];
                photo_capture_hook.Bind(guest,r[0],r[1],r[2]);r[5]=r[1];break;
            case 4:
                // MenuPhotoPresen assigns its decoded left eye directly to photo_pane.
                memory.Write32(r[0]+0x10,r[4]);
                photo_capture_hook.Bind(guest,memory.Read32(r[5]+0x28),r[4],r[4]+0x58);
                break;
            }
            return;
        }
        if(swi==MM3D::PauseTextureUpload::SVC) {
            using namespace MM3D::PauseTextureUpload;
            struct Guest {Memory::MemorySystem& memory;auto Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& regs=parent.jit->Regs();
            regs[0]=memory.Read32(regs[13]+0x2c); // Displaced LDR, also used by the fallback.
            const auto upload=OpeningUpload(guest,regs);
            if(!upload)return;
            if(!MappedImage(upload->source,Bytes) || !MappedImage(upload->destination,Bytes))return;
            auto source=std::make_unique_for_overwrite<std::array<u16,Texels>>();
            auto tiled=std::make_unique_for_overwrite<std::array<u16,Texels>>();
            memory.ReadBlock(upload->source,source->data(),Bytes);
            Tile(*source,*tiled,upload->flip);
            memory.WriteBlock(upload->destination,tiled->data(),Bytes);
            regs[15]=Cleanup; // The guest releases its scratch and publishes the real texture.
            if(pause_open_trace.page && pause_open_trace.Active())pause_open_trace.Mark("backdrop_tiled");
            return;
        }
        if(swi>=MM3D::PauseCapture::FirstSVC&&swi<MM3D::PauseCapture::FirstSVC+3) {
            struct ReadMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at){return memory.Read32OrNullopt(at);}
            } guest{memory};
            auto& regs=parent.jit->Regs();
            switch(swi-MM3D::PauseCapture::FirstSVC) {
            case 0:
                photo_capture_hook.Convert(guest,regs[7],regs[8],regs[4],regs[5]);
                if(pause_world.converting && regs[7]==0x6b7b6c && regs[5]==1)pause_capture_hook.manager=regs[7];
                else if(!menu_backdrop.HasRetainedCapture())pause_capture_hook.Convert(guest,regs[7],regs[8],regs[4],regs[5]);
                regs[0]=regs[7]+(regs[8]<<2);
                if(!menu_backdrop.HasRetainedCapture())ConvertPauseBackdrop(guest,regs);
                break;
            case 1: if(!menu_backdrop.HasRetainedCapture())pause_capture_hook.Bind(guest,regs[3],regs[2]);regs[12]=regs[0]+0x1c;break;
            case 2: if(shutter.owner==regs[0]){shutter={};MM3D::ShowPictograph::ResetSamples();}
                photo_capture_hook.Destroy(regs[0]);if(!menu_backdrop.HasRetainedCapture())pause_capture_hook.Reset();regs[4]=regs[0];break;
            }
            return;
        }
        if(swi>=MM3D::NativeInventory::FirstSVC && swi<=MM3D::NativeInventory::GearOpeningCursorSVC) {
            struct InventoryMemory {
                Memory::MemorySystem& memory;
                void ReadBlock(u32 at,void* dst,size_t n){memory.ReadBlock(at,dst,n);}
                void WriteBlock(u32 at,const void* src,size_t n){memory.WriteBlock(at,src,n);}
                bool HasNameOutline(u32 at) { return MM3D::HDFont::HasOutline(memory.GetPointer(at)); }
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at,u32 value) { memory.Write32(at,value); }
            } guest{memory};
            auto& regs=parent.jit->Regs();
            switch(swi-MM3D::NativeInventory::FirstSVC) {
            case 5: memory.Write8(regs[4]+0x196,1);break;
            case 4: MM3D::NativeInventory::ShowOpeningCursors(guest,regs);break;
            case 0: inventory_hook.Capture(guest,regs[0]); regs[4]=regs[0]; break;
            case 1: MM3D::ScreenShrink::Update(guest); if(MM3D::MenuBackdrop::CodeMatches(guest))menu_backdrop.Pass(guest,regs[0],regs[1]);
                if(regs[1]==0)TraceMenuBackdrop(guest,2);
                pictograph_hook.Pass(guest,regs[0],regs[1],parent.system.CoreTiming().GetGlobalTimeUs().count());
                options_hook.Pass(guest,regs[0],regs[1]); song_reset_hook.Pass(guest,regs[0],regs[1]); double_time_hook.Pass(guest,regs[0],regs[1]); dungeon_map_hook.Pass(guest,regs[0],regs[1]); song_hook.Pass(guest,regs[0],regs[1]); ocarina_hook.Pass(guest,regs[0],regs[1]); item_present_hook.Pass(guest,regs[0],regs[1]);
                if(regs[1]==4) MM3D::ItemSlideInterpolation::Publish({MM3D::guest_frames.load(),
                    MM3D::LinkPoseCapture::interpolation_generation.load(),item_present_hook.panel?item_present_hook.owner:0,
                    item_present_hook.transition_x,item_present_hook.transition_time,item_present_hook.transition_travel,
                    item_present_hook.transitioning,item_present_hook.transition_opening});
                press_hook.Pass(guest,regs[0],regs[1]); inventory_hook.Pass(guest,regs[0],regs[1]); notebook_hook.Pass(guest,regs[0],regs[1],parent.system.CoreTiming().GetGlobalTimeUs().count()); file_select_hook.Pass(guest,regs[0],regs[1],parent.system.CoreTiming().GetGlobalTimeUs().count());
                if(regs[1]==5) {
                    // Inspect the submitted queues after routing. A stale page
                    // pointer alone cannot keep interpolation active after exit.
                    const u32 menu_owner=inventory_hook.SubmittedInterpolationOwner(guest,regs[0]);
                    const bool native_map = MM3D::NativeMenuRate::MapPage(MM3D::NativeMenuRate::scene);
                    MM3D::DungeonMapInterpolation::Ownership map_ownership{};
                    if(MM3D::EffectCapture::active.load())
                        map_ownership={dungeon_map_hook.owner,dungeon_map_hook.panel,menu_owner,dungeon_map_hook.controller,
                            guest.Read(0x6890f4).value_or(0),guest.Read(0x689148).value_or(0),
                            guest.Read(0x689150).value_or(0),guest.Read(0x7786f8).value_or(0)};
                    const auto identity=dungeon_map_hook.InterpolationIdentity(guest,menu_owner);
                    const auto window=identity&&MM3D::DungeonMapInterpolation::edge_fade.load()>0 ?
                        dungeon_map_hook.MapWindow(guest) : std::nullopt;
                    MM3D::DungeonMapInterpolation::Publish(MM3D::guest_frames.load(),
                        MM3D::LinkPoseCapture::interpolation_generation.load(),
                        native_map ? std::nullopt : identity,map_ownership,window);
                    MM3D::InventoryInterpolation::Publish(MM3D::guest_frames.load(),
                        MM3D::LinkPoseCapture::interpolation_generation.load(),menu_owner,
                        native_map ? 0 : inventory_hook.SubmittedInterpolationOwner(guest,regs[0],true));
                }
                if(regs[1]==5) MM3D::FileSelectInput::Observe(file_select_hook.active &&
                    file_select_hook.entrance_pending);
                if(regs[1]==5) MM3D::FileSelectInterpolation::Publish({MM3D::guest_frames.load(),
                    MM3D::LinkPoseCapture::interpolation_generation.load(),
                    options_hook.panel});
                if(regs[1]==5&&file_select_hook.route_status!=file_select_hook.last_route_status) {
                    LOG_INFO(Core_ARM11,"MM3D FileSelect: active={} stage={} panel={:08x} summary={:08x} popup={:08x}",
                        file_select_hook.active,file_select_hook.route_status,file_select_hook.panel,file_select_hook.summary,file_select_hook.popup);
                    file_select_hook.last_route_status=file_select_hook.route_status;
                }
                parchment_hook.Pass(guest,inventory_hook,regs[0],regs[1],minimap_hook.placement);
                pause_popup.Queue(guest,regs[0],regs[1]);
                if (classic_save_hook.popup.visible)
                    MM3D::PopupWindow::Queue(guest,regs[0],regs[1],classic_save_hook.popup.layout);
                banner_hook.Pass(guest,regs[0],regs[1]);
                if(regs[1]==0) MM3D::BannerInterpolation::Publish(MM3D::guest_frames.load(),
                    MM3D::LinkPoseCapture::interpolation_generation.load(),banner_hook.owner);
                regs[4]=regs[0]; break;
            case 2: {
                if (parchment_hook.Owns(regs[4])) {
                    const auto root=parchment_hook.Root(guest,regs[4],regs[13]);
                    if (root) regs[2]=regs[13]=root;
                    else {
                        // Skip only this extra submission if its pane is unavailable.
                        guest.Write(regs[6],regs[0]);
                        regs[15]=0x126300;
                    }
                    break;
                }
                if (const bool hide_pause_hud=MM3D::MenuBackdrop::Hook::HideCaptureHud(guest,regs[4]);
                    (hide_pause_hud ||
                    file_select_hook.HideNamePrompt(guest,regs[4]) || pictograph_hook.HideInstruction(guest,regs[4])) &&
                   guest.Read(0x1262e8)==0x0a000003 && guest.Read(0x126300)==0xe8bd8070) {
                    if(hide_pause_hud && pause_open_trace.page && !pause_open_trace.hud_skipped && pause_open_trace.Active()) {
                        pause_open_trace.hud_skipped=true;
                        pause_open_trace.Mark("first_capture_hud_skipped");
                    }
                    // Same result as the native null-layout branch. Bypass both
                    // draw hooks together, before any per-layout state is pushed.
                    guest.Write(regs[6],regs[0]);
                    regs[15]=0x126300;
                    break;
                }
                pictograph_hook.Begin(guest,regs[4],MM3D::Widescreen::Active());
                classic_save_hook.BeginCycleDraw(guest,regs[4]); minigame_hook.Begin(guest,regs[4]); hud_buttons_hook.Begin(guest,regs[4]); song_reset_hook.Begin(guest,regs[4]); banner_hook.Begin(guest,regs[4],MM3D::Widescreen::Active()); double_time_hook.Begin(guest,regs[4]); dungeon_map_hook.Begin(guest,regs[4]); song_hook.Begin(guest,regs[4]); item_present_hook.Begin(guest,regs[4]); loading_icon_hook.Begin(guest,regs[4]); press_hook.Begin(guest,regs[4]); inventory_hook.Begin(guest,regs[4],MM3D::Widescreen::Active());
                if(shutter.layout && regs[4]==shutter.layout)
                    shutter.Draw(guest,inventory_hook,regs[4],parent.system.CoreTiming().GetGlobalTimeUs().count(),MM3D::guest_frames.load());
                MM3D::SubmenuHeader::Draw(guest,inventory_hook,regs[4]);
                const auto layout_time=parent.system.CoreTiming().GetGlobalTimeUs().count();
                header_clock.Draw(guest,inventory_hook,regs[4],layout_time);
                pause_open_trace.Draw(guest,inventory_hook,player_hud_hook,regs[4]);
                pause_icon_focus.Draw(guest,inventory_hook,regs[4],layout_time);
                notebook_hook.Begin(guest,regs[4],MM3D::Widescreen::Active()); file_select_hook.Begin(
                    guest,regs[4],MM3D::Widescreen::Active(),
                    classic_save_hook.popup.visible ? classic_save_hook.popup.layout :
                    pause_popup.visible ? pause_popup.layout : 0);
                if(MM3D::ClassicSaving::enabled && classic_save_hook.cycle) {
                    static std::vector<u32> traced_layouts;
                    static u32 traced_cycle=0;
                    if(traced_cycle!=classic_save_hook.cycle) {
                        traced_cycle=classic_save_hook.cycle;traced_layouts.clear();
                    }
                    if(traced_layouts.size()<32 && std::find(traced_layouts.begin(),traced_layouts.end(),regs[4])==traced_layouts.end()) {
                        traced_layouts.push_back(regs[4]);
                        const auto window=guest.Read(traced_cycle+0x174).value_or(0);
                        LOG_INFO(Core_ARM11,"Classic cycle draw: layout={:08x} message={} owned={:08x} inner={:08x} flags={:08x} hidden={}",
                            regs[4],MM3D::NativeInventory::LayoutNamed(guest,regs[4],"MessageWindow"),window,
                            window?guest.Read(window+0x358).value_or(0):0,
                            guest.Read(regs[4]+8+0xd4).value_or(0),
                            !classic_save_hook.cycle_draws.empty() && classic_save_hook.cycle_draws.back().address!=0);
                    }
                }
                options_hook.Begin(guest,regs[4]);
                player_hud_hook.Begin(guest,regs[4],layout_time);
                regs[2]=notebook_hook.PromptRoot(guest,regs[4],regs[13]);
                {const auto root=ocarina_hook.Root(guest,regs[4],regs[13],MM3D::Widescreen::Active());
                 if(root!=regs[4]+8)regs[2]=root;}
                {const auto root=magic_hook.Root(guest,regs[4],regs[13]);
                 if(root!=regs[4]+8)regs[2]=root;}
                regs[2]=item_shadow_hook.Root(guest,regs[4],regs[2],regs[2]!=regs[4]+8?regs[2]:regs[13]);
                {const auto root=song_hook.ShadowRoot(guest,regs[4],regs[13]);
                 if(root!=regs[4]+8)regs[2]=root;}
                {const auto content=regs[2];
                 regs[2]=song_hook.HeaderRoot(guest,regs[4],content,content!=regs[4]+8?content:regs[13]);}
                {const auto content=regs[2];
                 regs[2]=song_hook.PanelRoot(guest,regs[4],content,content!=regs[4]+8?content:regs[13]);}
                {const auto root=inventory_shadow_hook.GiveRoot(guest,inventory_hook,regs[4],regs[13],&item_present_hook);
                 if(root!=regs[4]+8)regs[2]=root;}
                items_map_prompt_hook.ResolveDescription(guest,item_preview_hook.owner,inventory_hook.panel);
                {const auto existing_root=regs[2];
                 const auto prompt_sp=existing_root!=regs[4]+8?existing_root:regs[13];
                 const auto root=items_map_prompt_hook.Root(guest,inventory_hook,regs[4],
                    prompt_sp,existing_root,MM3D::Widescreen::Active(),
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                 if(root!=regs[4]+8)regs[2]=root;}
                {const auto root=dungeon_map_hook.PromptRoot(guest,regs[4],regs[13],MM3D::Widescreen::Active());
                 if(root!=regs[4]+8)regs[2]=root;}
                {const auto content=regs[2];
                 regs[2]=dungeon_map_hook.PanelRoot(guest,regs[4],
                     content!=regs[4]+8?content:regs[13],content);}
                {const auto content=regs[2];
                 regs[2]=dungeon_map_hook.ShadowRoot(guest,regs[4],
                     content!=regs[4]+8?content:regs[13],content);
                 if(MM3D::EffectCapture::active.load()&&dungeon_map_hook.valid&&dungeon_map_hook.dungeon&&
                    regs[4]==dungeon_map_hook.backgrounds[1]&&(dungeon_map_hook.pass==1||dungeon_map_hook.pass==2)) {
                     const auto group=dungeon_map_hook.shadow_scratch.Child(guest,regs[4]+8,"backGround");
                     const auto pane=group?dungeon_map_hook.shadow_scratch.Child(guest,group,"map_base"):0;
                     const auto read=[&](u32 at){return guest.Read(at).value_or(0);};
                     MM3D::EffectCapture::MapShadow sample{MM3D::guest_frames.load(),{
                         dungeon_map_hook.pass,u32(dungeon_map_hook.border_overlay),u32(MM3D::HudAdjustments::hide_minimap.load()),
                         u32(regs[2]!=content),read(regs[2]+0x18),pane,
                         pane?read(pane+0xd4):0,pane?read(pane+0x134):0,pane?read(pane+0xe0):0,
                         pane?read(pane+0xf4):0,pane?read(pane+0xe4):0,pane?read(pane+0xf0):0,
                         pane?read(pane+0xec):0,pane?read(pane+0xfc):0,dungeon_map_hook.description_layout,
                         read(0x7786f8)}};
                     MM3D::EffectCapture::ObserveMapShadow(sample);
                 }}
                regs[2]=map_items_prompt_hook.MapRoot(guest,dungeon_map_hook,regs[4],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],MM3D::Widescreen::Active(),
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                regs[2]=world_map_prompt_hook.Root(guest,dungeon_map_hook,regs[4],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],MM3D::Widescreen::Active(),
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                {
                    std::array<u32,3> cards{};
                    regs[2]=menu_tabs_hook.Root(guest,inventory_hook,regs[4],
                        regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],cards);
                    regs[2]=inventory_shadow_hook.PauseRoot(guest,inventory_hook,regs[4],
                        regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],cards);
                }
                menu_help_hook.source.ResolveDescription(guest,item_preview_hook.owner,inventory_hook.panel);
                regs[2]=menu_help_hook.Root(guest,inventory_hook,regs[4],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2]);
                if(!item_present_hook.IsDescription(guest,select_help_hook.source.description))select_help_hook.source.description=0;
                regs[2]=select_help_hook.Root(guest,inventory_hook,regs[4],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],&item_present_hook);
                regs[2]=file_select_prompt_hook.Root(guest,file_select_hook,options_hook,regs[4],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],regs[2],MM3D::Widescreen::Active());
                regs[2]=pictograph_hook.Root(guest,regs[4],regs[2],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],MM3D::Widescreen::Active());
                regs[2]=classic_file_marker.Root(guest,file_select_hook,regs[4],regs[2],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],
                    file_select_hook.active?MM3D::ClassicSaving::PendingMask():0,
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                regs[2]=classic_owl_draw.Root(guest,regs[4],regs[2],
                    regs[2]!=regs[4]+8?regs[2]:regs[13],
                    classic_save_hook.presentation);
                {
                    static unsigned last_owl_draw_status=0;
                    const auto status=MM3D::ClassicSaving::owl_draw_status.load();
                    if(status!=last_owl_draw_status) {
                        LOG_INFO(Core_ARM11,"Classic owl draw: status={} (layout=1 labels=2 cursor=4 fade=8)",status);
                        last_owl_draw_status=status;
                    }
                }
                regs[2]=double_time_hook.ShadeRoot(guest,regs[4],regs[2],
                    regs[2]!=regs[4]+8?regs[2]:regs[13]);
                regs[2]=hud_item_background_hook.Root(guest,regs[4],regs[2],
                    regs[2]!=regs[4]+8?regs[2]:regs[13]);
                if(regs[2]!=regs[4]+8)regs[13]=regs[2];
                {const auto scene=MM3D::NativeMenuRate::scene.load();
                 item_numbers_hook.Begin(guest,regs[4],
                     scene==MM3D::NativeMenuRate::Scene::Items || scene==MM3D::NativeMenuRate::Scene::Masks,
                     Settings::values.custom_textures.GetValue() && parent.system.CustomTexManager().HasColorReplacement(
                         MM3D::ItemNumbers::TiledAtlasHash,MM3D::ItemNumbers::LegacyAtlasHash));}
                MM3D::PauseCursorLayers::OrderEquippedFrames(guest,inventory_hook,regs[4]);
                if (MM3D::NotebookPopups::enabled && !inventory_hook.frames.empty()) {
                    MM3D::NotebookPopups::CapturePlate(
                        guest, inventory_hook.frames.back(), regs[4],
                        parent.system.CoreTiming().GetGlobalTimeUs().count(), MM3D::guest_frames.load(),
                        MM3D::LinkPoseCapture::interpolation_generation.load());
                }
                dialogue_hook.advance.Render(guest,dialogue_hook.indicator_draws.emplace_back(),regs[4],
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                if(MM3D::CameraMidpoint::PresentPairs()) {
                    MM3D::CursorInterpolation::Publish(MM3D::guest_frames.load(),
                        MM3D::LinkPoseCapture::interpolation_generation.load(),
                        MM3D::MessageLayout::ReadCursors(guest,regs[4]));
                    std::shared_ptr<const MM3D::DialogueReveal::Page> page;
                    const auto panels=MM3D::MessageLayout::Read(guest,regs[4],true,&page);
                    MM3D::MessageInterpolation::Publish(MM3D::guest_frames.load(),
                        MM3D::LinkPoseCapture::interpolation_generation.load(),
                        panels,std::move(page));
                }
                break;
            }
            case 3:
                if (const auto sp=parchment_hook.End(guest)) {
                    regs[13]=sp;
                    guest.Write(regs[6],regs[0]);
                    break;
                }
                if(!dialogue_hook.indicator_draws.empty()) {
                    dialogue_hook.indicator_draws.back().Restore(guest);
                    dialogue_hook.indicator_draws.pop_back();
                }
                item_numbers_hook.scratch.End(guest);
                if(const auto sp=hud_item_background_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=double_time_hook.shade_scratch.End(guest))regs[13]=sp;
                classic_save_hook.EndCycleDraw(guest);
                if(const auto sp=classic_owl_draw.End(guest))regs[13]=sp;
                if(const auto sp=classic_file_marker.scratch.End(guest))regs[13]=sp;
                if(const auto sp=pictograph_hook.End(guest))regs[13]=sp;
                if(const auto sp=file_select_prompt_hook.End(guest))regs[13]=sp;
                if(const auto sp=select_help_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=menu_help_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=inventory_shadow_hook.pause_scratch.End(guest))regs[13]=sp;
                if(const auto sp=menu_tabs_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=world_map_prompt_hook.End(guest))regs[13]=sp;
                if(const auto sp=map_items_prompt_hook.prompt.End(guest))regs[13]=sp;
                if(const auto sp=dungeon_map_hook.shadow_scratch.End(guest))regs[13]=sp;
                if(const auto sp=dungeon_map_hook.panel_scratch.End(guest))regs[13]=sp;
                if(const auto sp=dungeon_map_hook.map_prompts.scratch.End(guest))regs[13]=sp;
                if(const auto sp=items_map_prompt_hook.prompt.End(guest))regs[13]=sp;
                if(const auto sp=inventory_shadow_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=song_hook.backdrop.scratch.End(guest))regs[13]=sp;
                if(const auto sp=song_hook.header.scratch.End(guest))regs[13]=sp;
                if(const auto sp=song_hook.shadow_scratch.End(guest))regs[13]=sp;
                if(const auto sp=item_shadow_hook.scratch.End(guest))regs[13]=sp;
                if(const auto sp=magic_hook.End(guest))regs[13]=sp;
                if(const auto sp=ocarina_hook.End(guest))regs[13]=sp;
                if(const auto sp=notebook_hook.prompt_hook.End(guest))regs[13]=sp;
                player_hud_hook.End(guest);
                options_hook.End(guest);
                song_hook.End(guest); item_present_hook.End(guest); file_select_hook.End(guest); notebook_hook.End(guest); inventory_hook.End(guest); press_hook.End(guest); loading_icon_hook.End(guest); dungeon_map_hook.End(guest); double_time_hook.End(guest); banner_hook.End(guest); song_reset_hook.End(guest); hud_buttons_hook.End(guest); minigame_hook.End(guest); guest.Write(regs[6],regs[0]); break;
            }
            return;
        }
        if(swi==MM3D::DialogueScale::GlyphSnapSVC || swi==MM3D::DialogueScale::PromptSpriteSVC) {
            struct Guest { Memory::MemorySystem& memory; auto Read(u32 at){return memory.Read32OrNullopt(at);} } guest{memory};
            const auto& regs=parent.jit->Regs();
            const bool sprite = swi==MM3D::DialogueScale::PromptSpriteSVC;
            const bool prompt = notebook_hook.prompt_hook.OwnsPromptPane(regs[6]) ||
                                menu_help_hook.scratch.OwnsPromptPane(regs[6]) ||
                                select_help_hook.scratch.OwnsPromptPane(regs[6]) ||
                                pictograph_hook.prompts.prompt.scratch.OwnsPromptPane(regs[6]);
            const bool event_text = !sprite && !prompt && MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) ==
                                        MM3D::NativeMenuRate::Scene::Notebook &&
                                    notebook_hook.EventCardGlyph(guest, regs[6]);
            const bool dialogue_text = !sprite && !prompt && MM3D::DialogueScale::fractional_text.load(std::memory_order_relaxed) &&
                                       MM3D::DialogueScale::GameplayGlyph(guest, regs[6]);
            const bool file_text = !sprite && MM3D::DialogueScale::FractionalFileGlyph(file_select_hook.active) &&
                MM3D::NativeMenuRate::scene.load(std::memory_order_relaxed) == MM3D::NativeMenuRate::Scene::FileSelect;
            const u32 snap = prompt || event_text || dialogue_text || file_text ? 0u : parent.jit->ExtRegs()[sprite ? 0 : 17];
            memory.Write32(regs[7]+0xd0,snap);
            return;
        }
        if(swi==MM3D::DialogueScale::NextPageSVC) {
            auto& regs=parent.jit->Regs();
            dialogue_hook.advance.Press(regs[4],parent.system.CoreTiming().GetGlobalTimeUs().count(),
                                        MM3D::TextboxIndicator::Get());
            regs[0]=regs[4]; // displaced MOV r0,r4
            return;
        }
        if(swi==MM3D::DialogueScale::AdvanceSVC) {
            auto& regs=parent.jit->Regs();
            // State 2 has accepted the native advance input. r4 is the message engine.
            dialogue_hook.advance.Press(regs[4]-0x368,parent.system.CoreTiming().GetGlobalTimeUs().count(),
                MM3D::TextboxIndicator::Get());
            regs[1]=0; // displaced MOV r1,#0
            return;
        }
        if(swi==MM3D::DialogueScale::BeforeSVC || swi==MM3D::DialogueScale::AfterSVC) {
            struct PoseMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at,u32 value) { memory.Write32(at,value); }
            } pose{memory};
            const auto layout=parent.jit->Regs()[4];
            if(swi==MM3D::DialogueScale::BeforeSVC) {
                notebook_hook.row_window.PrepareUpdateFade(pose,layout);
                const bool description=item_preview_hook.Description(pose,layout);
                const bool present_description=item_present_hook.IsDescription(pose,layout);
                if(present_description){select_help_hook.source.description=layout;
                    select_help_hook.source.description_panel=item_present_hook.panel;}
                const auto& setting=(item_present_hook.mask_menu?MM3D::NativeItemPresent::mask_poses:
                    MM3D::NativeItemPresent::poses)[MM3D::NativeItemPresent::Description];
                const MM3D::GearMenu::Pose description_pose{setting.x.load(),setting.y.load(),setting.scale.load()};
                const bool map_description=dungeon_map_hook.IsDescription(pose,layout);
                const auto& map_setting=MM3D::DungeonMap::poses[MM3D::DungeonMap::Description];
                const MM3D::GearMenu::Pose map_pose{map_setting.x.load(),map_setting.y.load(),map_setting.scale.load()};
                const bool reset_description=song_reset_hook.IsDescription(pose,layout);
                const auto& reset_setting=MM3D::SongReset::poses[MM3D::SongReset::Description];
                const MM3D::GearMenu::Pose reset_pose{reset_setting.x.load(),reset_setting.y.load(),reset_setting.scale.load()};
                const bool options_description=options_hook.IsDescription(pose,layout);
                dialogue_hook.Begin(pose,layout,description,description&&item_preview_hook.gear,
                    options_description?&options_hook.frame.description:reset_description?&reset_pose:map_description?&map_pose:present_description?&description_pose:nullptr,
                    parent.system.CoreTiming().GetGlobalTimeUs().count());
                item_present_hook.BeginPromptPose(pose,layout);
                parent.jit->Regs()[0]=layout+8; // displaced ADD r0,r4,#8
            } else {
                dungeon_map_hook.RememberDescription(pose,layout);
                item_present_hook.EndPromptPose(pose);
                dialogue_hook.End(pose,layout);
                parent.jit->Regs()[13]+=8; // displaced ADD sp,sp,#8
            }
            return;
        }
        if(swi>=MM3D::DungeonMap::DetailSVC&&swi<MM3D::DungeonMap::DetailSVC+MM3D::DungeonMap::DetailSites.size()) {
            auto& regs=parent.jit->Regs();
            auto& fp=parent.jit->ExtRegs();
            const auto frame=MM3D::guest_frames.load();
            switch(swi-MM3D::DungeonMap::DetailSVC) {
            case 0:
                fp[0]=memory.Read32(regs[13]); // displaced VLDR s0,[sp]
                dungeon_map_hook.player_xy={fp[0],memory.Read32(regs[13]+4)};
                dungeon_map_hook.player_projection_frame=frame;
                break;
            case 1:
                regs[4]=0;
                if (dungeon_map_hook.precise_markers || minimap_hook.player_xy) {
                    const auto caller=memory.Read32(regs[13]+188);
                    if (minimap_hook.player_xy && caller==dungeon_map_hook.marker_return &&
                        (caller==0x59c7dc || caller==0x59cd48)) {
                        dungeon_map_hook.RestoreXY(dungeon_map_hook.marker_xy,fp,2);
                        dungeon_map_hook.marker_return=0;
                    } else {
                        dungeon_map_hook.RestorePlayerMarker(frame,caller,fp,true,minimap_hook.player_xy);
                    }
                }
                break;
            case 2: {
                struct Guest {Memory::MemorySystem& mem;
                    auto Read(u32 at){return mem.Read32OrNullopt(at);}
                    void Write(u32 at,u32 v){mem.Write32(at,v);}
                } guest{memory};
                dungeon_map_hook.InsetRadarCell(guest,regs[4]);
                regs[13]+=48;
                break;
            }
            case 3:
            case 4:
                fp[2]=memory.Read32(regs[1]); fp[3]=memory.Read32(regs[1]+4);
                if (minimap_hook.player_xy) {
                    dungeon_map_hook.marker_return=swi==MM3D::DungeonMap::DetailSVC+3?0x59c7dc:0x59cd48;
                    dungeon_map_hook.marker_xy={fp[2],fp[3]};
                }
                break;
            }
            return;
        }
        if(swi>=MM3D::DungeonMap::MarkerSVC&&swi<=MM3D::DungeonMap::MarkerSVC+MM3D::DungeonMap::MarkerSites.size()) {
            const unsigned site=swi-MM3D::DungeonMap::MarkerSVC;
            auto& regs=parent.jit->Regs();
            auto& fp=parent.jit->ExtRegs();
            if(site<MM3D::DungeonMap::MarkerSites.size()) {
                fp[1]=memory.Read32(regs[1]); fp[2]=memory.Read32(regs[1]+4);
                dungeon_map_hook.RememberMarker(site,fp,minimap_hook.player_xy.has_value());
            } else {
                regs[1]=regs[13]+16;
                dungeon_map_hook.RestoreMarker(regs[14],fp,minimap_hook.player_xy.has_value());
                dungeon_map_hook.RestorePlayerMarker(MM3D::guest_frames.load(),regs[14],fp,false,minimap_hook.player_xy);
            }
            return;
        }
        if(swi>=MM3D::DungeonMap::FirstSVC&&swi<MM3D::DungeonMap::FirstSVC+MM3D::DungeonMap::PCs.size()) {
            struct MapMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            switch(swi-MM3D::DungeonMap::FirstSVC) {
            case 0: dungeon_map_hook.Capture(guest,regs[0],regs[1]);regs[4]=regs[0];break;
            case 1:
                dungeon_map_hook.BeforeMap(guest);
                regs[14]=MM3D::DungeonMap::PCs[1]+4;regs[15]=0x2a326c;break;
            case 2: dungeon_map_hook.AfterMap(guest);regs[0]=memory.Read8(regs[4]+0x74c);break;
            case 3:
                if(dungeon_map_hook.valid) MM3D::DungeonMap::LogInput(guest,regs[4],memory.Read8(regs[6]+0xc));
                regs[0]=memory.Read8(regs[6]+0xc);
                regs[0]=MM3D::DungeonMap::FilterA(guest,regs[4],regs[0]);
                break;
            case 4:
                regs[0]=memory.Read32(regs[4]+0x1c);
                if(dungeon_map_hook.SkipWorld(guest,regs[4]))regs[15]=MM3D::DungeonMap::WorldEnd;
                break;
            case 5:
                dungeon_map_hook.RememberZoom(guest,regs[4],regs[9],regs[0]);
                regs[14]=MM3D::DungeonMap::PCs[5]+4;regs[15]=MM3D::DungeonMap::SetZoom;
                break;
            case 6:
                regs[0]=dungeon_map_hook.EntryZoom(guest,regs[5]);
                break; // conditional MOVEQ; the following native BLEQ is preserved
            case 7:
                regs[0]=regs[5]+0x35c; // displaced ADD r0,r5,#860
                regs[15]=MM3D::DungeonMap::OverviewCursorNext(guest,regs[4]);
                break;
            }
            return;
        }
        if(swi==MM3D::OptionsMenu::DrawSVC||swi==MM3D::OptionsMenu::SelectSVC) {
            struct CodeMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            auto& regs=parent.jit->Regs();
            if(swi==MM3D::OptionsMenu::DrawSVC)options_hook.Capture(guest,regs[0]);
            else regs[2]=MM3D::OptionsMenu::Selection(guest,regs[0],regs[2]);
            regs[4]=regs[0];return;
        }
        if (swi==MM3D::NativeMinimap::BeforeSVC || swi==MM3D::NativeMinimap::AfterSVC) {
            struct MapMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at,u32 value) { memory.Write32(at,value); }
            } map_memory{memory};
            const auto screen=parent.jit->Regs()[4];
            if (swi==MM3D::NativeMinimap::BeforeSVC) {
                const auto game=parent.jit->Regs()[0];
                // Keep the native lower-screen map in its own queue while the
                // pictograph takes the top framebuffer as its source.
                const bool move_map=MM3D::Minimap::enabled.load() && !MM3D::PhotoCapture::TakingPhoto(map_memory);
                minimap_hook.Begin(map_memory,screen,move_map,game,
                    MM3D::MenuBackdrop::Hook::HideGameplayMap(map_memory,game) ||
                    menu_backdrop.HideResumingMap(map_memory,game,screen) ||
                    MM3D::ClassicDekuShrine::HideGameplayMap(map_memory, game));
            } else {
                const float cover=minimap_hook.notice_opacity>0.f && minimap_hook.notice_opacity<1.f ?
                    MM3D::NativeStartup::TopVisibility(map_memory) : 1.f;
                minimap_hook.End(map_memory,screen,MM3D::Minimap::enabled.load(),
                    MM3D::Minimap::scale.load(),MM3D::Minimap::opacity.load()*cover,
                    MM3D::Widescreen::Active() ? 400.f+(240.f*16.f/9.f-400.f)/2.f : 400.f);
                MM3D::DungeonMapInterpolation::gameplay_stamps.Publish(MM3D::guest_frames.load(),
                    MM3D::LinkPoseCapture::interpolation_generation.load(),minimap_hook.radar_identity);
                // Emulate the displaced LDR r0,[r4,#0x38], including paths which skip map drawing.
                parent.jit->Regs()[0]=memory.Read32(screen+0x38);
            }
            return;
        }
        if(swi>=MM3D::SongEffect::FirstSVC&&swi<MM3D::SongEffect::FirstSVC+MM3D::SongEffect::Loads.size()) {
            struct EffectMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 value){memory.Write32(at,value);}} guest{memory};
            auto& regs=parent.jit->Regs();
            MM3D::SongEffect::Expand(guest,regs[13],MM3D::CameraLive::desired_fov.load(),
                MM3D::Widescreen::Active(),MM3D::Widescreen::camera_zoom_out.load());
            regs[1]=regs[13]; // displaced MOV, including guarded fallback
            return;
        }
        if (swi == MM3D::TargetRecenter::SVC) {
            struct CameraMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
            } guest{memory};
            const auto& regs = parent.jit->Regs();
            const auto ticks = MM3D::TargetRecenter::EntryTicks(guest, regs[4], regs[0]);
            memory.Write16(regs[5]+0x22, static_cast<u16>(ticks)); // displaced STRH
            return;
        }
        if (swi == MM3D::AimReticle::ReleaseSVC || swi == MM3D::ThirdPersonAim::MoveSVC ||
            swi == MM3D::ThirdPersonAim::TargetSVC ||
            swi == MM3D::ThirdPersonAim::RecenterSVC ||
            swi == MM3D::ThirdPersonAim::MountedGyroSVC) {
            struct AimMemory {
                Memory::MemorySystem& memory;
                auto Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 value) { memory.Write32(at, value); }
            } guest{memory};
            auto& regs = parent.jit->Regs();
            if (swi == MM3D::AimReticle::ReleaseSVC) {
                regs[1] = memory.Read32(regs[4] + MM3D::LinkField::HeldActor); // displaced LDR
                if (player_hud_hook.aim_sight.projectile) {
                    const auto game = MM3D::PlayerHud::CurrentGameplay(guest);
                    player_hud_hook.aim_sight.Release(guest, game, regs[4], regs[1],
                                                      MM3D::guest_frames.load());
                }
                aim_motion = {};
            } else {
                const bool mouse = MM3D::FirstPersonAim::mouse_enabled.load() &&
                                   !MM3D::overlay_visible.load();
                MM3D::ThirdPersonAim::Handle(guest, regs, swi, aim_motion,
                    parent.system.CoreTiming().GetGlobalTimeUs().count(),
                    mouse ? &first_person_aim.mouse_turn : nullptr);
            }
            return;
        }
        if (swi >= MM3D::FirstPersonAim::FirstSVC &&
            swi < MM3D::FirstPersonAim::FirstSVC + MM3D::FirstPersonAim::Sites.size()) {
            const auto step = swi - MM3D::FirstPersonAim::FirstSVC;
            const auto mounted_input = [&] {
                struct Guest {
                    Memory::MemorySystem& memory;
                    auto Read(u32 at) { return memory.Read32OrNullopt(at); }
                } guest{memory};
                return MM3D::ThirdPersonAim::MountedAimInput(guest, parent.jit->Regs());
            };
            if (step == MM3D::FirstPersonAim::LookStickIdle || step == MM3D::FirstPersonAim::ZoomStickIdle) {
                // Left stick input must not reset the mounted gyro reference.
                auto& regs = parent.jit->Regs();
                regs[14] = regs[15];
                const bool mounted = step == MM3D::FirstPersonAim::LookStickIdle && mounted_input();
                const u32 mask = mounted ? 0x0f000000u : 0xff000000u;
                regs[0] = (memory.Read32(regs[0] + 8) & mask) == 0;
                return;
            }
            if (step >= MM3D::FirstPersonAim::LookInputY) {
                const bool mounted = (step == MM3D::FirstPersonAim::LookInputY ||
                                      step == MM3D::FirstPersonAim::LookInputX) && mounted_input();
                parent.jit->ExtRegs()[0] = MM3D::FirstPersonAim::ReadAimAxis(step, parent.jit->Regs(),
                    [&](u32 addr) { return memory.Read32(addr); }, mounted);
                return;
            }
            first_person_aim.Apply(step, parent.jit->Regs(),
                                   parent.jit->ExtRegs(), parent.system.CoreTiming().GetGlobalTimeUs().count(),
                                   MM3D::FirstPersonAim::mouse_enabled.load() && !MM3D::overlay_visible.load(),
                                   step == MM3D::FirstPersonAim::IdleBranch && mounted_input());
            return;
        }
        if (swi == MM3D::CameraResponse::SVC) {
            MM3D::CameraResponse::Prepare(parent.jit->Regs(), parent.jit->ExtRegs());
            return;
        }
        if (swi == MM3D::CameraDistance::FirstSVC || swi == MM3D::CameraDistance::FirstSVC + 1 ||
            swi==MM3D::CameraDistance::QuerySVC || swi==MM3D::CameraDistance::ResultSVC) {
            struct CameraMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }
                void Write(u32 at, u32 word) { memory.Write32(at, word); }
            } guest{memory};
            using namespace MM3D::CameraDistance;
            const bool smooth=smooth_pullback.load() && !entry_recovery_orbit.active &&
                !scripted_view_return.active && !arrival_lens.active && !arrival_orbit.follow_aim;
            const auto tick=MM3D::guest_frames.load();
            if(swi==QuerySVC || swi==ResultSVC) {
                if(swi==ResultSVC && MM3D::FormCamera::diagnostics.load()) {
                    const auto& regs=parent.jit->Regs();
                    LOG_INFO(Core_ARM11,"Form camera wall test: frame={} cam={:08x} hit={}",
                             tick,regs[4],regs[0]!=0);
                }
                OrbitQuery(guest,parent.jit->Regs(),parent.jit->ExtRegs(),orbit_wall,tick,swi==QuerySVC,smooth);
                return;
            }
            if(!smooth)scaled_wall={};
            const bool capture=swi==FirstSVC+1 && MM3D::FormCamera::diagnostics.load();
            if(swi==FirstSVC+1) {
                const auto cam=parent.jit->Regs()[4];
                const bool returning=entry_recovery_orbit.pending || entry_recovery_orbit.active ||
                    scripted_view_return.pending || scripted_view_return.active || arrival_orbit.pending;
                gameplay_orbit_return.Observe(guest,cam,pullback_return_aim,returning);
                pullback_return_aim.ObserveView(guest,cam,form_camera,
                    entry_recovery_orbit.active && entry_recovery_orbit.camera==cam
                    ? entry_recovery_orbit.return_radius : std::nullopt);
                scripted_view_return.ObserveView(guest,cam,pullback_return_aim);
            }
            const auto& site=swi==FirstSVC?Retail:Restoration;
            auto& regs=parent.jit->Regs();
            Publish(guest,regs,parent.jit->ExtRegs(),site,form_offset,view_handoff,smooth?&scaled_wall:nullptr,tick,
                    &aim_view,MM3D::guest_frame_time_us.load());
            // Publish may first call a second wall test for a scaled view.
            // Sample the final eye only when it is ready for View_LookAt.
            if (regs[15] == site.look_at)
                MM3D::DekuAimFade::Publish(tick, MM3D::LinkPoseCapture::interpolation_generation.load(),
                                           DekuFade(guest, regs));
            if (capture && gameplay_orbit_return.free_view && (*gameplay_orbit_return.owner)[ViewIndex::Camera] == regs[4] && regs[15] == site.look_at) {
                const auto [cam,player,form,scene]=*gameplay_orbit_return.owner;
                Vec eye,at;
                if(ReadVec(guest,regs[1],eye) && ReadVec(guest,regs[2],at)) {
                    const bool returning=entry_recovery_orbit.active && entry_recovery_orbit.camera==cam;
                    LOG_INFO(Core_ARM11,"Form camera comparison: frame={} cam={:08x} form={} scene={} "
                             "proposal={} proposed_goal={} intended={} shown={} native_return={} live_return_goal={}",
                             tick,cam,form,scene,gameplay_orbit_return.reason,gameplay_orbit_return.proposed.value_or(-1.f),
                             MM3D::FormCamera::Hook::DesiredRadius(guest,cam).value_or(-1.f),
                             Distance(eye,at),returning,
                             returning?entry_recovery_orbit.return_radius.value_or(-1.f):-1.f);
                }
            }
            return;
        }
        if(swi==MM3D::FormCamera::Normal1SVC||swi==MM3D::FormCamera::Normal3SVC) {
            struct CameraMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 word){memory.Write32(at,word);}} guest{memory};
            MM3D::FormCamera::StoreFollowLimits(guest,parent.jit->Regs(),parent.jit->ExtRegs(),
                                                swi==MM3D::FormCamera::Normal1SVC);
            return;
        }
        if(swi==MM3D::FormCamera::EntrySVC||swi==MM3D::FormCamera::RadiusSVC||swi==MM3D::FormCamera::LockSVC) {
            struct CameraMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 word){memory.Write32(at,word);}} guest{memory};
            auto& regs=parent.jit->Regs();
            if(swi==MM3D::FormCamera::EntrySVC) {
                const bool native_entry_orbit=gameplay_orbit_return.Enter(guest,regs[0],pullback_return_aim,entry_recovery_orbit);
                if (native_entry_orbit && entry_recovery_orbit.source ==
                        MM3D::FormCamera::EntryRecoveryOrbit::DestinationSource::GameplayOrbit)
                    form_camera.release_target = true; // Native verified the player's lock is released.
                form_camera.Entry(guest,regs,native_entry_orbit);
                const auto deku_lens_before=guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0);
                deku_free_camera.Step(guest,regs[0]);
                if(MM3D::FormCamera::diagnostics.load()) {
                    const auto actor=guest.Read(regs[0] + MM3D::CamField::Player).value_or(0);
                    LOG_INFO(Core_ARM11,"Deku free camera: armed={} recovering={} flags3={:08x} ground={:08x} lens_before={} lens_after={}",
                        deku_free_camera.armed,deku_free_camera.recovering,
                        actor?guest.Read(actor + MM3D::LinkField::Flags3).value_or(0):0,
                        actor?guest.Read(actor + MM3D::LinkField::GroundFlags).value_or(0):0,
                        std::bit_cast<float>(deku_lens_before),
                        std::bit_cast<float>(guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0)));
                }
                const bool return_lens_before=scripted_view_return.pending||scripted_view_return.active;
                const auto return_lens_bits=return_lens_before?guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0):0;
                if(scripted_view_return.Step(guest,regs[0],entry_recovery_orbit,pullback_return_aim)) {
                    form_camera.saved=false;
                    arrival_orbit={};
                }
                arrival_orbit.Step(guest,form_camera);
                if(return_lens_before&&MM3D::FormCamera::diagnostics.load())
                    LOG_INFO(Core_ARM11,"Scripted view return lens: cam={:08x} active={} before={} after={}",
                        regs[0],scripted_view_return.active,std::bit_cast<float>(return_lens_bits),
                        std::bit_cast<float>(guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0)));
                const bool arrival_before=arrival_lens.active;
                const auto arrival_bits=guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0);
                const auto expected_bits=arrival_lens.last_bits;
                if(scripted_view_return.active&&scripted_view_return.camera==regs[0])arrival_lens={};
                else arrival_lens.Step(guest,regs[0]);
                if((arrival_before||arrival_lens.active)&&MM3D::FormCamera::diagnostics.load())
                    LOG_INFO(Core_ARM11,"Arrival lens step: active={} setting={} normal={} before={} expected={} after={} rate={}",
                        arrival_lens.active,guest.Read(regs[0] + MM3D::CamField::SettingWord).value_or(0)>>16,
                        MM3D::FormCamera::NormalFov(guest,guest.Read(regs[0] + MM3D::CamField::SettingWord).value_or(0)>>16).value_or(-1.f),
                        std::bit_cast<float>(arrival_bits),std::bit_cast<float>(expected_bits),
                        std::bit_cast<float>(guest.Read(regs[0] + MM3D::CamField::Fov).value_or(0)),
                        std::bit_cast<float>(guest.Read(regs[0]+0xe8).value_or(0)));
                if(MM3D::FormCamera::diagnostics.load())
                    LOG_INFO(Core_ARM11,"Form camera entry: cam={:08x} phase={:08x} target={:08x} radius={} saved={} native_entry_orbit={}",
                        regs[4],guest.Read(regs[4] + MM3D::CamField::FlagsAndPhase).value_or(0),guest.Read(regs[4] + MM3D::CamField::Target).value_or(0),
                        form_camera.radius,form_camera.saved,native_entry_orbit);
            }
            else if(swi==MM3D::FormCamera::RadiusSVC) {
                const auto before=guest.Read(regs[13]);
                entry_recovery_orbit.FinishReturn(guest,regs,form_camera);
                form_camera.Radius(guest,regs);
                if(MM3D::FormCamera::diagnostics.load()) {
                    const auto after=guest.Read(regs[13]);
                    LOG_INFO(Core_ARM11,"Form camera orbit: cam={:08x} native={} applied={} saved={}",
                        regs[4],before?std::bit_cast<float>(*before):0.f,
                        after?std::bit_cast<float>(*after):0.f,form_camera.saved);
                }
            } else {
                const auto requested=regs[1];
                const auto cam=regs[0];
                form_camera.LockMode(guest,regs);
                if(MM3D::FormCamera::diagnostics.load()) {
                    const auto target=form_camera.Target(guest,cam,true);
                    const u32 player = target ? (*target)[MM3D::FormCamera::PlayerIndex::Actor] : 0;
                    LOG_INFO(Core_ARM11,"Form camera lock request: cam={:08x} requested={} mode={} native_lock_allowed={} camera_flags={:08x} camera_target={:08x} player_flags={:08x} player_target={:08x}",
                        cam,requested,guest.Read(cam + MM3D::CamField::ModeWord).value_or(0)&65535,
                        regs[15]==regs[14]&&regs[0]==0,
                        guest.Read(cam + MM3D::CamField::FlagsAndPhase).value_or(0),guest.Read(cam + MM3D::CamField::Target).value_or(0),
                        player?guest.Read(player + MM3D::LinkField::Flags1).value_or(0):0,
                        player?guest.Read(player + MM3D::LinkField::FocusActor).value_or(0):0);
                }
            }
            return;
        }
        if(swi==MM3D::FormCamera::SVC) {
            struct CameraMemory {Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}
                void Write(u32 at,u32 word){memory.Write32(at,word);}} guest{memory};
            const auto cam=parent.jit->Regs()[4];
            const float before_s0=std::bit_cast<float>(parent.jit->ExtRegs()[0]);
            const float before_s1=std::bit_cast<float>(parent.jit->ExtRegs()[1]);
            const auto mode=guest.Read(cam + MM3D::CamField::ModeWord),native=guest.Read(cam + MM3D::CamField::Radius);
            form_camera.Distance(guest,cam,parent.jit->ExtRegs());
            entry_recovery_orbit.ReturnDistance(cam,parent.jit->ExtRegs());
            if(!(scripted_view_return.talk&&scripted_view_return.pending&&scripted_view_return.camera==cam))
                pullback_return_aim.Framing(guest,cam,parent.jit->ExtRegs(),
                                            arrival_orbit.follow_aim||deku_free_camera.recover_arrival_aim,parent.jit->Regs()[13]);
            arrival_orbit.Framing(guest,parent.jit->Regs(),parent.jit->ExtRegs());
            deku_free_camera.Distance(guest,cam,parent.jit->ExtRegs(),parent.jit->Regs()[13]);
            const bool capture=MM3D::FormCamera::diagnostics.load();
            if(capture&&!form_trace_was_active) {form_trace_count=form_projection_count=0;form_last_native=form_last_output=form_last_radius=-1.f;form_last_mode=~0u;}
            form_trace_was_active=capture;
            if(capture) {
                ++form_trace_count;
                LOG_INFO(Core_ARM11,"Form camera distance: cam={:08x} mode={} native_radius={} s0_before={} s1_before={} s0_after={} s1_after={} saved_radius={} saved={}",
                    cam,mode?(*mode&65535):999u,native?std::bit_cast<float>(*native):0.f,
                    before_s0,before_s1,std::bit_cast<float>(parent.jit->ExtRegs()[0]),
                    std::bit_cast<float>(parent.jit->ExtRegs()[1]),form_camera.radius,form_camera.saved);
            }
            return;
        }
        if(swi==MM3D::CameraLive::ChangeModeSVC) {
            struct CameraMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            const auto cam=parent.jit->Regs()[0];
            const auto requested=parent.jit->Regs()[1];
            const auto mode_before=guest.Read(cam + MM3D::CamField::ModeWord);
            const auto effective=form_camera.RequestedMode(guest,cam,requested);
            parent.jit->Regs()[1]=effective;
            const bool arrival_before=arrival_lens.active;
            arrival_lens.Observe(guest,cam,effective);
            arrival_orbit.Observe(guest,cam,effective);
            entry_recovery_orbit.Observe(guest,cam,effective,form_camera,pullback_return_aim);
            form_camera.ChangeMode(guest,cam,effective);
            deku_free_camera.Observe(guest,cam,mode_before.value_or(~0u)&65535,effective);
            if(MM3D::FormCamera::diagnostics.load()) {
                const auto player=guest.Read(cam + MM3D::CamField::Player).value_or(0);
                LOG_INFO(Core_ARM11,"Arrival lens mode: before={} active={} setting={} normal={} native={} ground={:08x} requested={}",
                    arrival_before,arrival_lens.active,guest.Read(cam + MM3D::CamField::SettingWord).value_or(0)>>16,
                    MM3D::FormCamera::NormalFov(guest,guest.Read(cam + MM3D::CamField::SettingWord).value_or(0)>>16).value_or(-1.f),
                    std::bit_cast<float>(guest.Read(cam + MM3D::CamField::Fov).value_or(0)),
                    player?guest.Read(player + MM3D::LinkField::GroundFlags).value_or(0):0,effective);
                ++form_trace_count;
                // Restoration checks pad_state.c_stick.{x,y}_raw_last when choosing free camera.
                const auto game=guest.Read(cam + MM3D::CamField::Game).value_or(0);
                const auto stick=[&](u32 offset) {
                    return std::bit_cast<float>(game?guest.Read(game+offset).value_or(0x7fc00000u):0x7fc00000u);
                };
                LOG_INFO(Core_ARM11,"Form camera mode: cam={:08x} requested={} mode_before={} effective={} radius={} saved={} c_stick_raw_last=({},{})",
                    cam,requested,mode_before?(*mode_before&65535):999u,effective,form_camera.radius,form_camera.saved,
                    stick(0x80),stick(0x84));
            }
            parent.jit->Regs()[4]=cam+0x100; // displaced ADD; native mode selection retained
            return;
        }
        if(swi==MM3D::CameraLive::ProjectionSVC) {
            // SVC is a synchronization boundary: R4 and S0 are live here.
            // Emulate the replaced VLDR, changing only its destination register.
            const u32 native=memory.Read32(parent.jit->Regs()[4]+0x18);
            struct CameraMemory {Memory::MemorySystem& memory;std::optional<u32> Read(u32 at){return memory.Read32OrNullopt(at);}} guest{memory};
            const auto projection=parent.jit->Regs()[4];
            const float configured=MM3D::CameraLive::ConfiguredFov(guest,projection,&projection_handoff,MM3D::guest_frames.load());
            const auto output = MM3D::CameraLive::ProjectionValue(native,configured);
            parent.jit->ExtRegs()[0]=output;
            // Manual form capture remains available for all supported forms, including Deku.
            if(MM3D::FormCamera::diagnostics.load()) {
                const auto ctx=memory.Read32(0x72f5c0);
                std::optional<u32> game,player,form;
                if(ctx) game=memory.Read32(ctx+0x16c);
                if(game) player=memory.Read32(*game + MM3D::PlayField::Player);
                if(player) form=memory.Read32(*player + MM3D::LinkField::ItemAndForm);
                const bool form_match=form&&(MM3D::FormCamera::SupportedForm(*form >> MM3D::LinkField::FormShift)||(*form >> MM3D::LinkField::FormShift) == MM3D::LinkForm::Deku);
                if(form_match&&memory.Read32(MM3D::CameraLive::CameraPointer)==projection) {
                    const auto indices=game?memory.Read32(*game + MM3D::PlayField::CameraIndices):std::optional<u32>{};
                    const unsigned index=indices?(*indices>>16):99;
                    const auto camera=(game&&index<4)?(MM3D::PlayField::CameraAt(*game, index)):0;
                    const auto mode=camera?memory.Read32(camera + MM3D::CamField::ModeWord):std::optional<u32>{};
                    const auto radius=camera?memory.Read32(camera + MM3D::CamField::Radius):std::optional<u32>{};
                    const u32 mode_value=mode?(u32(*mode)&65535):999u;
                    const float native_value=std::bit_cast<float>(native),output_value=std::bit_cast<float>(output),
                        radius_value=radius?std::bit_cast<float>(*radius):0.f;
                    std::array<u32,6> pose{};
                    for(unsigned axis=0;axis<6;++axis)pose[axis]=memory.Read32(projection+0x28+axis*4);
                    const bool changed=pose!=form_last_pose||mode_value!=form_last_mode||std::abs(native_value-form_last_native)>.05f||
                        std::abs(output_value-form_last_output)>.05f||std::abs(radius_value-form_last_radius)>.05f;
                    if(changed) {
                        ++form_projection_count;form_last_pose=pose;form_last_mode=mode_value;form_last_native=native_value;
                        form_last_output=output_value;form_last_radius=radius_value;
                        const auto coordinate=[&](u32 address) {
                            return std::bit_cast<float>(guest.Read(address).value_or(0));
                        };
                        LOG_INFO(Core_ARM11,"Form camera projection: form={} mode={} native_fov={} configured={} output_fov={} radius={} projection={:08x} eye=({},{},{}) at=({},{},{}) target={:08x} flags={:08x} camera={:08x} index={} setting={} player_pos=({},{},{}) aim_offset=({},{},{}) aim_recovery={} waiting_for_ground={}",
                            *form >> MM3D::LinkField::FormShift,mode_value,native_value,configured,output_value,radius_value,projection,
                            std::bit_cast<float>(pose[0]),std::bit_cast<float>(pose[1]),std::bit_cast<float>(pose[2]),
                            std::bit_cast<float>(pose[3]),std::bit_cast<float>(pose[4]),std::bit_cast<float>(pose[5]),
                            camera?guest.Read(camera + MM3D::CamField::Target).value_or(0):0,camera?guest.Read(camera + MM3D::CamField::FlagsAndPhase).value_or(0):0,
                            camera,index,camera?guest.Read(camera + MM3D::CamField::SettingWord).value_or(0)>>16:0,
                            coordinate(*player+0x24),coordinate(*player+0x28),coordinate(*player+0x2c),
                            camera?coordinate(camera+0xf8):0.f,camera?coordinate(camera+0xfc):0.f,
                            camera?coordinate(camera+0x100):0.f,pullback_return_aim.pulled_back,
                            pullback_return_aim.awaiting_landing);
                    }
                }
            }
            return;
        }
#endif
        svc_context.CallSVC(swi);
    }

    void ExceptionRaised(VAddr pc, Dynarmic::A32::Exception exception) override {
        switch (exception) {
        case Dynarmic::A32::Exception::UndefinedInstruction:
        case Dynarmic::A32::Exception::UnpredictableInstruction:
        case Dynarmic::A32::Exception::DecodeError:
        case Dynarmic::A32::Exception::NoExecuteFault:
            break;
        case Dynarmic::A32::Exception::Breakpoint:
#ifdef ENABLE_GDBSTUB
            if (GDBStub::IsConnected()) {
                parent.SetPC(pc);
                parent.ServeBreak(SIGTRAP);
                return;
            }
#endif
            break;
        case Dynarmic::A32::Exception::SendEvent:
        case Dynarmic::A32::Exception::SendEventLocal:
        case Dynarmic::A32::Exception::WaitForInterrupt:
        case Dynarmic::A32::Exception::WaitForEvent:
        case Dynarmic::A32::Exception::Yield:
        case Dynarmic::A32::Exception::PreloadData:
        case Dynarmic::A32::Exception::PreloadDataWithIntentToWrite:
        case Dynarmic::A32::Exception::PreloadInstruction:
            return;
        }

        static constexpr auto ExceptionToString = [](Dynarmic::A32::Exception e) -> std::string {
            switch (e) {
            case Dynarmic::A32::Exception::UndefinedInstruction:
                return "UndefinedInstruction";
            case Dynarmic::A32::Exception::UnpredictableInstruction:
                return "UnpredictableInstruction";
            case Dynarmic::A32::Exception::DecodeError:
                return "DecodeError";
            case Dynarmic::A32::Exception::NoExecuteFault:
                return "NoExecuteFault";
            case Dynarmic::A32::Exception::Breakpoint:
                return "Breakpoint";
            default:
                return fmt::format("Unknown({})", e);
            }
        };

        parent.SetPC(pc);
#ifdef ENABLE_GDBSTUB
        if (GDBStub::IsConnected()) {
            parent.ServeBreak(SIGILL);
        } else
#endif
        {
            Core::ExceptionType exc_type;
            switch (exception) {
            case Dynarmic::A32::Exception::UndefinedInstruction:
            case Dynarmic::A32::Exception::UnpredictableInstruction:
            case Dynarmic::A32::Exception::DecodeError:
            case Dynarmic::A32::Exception::NoExecuteFault:
                exc_type = Core::ExceptionType::UndefinedInstruction;
                break;
            case Dynarmic::A32::Exception::Breakpoint:
                exc_type = Core::ExceptionType::Break;
                break;
            default:
                exc_type = Core::ExceptionType::UndefinedInstruction;
                break;
            }
            Core::LogException(parent.system, exc_type);
        }
    }

    void AddTicks(std::uint64_t ticks) override {
        parent.GetTimer().AddTicks(ticks);
    }
    std::uint64_t GetTicksRemaining() override {
        s64 ticks = parent.GetTimer().GetDowncount();
        return static_cast<u64>(ticks <= 0 ? 0 : ticks);
    }
    std::uint64_t GetTicksForCode(bool is_thumb, VAddr, std::uint32_t instruction) override {
        return Core::TicksForInstruction(is_thumb, instruction);
    }

    ARM_Dynarmic& parent;
    Kernel::SVCContext svc_context;
    Memory::MemorySystem& memory;
};

ARM_Dynarmic::ARM_Dynarmic(Core::System& system_, Memory::MemorySystem& memory_, u32 core_id_,
                           std::shared_ptr<Core::Timing::Timer> timer_,
                           Core::ExclusiveMonitor& exclusive_monitor_)
    : ARM_Interface(core_id_, timer_), system(system_), memory(memory_),
      cb(std::make_unique<DynarmicUserCallbacks>(*this)),
      exclusive_monitor{dynamic_cast<Core::DynarmicExclusiveMonitor&>(exclusive_monitor_)} {
    SetPageTable(memory.GetCurrentPageTable());
}

ARM_Dynarmic::~ARM_Dynarmic() = default;

MICROPROFILE_DEFINE(ARM_Jit, "ARM JIT", "ARM JIT", MP_RGB(255, 64, 64));

void ARM_Dynarmic::Run() {
    ASSERT(memory.GetCurrentPageTable() == current_page_table);
    MICROPROFILE_SCOPE(ARM_Jit);
    if (break_flag) [[unlikely]] {
        return;
    }

#ifdef ENABLE_MM3D_PRESENTATION
    if(MM3D::CameraMidpoint::enabled.load() || MM3D::CameraLive::enabled.load() || MM3D::CameraLive::capture_requested.load() || MM3D::CameraLive::desired_fov.load()>45.f || MM3D::CameraLive::needs_service.load()) {
        const auto process=system.Kernel().GetCurrentProcess();
        if(process && process->codeset && MM3D::Region::Supported(process->codeset->program_id)) {
            struct CameraMemory {
                Memory::MemorySystem& memory;
                std::optional<u32> Read(u32 at) { return memory.Read32OrNullopt(at); }


            } camera_memory{memory};
            MM3D::CameraLive::Service(camera_memory,current_page_table.get(),std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        }
    }
    UpdateGlyphSnapMode();
    UpdateCameraTraceMode();
    if(camera_tracing && MM3D::CameraWriter::ShouldTrace()) {
        // Bound host time independently of guest progress/rendering. Each Step
        // returns after one instruction, including conditional and idle-loop code.
        for(unsigned i=0; i<256 && GetTimer().GetDowncount()>0; ++i) {
            if(!MM3D::CameraWriter::ShouldTrace()) break;
            const auto halt = MM3D::CameraWriter::StepWithSnapshot(*jit, cb->camera_instruction);
            if((halt & Dynarmic::HaltReason::UserDefined1) == Dynarmic::HaltReason::UserDefined1) break;
        }
    } else
#endif
    {
        jit->Run();
    }
#ifdef ENABLE_MM3D_PRESENTATION
    if (MM3D::NotebookInspector::enabled.load() && current_page_table) {
        struct Pages {
            Memory::MemorySystem& memory;
            Memory::PageTable& table;
            size_t size() const { return Memory::PAGE_TABLE_NUM_ENTRIES; }
            u8* operator[](size_t i) {
                if (table.attributes[i] == Memory::PageType::RasterizerCachedMemory)
                    return memory.GetPointer(static_cast<u32>(i << 12));
                return table.GetPointerArray()[i];
            }
        } pages{memory, *current_page_table};
        MM3D::NotebookInspector::Poll(pages, current_page_table.get());
    }
#endif
}

void ARM_Dynarmic::Step() {
    if (break_flag) [[unlikely]] {
        return;
    }

#ifdef ENABLE_MM3D_PRESENTATION
    UpdateGlyphSnapMode();
    UpdateCameraTraceMode();
    if(camera_tracing && MM3D::CameraWriter::ShouldTrace()) MM3D::CameraWriter::StepWithSnapshot(*jit, cb->camera_instruction);
    else
#endif
        jit->Step();
}

#ifdef ENABLE_MM3D_PRESENTATION
void ARM_Dynarmic::UpdateGlyphSnapMode() {
    using namespace MM3D::NativeMenuRate;
    const auto page=scene.load(std::memory_order_relaxed);
    const bool prompts=Inventory(page) || page==Scene::Gear || page==Scene::Notebook ||
                       page==Scene::ShowPictograph || cb->item_present_hook.panel!=0;
    const auto update=[&](bool& active,bool wanted,u32 address) {
        if (active==wanted) return;
        active=wanted;
        for (auto* cache : {&jits,&camera_other_jits})
            for (const auto& entry : *cache) entry.second->InvalidateCacheRange(address,4);
    };
    update(intercept_glyph_snap,prompts || MM3D::DialogueScale::fractional_text.load(),
           MM3D::DialogueScale::GlyphSnap);
    update(intercept_prompt_sprites,prompts,MM3D::DialogueScale::PromptSpriteSnap);
}

void ARM_Dynarmic::UpdateCameraTraceMode() {
    const bool wanted = MM3D::CameraWriter::ShouldTrace();
    if(wanted == camera_tracing) return;
    ThreadContext saved{};
    SaveContext(saved);
    // Switching backends may spuriously fail an outstanding exclusive store;
    // ARM permits this. Do not carry a stale local reservation into the new JIT.
    jit->ClearExclusiveState();
    jit = nullptr;
    jits.swap(camera_other_jits);
    camera_tracing = wanted;
    SetPageTable(current_page_table);
    jit->ClearExclusiveState();
    LoadContext(saved);
}
#endif
void ARM_Dynarmic::SetPC(u32 pc) {
    jit->Regs()[15] = pc;
}

u32 ARM_Dynarmic::GetPC() const {
    return jit->Regs()[15];
}

u32 ARM_Dynarmic::GetReg(int index) const {
    return jit->Regs()[index];
}

void ARM_Dynarmic::SetReg(int index, u32 value) {
    jit->Regs()[index] = value;
}

u32 ARM_Dynarmic::GetVFPReg(int index) const {
    return jit->ExtRegs()[index];
}

void ARM_Dynarmic::SetVFPReg(int index, u32 value) {
    jit->ExtRegs()[index] = value;
}

u32 ARM_Dynarmic::GetVFPSystemReg(VFPSystemRegister reg) const {
    switch (reg) {
    case VFP_FPSCR:
        return jit->Fpscr();
    case VFP_FPEXC:
        return fpexc;
    default:
        UNREACHABLE_MSG("Unknown VFP system register: {}", reg);
    }

    return UINT_MAX;
}

void ARM_Dynarmic::SetVFPSystemReg(VFPSystemRegister reg, u32 value) {
    switch (reg) {
    case VFP_FPSCR:
        jit->SetFpscr(value);
        return;
    case VFP_FPEXC:
        fpexc = value;
        return;
    default:
        UNREACHABLE_MSG("Unknown VFP system register: {}", reg);
    }
}

u32 ARM_Dynarmic::GetCPSR() const {
    return jit->Cpsr();
}

void ARM_Dynarmic::SetCPSR(u32 cpsr) {
    jit->SetCpsr(cpsr);
}

u32 ARM_Dynarmic::GetCP15Register(CP15Register reg) const {
    switch (reg) {
    case CP15_THREAD_UPRW:
        return cp15_state.cp15_thread_uprw;
    case CP15_THREAD_URO:
        return cp15_state.cp15_thread_uro;
    default:
        UNREACHABLE_MSG("Unknown CP15 register: {}", reg);
    }

    return 0;
}

void ARM_Dynarmic::SetCP15Register(CP15Register reg, u32 value) {
    switch (reg) {
    case CP15_THREAD_UPRW:
        cp15_state.cp15_thread_uprw = value;
        return;
    case CP15_THREAD_URO:
        cp15_state.cp15_thread_uro = value;
        return;
    default:
        UNREACHABLE_MSG("Unknown CP15 register: {}", reg);
    }
}

void ARM_Dynarmic::SaveContext(ThreadContext& ctx) {
    ctx.cpu_registers = jit->Regs();
    ctx.cpsr = jit->Cpsr();
    ctx.fpu_registers = jit->ExtRegs();
    ctx.fpscr = jit->Fpscr();
    ctx.fpexc = fpexc;
}

void ARM_Dynarmic::LoadContext(const ThreadContext& ctx) {
    jit->Regs() = ctx.cpu_registers;
    jit->SetCpsr(ctx.cpsr);
    jit->ExtRegs() = ctx.fpu_registers;
    jit->SetFpscr(ctx.fpscr);
    fpexc = ctx.fpexc;
}

void ARM_Dynarmic::PrepareReschedule() {
    if (jit->IsExecuting()) {
        jit->HaltExecution();
    }
}

void ARM_Dynarmic::ClearInstructionCache() {
#ifdef ENABLE_MM3D_PRESENTATION
    cb->pause_world={};
    cb->menu_page_switch={};cb->menu_memory={};cb->menu_backdrop={};cb->menu_sound_context=0;cb->menu_close_cue={};
    for(const auto& j : camera_other_jits) j.second->ClearCache();
#endif
    for (const auto& j : jits) {
        j.second->ClearCache();
    }
}

void ARM_Dynarmic::InvalidateCacheRange(u32 start_address, std::size_t length) {
    jit->InvalidateCacheRange(start_address, length);
#ifdef ENABLE_MM3D_PRESENTATION
    // Also invalidate the dormant mode's cache for the active process.
    auto other = camera_other_jits.find(current_page_table);
    if(other != camera_other_jits.end()) other->second->InvalidateCacheRange(start_address, length);
#endif
}

void ARM_Dynarmic::ClearExclusiveState() {
    jit->ClearExclusiveState();
}

std::shared_ptr<Memory::PageTable> ARM_Dynarmic::GetPageTable() const {
    return current_page_table;
}

void ARM_Dynarmic::SetPageTable(const std::shared_ptr<Memory::PageTable>& page_table) {
    current_page_table = page_table;
    ThreadContext ctx{};
    if (jit) {
        SaveContext(ctx);
    }

    auto iter = jits.find(current_page_table);
    if (iter != jits.end()) {
        jit = iter->second.get();
        LoadContext(ctx);
        return;
    }

    auto new_jit = MakeJit();
    jit = new_jit.get();
    LoadContext(ctx);
    jits.emplace(current_page_table, std::move(new_jit));
}

void ARM_Dynarmic::ServeBreak([[maybe_unused]] int signal) {
#ifdef ENABLE_GDBSTUB
    GDBStub::Break(signal);
#endif
}

std::unique_ptr<Dynarmic::A32::Jit> ARM_Dynarmic::MakeJit() {
    Dynarmic::A32::UserConfig config;
    config.callbacks = cb.get();
    if (current_page_table
#ifdef ENABLE_MM3D_PRESENTATION
        && !camera_tracing
#endif
    ) {
        config.page_table = &current_page_table->GetPointerArray();
    }
#ifdef ENABLE_MM3D_PRESENTATION
    if(camera_tracing) config.code_cache_size = 16 * 1024 * 1024;
#endif
    config.coprocessors[15] = std::make_shared<DynarmicCP15>(cp15_state);
    config.define_unpredictable_behaviour = true;

    // Multi-process state
    config.processor_id = GetID();
    config.global_monitor = &exclusive_monitor.monitor;

    return std::make_unique<Dynarmic::A32::Jit>(config);
}

} // namespace Core
