// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "mm3d/bomber_approach.h"
#include "mm3d/classic_anju_dialogue.h"
#include "mm3d/classic_bomber_glide.h"
#include "mm3d/classic_bomber_locations.h"
#include "mm3d/classic_bomber_scene.h"
#include "mm3d/classic_bomber_fan.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/classic_soaring_dialogue.h"
#include "mm3d/classic_spider_house_dialogue.h"
#include "mm3d/classic_well.h"
#include "mm3d/classic_well_dialogue.h"
#include "mm3d/classic_stone_mask_resources.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_tatl_dialogue.h"
#include "mm3d/control_swap_text.h"
#include "mm3d/name_keyboard.h"
#include "mm3d/notebook_popup_dialogue.h"
#include "mm3d/poe_preview.h"

using namespace MM3D::ClassicBombers;
void Check(bool ok, const char* label) {
    if (!ok)
        throw std::runtime_error(label);
}
struct Memory {
    std::map<U32, U32> words;
    std::optional<U32> Read(U32 a) {
        if (!words.contains(a))
            return {};
        return words[a];
    }
    U32 Read32(U32 a) { return words[a]; }
    void Write32(U32 a, U32 v) { words[a] = v; }
    U32 Read8(U32 a) {
        return (words[a & ~3u] >> ((a & 3) * 8)) & 255;
    }
    U32 Read16(U32 a) {
        return Read8(a) | (Read8(a + 1) << 8);
    }
    void Write8(U32 a, U32 value) {
        auto& v = words[a & ~3u];
        auto shift = (a & 3) * 8;
        v = (v & ~(255u << shift)) | ((value & 255) << shift);
    }
    void Write16(U32 a, U32 value) {
        auto& v = words[a & ~3u];
        auto shift = (a & 2) * 8;
        v = (v & ~(65535u << shift)) | ((value & 65535) << shift);
    }
    void Write(U32 a, U32 v) {
        words[a] = v;
    }
};
void CheckNotebookCamera() {
    Memory m;
    constexpr U32 play = 0x08041de0, cam = play + 0x408;
    constexpr U32 jim = 0x091c09b0, player = 0x09000000, sp = 0x0fff0000;
    m.Write(sp + 0x24, cam + 0x30);
    m.Write(sp + 0x78, cam + 0x100);
    m.Write(cam + 0xa0, play);
    m.Write(cam + 0xa4, player);
    m.Write(cam + 0xbc, jim);
    m.Write(cam + 0x3c, jim);
    m.Write(cam + 0x158, 11);
    m.Write(play + 0xa78, 0);
    m.Write(play + 0x20dc, player);
    m.Write(player + 0x1fc, 4u << 24);
    m.Write(jim + 0xb5c, Lineup::ChallengeDialogue);
    m.Write16(jim + 0xb98, 3);
    m.Write16(jim + 0xbce, 0);
    m.Write16(jim + 0x11a, JimRules);
    m.Write(cam + 0x2c, 30);
    m.Write(cam + 0x4c, 30);
    m.Write(cam + 0x110, std::bit_cast<U32>(45.f));
    m.Write(cam + 0x20, std::bit_cast<U32>(35.f));
    m.Write(cam + 0x50, std::bit_cast<U32>(-666.f));
    m.Write(cam + 0x5c, std::bit_cast<U32>(-666.03064f));
    m.Write(sp + 0x2c, 0x1234); // retain TALK's pitch
    auto run = [&](int start, int first, int other, int chosen, int fallback) {
        auto copy = m;
        copy.Write(sp + 0x40, start);
        copy.Write16(sp + 0x2e, first);
        copy.Write(sp + 0xa8, other);
        auto expected = copy.words;
        expected[sp + 0x2c] = (U32(chosen) << 16) | 0x1234;
        expected[sp + 0xa8] = U32(fallback);
        std::array<U32, 16> r{};
        std::array<U32, 64> fp{};
        r[4] = cam;
        r[13] = sp;
        r[15] = NotebookCamera::TalkSetup + 4;
        const auto svc = Instruction(NotebookCamera::TalkSetup, 0xe1dd02fe) & 0xffffff;
        Check(svc >= FirstSVC && svc < FirstSVC + std::size(Sites), "TALK setup hook");
        Handle(copy, r, fp, svc - FirstSVC);
        Check(r[0] == U32(chosen) && r[15] == NotebookCamera::TalkSetup + 4, "resume native TALK setup");
        Check(copy.words == expected, "only the two TALK yaw candidates may change");
    };
    status = Status::On;
    // Native candidate pairs from the five lineup positions, in binary angles.
    // The last slot needs a smaller turn even on the nearer side.
    run(-8, 8932, 3540, 3540, 8932);
    run(-8, 6184, -966, -966, 6184);
    run(-8, -5421, 1903, 1903, -5421);
    run(-8, -8527, -2681, -2681, -8527);
    run(-8, -9900, -6704, -8 - NotebookCamera::ReturnArc, -9900);
    run(0, 5000, 6000, NotebookCamera::ReturnArc, 6000);
    run(32760, -32760, 24000, -32760, 24000); // short turn across signed wrap
    run(-32000, 21000, 31000, 31000, 21000);
    run(-15565, -11015, 12000, -11015, 12000); // already short enough
    for (auto [address, value] : std::array<std::pair<U32, U32>, 9>{{
             {jim + 0xb5c, 0x380760}, {jim + 0xb98, 4}, {jim + 0x118, 0}, {player + 0x1fc, 3u << 24},
             {play + 0xa78, 1u << 16}, {cam + 0x158, 0}, {cam + 0xbc, 0}, {cam + 0x3c, 0},
             {sp + 0x24, 0}}}) {
        const auto saved = m.words.at(address);
        m.words[address] = value;
        run(-8, -9900, -6704, -9900, -6704);
        m.words[address] = saved;
    }
    // The hideout uses the same rules message with its own action and route
    // flag. Its arrival angle varies with Link's position in the alley.
    m.Write16(jim + 0xbce, 1);
    m.Write16(jim + 0xb98, 0);
    m.Write(jim + 0xb5c, 0x380760);
    run(16384, 23969, 13603, 13603, 23969);
    run(16384, 10621, 20641, 20641, 10621);
    run(16384, 7468, 17534, 17534, 7468);
    for (U32 message : {0x72fu, 0x730u, 0x734u, 0x735u}) {
        m.Write16(jim + 0x11a, message);
        run(16384, 10621, 20641, 10621, 20641);
    }
    m.Write16(jim + 0x11a, JimRules);
    status = Status::Off;
    run(16384, 10621, 20641, 10621, 20641);
}
void Gameplay() {
    Memory m;
    for (const auto& s : Sites) {
        m.words[s.pc] = s.word;
        m.words[s.pc + 4] = s.next;
    }
    for (const auto& s : Lineup::Code)
        m.words[s.pc] = s.word;
    m.words[Lineup::RotateHead] ^= 1;
    Check(!CodeMatches(m), "reject modified head callback");
    m.words[Lineup::RotateHead] ^= 1;
    constexpr U32 self = 0x1000000, base = 0x1200000;
    m.words[self + 4] = base;
    m.words[self + 8] = base + 16;
    m.words[self + 16] = 20;
    m.words[base] = 0x47534d47;
    m.words[base + 8] = Count;
    m.words[Quest] = 0x99;
    m.words[Events] = 0x100000;
    m.words[Week] = 0;
    auto start = [&](U32 language, bool enabled = true, bool translation = false) {
        status = Status::Waiting;
        requested = enabled;
        m.words[base + 12] = language;
        Message(m, self, 0, translation);
        return status.load();
    };
    Check(start(2, false) == Status::Off, "default");
    Check(start(2, true, true) == Status::Unsupported, "translated");
    Check(start(512) == Status::Unsupported, "unknown language");
    Check(start(2) == Status::Unsupported, "unprepared scene");
    resources_ready = true;
    m.words[base + 8] = OriginalCount;
    Check(start(2) == Status::Unsupported, "no supplemental dialogue");
    m.words[base + 8] = Count;
    m.words[Sites[0].pc] ^= 4;
    Check(start(2) == Status::Unsupported, "changed instructions");
    m.words[Sites[0].pc] ^= 4;
    for (const auto& s : Sites)
        m.words[s.pc] = Instruction(s.pc, s.word);
    for (const auto& archive : Archives)
        Check(start(archive.language) == Status::On, "supported language");
    Message(m, self, 0x2053, false);
    Check(m.words[Quest] == 0x99, "ordinary farewell");
    Message(m, self, 0x71c, false);
    Check(m.words[Quest] == (0x99 | Notebook) && m.words[Events] == 0x100000, "pending membership");
    requested = false;
    Message(m, self, 0x715, false);
    Check(status == Status::On && AwaitingNotebook(m), "disable takes effect next boot");
    std::array<U32, 16> r{};
    std::array<U32, 64> fp{};
    auto run = [&](U32 pc) {
        for (U32 i = 0; i < std::size(Sites); ++i)
            if (Sites[i].pc == pc) {
                Handle(m, r, fp, i);
                return;
            }
        throw std::runtime_error("missing site");
    };
    constexpr U32 play = 0x2100000, box = 0x2300000;
    auto closePickup = [&](U32 pc, U32 id, U32 count) {
        r[0] = play;
        r[1] = PendingEventCount;
        r[4] = box;
        m.Write16(box + CurrentMessage, id);
        m.Write16(play + EventMessage, 0xffff);
        m.Write16(play + PendingEvents, 12);
        m.Write16(play + PendingEventCount - 1, (count << 8) | 0xab);
        run(pc);
        Check(m.Read8(play + PendingEventCount - 1) == 0xab, "preserve adjacent field");
        return r[1];
    };
    auto checkHideout = [&](bool relocated) {
        auto load = [&](U32 pc, U32 literal, unsigned reg, float original) {
            m.words[literal] = std::bit_cast<U32>(original);
            fp.fill(0);
            run(pc);
            const float value = std::bit_cast<float>(fp[reg]);
            Check(relocated || value == original, "preserve native position outside the quest");
            return value;
        };
        const float triggerX = load(0x4b6978, 0x4b6b04, 0, 1340);
        const float triggerZ = load(0x4b697c, 0x4b6b08, 1, -1795);
        float x = load(0x33e6ac, 0x33e6fc, 0, 1360);
        float z = load(0x33e6b0, 0x33e700, 1, -1870);
        const float stopX = load(0x38067c, 0x380740, 16, 1350);
        const float stopZ = load(0x3806a4, 0x380744, 0, -1800);
        const float inverseZ = load(0x3806b8, 0x380748, 2, 1800);
        if (!relocated)
            return;

        auto triggers = [&](float linkX, float linkZ) {
            return std::hypot(linkX - triggerX, linkZ - triggerZ) < 80;
        };
        Check(!triggers(1380, -2088) && triggers(1375, -2088), "first step out of the alley");
        Check(triggers(1370, -2108) && triggers(1370, -2068), "both sides of the exit");
        Check(!triggers(1340, -1795), "no trigger at the old corner");
        Check(x < 1375 && z < -2117 && z < stopZ, "Jim runs in from the right");
        Check(stopX < 1375 && std::abs(stopZ + 2088) < 10, "Jim stops in front of Link");

        // Replay the native approach and its separate four-unit arrival test.
        for (int frame = 0; frame < 45; ++frame) {
            x += std::clamp((stopX - x) * 0.3f, -2.0f, 2.0f);
            z += std::clamp((stopZ - z) * 0.3f, -2.0f, 2.0f);
            if (std::hypot(x - stopX, z + inverseZ) < 4) {
                Check(frame >= 30, "keep the run visible before dialogue");
                return;
            }
        }
        Check(false, "Jim reaches the conversation trigger");
    };
    checkHideout(true);
    for (const auto& s : Sites) {
        if (s.action != Action::QuestRead)
            continue;
        r[(s.word >> 16) & 15] = SaveBase;
        run(s.pc);
        Check(r[(s.word >> 12) & 15] == 0x99 && m.words[Quest] == (0x99 | Notebook),
              "masked only on read");
    }
    auto checkAlarmTutorial = [&](bool deferred) {
        for (U32 flags : {0x15u, 0x55u}) {
            const U32 saved = 0xaabb00ccu | (flags << 8);
            m.words[AlarmFlags & ~3u] = saved;
            const U32 expected = deferred ? flags | AlarmTutorialSeen : flags;
            r[11] = SaveBase + 0x1000;
            run(0x2e3474);
            Check(r[0] == expected, "Romani alarm tutorial");
            for (U32 pc : {0x51abc8u, 0x51b3dcu}) {
                r[0] = SaveBase + 0x1000;
                run(pc);
                Check(r[1] == expected, "Anju and Gorman alarm tutorial");
            }
            Check(m.words[AlarmFlags & ~3u] == saved, "do not consume the alarm tutorial");
        }
    };
    auto checkAccess = [&](bool member) {
        checkAlarmTutorial(!member);
        r[0] = SaveBase;
        const U32 flags = m.words[Quest];
        run(0x7d071c);
        const U32 visible = member ? flags : flags & ~Notebook;
        Check(r[3] == ((visible >> 16) & 255) && m.words[Quest] == flags,
              "Start/Select respects membership without changing the save");
        r[9] = SaveBase + 0x1000;
        m.words[Week] |= 0x80;
        run(0x56e41c);
        Check(r[0] == (member ? 0x80 : 0), "member greeting only after receipt");
        Check(m.words[Week] & 0x80, "preserve weekly flag");
        for (U32 form : {4u, 3u, 2u, 1u}) {
            const U32 expected = !member && form == 4 ? 0 : form;
            r[9] = 0x2100000;
            m.words[r[9] + 0x1fc] = form << 24;
            for (U32 pc : {0x56de8cu, 0x56e0c4u, 0x56e394u}) {
                run(pc);
                Check(r[0] == expected, "approach and manual talk");
            }
            // Advancing an ordinary greeting rechecks eligibility using a different register.
            r[11] = r[9];
            r[9] = 0x2200000;
            m.words[r[9] + 0x1fc] = 1u << 24;
            run(0x56836c);
            Check(r[0] == expected && m.Read8(r[11] + 0x1ff) == form,
                  "no mid-conversation switch to a rumor");
        }
    };
    m.words[Quest] |= 0xa50000;
    checkAccess(false);
    m.words[Quest] = 0x99 | Notebook;
    r[4] = 0x2000000;
    r[0] = 0x719;
    run(0x37e3c8);
    Check(m.Read16(r[4] + 26) == 0x71d, "greeting");
    run(0x4d1e80);
    Check(r[2] == 2 && m.Read16(r[4] + 164) == 4, "invite");
    m.Write16(r[4] + 198, 1);
    run(0x4d1e80);
    Check(m.Read16(r[4] + 164) == 3, "declined");
    m.words[Week] = Retry;
    run(0x4d1e80);
    Check(m.Read16(r[4] + 164) == 11, "retry");
    Check(start(2, false) == Status::Off, "restart off");
    run(0x4d1e80);
    Check(r[2] == 0, "vanilla human balloon reaction when disabled");
    Check(closePickup(0x1d7864, NotebookPickup, 0) == 0, "original pickup timing when disabled");
    requested = true;
    Message(m, self, 0x71c, false);
    Check(status == Status::Off, "enable takes effect next boot");
    r[0] = 0x719;
    run(0x37e3c8);
    Check(m.Read16(r[4] + 26) == 0x719, "vanilla Jim greeting");
    checkHideout(false);
    checkAccess(true);
    r[9] = SaveBase;
    run(0x4b6950);
    Check(r[0] == (0x99 | Notebook), "vanilla ownership");
    start(2);
    for (U32 pc : {0x1d7864u, 0x1d7e5cu}) {
        Check(closePickup(pc, 0x51, 0) == 0, "ordinary pickup");
        Check(closePickup(pc, NotebookPickup, 1) == 1 && m.Read16(play + PendingEvents) == 12 &&
                  m.Read16(play + EventMessage) == 0xffff, "preserve unrelated event");
        Check(closePickup(pc, NotebookPickup, 0) == 1 &&
                  m.Read16(play + PendingEvents) == ReceiptEvent &&
                  m.Read16(play + EventMessage) == NotebookPickup, "queue at pickup close");
    }
    m.Write8(play + PendingEventCount, 0);
    m.Write16(play + EventMessage, 0xffff);
    r[8] = play + 0x8320;
    r[6] = 0x715;
    run(0x1cd00c);
    Check(r[0] == ~U32{0} && !m.Read8(play + PendingEventCount), "signed native gate");
    r[6] = JimRules;
    run(0x1cd00c);
    run(0x1cd00c);
    Check(r[0] == NotebookPickup && m.Read8(play + PendingEventCount) == 1 &&
              m.Read16(play + PendingEvents) == ReceiptEvent, "direct transition queues once");
    Check(Instruction(0x2c463c, 0xe3a00000) == 0xe3a00000, "leave native pickup intact");
    r[3] = SaveBase;
    run(0x2204fc);
    Check(m.words[Events] == 0x100000 && !(r[4] & Notebook), "allow receipt into queue");
    m.words[Events] |= Received;
    r[1] = SaveBase;
    run(0x1d2850);
    Check((r[1] & Notebook) && m.words[Events] == (0x100000 | Received),
          "receipt can update the code entry and show the native popup");
    Check(closePickup(0x1d7864, NotebookPickup, 0) == 0, "do not bind an already received Notebook");
    r[3] = SaveBase;
    run(0x2204fc);
    Check((r[4] & Notebook) && (m.words[Events] & Received),
          "the native farewell sees the completed receipt and skips the duplicate");
    r[4] = 0x2000000;
    m.words[Week] = JoinedThisCycle;
    run(0x4d1e80);
    Check(r[2] == 0, "already joined this cycle, use member greeting after the pop");
    r[0] = 0x719;
    run(0x37e3c8);
    Check(m.Read16(r[4] + 26) == 0x71e && m.Read16(r[4] + 0xaa4) == 0 &&
              m.Read16(r[4] + 0xaa6) == 3,
          "Jim recognizes the player after joining");
    m.words[Week] = 0;
    r[0] = 0x719;
    run(0x37e3c8);
    Check(m.Read16(r[4] + 26) == 0x71d && !AwaitingNotebook(m),
          "Jim forgets after a reset, player keeps notebook");
    // The balloon hook uses Jim + 0xb00. The greeting hook uses Jim + 0x100.
    r[4] += 0xa00;
    m.Write16(r[4] + 198, 0);
    run(0x4d1e80);
    Check(r[2] == 2 && m.Read16(r[4] + 164) == 4, "new cycle balloon invitation with notebook");
    m.Write16(r[4] + 198, 1);
    run(0x4d1e80);
    Check(r[2] == 2 && m.Read16(r[4] + 164) == 3, "repeat invitation after declining");
    m.words[Week] = Retry;
    run(0x4d1e80);
    Check(r[2] == 2 && m.Read16(r[4] + 164) == 11, "retry with notebook after popping balloon");
    r[4] -= 0xa00;
    r[0] = 0x719;
    run(0x37e3c8);
    Check(m.Read16(r[4] + 26) == 0x712 && m.Read16(r[4] + 0xaa6) == 2,
          "retry with notebook after balloon respawns");
    m.words[Week] = 0;
    r[0] = SaveBase;
    run(0x490804);
    Check((r[0] & Notebook) && !AwaitingNotebook(m), "replay skips duplicate notebook reward");
    start(2);
    checkHideout(false);
    checkAccess(true);
    r[9] = SaveBase;
    run(0x4b6950);
    Check(r[0] == (0x99 | Notebook), "no repeat");
    run(0x4d1e80);
    Check(r[2] == 0, "member");

    constexpr U32 jim = 0x2000000;
    r[0] = jim;
    m.Write16(jim + 0x96, 0x4321);
    m.Write16(jim + 0x11a, JimRules);
    run(0x380764);
    Check(r[4] == jim && m.Read16(jim + 0x32) == 0x4321 && m.Read16(jim + 0xc2) == 0x4321,
          "face Link during rules");
    m.Write16(jim + 0x11a, 0x735);
    m.Write16(jim + 0x96, 0xa123);
    run(0x380764);
    Check(m.Read16(jim + 0x32) == 0x4321, "leave departure alone");

    // Exercise the limb callback without touching the whole actor's pose.
    m.Write16(jim + 0xc2, 0x4321);
    m.Write16(jim + 0xb62, 0xe000);
    auto limb = [&](U32 action, U32 step, U32 part, U32 role, bool turns) {
        m.Write(jim + 0xb5c, action);
        m.Write16(jim + 0xb98, step);
        m.Write(jim + 0xbcc, role);
        r[0] = play;
        r[1] = part;
        r[2] = 0x2500000;
        r[3] = jim;
        r[14] = 0x123456;
        r[15] = 0x4b6be0;
        run(0x4b6bdc);
        Check(r[14] == 0x123456 && r[2] == 0x2500000, "preserve return and bone matrix");
        if (turns) {
            Check(r[15] == Lineup::RotateHead && m.Read16(r[3] + 0xb6e) == 0xe000,
                  "use Jim's smoothed head angle");
        } else {
            Check(!r[0] && r[3] == jim && r[15] == 0x4b6be0, "leave native limb alone");
        }
        Check(m.Read16(jim + 0x32) == 0x4321 && m.Read16(jim + 0xc2) == 0x4321,
              "keep feet facing down the row's original axis");
    };
    for (bool enabled : {true, false}) {
        start(2, enabled);
        for (U32 part = 0; part < 17; ++part) {
            const bool head = enabled && part == 9;
            for (U32 step = 0; step <= 5; ++step)
                limb(Lineup::ChallengeDialogue, step, part, 0, head && step < 5);
            for (U32 action : {Lineup::OfferNotebook, Lineup::WaitForTalk}) {
                limb(action, 2, part, 0, head);
                limb(action, 2, part, 1u << 16, false); // hideout
            }
            limb(Lineup::ChallengeDialogue, 0, part, 1, false);
            limb(0x4aebd4, 4, part, 0, false); // number reveal
        }
    }

    constexpr U32 bomber = 0x2200000, player = 0x2300000;
    m.words[bomber] = 0x20f;
    m.words[bomber + 0xb68] = 0x56dd04;
    m.words[Events] |= Received;
    for (bool classic : {false, true}) {
        start(256, classic);
        Check(LookupId(m, self, JimRules) == (classic ? NotebookRules : JimRules) &&
                  LookupId(m, self, NotebookRules) == NotebookRules &&
                  LookupId(m, self, 0x717) == 0x717, "only redirect the handoff rules");
        m.words[base + 8] = OriginalCount;
        Check(LookupId(m, self, JimRules) == JimRules, "leave unexpanded archives alone");
        m.words[base + 8] = Count;
        for (bool disabled : {true, false}) {
            MM3D::BomberApproach::disabled = disabled;
            Check(MM3D::BomberApproach::Suppress(m, bomber) == disabled,
                  "automatic approaches follow their own setting");
            for (U32 pc : {0x56de8cu, 0x56e0c4u, 0x56e394u, 0x56836cu}) {
                r[9] = r[11] = player;
                m.Write8(player + 0x1ff, 4);
                run(pc);
                Check(r[0] == 4 && m.Read8(player + 0x1ff) == 4,
                      "members can hear rumors even with automatic approaches off");
            }
        }
    }

    disable_rumors = true;
    m.words[base + 8] = OriginalCount;
    Check(start(2, false) == Status::Unsupported && !RumorsDisabled(),
          "never select the missing human greeting on an unexpanded archive");
    m.words[base + 8] = Count;
    for (const auto& site : Sites) {
        const bool roaming = site.action == Action::Rumor || site.action == Action::MemberGreeting;
        Check((Instruction(site.pc, site.word, true) != site.word) == roaming,
              "standalone rumor setting leaves Jim and Notebook ownership unhooked");
    }
    for (bool classic : {false, true}) {
        for (const auto& archive : Archives) {
            Check(start(archive.language, classic) == (classic ? Status::On : Status::Off) &&
                      RumorsDisabled() && !AwaitingNotebook(m), "members can disable rumors in every region");
            r[5] = bomber + 0xb00;
            r[9] = SaveBase + 0x1000;
            m.Write8(Week, JoinedThisCycle | 1);
            for (U32 slot = 0; slot <= 4; ++slot) {
                m.Write16(bomber + 0xbaa, slot);
                run(0x56e41c);
                Check(r[0] == (slot ? 1u : JoinedThisCycle | 1u) && m.Read8(Week) == (JoinedThisCycle | 1u),
                      "blue hats use the initial greeting without changing Jim or membership");
            }
            for (U32 form : {0u, 1u, 2u, 3u, 4u}) {
                r[9] = r[11] = player;
                m.Write8(player + 0x1ff, form);
                for (U32 pc : {0x56de8cu, 0x56e0c4u, 0x56e394u, 0x56836cu}) {
                    run(pc);
                    Check(r[0] == (form == 4 ? 0 : form) && m.Read8(player + 0x1ff) == form,
                          "block approach, rumor selection and advance while preserving form reactions");
                }
            }
        }
    }
    disable_rumors = false;
}

