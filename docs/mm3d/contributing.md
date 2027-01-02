# Working on DekUI gameplay features

Start with a setting you can see in the menu. Search for its label in
[overlay.cpp](../../src/mm3d/overlay.cpp), then follow the setting's C++ name.
For example, run these searches from the repository root.

```sh
git grep -n 'Weaker enhanced defense' -- src/mm3d/overlay.cpp
git grep -n 'weaker_enhanced_defense' -- src
git grep -n 'DefenseDelta' -- src tools/mm3d
```

## Follow one hit through the code

DekUI runs in Azahar on your computer (the **host**). MM3D runs inside it as
an emulated 3DS program (the **guest**). A hook lets DekUI run C++ when the
guest reaches a particular instruction.

1. **Read the option.** [settings.h](../../src/mm3d/settings.h) sets the default
   to false. [settings.cpp](../../src/mm3d/settings.cpp) loads and saves the
   JSON key. In the overlay, `ApplyDifficultyModifiers` publishes the current
   value to the atomic flag in [difficulty.h](../../src/mm3d/difficulty.h).
2. **Find the instruction.** In [arm_dynarmic.cpp](../../src/core/arm/dynarmic/arm_dynarmic.cpp),
   search for `Difficulty::Instruction`. The program counter (PC) identifies
   a guest address. The word at that address encodes the ARM instruction.
   DekUI checks the program ID and uses `CodeMatches` to verify the surrounding
   instructions before substituting a supervisor call (SVC). If the checks fail,
   this hook leaves the instruction alone.
3. **Apply defense.** Search the same file for `Difficulty::DefenseSVC`.
   The handler passes registers r4 and r1, the CPU status flags (CPSR), and the
   setting to `DefenseDelta`. The original instruction runs only when the
   negative and overflow flags differ. If they match, r4 stays unchanged.
   With the option off, the hook still has to reproduce the original conditional
   shift. This is what comments mean by a *displaced instruction*.
4. **Scale the hit.** A second hook calls `DamageMultiplier` and `ApplyDamage`.
   One heart is 16 health units. For a hit of −16 with the upgrade and weaker
   defense enabled, the delta becomes −12. A 2× multiplier then takes health
   from 48 to 24. See [difficulty_check.cpp](../../tools/mm3d/difficulty_check.cpp)
   for this exact case and the rounding checks.
5. **Check the player-facing text.** The reward message and Notebook description
   take a separate path through `SingleScreenText::SVC` and
   [DefenseText::Hook::Message](../../src/mm3d/defense_text.h). A change to
   the percentage also needs a review of both localized messages.

## Where to look next

| Feature | Start here | Tests to read |
| --- | --- | --- |
| Third-person movement and gyro | [EligibleAction, Current and Handle](../../src/mm3d/third_person_aim.h) decide when to aim and update the pose. | [Stick controls](../../tools/mm3d/stick_controls_check.cpp) and [camera](../../src/mm3d/camera_live_tests.cpp) |
| Stick response and Zora fins | [ResponseTime](../../src/mm3d/camera_response.h) selects the acceleration or deceleration time. [FinInput::Route](../../src/mm3d/stick_controls.h) keeps raised fins ready only while the player holds target. B alone uses native aiming. | [Camera](../../src/mm3d/camera_live_tests.cpp) and [stick controls](../../tools/mm3d/stick_controls_check.cpp) |
| Reticle and projectile direction | [Sight::Sample and Sight::Release](../../src/mm3d/aim_reticle.h) sample the camera and adjust launch rotation. The game handles collisions in flight. | [Camera](../../src/mm3d/camera_live_tests.cpp) |
| Notebook Events list | [Bind and FinishBind](../../src/mm3d/notebook_rows.h) capture artwork before slots get reused. Expand orders the slots and DrawExtra fills in cached rows, including the one under the banner. | [Native inventory](../../tools/mm3d/native_inventory_check.cpp) |
| Notebook notifications | [Queue, Display and Input](../../src/mm3d/notebook_popups.h) track pending notices, what is still visible and when the player can advance. [ResolveHudFade](../../src/mm3d/player_hud.h) handles HUD visibility. | [Bombers](../../src/mm3d/classic_bomber_tests.cpp) |
| Anju and Kafei | [Apply, PrepareSchedule and PrepareBars](../../src/mm3d/classic_anju_kafei.h) handle the scripts, time labels and bar widths separately. Check all three when a time changes. | [Bombers](../../src/mm3d/classic_bomber_tests.cpp) |
| Pose interpolation | [History::Apply](../../src/mm3d/link_interpolation.h) identifies which actor owns a draw. [Half](../../src/mm3d/link_pose_math.h) separates scale from rotation before blending. | [Camera midpoint](../../src/mm3d/camera_midpoint_tests.cpp) |
| Selling and buying | [CuriosityShop::Price](../../src/mm3d/curiosity_shop.h) sets a sale offer. [ScaleCharge](../../src/mm3d/prices.h) handles purchase costs. | [Difficulty](../../tools/mm3d/difficulty_check.cpp) and [prices](../../tools/mm3d/prices_check.cpp) |

## Following a camera change

Start with the action on screen. Each file below handles a different part of
the same camera update.

| What you see | Where to look |
| --- | --- |
| The stick starts moving while Link is targeting | [camera_follow.h](../../src/mm3d/camera_follow.h) checks who owns the camera and whether the mode can change. |
| Link rolls or swims after entering an area | [camera_arrival.h](../../src/mm3d/camera_arrival.h) tracks the interrupted camera distance, pitch and field of view. |
| The view returns from a door, dialogue or aiming | [camera_return.h](../../src/mm3d/camera_return.h) decides when the main camera can resume. |
| Deku Link hops across water or flies from a flower | [deku_camera.h](../../src/mm3d/deku_camera.h) distinguishes a hop from flight using the player flags. |
| The camera hits a wall or changes distance | [camera_distance.h](../../src/mm3d/camera_distance.h) applies the distance setting and handles collision recovery. |

