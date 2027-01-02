// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdlib>
#include <optional>
#include "mm3d/classic_bomber_dialogue.h"
#include "mm3d/guest_addresses.h"
#include "mm3d/guest_layout.h"

namespace MM3D::ClassicBombers {

// Decide once at the first main message lookup, before entering the tower.
// Changing modes halfway through a conversation could strand the actor.
enum class Status { Waiting, Off, On, Unsupported };
inline std::atomic<Status> status{Status::Waiting};
inline std::atomic_bool requested{false};
inline std::atomic_bool resources_ready{false};
inline std::atomic_bool disable_rumors{false};

// The human greeting (0x73d) is missing from retail dialogue. Both options
// need the localized messages, but only Classic Bombers changes the quest.
inline bool NeedsDialogue() {
    return requested || disable_rumors;
}

inline bool RumorsDisabled() {
    const auto session = status.load();
    return disable_rumors && (session == Status::On || session == Status::Off);
}

constexpr U32 SaveBase = GuestAddress::ActiveSave;
constexpr U32 Quest = GuestAddress::QuestFlags, Notebook = 0x40000;
constexpr U32 Events = SaveBase + 0x1294, Received = 0x20u << 16; // event 47, byte 70
constexpr U32 Week = SaveBase + 0x12a4, JoinedThisCycle = 0x80, Retry = 1u << 8;
constexpr U32 AlarmFlags = SaveBase + 0x12d9, AlarmTutorialSeen = 0x40;
constexpr U32 NotebookPickup = 0x0050;
constexpr U32 ReceiptEvent = NoticeQueue::NotebookReceipt;
constexpr U32 PendingEventCount = PlayField::MessageContext + NoticeQueue::Count;
constexpr U32 PendingEvents = PlayField::MessageContext + NoticeQueue::Events;
constexpr U32 EventMessage = PlayField::MessageContext + NoticeQueue::OwnerMessage;
constexpr U32 CurrentMessage = 0x3f4;
constexpr U32 FirstSVC = 0xfffac8;

enum class Action {
    QuestRead,
    NotebookShortcut,
    AlarmTutorial,
    ClosePickup,
    BeginRules,
    Rumor,
    MemberGreeting,
    Challenge,
    Greeting,
    FaceLink,
    LineupLimb,
    TalkSetup,
    HideoutCoordinate,
};

namespace Lineup {
constexpr U32 ChallengeDialogue = 0x490614, OfferNotebook = 0x2c4624, WaitForTalk = 0x443b00;
constexpr U32 Head = 9, RotateHead = 0x3f6f20;
// Both Bomber actors use the same skeleton. The roaming actor's limb
// callback reads just two angles, stored twelve bytes earlier on Jim.
constexpr U32 AngleOffset = 0xb6e - 0xb62;

struct Signature {
    U32 pc, word;
};

inline constexpr Signature Code[]{
    {0x4d82c4, 0x4b6bdc},
    {0x453108, RotateHead},
    {RotateHead, 0xe92d4070},
    {0x3f6f24, 0xe3510009},
    {0x3f6f34, 0xe2835c0b},
    {0x3f6f3c, 0xe1d506fe},
    {0x3f6fd4, 0xe1d506fc},
    {0x3f7074, 0x38c90fdb},
    // TALK stores its starting yaw and both possible angles before testing walls.
    {0x441330, 0xe58d0040},
    {0x4414ec, 0xe1cd22be},
    {0x4414f4, 0xe58d00a8},
    {0x44150c, 0xe58d0038},
    {0x44162c, 0xe59d00a8},
    {0x441710, 0xe1cd02be},
};
} // namespace Lineup

namespace Hideout {
constexpr U32 Dialogue = 0x380760;
// East Clock Town entrance 2 faces -X. Jim waits invisibly until Link
// enters the original 80-unit radius, then runs in from Link's right (-Z).
constexpr float ExitX = 1380.0f, ExitZ = -2088.0f;
constexpr float TriggerX = ExitX - 4.0f - 80.0f;
constexpr float StopX = TriggerX + 10.0f, StopZ = ExitZ - 5.0f;
constexpr float StartX = StopX + 10.0f, StartZ = StopZ - 70.0f;
} // namespace Hideout

namespace NotebookCamera {
constexpr U32 TalkSetup = 0x441500;
// The Blast Mask handoff turns about 25 degrees during the 30-tick pullback.
// Keep the normal TALK transition and prefer the nearer side of the speakers
// when the return from either Notebook handoff would swing across Link.
constexpr int ReturnArc = (25 * 65536 + 180) / 360;

template <class Memory, class Registers>
void BeginTalk(Memory& memory, Registers& regs) {
    const U32 cam = regs[4], sp = regs[13];
    const auto first = static_cast<std::int16_t>(memory.Read16(sp + 0x2e));
    regs[0] = static_cast<U32>(first); // displaced LDRSH
    if (status != Status::On || memory.Read(sp + 0x24) != cam + 0x30 ||
        memory.Read(sp + 0x78) != cam + 0x100)
        return;
    const U32 play = memory.Read(cam + CamField::Game).value_or(0);
    if (!play || cam != play + PlayField::MainCamera ||
        memory.Read16(play + PlayField::ActiveCameraIndex) ||
        memory.Read16(cam + CamField::ModeWord) != CamMode::Talk)
        return;
    const U32 jim = memory.Read(cam + CamField::Target).value_or(0);
    if (!jim || memory.Read(cam + 0x3c) != jim || memory.Read16(jim + 0x11a) != JimRules)
        return;
    // Only the lineup advances a step counter. The hideout resumes directly
    // in its conversation handler after the same Notebook notification.
    const auto action = memory.Read(jim + 0xb5c);
    const bool hideout = memory.Read16(jim + 0xbce) != 0;
    if (hideout ? action != Hideout::Dialogue
                : (action != Lineup::ChallengeDialogue || memory.Read16(jim + 0xb98) != 3))
        return;
    const U32 player = memory.Read(cam + CamField::Player).value_or(0);
    if (!player || memory.Read(play + PlayField::Player) != player ||
        memory.Read8(player + LinkField::FormByte) != LinkForm::Human)
        return;

    const auto start = memory.Read16(sp + 0x40);
    const int turn = static_cast<std::int16_t>(first - start);
    if (std::abs(turn) <= ReturnArc)
        return;
    const int other = static_cast<std::int16_t>(memory.Read16(sp + 0xa8) - start);
    const bool swap = std::abs(other) < std::abs(turn);
    const int step = std::clamp(swap ? other : turn, -ReturnArc, ReturnArc);
    // Both candidates still go through the native obstruction checks. Leave
    // the original far side available if the shorter approach is blocked.
    if (swap)
        memory.Write(sp + 0xa8, static_cast<U32>(first));
    memory.Write16(sp + 0x2e, start + step);
    regs[0] = static_cast<U32>(static_cast<std::int16_t>(start + step));
}
} // namespace NotebookCamera

struct Site {
    U32 pc, word, next;
    Action action;
    float coordinate = 0.0f;