Bytes Load(const char* file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
void CheckBomberGlide() {
    namespace G = MM3D::ClassicBomberGlide;
    namespace Locations = MM3D::ClassicBomberLocations;
    Memory m;
    for (auto s : G::Guards) m.Write32(s.pc, s.word);
    for (auto s : G::Sites) {
        m.Write32(s.pc, s.word);
        Check(G::Instruction(s.pc, s.word) != s.word && !G::Instruction(s.pc, 0),
              "glide instruction signature");
    }
    Check(G::CodeMatches(m), "compatible glide code");
    m.Write32(G::ChangeAnim, 0);
    Check(!G::CodeMatches(m), "reject incompatible animation code");

    constexpr U32 kid = 0x10000, bird = 0x20000, play = 0x30000, player = 0x40000, sp = 0x50000;
    std::array<U32, 16> r{};
    std::array<U32, 64> fp{};
    m.Write16(kid, 0x20e);
    m.Write16(kid + 28, 0xb22);
    for (U32 offset : {8u, 36u}) {
        m.Write32(kid + offset, G::Bits(1291));
        m.Write32(kid + offset + 4, G::Bits(300));
        m.Write32(kid + offset + 8, G::Bits(-808));
    }
    m.Write32(play + 0x20dc, player);
    r[4] = kid;
    r[5] = play;
    r[13] = sp;
    r[0] = G::Wander;
    Locations::enabled = false;
    G::Handle(m, r, fp, G::Spawn);
    Check(!r[15] && m.Read32(kid + G::Action) == G::Wander, "default has no Cucco");
    Locations::enabled = true;
    m.Write16(kid + 28, 0xb21);
    Check(!G::Rooftop(m, kid), "other hiders unchanged");
    m.Write16(kid + 28, 0xb22);
    G::Handle(m, r, fp, G::SavePlay);
    G::Handle(m, r, fp, G::Spawn);
    Check(r[15] == G::SpawnActor && r[1] == play && r[2] == G::Cucco &&
              m.Read32(sp + 8) == 2 && fp[1] == G::Bits(330), "spawn a held Cucco");
    auto failed = r;
    failed[0] = 0;
    G::Handle(m, failed, fp, G::FinishInit);
    Check(failed[13] == sp + 20 && !m.Read32(kid + G::Bird), "spawn failure exits normally");
    m.Write16(bird, G::Cucco);
    m.Write32(bird + 0x140, G::CuccoUpdate);
    r[0] = bird;
    G::Handle(m, r, fp, G::FinishInit);
    Check(r[15] == G::ChangeAnim && r[1] == 11 && m.Read32(kid + G::Bird) == bird,
          "hold animation and attachment");
    G::Handle(m, r, fp, G::FinishInit);
    Check(r[13] == sp + 20, "return from animation once");

    r[6] = play;
    const auto update = [&] {
        r[15] = G::Sites[G::Update].pc + 4;
        G::Handle(m, r, fp, G::Update);
    };
    m.Write8(kid + 0x94, 1);
    m.Write32(kid + 0x9c, G::Bits(100));
    m.Write32(player + 40, G::Bits(100));
    update();
    Check(!m.Read32(kid + G::Speed) && r[15] == G::Move, "wait above the street");
    m.Write32(player + 40, G::Bits(300));
    m.Write32(kid + 0x9c, G::Bits(200));
    update();
    Check(!m.Read32(kid + G::Speed), "wait outside approach radius");
    m.Write32(kid + 0x9c, G::Bits(199));
    update();
    Check(m.Read32(kid + G::Speed) == G::Bits(2), "run toward edge");
    m.Write8(kid + 0x94, 0);
    m.Write32(kid + 0x9c, G::Bits(500));
    update();
    Check(m.Read32(kid + G::Speed) == G::Bits(4) && !m.Read32(bird + 0x6f8),
          "keep gliding away from Link");
    auto flying = m;
    m.Write8(kid + 0x94, 1);
    m.Write32(kid + 40, G::Bits(100));
    update();
    Check(m.Read32(bird + 0x6f8) == G::Bits(90000) && !m.Read32(kid + G::Bird) &&
              m.Read32(kid + 0xb80) == G::Bits(100) && m.Read32(kid + G::Gravity) == G::Bits(-2) &&
              r[15] == G::ChangeAnim && r[1] == 6, "release and react at landing");
    update();
    Check(r[2] == G::Surprise && r[15] == G::Sites[G::Update].pc + 4, "native chase resumes");
    m = flying;
    m.Write8(kid + 0xbd5, 3);
    update();
    Check(!m.Read32(kid + G::Bird) && m.Read8(kid + 0xbd5) == 1, "hit interrupts glide");
    m = flying;
    m.Write32(bird + 0x140, 0);
    update();
    Check(!m.Read32(bird + 0x6f8) && !m.Read32(kid + G::Bird), "lost bird stays untouched");
    Locations::enabled = false;
}

void CheckBomberLocations(const std::string& directory) {
    namespace Locations = MM3D::ClassicBomberLocations;
    const auto room = [&](const char* name) {
        return Load((directory + "/z2_" + name + "_0_info.zsi").c_str());
    };
    std::array rooms{room("backtown"), room("town"), room("clocktower"), room("alley")};
    const auto prepare = [](auto& r) { return Locations::Prepare(r[0], r[1], r[2], r[3]); };
    const auto original = rooms;
    for (unsigned i = 0; i < rooms.size(); ++i) {
        auto custom = original;
        custom[i].clear();
        Check(!prepare(custom), "reject missing room");
    }
    Check(prepare(rooms), "recognize Clock Town rooms");
    auto west = room("ichiba");
    Check(MM3D::SceneResources::Unpack(west, 1027624), "West Clock Town");
    const auto actors = [](const Bytes& data, size_t header) {
        std::vector<std::array<unsigned char, 16>> list;
        Check(data.at(header) == 1, "room actor command");
        const size_t start = 16 + Read(data, header + 4);
        Check(start + 16 * data[header + 1] <= data.size(), "actor bounds");
        for (unsigned i = 0; i < data[header + 1]; ++i) {
            list.emplace_back();
            std::copy_n(data.begin() + start + 16 * i, 16, list.back().begin());
        }
        return list;
    };
    const auto mask = [&](const Bytes& data, size_t header) {
        unsigned flags = 0;
        for (auto& actor : actors(data, header)) {
            if (actor[0] != 0x0e || actor[1] != 2) continue;
            const unsigned index = actor[14] >> 4 ? (actor[14] & 15) + 1 : 0;
            Check(index < 5 && !(flags & (1u << index)), "distinct Bomber identities");
            flags |= 1u << index;
        }
        return flags;
    };
    Check(mask(west, 0x48) == 2, "west hider");
    constexpr unsigned expected[]{0x11, 0x0c, 0, 0};
    for (unsigned i = 0; i < rooms.size(); ++i) {
        const size_t header = i == 3 ? 0x40 : 0x48;
        Check(mask(rooms[i], header) == expected[i], "original catch flags per district");
        auto raw = original[i];
        Check(MM3D::SceneResources::Unpack(raw, Read(raw, 8)), "unpack original");
        auto before = actors(raw, header);
        auto after = actors(rooms[i], header);
        if (i < 2) {
            auto alternate = actors(raw, 0x88);
            Check(actors(rooms[i], 0x88) == alternate, "preserve alternate setup");
            Check(std::find(alternate.begin(), alternate.end(), after.back()) != alternate.end(),
                  "reuse the original hiding spot");
            after.pop_back();
        } else {
            std::erase_if(before, [](const auto& a) {
                return (a[0] == 0x5b && a[1] == 0 && a[14] == 0x80 && a[15] == 0x82) ||
                       (a[0] == 0x0e && a[1] == 2);
            });
        }
        Check(before == after, "preserve all unrelated actors in order");
    }
    namespace Poe = MM3D::PoePreview;
    for (auto pool : {original[3], rooms[3]}) {
        auto raw = pool;
        Check(MM3D::SceneResources::Unpack(raw, Poe::Size), "unpack Laundry Pool");
        Check(Poe::Prepare(pool) && std::equal(raw.begin(), raw.end(), pool.begin()),
              "Poe preview preserves original room");
        auto view = pool;
        Poe::enabled = false;
        Poe::Apply(view, 0);
        Check(view == pool, "disabled preview leaves actor and object lists alone");
        Poe::enabled = true;
        Poe::Apply(std::span(view).first(64), 0);
        Poe::Apply(std::span(view).subspan(64), 64);
        Check(view == pool, "split commands cannot enable only half the preview");
        Poe::Apply(std::span(view).subspan(32, 64), 32);
        Poe::enabled = false;
        auto before = actors(raw, 0x40);
        auto after = actors(view, 0x40);
        Check(after.size() == before.size() + 1 && std::equal(before.begin(), before.end(), after.begin()),
              "add one Poe without changing hiders or other actors");
        const auto& poe = after.back();
        Check(poe[0] == 0x83 && poe[1] == 1 && poe[14] == 0xff && poe[15] == 0,
              "regular Stone Tower Poe");
        const size_t old_objects = 16 + Read(raw, 0x3c), new_objects = 16 + Read(view, 0x3c);
        Check(view[0x39] == 15 && new_objects + 30 <= view.size() &&
                  std::equal(raw.begin() + old_objects, raw.begin() + old_objects + 28,
                             view.begin() + new_objects) && Read(view, new_objects + 28, 2) == 0x1c3,
              "preserve object order and load the regular Poe model");
        raw.back() ^= 1;
        Check(!Poe::Prepare(raw) && !Poe::Prepare(pool), "reject modified or already staged pool");
    }
    Check(!prepare(rooms), "never duplicate hiders");
    std::cout << directory << " Bomber locations passed\n";
}

void CheckPopupRegions() {
    namespace P = MM3D::NotebookPopups;
    namespace R = MM3D::Region;
    Check(P::DialogueFiles(0, false).empty(), "reject unknown popup region");
    U32 seen = 0;
    for (auto title : {R::USA, R::Europe, R::Japan}) {
        Check(P::DialogueFiles(title, true).empty(), "imported pop-ups use the translation layer only");
        U32 slots = 0;
        for (auto file : P::DialogueFiles(title, false)) {
            Check(FindArchive(file.language) && !(seen & file.language), "unique stock archive");
            slots |= file.language;
            seen |= file.language;
        }
        Check(slots == (title == R::USA ? 0x0e : title == R::Europe ? 0x1f0 : 1),
              "all regional popup languages");
    }
}
void CheckPopupDialogue(const Bytes& source, U32 language, bool expanded) {
    namespace P = MM3D::NotebookPopups;
    Bytes data = source;
    Check(!P::PrepareDialogue(data, 0, expanded) && data == source, "reject unknown language");
    Check(!P::PrepareDialogue(data, language == 1 ? 2 : 1, expanded) && data == source,
          "reject mismatched archive");
    if (!expanded) {
        data.back() ^= 1;
        Check(!P::PrepareDialogue(data, language, false), "reject changed stock archive");
        data.back() ^= 1;
    }
    Check(P::PrepareDialogue(data, language, expanded), "prepare regional popup dialogue");
    Check(data.size() == source.size(), "popup edits preserve archive size");
    unsigned rumors = 0, notices = 0;
    for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
        const U32 id = Read(data, row, 2);
        const U32 offset = Read(source, row + 12), length = Read(source, row + 16);
        if (P::IsRumor(id)) {
            ++rumors;
            Check(Read(data, row + 8) == 0xff0000 && Read(data, row + 12) == offset + 8 &&
                      Read(data, row + 16) == length - 8 &&
                      Read(data, offset + length - 8, 2) == 0x2b &&
                      std::equal(data.begin() + offset + 8, data.begin() + offset + length - 8,
                                 source.begin() + offset + 8),
                  "rumors keep native text and wrapping with no icon");
        } else if (id && std::find(std::begin(P::notices), std::end(P::notices), id) !=
                             std::end(P::notices)) {
            ++notices;
            Check(Read(data, row + 8) == (Read(source, row + 8) & 0xffff0000) &&
                      std::equal(data.begin() + offset, data.begin() + offset + length,
                                 source.begin() + offset),
                  "preserve event and character text, icons and timing");
        } else {
            Check(std::equal(data.begin() + row, data.begin() + row + Stride, source.begin() + row),
                  "unrelated dialogue metadata is unchanged");
        }
    }
    Check(rumors == 62 && notices == 192, "all popup messages");
}

