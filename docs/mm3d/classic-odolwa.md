# Classic Odolwa feasibility

This is a design note. DekUI currently offers the MM3D and Project Restoration
versions of this fight. A third choice could reproduce much of the N64 combat
using the existing 3DS actor and animations. The biggest uncertainty is how
the 3DS hit regions, animation events and recovery timers work together in play.

## What would change for players

Project Restoration already removes the eye phase, gives Odolwa 20 HP and
prevents normal arrows from taking HP. The first test for Classic should be a
fast fight. On N64 a player can beat him without seeing the bug cutscene, even
after taking him below half health.

| Decision | N64 behavior | What to change from Project Restoration |
| --- | --- | --- |
| Summon bugs | Check for more than 1,000 combat ticks on entry to the wait state. At 20 Hz that is about 50 seconds. | Keep the equivalent elapsed time at 30 Hz. Remove the 10 HP shortcut and check the transition on wait entry. Verify the counter starts after the intro. |
| Wait and dance | The base wait is 80 ticks, about four seconds. Attacks, jumps and animation events can end it early. Later waits include dances that can trigger fire, rocks or insects. | Restoration uses 90 ticks after the intro, then 60 or 75 early and 15 or 30 late at 30 Hz. Recreate the interrupts before lengthening the waits or the fight will feel idle. |
| Defend | A random choice on wait entry allows a proximity jump within 150 units. Separately, a frontal attack can trigger a guard or evasive jump. A flank can bypass that defense. | Replace the extra proximity jump within 120 units in the relevant waiting and charge states. Preserve the intro and arrow handling in the same callback. |
| Choose an attack | For a grounded target, a non-forced selection can first dance (20%). Up to 150 units, split kick and shield bash evenly. Up to 250, slash horizontally. Farther away, slash vertically or spin below 8 HP (75% spin chance). Beyond 450 on wait exit, choose a run or jumping attack. | Reuse the available actions. Verify distances against the 3DS arena. The patched spin branch uses a 50% chance. |
| Recover from damage | The first downed window lasts 20 ticks. An eligible follow-up with more than five ticks left disables collision for 20 ticks. A hit in the last five resets the window. | Restoration subtracts damage from a separate budget that resets to three on retreat. Replacing it requires testing the exact frame that collision becomes active again. |

The timing above uses gameplay updates. Presentation at 60 fps must give the
same results. Preserve normal arrow dazes, test Deku Nuts and bubbles separately,
and check elemental effects before changing the reaction table.

## Where to start

1. Log action transitions, distance, facing, phase counter, HP, damage and
   invulnerability on the boss actor. Exclude summoned enemies and afterimages.
   Exercise both the intro and a rematch. Capture the equivalent N64 situations.
2. Prototype phase timing, defensive movement and attack choice first. Match
   existing 3DS animations to transitions. The actor archive contains guard,
   kick, attack, jump, spin, run and dance animations, but their contact frames
   still need checking.
3. Handle recovery separately. Compare rapid hits with a delayed final hit at
   the edge of the window. Check that the last hit still triggers death,
   removes hazards and makes the reward and exit available.
4. Expose **Odolwa \*** with **MM3D**, **Project Restoration** and **Classic**
   only after the new path works. Keep existing false and true settings mapped
   to MM3D and Project Restoration. Preserve Project Restoration as the default.
   A separate Classic flag can request the additional patches at boot.

## Code map

The addresses below identify the inspected, patched guest build. Verify
instructions and actor layout for each supported region before making changes.
Keep any additional patches separate from the bundled source and apply them
as a group only after the base Restoration patch is verified. Fall back to the
verified Restoration fight if a Classic check fails.

| Location | Purpose |
| --- | --- |
| [Restoration options](../../src/mm3d/project_restoration.h) and [patch ranges](../../src/mm3d/project_restoration_patch.h) | Boot configuration, 15 Odolwa ranges and two callback edits |
| [Restoration actor layout](https://github.com/leoetlino/project-restoration/blob/8bb2a7b8ab00a609c9c0edbd979380c21d26ed23/source/game/actors/boss_odolwa.h) | Current and previous actions at offsets +0x13d4 and +0x13d8 |
| [Restoration phase and wait helpers](https://github.com/leoetlino/project-restoration/blob/8bb2a7b8ab00a609c9c0edbd979380c21d26ed23/source/rst/fixes/boss.cpp#L40-L60) | Phase helper 0x7cf2b4, callers at 0x30c5d0 and 0x572c0c |
| [Restoration hooks](https://github.com/leoetlino/project-restoration/blob/8bb2a7b8ab00a609c9c0edbd979380c21d26ed23/hooks/rst_boss_odolwa.hks) | Wait action 0x5725e4, spin comparison 0x572bd4, collision call 0x29e5e4 |
| [Restoration per-update fixes](https://github.com/leoetlino/project-restoration/blob/8bb2a7b8ab00a609c9c0edbd979380c21d26ed23/source/rst/fixes/boss.cpp#L253-L297) | Shared intro, arrow and jump logic at 0x7d2aa0 |

The N64 reference is the [Odolwa actor](https://github.com/zeldaret/mm/blob/c632c7afa7c1501e44cff42e5f45f8ef14d40b69/src/overlays/actors/ovl_Boss_01/z_boss_01.c).
Look at Boss01_SelectAttack, Boss01_SetupWait, Boss01_Wait, Boss01_Update,
Boss01_SetupDamaged and Boss01_UpdateDamage. For the recovery cutoff, follow
the comparison in Boss01_SetupDamaged. Its nearby comment is misleading.

Before enabling the option in a preset, exercise all three modes on supported
regions, including first entry, rematch, a quick kill, a long fight, a death
and retry, and a room reload. Check boss damage settings with the fire ring
and summoned enemies separately. Compare 30 and 60 fps presentation and
verify the two existing modes retain their current behavior.
