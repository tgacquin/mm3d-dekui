// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

namespace MM3D {

// Byte offsets from a guest pointer. Keep reads in the memory adapter so callers
// can distinguish a missing word from a valid zero. Several 32-bit reads span
// adjacent fields. Word offsets below refer to the start of the aligned read.
constexpr std::uint32_t GameplayState = 0x402; // Low half of PlayField::StateWord

namespace PlayField {
constexpr std::uint32_t Input = 0x28;
constexpr std::uint32_t PressedButtons = Input + 0xc;
constexpr std::uint32_t StickX = 0x80;
constexpr std::uint32_t StickY = 0x84;
constexpr std::uint32_t StateWord = 0x13c;
constexpr std::uint32_t StateHighByte = StateWord + 1;
constexpr std::uint32_t SceneWord = 0x148;
constexpr std::uint32_t View = 0x1f8;
constexpr std::uint32_t MainCamera = 0x408;
constexpr std::uint32_t CameraStride = 0x198;
constexpr std::uint32_t CameraIndices = 0xa78;
constexpr std::uint32_t ActiveCameraIndex = CameraIndices + 2;
constexpr std::uint32_t PauseWord = 0xaac;
// Each actor category has a 12-byte list descriptor. These offsets point
// directly to the head pointer for the indicated category.
constexpr std::uint32_t BackgroundActors = 0x20d0;
constexpr std::uint32_t Player = 0x20dc;
constexpr std::uint32_t Npcs = 0x20f4;
constexpr std::uint32_t Props = 0x210c;
constexpr std::uint32_t Items = 0x2118;
constexpr std::uint32_t MessageContext = 0x8020;

constexpr std::uint32_t CameraAt(std::uint32_t game, std::uint32_t index) {
    return game + MainCamera + index * CameraStride;
}
} // namespace PlayField

// The Bombers write through PlayState. The notice dispatcher already has
// the embedded message context. Both access the same ten 16-bit event IDs.
namespace NoticeQueue {
constexpr std::uint32_t Count = 0x3cd;
constexpr std::uint32_t Events = 0x3ce;
constexpr std::uint32_t Capacity = 10;
constexpr std::uint32_t OwnerMessage = Events + Capacity * 2;
constexpr std::uint32_t NotebookReceipt = 47;
static_assert(PlayField::MessageContext + Count == 0x83ed);
static_assert(PlayField::MessageContext + OwnerMessage == 0x8402);
} // namespace NoticeQueue

// The rendered view and the camera driving it have different layouts.
namespace ViewField {
constexpr std::uint32_t Eye = 0x28;
constexpr std::uint32_t At = 0x34;
constexpr std::uint32_t ProjectionY = 0xd0; // Projection matrix element 5
} // namespace ViewField

namespace CamField {
// The camera's first bytes hold mode-specific parameters.
constexpr std::uint32_t TalkDuration = 0x2c;
constexpr std::uint32_t TalkRemaining = 0x4c;
constexpr std::uint32_t At = 0x50;
constexpr std::uint32_t Eye = 0x5c;
constexpr std::uint32_t DesiredEye = 0x74; // Before wall collision
constexpr std::uint32_t Game = 0xa0;
constexpr std::uint32_t Player = 0xa4;
constexpr std::uint32_t Target = 0xbc;
constexpr std::uint32_t VerticalAimRate = 0xe0;
constexpr std::uint32_t HorizontalAimRate = 0xe4;
constexpr std::uint32_t Radius = 0xf0;
constexpr std::uint32_t AimOffsetX = 0xf8;
constexpr std::uint32_t AimOffsetY = 0xfc;
constexpr std::uint32_t AimOffsetZ = 0x100;
constexpr std::uint32_t Fov = 0x110;
constexpr std::uint32_t SettingWord = 0x154;   // High half
constexpr std::uint32_t ModeWord = 0x158;      // Low half
constexpr std::uint32_t FlagsAndPhase = 0x170; // Flags low, phase high
} // namespace CamField

// Low 24 bits of the actor header are the actor ID and category.
// The player is actor zero in category two. Ignore the room byte.
constexpr std::uint32_t ActorIdAndCategory = 0xffffff;
constexpr std::uint32_t PlayerActor = 0x020000;

namespace ActorField {
constexpr std::uint32_t Parent = 0x128;
constexpr std::uint32_t Next = 0x134;
constexpr std::uint32_t Update = 0x140;
} // namespace ActorField

namespace SceneId {
constexpr std::uint32_t HoneyAndDarling = 0x11;
constexpr std::uint32_t TownShootingGallery = 0x20;
constexpr std::uint32_t SwampShootingGallery = 0x24;
constexpr std::uint32_t FairyFountain = 0x26;
constexpr std::uint32_t GreatBayTemple = 0x49;
constexpr std::uint32_t DekuShrine = 0x52;
constexpr std::uint32_t WestClockTown = 0x6d;
} // namespace SceneId

namespace LinkField {
constexpr std::uint32_t Position = 0x24;
constexpr std::uint32_t FocusPosition = 0x3c;
constexpr std::uint32_t FocusRotation = 0x48;
constexpr std::uint32_t GroundFlags = 0x94;
constexpr std::uint32_t BodyRotation = 0xc0;
constexpr std::uint32_t MessageWord = 0x118;
constexpr std::uint32_t ChildActor = 0x12c;
constexpr std::uint32_t ItemActionWord = 0x1f8;
constexpr std::uint32_t ItemAndForm = 0x1fc; // Held item low, transformation high
constexpr std::uint32_t FormByte = ItemAndForm + 3;
constexpr std::uint32_t HeldActor = 0x8e4;
constexpr std::uint32_t GetItemBlock = 0x900;
constexpr std::uint32_t GetItemId = GetItemBlock + 0x1c;
constexpr std::uint32_t GetItemActor = 0x920;
constexpr std::uint32_t FocusActor = 0xdfc;
constexpr std::uint32_t Action = 0xe14;
constexpr std::uint32_t Flags1 = 0x11db0;
constexpr std::uint32_t Flags2 = 0x11db4;
constexpr std::uint32_t Flags3 = 0x11db8;
constexpr std::uint32_t InteractionActor = 0x11dd0;
// Several routines keep a register pointing at this block inside Link.
constexpr std::uint32_t ActionBlock = 0x11e00;
constexpr std::uint32_t UpperBodyAction = ActionBlock + 0x20;
constexpr std::uint32_t DrawTimerWord = 0x11e2c;
constexpr std::uint32_t TravelRotation = 0x11e34;
constexpr std::uint32_t GetItemMessage = ActionBlock + 0x92;

constexpr unsigned FormShift = 24;   // ItemAndForm byte 3
constexpr unsigned SlotShift = 16;   // ItemActionWord byte 2
constexpr unsigned ActionShift = 24; // ItemActionWord byte 3
} // namespace LinkField

// Compare these against the decoded unsigned fields. Keep unknown values
// intact until the caller has checked them (zero is a valid form and mode).
namespace LinkForm {
enum Id : std::uint32_t { FierceDeity = 0, Goron = 1, Zora = 2, Deku = 3, Human = 4 };
} // namespace LinkForm

// These addresses identify the routine currently controlling Link.
namespace LinkAction {
constexpr std::uint32_t Idle = 0x1fcb34;
constexpr std::uint32_t Conversation = 0x22d06c;
} // namespace LinkAction

// Item actions are separate from inventory item IDs and button slots.
namespace ItemAction {
enum Id : std::uint32_t { Fins = 8, Bow = 9, LightArrow = 12, Hookshot = 13, Bubble = 0x12 };
} // namespace ItemAction

// Flags1. Parallel aim can set Targeting even when FocusActor is null.
namespace PlayerStateFlags1 {
constexpr std::uint32_t ChargingSpin = 0x1000;
constexpr std::uint32_t RangedStance = 0x8 | 0x1000000; // Either stance allows the draw timer check
constexpr std::uint32_t AlternateAim = 0x202000;
constexpr std::uint32_t Targeting = 0x8000;
constexpr std::uint32_t Friendly = 0x10000;
constexpr std::uint32_t Parallel = 0x20000;
constexpr std::uint32_t FirstPerson = 0x100000;
constexpr std::uint32_t Riding = 0x800000;
constexpr std::uint32_t Talking = 0x2000000;
} // namespace PlayerStateFlags1

namespace PlayerStateFlags2 {
// Forward walking sets this for the late update that turns Link toward travel.
constexpr std::uint32_t FaceTravelDirection = 0x20;
} // namespace PlayerStateFlags2

// Flags3 distinguishes flower flight from a water hop even when both
// start in the air and the stick has already switched to free camera.
namespace PlayerStateFlags3 {
constexpr std::uint32_t GoronCurled = 0x1000;
constexpr std::uint32_t FlowerFlight = 0x2200; // Either bit counts while airborne.
constexpr std::uint32_t FlowerTransition = 0x100;
constexpr std::uint32_t FlowerStates = FlowerFlight | FlowerTransition;
} // namespace PlayerStateFlags3

constexpr std::uint32_t CameraLock = 8; // Low half of CamField::FlagsAndPhase

namespace CamSetting {
enum Id : std::uint32_t {
    Follow = 1,
    Horse = 4,
    Zora = 5,
    Door = 8,
    Demo = 9,
    Scripted = 10,
    Ocarina = 0x13,
    Transformation = 0x1b,
    AreaEntry = 0x50,
};
} // namespace CamSetting

// Camera modes select an action within a setting. The setting has its own ID.
namespace CamMode {
enum Id : std::uint32_t {
    Normal = 0,
    Jump = 1,
    RollOrSwim = 2,
    Bubble = 3,
    ParallelAim = 4,
    DekuFlight = 5,
    Subject = 6,
    FinsInFlight = 7,
    KeepOn = 9,
    Parallel = 10,
    Talk = 11,
    RangedAim = 12,
    Bow = 13,
    Battle = 14,
    Still = 16,
    SpinCharge = 17,
    FreeFall = 21,
    PushPull = 24,
    GoronJump = 26,
    Free = 31,
};
} // namespace CamMode

// The game stores four cameras, then four pointers and two 16-bit indices.
// The active camera index and Link's form can also be read individually.
static_assert(PlayField::CameraAt(0, 0) + CamField::ModeWord == 0x560);
static_assert(PlayField::CameraAt(0, 3) + PlayField::CameraStride + 4 * 4 == PlayField::CameraIndices);
static_assert(PlayField::ActiveCameraIndex == 0xa7a);
static_assert(LinkField::ItemAndForm + LinkField::FormShift / 8 == LinkField::FormByte);

} // namespace MM3D