void Assets(const Bytes& archive, const Bytes& scene) {
    const auto text = ExpandDialogue(archive);
    Check(!text.empty() && Read(text, 8) == Count, "regional archive");
    const auto language = Read(archive, 12);
    CheckPopupDialogue(archive, language, false);
    CheckPopupDialogue(text, language, true);
    const auto message = [](const Bytes& data, U32 field) {
        const auto off = Read(data, field);
        return std::string(reinterpret_cast<const char*>(data.data() + off), Read(data, field + 4));
    };
    const auto check_rules = [&](U32 field) {
        const auto full = message(text, field);
        const std::string page("\x7f\0\x02\0", 4);
        const auto first = full.find(page), last = full.rfind(page);
        Check(first < last, "original rules have three pages");
        for (const auto& recipe : MM3D::ControlSwap::NotebookButtons) {
            if (recipe.id != NotebookRules || recipe.language != (language == 16 ? 2 : language))
                continue;
            const auto swapped = MM3D::ControlSwap::NotebookText(recipe, full, true);
            Check(swapped && swapped->find("SELECT") != std::string::npos &&
                  MM3D::ControlSwap::NotebookText(recipe, *swapped, false) == full,
                  "rules follow START/SELECT in both directions");
        }
    };
    U32 handoff = 0;
    U32 old = 16, previous = 0;
    for (U32 i = 0; i < Count; ++i) {
        auto row = 16 + 20 * i, id = Read(text, row, 2), off = Read(text, row + 12),
             size = Read(text, row + 16);
        Check((!i || id > previous) && off + size <= text.size() && (size || !off), "sorted index");
        previous = id;
        if (id == JimRules)
            handoff = row + 12;
        if (id == NotebookRules) {
            check_rules(row + 12);
            Check(handoff && message(text, handoff) == message(text, row + 12),
                  "handoff matches reminder");
        }
        if (Read(archive, old, 2) == id) {
            Check(std::equal(text.begin() + row, text.begin() + row + 12, archive.begin() + old) &&
                      size == Read(archive, old + 16) &&
                      std::equal(text.begin() + off, text.begin() + off + size,
                                 archive.begin() + Read(archive, old + 12)),
                  "original row");
            old += 20;
        }
    }
    Check(old == 16 + OriginalCount * 20, "kept original messages");
    if (Read(archive, archive.size() - 4) == 0x314c4150) {
        auto before = Read(archive, archive.size() - 16);
        auto after = Read(text, text.size() - 16);
        for (; before < archive.size() - 16; before += 16, after += 16) {
            Check(Read(text, Read(text, after + 4), 2) == Read(archive, before),
                  "variant points to corresponding index row");
            auto src = Read(archive, before + 8), dst = Read(text, after + 8);
            for (U32 i = 0; i < Read(archive, before + 12); ++i, src += 16, dst += 16) {
                if (Read(archive, before) == NotebookRules)
                    check_rules(dst + 8);
                const auto offset = Read(archive, src + 8);
                Check(std::equal(archive.begin() + offset,
                                 archive.begin() + offset + Read(archive, src + 12),
                                 text.begin() + Read(text, dst + 8)), "original variant text");
            }
        }
        Check(after == text.size() - 16, "variant directory ends at footer");
    }
    auto edited = SkipSalesmanGift(scene);
    Check(edited.size() == scene.size() && !edited.empty() && Read(edited, 0x8d9c + 48) == 9,
          "tower header");
    size_t at = 0x8ddc + Read(edited, 0x8d9c + 60);
    Check(Read(edited, 0x8dd0) == 2083 - 390, "remove entire gift and explanation");
    for (auto offset : {6, 10, 22})
        Check(Read(edited, 0x93fc + offset, 2) == 109, "stationary shot duration");
    bool farewell = false, reassurance = false, pose = false;
    for (int i = 0; i < 8; ++i) {
        auto type = Read(edited, at), count = Read(edited, at + 4);
        at += 8;
        Check(type != 300, "removed fanfare");
        for (U32 j = 0; j < count; ++j) {
            auto id = Read(edited, at, 2);
            const auto from = Read(edited, at + 2, 2), to = Read(edited, at + 4, 2);
            Check(from < to, "frame order");
            if (type == 130 && id == 30)
                pose = from == 528;
            if (type == 10) {
                Check(id != 0x50 && id != 0x2050 && id != 0x2052, "omitted salesman's gift");
                if (id == 0x71c)
                    farewell = from == 420 && to == 520;
                if (id == 0x2002)
                    reassurance = from == 530 && to == 628;
            }
            at += type == 10 ? 12 : type == 150 || type == 152 ? 8 : 48;
        }
    }
    Check(farewell && reassurance && pose, "farewell pacing and pose stay synchronized");
    Check(std::equal(edited.begin() + 0x9edc, edited.end(), scene.begin() + 0x9edc),
          "isolated scene");
}
// Glyph advances in the Western and fan font tables, grouped by pixel width.
// Round spaces up to five. Reserve a full cell for any unlisted character.
constexpr unsigned Advance(char16_t ch) {
    constexpr std::u16string_view widths[]{
        u"!'.:Iil¡ﺃﺇﺍ", // 4
        u" ,fjtìíîłﺄﺎﺑﺒﺗﺘﺜﻟﻠﻧﻨﻳﻴ", // 5
        u"1Jrгﺭﺯ", // 6
        u"-sśвзктьэﺀﺮﺰﻛ", // 7
        u"?Lacgkqvxyz¿ßàáäçñćźżЗПабеийлнпрсухчяёﺓﺔﺩﺫﻋﻓﻔﻗﻘﻜﻣﻪﻬﻭﻮ", // 8
        u"023EFRSTYbdehnopuÇÉÚâãèéêòóôöùúüęБВГЕИКНСТУЧЯдмоцшﺪﺬﻉﻊﻌﻐﻡﻤﻵﻷﻻﻼ", // 9
        u"4ABCGHKOPQUVZÀąĆАДОРЭщыюﺝﺟﺡﺣﺧﻝﻥﻫ", // 10
        u"DNwÄжﺠﺢﺤﺦﺨﻄﻞﻢﻦﻰﻲ", // 11
        u"mﺳﺴﺷﺸﻂﻕﻖﻙﻱ", // 12
        u"MWфﺻﺿﻚ", // 13
        u"ﺏﺕﺖﺚﺼﻀﻑﻒ", // 14
    };
    for (unsigned i = 0; i < std::size(widths); ++i)
        if (widths[i].find(ch) != std::u16string_view::npos)
            return 4 + i;
    return 16;
}