For third-person aiming, [third_person_aim_hooks.h](../../src/mm3d/third_person_aim_hooks.h)
checks the original ARM instructions. [third_person_aim.h](../../src/mm3d/third_person_aim.h)
decides which actions can use the stick and updates Link's pose.

## Finding a game address

[guest_addresses.h](../../src/mm3d/guest_addresses.h) names shared locations in
the emulated game's memory. For example, reading `GuestAddress::Health` as a
16-bit value gives Link's current health. Reading `GuestAddress::CurrentPagePointer`
gives the address of the active page. Check the pointer before reading its fields.

[guest_layout.h](../../src/mm3d/guest_layout.h) describes fields relative to
a game, camera or player pointer. For example, the 32-bit word at
`player + LinkField::ItemAndForm` contains the held item in its low byte
and Link's form in its high byte. Compare the high byte with `LinkForm::Deku`
to check for Deku Link. A missing read and form zero have different meanings.
Zero is Fierce Deity.

### Reading player flags

Use the field name to locate a word and the matching flag group to interpret
it. For example, [DekuFreeCamera](../../src/mm3d/deku_camera.h) reads
`LinkField::Flags3` and tests `PlayerStateFlags3::FlowerFlight`. That mask
covers two bits. Either bit can signal flight, but Link also has to be
airborne. A water hop passes only the airborne check. The same bit position
in another word can mean something else. In the first word, `0x1000` tracks
a spin charge. In the third, it tracks a curled Goron.

### Reading a menu or message

[ui_layout.h](../../src/mm3d/ui_layout.h) groups offsets by what the pointer
refers to. Starting from a layout, add `PaneField::RootOffset` to reach its
embedded root pane. Starting from a pane, read `PaneField::Geometry` to get
a pointer. Check the geometry type before interpreting the data. A rectangle
stores its horizontal texture coordinate where a text object stores its font.

For the [Notebook](../../src/mm3d/notebook_popups.h), distinguish the open
message window from the pending event queue. The window tracks the current
line. The queue lives inside `PlayField::MessageContext`. Code with a play
pointer must add that offset first. Code handed the message context directly
can use `NoticeQueue::Count` and `NoticeQueue::Events` immediately.

### Changing a dialogue script

Keep script addresses with the feature that owns them. In
[classic_anju_kafei.h](../../src/mm3d/classic_anju_kafei.h), Madame Aroma's
schedule checks one start hour and reports another field to the caller. Both
writes use `delivery_hour`. The [tests](../../src/mm3d/classic_bomber_tests.cpp)
check the numeric destinations independently so a typo in a constant fails the test.

The same file changes Anju's response to “Yes” by replacing one command byte.
The original `01 00 03` means “skip three bytes if Link is a Goron.”
The replacement `19 00 03` always skips the next three bytes. Those bytes
are the jump to the rejection dialogue. The restored path uses the existing
confirmation sequence, including its sound and message `0x28a9`.

## What a native port would need

A guest address such as `player + 0x1fc` is a byte offset in MM3D's memory.
Read it through the supplied memory object. A failed read can return an empty
optional. Check what the caller does in that case before changing a fallback.
In register arrays, index 13 is the stack pointer, 14 is the link register
(often a return address), and 15 is the program counter.

For a native MM3D port, first identify the equivalent point in the game's
update or draw loop. Then separate the calculation from how DekUI gets its inputs.

- **Damage.** Keep the integer rounding, minimum loss and order of operations.
  Get the upgrade state and attacker from the engine's damage handling.
  The ARM condition flags and saved stack offsets belong to this emulator hook.
- **Aiming.** Reuse the angle math after checking units, axis signs and tick
  rate. Supply the native player pose, camera, motion samples and collision data.
  Keep the distinction between sampling the view and releasing the projectile.
- **Notebook.** Preserve the visible row order and transition timing. Find the
  native layout objects that own those rows and their opacity. The current
  memory writes depend on MM3D's layout format.

## Check a readability change

Use the [build instructions](../../SOURCE.md#build-reference) to configure a
build first. This example uses a macOS Release build in `build-macos`. Build
the relevant targets before running CTest so it exercises the edited headers.

```sh
cmake --build build-macos --target azahar mm3d_tests mm3d_difficulty_tests \
  mm3d_classic_fairy_tests mm3d_camera_live_tests mm3d_stick_controls_tests \
  mm3d_native_inventory_tests mm3d_classic_bomber_tests mm3d_camera_midpoint_tests
ctest --test-dir build-macos --output-on-failure \
  -R '^mm3d_(diagnostics|difficulty|classic_fairies|camera_live|camera_midpoint|classic_bombers|stick_controls|native_inventory|localized_prompts)$'
```

For a byte comparison, save a copy of the executable and affected object files
outside the build directory **before editing**. Rebuild with the same compiler,
flags and paths, then use `cmp` on each pair. If an object differs, isolate
the source change that caused it. Even extracting a condition into a local
variable can change the generated instructions. A log message can also record
its source line, so moving the call can change an object file even when the
message stays the same.

If only a linked executable differs, relink unchanged objects to check for
linker variability. Report object and executable comparisons separately.
Identical bytes establish a match for the artifacts and configuration checked.
Other platforms and build configurations need their own comparisons.