    // ARM LDR and LDRB encode the base and destination in the same fields.
    U32 BaseRegister() const {
        return (word >> 16) & 15;
    }

    U32 DestinationRegister() const {
        return (word >> 12) & 15;
    }

    // Jim's VLDR instructions load one single-precision register from PC + 8.
    U32 FloatRegister() const {
        return DestinationRegister() * 2 + ((word >> 22) & 1);
    }

    U32 LiteralAddress() const {
        return pc + 8 + (word & 0xff) * 4;
    }
};

inline constexpr Site Sites[]{
    // Queue, event processing, menu and HUD ownership checks.
    {0x1d2850, 0xe59111f8, 0xe0820080, Action::QuestRead},
    {0x2204fc, 0xe59341f8, 0xe59f3078, Action::QuestRead},
    {0x2b4b4c, 0xe59001f8, 0xe5911048, Action::QuestRead},
    {0x31fa5c, 0xe59501f8, 0xe5911048, Action::QuestRead},
    {0x31fc18, 0xe59221f8, 0xe5933048, Action::QuestRead},
    {0x355c70, 0xe59801f8, 0xe5911048, Action::QuestRead},
    {0x355fa4, 0xe59001f8, 0xe5911048, Action::QuestRead},
    {0x59ba08, 0xe59001f8, 0xe5911048, Action::QuestRead},
    {0x5a5d48, 0xe59001f8, 0xe5911048, Action::QuestRead},
    {0x490804, 0xe59001f8, 0xe5911048, Action::QuestRead}, // all five caught
    {0x4b6950, 0xe59901f8, 0xe5911048, Action::QuestRead}, // leaving the hideout
    // Restoration reads the third quest byte after routing Start/Select.
    {0x7d071c, 0xe5d031fa, 0xe3130004, Action::NotebookShortcut},

    // Wandering Bombers choose a conversation, then check again on advance.
    {0x56de8c, 0xe5d901ff, 0xe3500004, Action::Rumor}, // first approach check
    {0x56e0c4, 0xe5d901ff, 0xe3500004, Action::Rumor}, // roaming
    {0x56e394, 0xe5d901ff, 0xe3500004, Action::Rumor}, // manual talk
    {0x56836c, 0xe5db01ff, 0xe2875c01, Action::Rumor}, // advancing the textbox
    {0x56e41c, 0xe5d902a4, 0xe3100080, Action::MemberGreeting},

    // Jim's invitation and greeting.
    {0x4d1e80, 0xe3a02000, 0xe1a01009, Action::Challenge},
    {0x37e3c8, 0xe1c401ba, 0xe8bd8010, Action::Greeting},

    // Only the hideout exit scene uses these positions. Keep the native
    // entrance checks, facing, movement speed and conversation transition.
    {0x4b6978, 0xed9f0a61, 0xeddf0a61, Action::HideoutCoordinate, Hideout::TriggerX},
    {0x4b697c, 0xeddf0a61, 0xe3c00001, Action::HideoutCoordinate, Hideout::ExitZ},
    {0x33e6ac, 0xed9f0a12, 0xeddf0a12, Action::HideoutCoordinate, Hideout::StartX},
    {0x33e6b0, 0xeddf0a12, 0xe5840144, Action::HideoutCoordinate, Hideout::StartZ},
    {0x38067c, 0xed9f8a2f, 0xe1d50cb2, Action::HideoutCoordinate, Hideout::StopX},
    {0x3806a4, 0xed9f0a26, 0xe284002c, Action::HideoutCoordinate, Hideout::StopZ},
    // The arrival test adds the inverse Z coordinate to Jim's position.
    {0x3806b8, 0xed9f1a22, 0xee700ac8, Action::HideoutCoordinate, -Hideout::StopZ},

    // Jim's hideout conversation, after his approach or the item presentation.
    {Hideout::Dialogue + 4, 0xe1a04000, 0xe2810902, Action::FaceLink},

    // The lineup has an empty limb callback despite updating its head angles.
    {0x4b6bdc, 0xe3a00000, 0xe12fff1e, Action::LineupLimb},

    {NotebookCamera::TalkSetup, 0xe1dd02fe, 0xee7b0ac0, Action::TalkSetup},

    // All three appointments can queue Tatl's one-time alarm lesson (0x285).
    {0x2e3474, 0xe5db02d9, 0xe3100040, Action::AlarmTutorial}, // Romani, barn
    {0x51abc8, 0xe5d012d9, 0xe3110040, Action::AlarmTutorial}, // Anju, kitchen
    {0x51b3dc, 0xe5d012d9, 0xe3110040, Action::AlarmTutorial}, // Gorman, milk

    // The two textbox close paths and the deferred-message check before Jim's rules.
    {0x1d7864, 0xe7d11000, 0xe3510000, Action::ClosePickup},
    {0x1d7e5c, 0xe7d11000, 0xe3510000, Action::ClosePickup},
    {0x1cd00c, 0xe1d80ef2, 0xe2877020, Action::BeginRules},
};
static_assert(FirstSVC + std::size(Sites) <= 0xfffaf0); // DialogueScale starts here.

inline U32 Instruction(U32 pc, U32 word, bool roaming_only = false) {
    for (U32 i = 0; i < std::size(Sites); ++i) {
        const auto& site = Sites[i];
        if (pc != site.pc || word != site.word)
            continue;
        if (roaming_only && site.action != Action::Rumor && site.action != Action::MemberGreeting)
            return word;
        return 0xef000000 | (FirstSVC + i);
    }
    return word;
}

template <class Memory>
bool CodeMatches(Memory& memory) {
    // Adjacent X/Z loads can both have been translated already.
    const auto matches = [&](U32 pc, U32 expected) {
        const auto word = memory.Read(pc);
        return word == expected || word == Instruction(pc, expected);
    };
    for (const auto& s : Sites) {
        if (!matches(s.pc, s.word) || !matches(s.pc + 4, s.next))
            return false;
    }
    for (const auto& s : Lineup::Code)
        if (memory.Read(s.pc) != s.word)
            return false;
    return true;
}

template <class Memory>
void Message(Memory& memory, U32 self, U32 id, bool incompatible_import) {
    const auto base = memory.Read(self + 4).value_or(0);
    if (status == Status::Waiting) {
        if (!base || memory.Read(base) != 0x47534d47 || memory.Read(base + 8).value_or(0) < 1000 ||
            memory.Read(self + 16) != 20 || memory.Read(self + 8) != base + 16)
            return;
        const auto lang = memory.Read(base + 12).value_or(0);
        if (incompatible_import || !FindArchive(lang) || !CodeMatches(memory))
            status = Status::Unsupported;
        else if (NeedsDialogue() && (!resources_ready || memory.Read(base + 8) != Count))
            status = Status::Unsupported;
        else
            status = requested ? Status::On : Status::Off;
    }

    // The private farewell replaces the salesman grant. Keep vanilla ownership
    // for export, but leave the actual receipt event pending until Jim hands it over.
    if (status == Status::On && id == 0x71c && base && memory.Read(base + 8) == Count &&
        memory.Read(self + 8) == base + 16 && !incompatible_import) {
        if (const auto quest = memory.Read(Quest))
            memory.Write(Quest, *quest | Notebook);
    }
}

// Keep the private handoff ID in the actor and camera. Only the text lookup
// uses the reminder, including its live START/SELECT prompt.
template <class Memory>
U32 LookupId(Memory& memory, U32 self, U32 id) {
    if (id != JimRules || status != Status::On)
        return id;
    const auto base = memory.Read(self + 4).value_or(0);
    return base && memory.Read(base + 8) == Count && memory.Read(self + 8) == base + 16
               ? NotebookRules
               : id;
}

// Keep the save compatible with the original game. Until Jim's receipt
// event, hide ownership only from the checks that expose the Notebook.
template <class Memory>
bool AwaitingNotebook(Memory& memory) {
    if (status != Status::On)
        return false;
    const auto events = memory.Read(Events);
    return events && (*events & Received) == 0;
}

// Jim's item presentation can skip the Clock Tower's receipt handler. Feed
// event 47 to MM3D's own dispatcher, which updates the Notebook, presents
// the notification and resumes the conversation. Never replace another event.
template <class Memory>
void QueueReceipt(Memory& memory, U32 play, U32 closing) {
    const auto count = memory.Read8(play + PendingEventCount);
    if (count == 0) {
        memory.Write16(play + PendingEvents, ReceiptEvent);
        memory.Write8(play + PendingEventCount, 1);
    } else if (count != 1 || memory.Read16(play + PendingEvents) != ReceiptEvent) {
        return;
    }
    memory.Write16(play + EventMessage, closing);
}

template <class Memory, class Registers, class FloatRegisters>
void Handle(Memory& memory, Registers& regs, FloatRegisters& fp, U32 index) {
    const auto& site = Sites[index];
    const bool pending = site.action != Action::LineupLimb && site.action != Action::TalkSetup &&
                         AwaitingNotebook(memory);
    switch (site.action) {
    case Action::TalkSetup:
        NotebookCamera::BeginTalk(memory, regs);
        break;
    case Action::LineupLimb: {
        const U32 actor = regs[3];
        // The two halfwords identify the leader (slot type 0) and route
        // (0 for the lineup). Jim's update already eases his gaze back to
        // centre for the salute and toward Link again for the handoff.
        if (regs[1] == Lineup::Head && status == Status::On && actor &&
            memory.Read(actor + 0xbcc) == 0) {
            const auto action = memory.Read(actor + 0xb5c);
            if ((action == Lineup::ChallengeDialogue && memory.Read16(actor + 0xb98) < 5) ||
                action == Lineup::OfferNotebook || action == Lineup::WaitForTalk) {
                regs[3] = actor - Lineup::AngleOffset;
                regs[15] = Lineup::RotateHead; // tail call, keep the original return address
                break;
            }
        }
        regs[0] = 0; // displaced MOV, followed by BX LR
        break;
    }
    case Action::FaceLink:
        regs[4] = regs[0];
        if (status == Status::On && memory.Read16(regs[4] + 0x11a) == JimRules) {
            // Use the engine's current yaw to the player for both the body
            // and rendered pose. Leave the run-in and departure untouched.
            const auto yaw = memory.Read16(regs[4] + 0x96);
            memory.Write16(regs[4] + 0x32, yaw);
            memory.Write16(regs[4] + 0xc2, yaw);
        }
        break;
    case Action::HideoutCoordinate:
        fp[site.FloatRegister()] = pending ? std::bit_cast<U32>(site.coordinate)
                                           : memory.Read(site.LiteralAddress()).value_or(0);
        break;
    case Action::QuestRead: {
        const U32 addr = regs[site.BaseRegister()] + 0x1f8;
        const U32 native = memory.Read(addr).value_or(0);
        regs[site.DestinationRegister()] = pending && addr == Quest ? native & ~Notebook : native;
        break;
    }
    case Action::NotebookShortcut: {
        constexpr U32 notebookBit = Notebook >> 16;
        const U32 addr = regs[0] + 0x1fa;
        const U32 flags = memory.Read8(addr);
        regs[3] = pending && addr == Quest + 2 ? flags & ~notebookBit : flags;
        break;
    }
    case Action::AlarmTutorial: {
        // Skip the request without consuming the one-time hint in the save.
        const U32 addr = regs[site.BaseRegister()] + 0x2d9;
        const U32 flags = memory.Read8(addr);
        const bool defer = pending && addr == AlarmFlags;
        regs[site.DestinationRegister()] = defer ? flags | AlarmTutorialSeen : flags;
        break;
    }
    case Action::ClosePickup:
        if (pending && regs[1] == PendingEventCount &&
            memory.Read16(regs[4] + CurrentMessage) == NotebookPickup)
            QueueReceipt(memory, regs[0], NotebookPickup);
        regs[1] = memory.Read8(regs[0] + regs[1]);
        break;
    case Action::BeginRules: {
        // A direct transition skips the close checks. Here r8 points to
        // PlayState + 0x8320 and the displaced LDRSH reads the message gate.
        const U32 play = regs[8] - 0x8320;
        if (pending && regs[6] == JimRules)
            QueueReceipt(memory, play, memory.Read16(regs[4] + CurrentMessage));
        regs[0] = static_cast<std::int16_t>(memory.Read16(play + EventMessage));
        break;
    }
    case Action::Rumor: {
        // Only the rumor tests see a different form. The dialogue selector
        // and head tracking still see human Link. Talk uses r11, roaming r9.
        // The rumor check only distinguishes Human from every other form.
        const U32 form = memory.Read8(regs[site.BaseRegister()] + LinkField::FormByte);
        regs[0] =
            form == LinkForm::Human && (pending || RumorsDisabled()) ? LinkForm::FierceDeity : form;
        break;
    }
    case Action::MemberGreeting: {
        // For human Link, 0x73d leads to the same Yes/No question as the
        // Goron and Zora greetings. Deku's story-dependent lines stay native.
        // The roaming routine keeps the Bomber number at r5 + 0xaa.
        constexpr U32 bomberNumber = 0xaa;
        regs[0] = memory.Read8(regs[9] + 0x2a4);
        if (pending || (RumorsDisabled() && memory.Read16(regs[5] + bomberNumber) != 0))
            regs[0] &= ~JoinedThisCycle;
        break;
    }
    case Action::Challenge: {
        regs[2] = 0;
        if (status != Status::On)
            break;
        // The challenge resets with the cycle. Notebook receipt stays permanent.
        // Leave members on group 0 for the shared greeting handler below.
        const U32 week = memory.Read(Week).value_or(0);
        if (pending || !(week & JoinedThisCycle)) {
            const bool declined = memory.Read16(regs[4] + 198) != 0;
            const bool retry = week & Retry;
            memory.Write16(regs[4] + 164, retry ? 11 : declined ? 3 : 4);
            regs[2] = 2;
        }
        break;
    }
    case Action::Greeting:
        if (status == Status::On && regs[0] == 0x719) {
            const U32 week = memory.Read(Week).value_or(0);
            if (!pending && (week & JoinedThisCycle)) {
                // Jim's native member conversation starts at index 0 of group 3.
                // After a time reset he forgets Link, who keeps the Notebook.
                memory.Write16(regs[4] + 0xaa4, 0);
                memory.Write16(regs[4] + 0xaa6, 3);
                regs[0] = 0x71e;
            } else if (week & Retry) {
                // A failed game can respawn Jim with the balloon still up.
                memory.Write16(regs[4] + 0xaa4, 11);
                memory.Write16(regs[4] + 0xaa6, 2);
                regs[0] = 0x712;
            } else {
                regs[0] = 0x71d;
            }
        }
        memory.Write16(regs[4] + 26, regs[0]);
        break;
    }
}
} // namespace MM3D::ClassicBombers