// Jim's own 0x719 uses this complete line in both English archives.
constexpr auto EnglishWidth = [] {
    unsigned width = 0;
    for (auto ch : std::u16string_view(u"I'm busy practicing with my blowgun!"))
        width += Advance(ch);
    return width;
}();

void CheckDialogue(const Dialogue::Line& english, const Dialogue::Line& line,
                   U32 language, bool chinese = false) {
    if (line.source)
        return;
    const bool japanese = language == 1;
    const unsigned max_width = japanese ? 18 : language == 2 ? EnglishWidth : 224;
    Check(!line.text.empty() && !Dialogue::Encode(line, japanese).empty(), "missing localized line");
    const auto count = [](std::string_view text, std::string_view token) {
        unsigned total = 0;
        for (auto pos = text.find(token); pos != text.npos; pos = text.find(token, pos + token.size()))
            ++total;
        return total;
    };
    for (auto token : {"{name}", "{code}", "{pause}", "{voice0}", "{voice1}", "{voice2}", "{voice3}"})
        Check(count(line.text, token) == count(english.text, token), "preserve every dialogue cue");

    // Japanese reserves space for readings. Other boxes allow four rows.
    const unsigned cell = japanese ? 1 : 16;
    const auto text = Common::UTF8ToUTF16(line.text);
    unsigned page = 1, row = 1, width = 0;
    bool red = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const auto ch = text[i];
        if (ch == u'\f') {
            Check(!red, "close emphasis before a page break");
            ++page;
            row = 1;
            width = 0;
        } else if (ch == u'\n') {
            ++row;
            width = 0;
        } else if (ch == u'{') {
            const auto end = text.find(u'}', i);
            Check(end != text.npos, "unterminated dialogue cue");
            const auto token = text.substr(i + 1, end - i - 1);
            if (token == u"name")
                width += MM3D::NameKeyboard::MaxName * cell;
            else if (token == u"code")
                width += 5 * cell;
            i = end;
        } else if (ch == u'[' || ch == u']') {
            Check(red == (ch == u']'), "balanced emphasis");
            red = !red;
        } else {
            width += japanese || chinese ? cell : Advance(ch);
        }
        if (row > (japanese ? 3 : 4) || width > max_width) {
            std::cerr << "Dialogue 0x" << std::hex << line.id << std::dec << " page "
                      << page << " row " << row << " width " << width << " in " << line.text << '\n';
            throw std::runtime_error("Bomber dialogue exceeds the text box");
        }
    }
    Check(!red, "close emphasis before message end");
}

