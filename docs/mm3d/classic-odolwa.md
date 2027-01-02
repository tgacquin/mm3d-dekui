# Odolwa prototype notes

This is an offline prototype. The game offers MM3D and Project Restoration
through the existing Odolwa checkbox. The prototype has no runtime hooks,
settings or preset entries. Loading an experimental profile keeps the
Project Restoration checkbox value.

The active Project Restoration checkbox also controls DekUI’s arena edit in
`odolwa_arena.h`. The four outer Deku Flowers are the last four actors in the
room. Shortening the list leaves the center flower and the rest of the room
intact. This edit is independent of the prototype below.

## Fight behavior

The decision rules follow the [N64 Boss01 actor](https://github.com/zeldaret/mm/blob/c632c7afa7c1501e44cff42e5f45f8ef14d40b69/src/overlays/actors/ovl_Boss_01/z_boss_01.c).
The game runs combat at 30 updates per second. Each timer converts the
corresponding 20 Hz duration once, rounding half ticks up. Presentation
interpolation has no role in selecting attacks or timing recovery.

- The opening stance lasts up to four seconds. A close approach can
  interrupt a wait if Odolwa rolled a jump on entry. Frontal attacks can
  trigger a guard or evasion. Flanking bypasses the frontal check.
- At up to 450 units, Odolwa delays his attack if Link is above 200 units.
  Otherwise he has a 20% chance of dancing for two seconds before he
  attacks. The dance cannot chain into another pre-attack dance.
- At up to 150 units he chooses equally between a kick and a shield bash.
  From there through 250 units he slashes horizontally. Farther out he
  lunges with a vertical slash, with a 75% chance of spinning instead
  below 8 HP. A wait ending beyond 450 units leads to a run or jumping slash.
- On the first eligible wait after 50 seconds the bug cutscene can start.
  Later random waits have a 30% chance of summoning moths. The other
  choices use the 12 N64 wait types, with bugs, fire or rocks where applicable.
- Normal arrows daze him. Nuts and bubbles stun him. An initial damaging
  strike gives a one-second recovery window. An eligible follow-up with
  more than eight 3DS ticks left disables collision for a second. In the
  last eight ticks it refreshes the window. This follows the comparison
  in Boss01_SetupDamaged, whose introductory comment reverses the branches.

## Adaptation to MM3D

The [implementation](../../src/mm3d/classic_odolwa.h) uses the existing
MM3D actor, model, effects, weapon upgrades, and collision primitives.
Project Restoration supplies the eye removal, intro fixes and death sequence.
The attack probabilities match the reference, but the game consumes a different
sequence of random numbers. Hazard placement and animation timing can also
differ from N64.

Animation IDs follow the [original animation names](https://github.com/zeldaret/mm/blob/c632c7afa7c1501e44cff42e5f45f8ef14d40b69/assets/xml/objects/object_boss01.xml).
MM3D lacks the side-to-side dance and jump dance. Their substitutes are
`dance_rock` and `dance_jump`. The moth summon uses `dance_bug`.
The close attack sphere follows the shield during the bash. Contact, sound
and trail frames account for the 3DS clips, including the earlier sweep of
`jmp_at02`. The spin starts directly in `jmp_spin`.

## Safety and testing

The prototype's layout check covers patched guest code, and each
instruction substitution checks its original word. Integration would need
to verify the layout at boot before installing any JIT hooks. The proposed
per-fight state uses Odolwa's former look-behind counter.

The [standalone test](../../src/mm3d/classic_odolwa_tests.cpp) covers
decisions, transitions, timers, attack reactions and contact frames.
Run the CTest target `mm3d_classic_odolwa`. For a local layout check,
`mm3d_odolwa_tests <hex-title-id> <base-code> <patched-code>` also checks
the region, individual boss overrides, instruction signatures and rejection
of modified blocks.

Offline tests cannot verify the rendered blends or play through the encounter.
In-game regression coverage should include intro and rematch, interruptions,
a quick kill, a long fight, death and retry, and access to the reward and warp.
