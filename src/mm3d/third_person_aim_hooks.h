// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>

namespace MM3D::ThirdPersonAim {

using U32 = std::uint32_t;

// The hooks replace specific ARM instructions. Match the saved registers,
// branch destinations and displaced operations before routing input.
constexpr U32 MovePC = 0x23c4c8, TargetPC = 0x204d84, RecenterPC = 0x22b3cc;
constexpr U32 MoveSVC = 0xfffb78, TargetSVC = 0xfffb79, RecenterSVC = 0xfffb7a;
constexpr U32 MountedAimReturn = 0x226154;
constexpr U32 MountedGyroPC = 0x21c7f8, MountedGyroSVC = 0xfffb7d, FinishAim = 0x21ca94;
constexpr U32 LockedBranch = 0x204e2c, ParallelBranch = 0x204d98;
constexpr U32 AfterAimPose = 0x23a910, NativeLookAhead = 0x23671c;
constexpr U32 ResumeMovement = 0x23c57c;

constexpr U32 ServiceFor(U32 pc) {
    switch (pc) {
    case MountedGyroPC:
        return MountedGyroSVC;
    case MovePC:
        return MoveSVC;
    case TargetPC:
        return TargetSVC;
    case RecenterPC:
        return RecenterSVC;
    default:
        return 0;
    }
}

// Validate the saved registers used by MountedAimInput and the jump past
// the game's absolute gyro calculation to the shared pose update.
template <class Read>
bool MountedGyroMatches(Read read) {
    return read(0x226150) == 0xebffd915u && read(MountedAimReturn) == 0xe1d41cb2u &&
           read(0x21c5ac) == 0xe92d4fffu && read(0x21c5b4) == 0xed2d8b04u &&
           read(0x21c5b8) == 0xe24dd014u && read(0x21c680) == 0x0a00005cu &&
           read(MountedGyroPC) == 0xe59609bcu && read(0x21c7fc) == 0xe3100001u &&
           read(FinishAim) == 0xe2840801u && read(FinishAim + 4) == 0xe2800c1du;
}

// Both a new lock and an existing lock pass this branch before the game
// chooses a camera. Verify it independently so other builds keep manual aim.
template <class Read>
bool TargetMatches(Read read) {
    return read(0x204c90) == 0xe5840dfcu && read(0x204d78) == 0xe5950db8u &&
           read(TargetPC) == 0xea000028u && read(LockedBranch) == 0xe5950db0u &&
           read(LockedBranch + 4) == 0xe3c00803u && read(ParallelBranch) == 0xe5950db0u &&
           read(ParallelBranch + 4) == 0xe3100802u && read(0x204dc8) == 0xe5940dfcu;
}

// Only intercept the no-target branch of the parallel movement helper. Verify
// the sites together, including the saved LR layout and the native pose call.
template <class Read>
bool Matches(Read read) {
    return read(0x23a794) == 0xe3811020u && read(0x23a798) == 0xe5801db4u &&
           read(0x23a90c) == 0xebffc239u && read(0x22b3c8) == 0xe8bd41f0u &&
           read(RecenterPC) == 0xea002cd2u && read(0x207138) == 0xe1d713f4u &&
           read(0x20713c) == 0xe3a02e7du && read(0x23c420) == 0xe92d47f0u &&
           read(0x23c438) == 0xe24dd008u && read(0x23c480) == 0x0a000010u &&
           read(MovePC) == 0xe6ff0075u && read(0x23c4cc) == 0xebffb3f5u &&
           read(0x23c57c) == 0xe3a01001u && read(0x23c580) == 0xe1a00004u &&
           read(0x23c584) == 0xebfffafau && read(0x23c588) == 0xe320f000u &&
           read(0x23c590) == 0xea000014u && read(0x23c5e8) == 0xe3a00000u &&
           read(0x23c5ec) == 0xe28dd008u && read(0x23c5f4) == 0xe8bd87f0u;
}

} // namespace MM3D::ThirdPersonAim