void DialogueControls() {
    namespace Fan = MM3D::FanText;
    for (const auto& english : Dialogue::Lines) {
        if (english.id == 0x71e || english.id == 0x730)
            Check(std::count(english.text.begin(), english.text.end(), '\n') == 1,
                  "Jim's greeting and hideout question each fit on two lines");
        for (const auto& archive : Archives)
            CheckDialogue(english, Localize(english, archive.language),
                          MM3D::Region::TextLanguage(archive.language));
        for (unsigned i = 1; i < Fan::Count; ++i) {
            const auto line = Dialogue::LocalizeFan(english, static_cast<Fan::Language>(i));
            Check(line.source == english.source, "reuse the translated rules, choice and farewell");
            if (i == Fan::Arabic)
                Check(line.text.find("،") == line.text.npos && line.text.find("؟") == line.text.npos,
                      "use punctuation available in the Arabic pack");
            CheckDialogue(english, line, 0, i == Fan::Chinese);
        }
    }
    Check(Read(Dialogue::Encode({0, "あい"}, true), 0) == 0x30443042, "UTF-16LE Japanese");
    const auto encoded = Dialogue::Encode({0, "[{name}]\f{pause}{voice3}{code}", true});
    const Bytes expected{
        0x7f, 0, 0x3a, 0, 1, 0, 0x7f, 0, 3, 0, 0x7f, 0, 0x3a, 0, 11, 0,
        0x7f, 0, 0x31, 0, 0, 0, 0x7f, 0, 2, 0, 0x7f, 0, 0x3a, 0, 11, 0,
        0x7f, 0, 0x29, 0, 10, 0, 0x7f, 0, 0x32, 0, 0, 0, 0xfc, 8, 0, 1,
        0x7f, 0, 0x14, 0, 0x7f, 0, 0x2b, 0, 0, 0, 0x7f, 0, 0, 0};
    Check(encoded == expected, "name, emphasis, page, pause, voice, code and ending");
    for (const auto& line : Dialogue::Lines) {
        if (line.id != 0x733 && line.id != 0x710)
            continue;
        const auto data = Dialogue::Encode(line);
        const size_t cue = line.id == 0x733 ? 12 : 4;
        Check(data.size() >= cue + 7 && Read(data, cue) == 0x010008fc &&
                  std::string_view(reinterpret_cast<const char*>(data.data() + cue + 4), 3) == "You",
              "Jim's voice cue preserves the opening word with or without a pause");
    }
    Check(Dialogue::Encode({0, "{unknown}"}).empty(), "reject invalid controls");
}

namespace Stone = MM3D::ClassicStoneMask;

void CheckStoneMask() {
    Check(!Stone::requested && !Stone::enabled, "Stone Mask is opt-in");
    struct Code {
        std::map<U32, U32> words;
        U32 Read32OrNullopt(U32 pc) const { return words.at(pc); }
    } code{{{0x4bb97c, 0xe19000b5}, {0x4bb9a8, 0x0a000001}, {0x4bb9ac, 0xe1a00004},
            {0x2c4784, 0xe3811040}, {0x569f1c, 0xecbd8b02}, {0x569f28, 0xeaf68967},
            {0x571f54, 0x1a000016}, {0x571fb4, 0xe5c489a6}}};
    for (const auto& patch : Stone::Patches)
        code.words[patch.pc] = patch.original;
    for (bool relocate : {true, false}) {
        Stone::enabled = relocate;
        for (bool tatl : {true, false}) {
            MM3D::ClassicTatl::enabled = tatl;
            for (const auto& patch : Stone::Patches) {
                const bool apply = relocate || (tatl && patch.pc == 0x571f58);
                Check(Stone::Instruction(code, patch.pc, patch.original) ==
                          (apply ? patch.replacement : patch.original),
                      "Classic Tatl alone skips Shiro's hint without relocating him");
            }
            code.words[0x571fb4] ^= 1;
            Check(Stone::Instruction(code, 0x571f58, 0xe5950024) == 0xe5950024,
                  "preserve unexpected Shiro code");
            code.words[0x571fb4] ^= 1;
        }
    }
    Bytes bad;
    Check(!Stone::PrepareRoad({}, bad) && !Stone::PrepareSchedule(bad) &&
              !Stone::PrepareDialogue(bad, 2, true), "reject missing Stone Mask files");
    Bytes lzs{0x4c, 0x7a, 0x53, 1, 0, 0, 0, 0, 6, 0, 0, 0, 6, 0, 0, 0,
              7, 'a', 'b', 'c', 0xee, 0xf0};
    auto short_file = lzs;
    short_file.pop_back();
    Check(!Stone::Unpack(short_file, 6) && Stone::Unpack(lzs, 6) &&
              lzs == Bytes{'a', 'b', 'c', 'a', 'b', 'c'}, "road LzS bounds and back-reference");
    for (const auto& archive : Archives) {
        const auto text = Stone::Localize(archive.language);
        for (auto line : {text.patrol, text.farewell, text.healed, text.gossip, text.bomber,
                          text.rumor, text.missed})
            CheckDialogue({}, {0x1474, line}, MM3D::Region::TextLanguage(archive.language));
    }
}

namespace AK = MM3D::ClassicAnjuKafei;
void CheckAnjuKafei() {
    const auto booked = [](U32 id, U32 language, std::string_view input, std::string_view expected) {
        const auto original = Dialogue::Encode({id, input});
        const auto kept = Dialogue::Encode({id, expected});
        Bytes data(Header + Stride);
        Put(data, Header, id, 2);
        Put(data, Header + 12, Header + Stride);
        Put(data, Header + 16, static_cast<U32>(original.size()));
        data.insert(data.end(), original.begin(), original.end());
        AK::RemoveGoronHint(data, Header, language);
        Check(Read(data, Header + 16) == kept.size() &&
                  std::equal(kept.begin(), kept.end(), data.begin() + Header + Stride),
              "keep Anju's localized pages, voice and continue command");
    };
    booked(0x28a3, 2, "Full.\f[Goron]\fCarnival.\fReserve.", "Full.\fCarnival.\fReserve.");
    booked(0x28a4, 2, "{voice1}Oh!\fFull.\f[Goron]\fReserve.", "{voice1}Oh!\fFull.\fReserve.");
    booked(0x28a3, 256, "Full.\fCarnival.\f[Goron]\fReserve.", "Full.\fCarnival.\fReserve.");
    booked(0x28a3, 2, "A\f[B]\fC", "A\f[B]\fC");
    booked(0x28a3, 2, "A\fB\fC\fD", "A\fB\fC\fD");

    Bytes layout(128);
    const auto field = [&](U32 off, float value) {
        Put(layout, off, std::bit_cast<U32>(value));
    };
    field(0, 8);   // anchor
    field(16, 47); // right cap
    field(64, -28);
    field(76, 75);
    field(112, -36);
    auto expected = layout;
    AK::ShortenBar(layout, {64, 0, 36});
    std::swap(layout, expected);
    field(0, 26);
    field(64, 8);
    field(76, 39);
    field(112, 0);
    Check(layout == expected, "move bar start and anchor while preserving the right edge");
    Bytes schedule(14896);
    Put(schedule, 0, 0x01646373);
    for (const auto event : AK::Events) {
        const auto i = event.offset;
        Put(schedule, i + 12, event.location);
        Put(schedule, i + 36, event.description);
        schedule[i + 18] = schedule[i + 21] = 3;
        schedule[i + 25] = event.start;
        schedule[i + 30] = event.end_minute;
        schedule[i + 31] = event.end;
    }
    auto invalid = schedule;
    invalid[0xa5c + 36] ^= 1;
    auto copy = invalid;
    Check(!AK::PrepareSchedule(copy) && copy == invalid, "reject mismatched Notebook without edits");
    copy = schedule;
    schedule[0xad1] = 13;
    schedule[0x961] = schedule[0xa75] = 18;
    Check(AK::PrepareSchedule(copy) && copy == schedule, "only move three Final Day start times");
    Check(!AK::Matches(copy), "reject truncated game image");
    std::map<U32, unsigned> writes;
    const auto write = [&](U32 address, unsigned value) { writes[address] = value; };
    AK::requested = AK::room_key = AK::handoff = true;
    AK::Apply(write);
    Check(writes.empty(), "no changes for unknown game scripts");
    AK::compatible = true;
    AK::handoff = false;
    AK::Apply(write);
    Check(writes.size() == 1 && writes.at(0x66f71f) == 0x19, "only change the Yes form gate");
    writes.clear();
    AK::room_key = false;
    AK::handoff = true;
    AK::Apply(write);
    Check(writes.at(0x680908) == 17 && !writes.contains(0x680936),
          "extend only the Final Day letter route to 5 PM");
    Check(writes.size() == 10 && writes.at(0x68091e) == 6 && writes.at(0x674850) == 13 && writes.at(0x66ea99) == 18 &&
          writes.at(0x66eaa0) == 18 && writes.at(0x674810) == 18 && writes.at(0x68090d) == 18 &&
          writes.at(0x68093b) == 18 && writes.at(0x680924) == 21 && writes.at(0x68094f) == 20,
          "restore back room, Milk Bar and both Post Office schedules together");
    AK::requested = AK::room_key = AK::handoff = AK::compatible = false;
}

void StoneAssets(const Bytes& scene, Bytes room, Bytes schedule) {
    Check(Stone::PrepareRoad(scene, room), "road geometry and room");
    Check(room.at(0x41) == 83 && Read(room, 604996, 2) == 0x1d9 &&
              Read(room, 604998, 2) == 1550 && Read(room, 605000, 2) == 200 &&
              Read(room, 605002, 2) == 50, "Shiro placement");
    for (size_t i = 1; i <= 7; ++i)
        Check(Read(room, 604996 + 16 * i, 2) == 0x7c, "stone ring");
    auto original = schedule;
    Check(Stone::PrepareSchedule(schedule), "Shiro event");
    original.at(0x1130 + 49) = 0xff;
    Check(original == schedule, "only remove the fortress map from Shiro's card");
    original[0xad1] = 13;
    original[0x961] = original[0xa75] = 18;
    Check(AK::PrepareSchedule(schedule) && original == schedule, "keep Shiro's Notebook edits");
}

namespace Tatl = MM3D::ClassicTatl;
void CheckTatl() {
    namespace Fan = MM3D::FanText;
    Check(!Tatl::enabled && !Tatl::requested, "Classic Tatl defaults off");
    for (U32 id : {0x215, 0x21d, 0x21f, 0x224, 0x230, 0x23c, 0x244}) {
        const Dialogue::Line english{id, Tatl::ShortHint(id, 2)};
        for (const auto& archive : Archives) {
            const auto language = MM3D::Region::TextLanguage(archive.language);
            if (id != 0x23c || language == 2)
                CheckDialogue(english, {id, Tatl::ShortHint(id, archive.language)}, language);
        }
        for (unsigned i = 1; i < Fan::Count; ++i) {
            const auto fan = static_cast<Fan::Language>(i);
            CheckDialogue(english, {id, MM3D::ClassicFan::Text(id, fan)}, 0, fan == Fan::Chinese);
        }
    }
    Bytes empty;
    Check(!Tatl::PrepareDialogue(empty, 0, false), "unknown language");
    Memory memory;
    std::array<U32, 16> r{};
    r[6] = 0x09000000;
    const U32 prompt = r[6] + 0xcc;
    constexpr U32 queue = 0x08000000 + 0x4f4;
    for (U32 id = 0; id <= 0x7fff; ++id) {
        const bool skip = id >= 0x266 && id <= 0x285;
        for (U32 value : {id, (0u - id) & 0xffff}) {
            memory.Write32(prompt, 0xabcd0000 | value);
            Tatl::Handle(memory, r, Tatl::PromptSVC);
            Check(r[1] == (skip ? 0 : value) && memory.Read32(prompt) == (0xabcd0000 | r[1]),
                  "preserve unrelated prompts and neighboring data");
        }
        r[0] = queue - 0x4f4;
        memory.Write32(queue, id);
        Tatl::Handle(memory, r, Tatl::QueueSVC);
        const bool skip_queue = skip || id == 0x1639 || id == 0x354d;
        Check(r[0] == (skip_queue ? 0 : id) && memory.Read32(queue) == r[0], "queued dialogue");
    }
    for (const auto& [pc, word] : Tatl::Guards) {
        const auto out = Tatl::Instruction(pc, word);
        if (pc == 0x414780)
            Check(out == 0xea00000a && pc + 8 + 4 * (out & 0xffffff) == 0x4147b0,
                  "skip the Butler hint and resume the race update");
        else if (pc == 0x358460 || pc == 0x358468 || pc == 0x35cad8 || pc == 0x35cae0 ||
                 pc == 0x36b2f0 || pc == 0x36b2fc || pc == 0x3ad1dc || pc == 0x3ad1e8)
            Check(out == 0xe320f000, "skip only the wrong-instrument cue and message writes");
        else if (pc == Tatl::GearTransition || pc == Tatl::GearWait)
            Check(out == 0xe3a00020, "skip gear transition and cutscene queue");
        else if (pc == Tatl::AlarmVariant)
            Check((out & 0xfffff000) == 0x359f0000 && pc + 8 + (out & 0xfff) == 0x47b590,
                  "keep the requested alarm without the extra speech");
        else if (pc == Tatl::GearPickup)
            Check(out == 0xe3a01020, "finish the Tear pickup normally");
        else
            Check((out != word) == (pc == Tatl::PromptPC || pc == Tatl::QueuePC || pc == Tatl::FairyPC),
                  "only patch Tatl selection");
        Check(Tatl::Instruction(pc, word ^ 1) == (word ^ 1), "unexpected opcode");
    }
}

void CheckOwlDialogue(Bytes data, bool verified);

namespace Spider = MM3D::ClassicSpiderHouse;

namespace Well = MM3D::ClassicWell;

void CheckWellDialogue(Bytes data, bool verified) {
    const auto language = Read(data, 12);
    const auto before = data;
    Check(Well::PrepareClues(data, language, verified, false), "prepare Well clues");
    CheckOwlDialogue(data, true);
    const bool english = MM3D::Region::TextLanguage(language) == 2;
    unsigned changed = 0;
    for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        const auto offset = Read(data, row + 12), size = Read(data, row + 16);
        if (offset == Read(before, row + 12)) {
            Check(size == Read(before, row + 16) &&
                  std::equal(data.begin() + offset, data.begin() + offset + size,
                             before.begin() + offset), "unrelated dialogue unchanged");
            continue;
        }
        Check(changed < std::size(Well::Clues) && Well::Clues[changed].id == id &&
              Read(data, offset + size - 8) == 0x1002b && Read(data, offset + size - 4) == 0x7f,
              "Well clues still open item selection");
        ++changed;
    }
    Check(changed == (english ? 5 : 4), "all Well clues present");
    if (Read(before, before.size() - 4) == 0x314c4150) {
        const auto directory = Read(before, before.size() - 16);
        Check(Read(data, data.size() - 16) == directory + data.size() - before.size() &&
              std::equal(before.begin() + directory, before.end() - 16,
                         data.begin() + Read(data, data.size() - 16)), "preserve PAL1 variants");
    }
}

void CheckSpiderDialogue(Bytes data, bool verified) {
    const auto language = Read(data, 12);
    auto expected = data;
    if (!verified) {
        data.back() ^= 1;
        Check(!Spider::PrepareDialogue(data, language, false), "reject changed Spider House archive");
        data = expected;
    }
    Check(Spider::PrepareDialogue(data, language, verified), "prepare Spider House dialogue");
    CheckWellDialogue(data, true);
    CheckOwlDialogue(data, true);
    unsigned changed = 0;
    for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
        const auto id = Read(data, row, 2);
        if (id != 0x113c && id != 0x113d && id != 0x1141 && id != Spider::RepeatRed)
            continue;
        const auto offset = Read(expected, row + 12), old_size = Read(expected, row + 16);
        const auto size = Read(data, row + 16);
        Check(size > 10 && size < old_size && Read(data, offset + size - 8) == 0x2b &&
              Read(data, offset + size - 4) == 0x7f, "hand back to the Spider House owner");
        if (MM3D::Region::TextLanguage(language) == 2) {
            const auto text = Dialogue::Encode({id, id == 0x1141 ? Spider::LastDay :
                id == Spider::RepeatRed ? Spider::LastDayRepeat : Spider::Savings, true});
            Check(size == text.size() && std::equal(text.begin(), text.end(), data.begin() + offset),
                  "N64 Rupee response");
        } else {
            Check(Read(expected, offset + size - 4) == 0x2007f &&
                  std::equal(data.begin() + offset, data.begin() + offset + size - 8,
                             expected.begin() + offset), "only retain the localized first page");
        }
        Put(expected, row + 16, size);
        std::copy_n(data.begin() + offset, size, expected.begin() + offset);
        std::fill(expected.begin() + offset + size, expected.begin() + offset + old_size, 0);
        ++changed;
    }
    Check(changed == 4 && expected == data, "preserve pass, wallet hints and unrelated dialogue");
}

void CheckTatlDialogue(Bytes data, bool verified) {
    const auto before = data;
    const auto language = Read(data, 12);
    if (!verified) {
        data.back() ^= 1;
        Check(!Tatl::PrepareDialogue(data, language, false), "reject modified Tatl archive");
        data = before;
    }
    Check(Tatl::PrepareDialogue(data, language, verified), "localized Tatl clues");
    Check(data.size() == before.size(), "retain Tatl archive size");
    CheckSpiderDialogue(data, true);
    CheckOwlDialogue(data, true);
    for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
        const auto id = Read(data, row, 2), offset = Read(data, row + 12);
        const U32 size = Read(data, row + 16);
        Check(offset == Read(before, row + 12), "Tatl message offsets");
        const bool stack = id == 0x23c && MM3D::Region::TextLanguage(language) == 2;
        const bool prompt = id == 0x21d || id == 0x21f || id == 0x244;
        if (stack || prompt || id == 0x201 || id == 0x215 || id == 0x224 || id == 0x230 ||
            id == 0x23d || id == 0x251 || id == 0x253 || id == 0x25e) {
            Check(size >= 16 && size < Read(before, row + 16) && !(size % 2) &&
                  Read(data, offset + size - 4) == 0x7f, "end shortened Tatl clue");
            const auto commands = [&](const Bytes& archive, U32 command) {
                unsigned matches = 0;
                for (U32 at = 2; at + 4 <= Read(archive, row + 16); at += 2)
                    matches += Read(archive, offset + at) == command &&
                               (archive[offset + at - 1] == 0x7f || Read(archive, offset + at - 2, 2) == 0x7f);
                return matches;
            };
            Check(commands(data, prompt ? 0x1002b : 0x31) >= 1, "keep Tatl conversation type");
            if (id == 0x201)
                Check(commands(data, 0x10025) == 3 && !commands(data, 0x60025),
                      "keep launch and landing buttons, remove the camera tip");
            if (id == 0x215 || id == 0x23d) {
                const auto pages = Tatl::PageEnds(data, offset, size);
                const auto old = Tatl::PageEnds(before, offset, Read(before, row + 16));
                Check(pages.size() + (id == 0x215 ? 2 : 1) == old.size() && !pages.empty() &&
                          std::equal(before.begin() + offset, before.begin() + offset + pages.back(),
                                     data.begin() + offset),
                      "preserve Tatl's opening pages");
                if (id == 0x23d)
                    Check(std::equal(data.begin() + offset + pages.back(), data.begin() + offset + size,
                                     before.begin() + offset + old.back()),
                          "keep Tatl's final line about the giants");
            }
        } else {
            Check(size == Read(before, row + 16) &&
                  std::equal(data.begin() + offset, data.begin() + offset + size,
                             before.begin() + offset), "other dialogue unchanged");
        }
    }
}

void CheckOwlDialogue(Bytes data, bool verified) {
    namespace Song = MM3D::ClassicSoaring;
    const auto before = data;
    const auto language = Read(data, 12);
    if (MM3D::Region::TextLanguage(language) != 2) {
        Check(!Song::PrepareDialogue(data, language, verified) && data == before,
              "preserve non-English owl dialogue");
        return;
    }
    Check(Song::PrepareDialogue(data, language, verified), "restore English owl question");
    const auto text = Dialogue::Encode(Song::OwlQuestion);
    for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
        if (Read(data, row, 2) != 0xbfa)
            continue;
        const auto offset = Read(data, row + 12);
        Check(offset == before.size() && Read(data, row + 16) == text.size() &&
              std::equal(text.begin(), text.end(), data.begin() + offset), "owl question payload");
        Check(Read(data, offset + text.size() - 8) == 0x1002b, "continue owl dialogue");
        Check(std::equal(before.begin(), before.begin() + row + 12, data.begin()) &&
              std::equal(before.begin() + row + Stride, before.end(), data.begin() + row + Stride),
              "preserve all other messages");
        return;
    }
    Check(false, "missing owl question");
}

void StoneDialogue(const Bytes& archive) {
    CheckSpiderDialogue(archive, false);
    CheckOwlDialogue(archive, false);
    CheckTatlDialogue(archive, false);
    const auto language = Read(archive, 12);
    for (bool expanded : {false, true}) {
        for (bool popups : {false, true}) {
            auto data = expanded ? ExpandDialogue(archive) : archive;
            if (popups)
                Check(MM3D::NotebookPopups::PrepareDialogue(data, language, expanded), "popups");
            const auto before = data;
            Check(Stone::PrepareDialogue(data, language, expanded || popups), "Stone Mask dialogue");
            CheckTatlDialogue(data, true);
            Check(data.size() == before.size(), "retain archive size");
            U32 road = 0;
            for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
                const auto id = Read(data, row, 2), offset = Read(data, row + 12);
                Check(offset == Read(before, row + 12), "retain message offsets");
                if (id == 0x1091) {
                    const U32 size = Read(data, row + 16);
                    Check(size < Read(before, row + 16) && Read(data, offset + size - 8) == 0x1002b,
                          "keep the coastal warning and advance past the outdated soldier lead");
                }
                if (id == 0x14e)
                    road = row;
                if (id == 0x507c) {
                    Check(road != 0, "road name present");
                    const auto name = data.begin() + Read(data, road + 12);
                    const auto size = Read(data, road + 16);
                    const bool two_flags = language == 1 || language == 32;
                    Check(Read(data, row + 16) == size + (two_flags ? 12 : 6) &&
                              std::equal(name, name + size - 2, data.begin() + offset + 6),
                          "localized road label");
                    if (two_flags)
                        Check(Read(data, offset + 6 + size - 2) == 0x002f0025,
                              "retain second flag after road name");
                }
            }
        }
    }
}

int main(int argc, char** argv) {
    CheckAnjuKafei();
    if (argc == 4 && std::string(argv[1]) == "--anju-bars") {
        auto upper = Load(argv[2]), lower = Load(argv[3]);
        const auto original = upper;
        lower.at(0x45d0) ^= 1;
        Check(!AK::PrepareBars(upper, lower) && upper == original, "reject mismatched layouts together");
        lower.at(0x45d0) ^= 1;
        Check(AK::PrepareBars(upper, lower), "both character schedule archives");
        const auto x = [](const Bytes& bytes, U32 offset) {
            return std::bit_cast<float>(Read(bytes, offset));
        };
        Check(x(upper, 0x2c48) == 0 && x(upper, 0x3898) == 0 && x(upper, 0x42c0) == 0 &&
              x(lower, 0x2ecc) == 743 && x(lower, 0x3b7c) == 743 && x(lower, 0x4600) == 684,
              "Final Day bar starts at 6 PM, 6 PM and 1 PM in both layouts");
        Check(x(upper, 0x403c) == 21 && x(lower, 0x43c0) == 738 &&
              x(upper, 0x4290) + x(upper, 0x429c) == 35 &&
              x(lower, 0x45d0) + x(lower, 0x45dc) == 783,
              "back room selection moves and closing edge stays put");
        return 0;
    }
    if (argc >= 4 && std::string(argv[1]) == "--anju") {
        auto code = Load(argv[2]);
        Check(AK::Matches(code), "expected Anju and Kafei scripts");
        code[0x68093b - AK::Base] ^= 1;
        Check(!AK::Matches(code), "reject modified Postman schedule");
        for (int i = 3; i < argc; ++i) {
            auto data = Load(argv[i]);
            const auto language = Read(data, 12);
            const bool imported = std::string(argv[i]).find("/translations/") != std::string::npos;
            const auto original = data;
            Check(AK::PrepareDialogue(data, language, imported), "Anju's translated reservation");
            unsigned replies = 0, hints = 0;
            for (U32 row = Header; row < Header + Read(data, 8) * Stride; row += Stride) {
                const auto id = Read(data, row, 2);
                if (id == 0x50dd || id == 0x51b3 || id == 0x5209) {
                    const auto start = Read(data, row + 12), n = Read(data, row + 16);
                    const auto old = Read(original, row + 16);
                    const bool changed = n != old || !std::equal(data.begin() + start, data.begin() + start + n,
                                                                 original.begin() + start);
                    Check(changed == !imported && n <= old && !(n % 2) &&
                          std::equal(data.begin() + start + n - 4, data.begin() + start + n,
                                     original.begin() + start + old - 4), "localized inn hint and terminator");
                    ++hints;
                }
                if (!imported && MM3D::Region::TextLanguage(language) == 2 && id >= 0x28a9 && id <= 0x28ab) {
                    const auto start = Read(data, row + 12), n = Read(data, row + 16);
                    const std::string_view line(reinterpret_cast<const char*>(data.data() + start), n);
                    const auto part = id == 0x28a9 ? "You do have a reservation?" :
                                      id == 0x28aa ? "One moment, please." : "afternoon arrival.";
                    Check(line.find(part) != line.npos && line.find("Goron") == line.npos &&
                          (id != 0x28ab || line.find("Knife Chamber") != line.npos),
                          "original check-in and room key instructions");
                }
                if (id != 0x28a3 && id != 0x28a4)
                    continue;
                const auto offset = Read(data, row + 12), size = Read(data, row + 16);
                const auto old_size = Read(original, row + 16);
                Check(size < old_size && offset == Read(original, row + 12) &&
                          std::equal(data.begin() + offset + size - 10, data.begin() + offset + size,
                                     original.begin() + offset + old_size - 10),
                      "trim the hint and preserve the end of the booked reply");
                ++replies;
            }
            Check(replies == 2, "both fully booked replies");
            Check(imported || hints == 3, "three inn hints");
            const auto patched = data;
            Check(!AK::PrepareDialogue(data, language, imported) && data == patched, "reject repeat edits");
        }
        return 0;
    }
    for (const auto& clue : Well::Clues)
        CheckDialogue({}, clue, 2);
    if (argc >= 4 && std::string(argv[1]) == "--well") {
        auto code = Load(argv[2]);
        const auto original = code;
        Check(!Well::Apply(0, code) && code == original, "skip unsupported title");
        code[0x585164] ^= 1;
        const auto mismatch = code;
        Check(!Well::Apply(MM3D::Region::USA, code) && code == mismatch, "reject modified request table");
        code = original;
        Check(Well::Apply(MM3D::Region::USA, code), "apply original Gibdo requirements");
        for (unsigned i = 0; i < 10; ++i)
            Check(Read(code, 0x585164 + 16 * i) == (i == 1 ? 5 : i == 5 || i == 6 ? 10 : 1),
                  "Gibdo request amount");
        for (int i = 3; i < argc; ++i) {
            const auto data = Load(argv[i]);
            CheckWellDialogue(data, false);
            CheckSpiderDialogue(ExpandDialogue(data), true);
        }
        return 0;
    }
    if (argc >= 3 && std::string(argv[1]) == "--locations") {
        for (int i = 2; i < argc; ++i)
            CheckBomberLocations(argv[i]);
        return 0;
    }
    for (const auto line : {Spider::Savings, Spider::LastDay, Spider::LastDayRepeat})
        CheckDialogue({}, {0x1141, line, true}, 2);
    CheckDialogue({}, MM3D::ClassicSoaring::OwlQuestion, 2);
    CheckTatl();
    CheckStoneMask();
    if (argc >= 5) {
        StoneAssets(Load(argv[1]), Load(argv[2]), Load(argv[3]));
        for (int i = 4; i < argc; ++i) {
            std::cerr << "Shiro: " << argv[i] << '\n';
            StoneDialogue(Load(argv[i]));
        }
    }
    CheckPopupRegions();
    CheckBomberGlide();
    CheckNotebookCamera();
    Gameplay();
    DialogueControls();
    Check(ExpandDialogue({}).empty() && SkipSalesmanGift(Bytes(50076)).empty(),
          "unsupported assets");
    U32 previous = 0;
    for (const auto& line : Dialogue::Lines) {
        Check(line.id > previous && (line.source || !line.text.empty()), "valid dialogue");
        previous = line.id;
        if (!line.source) {
            auto data = Dialogue::Encode(line);
            Check(data.size() >= 4 && data.size() % 2 == 0 && Read(data, data.size() - 4) == 0x7f,
                  "message termination");
        }
    }
    if (argc == 3)
        Assets(Load(argv[1]), Load(argv[2]));
    std::cout << "Classic Bombers checks passed\n";
}
