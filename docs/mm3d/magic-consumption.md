# Magic consumption multiplier

**Difficulty → Magic → Magic consumption multiplier** applies immediately.
The slider runs from 1.00× to 2.00× in 0.25× steps. Selecting **Default**
under **Difficulty → Preset** resets it to 1.00×. Older profiles above 2.00× load at 2.00×.

The meter holds whole units. At 1.25×, two consecutive paid spins cost
two units and then three. Only a successful payment advances the fraction.
Cancelling a shot or failing a balance check leaves it unchanged. Changing
the multiplier clears the fraction and preserves any whole units already
reserved by the game.

`src/mm3d/magic_consumption.h` defines the hooks. The JIT checks the whole
set of instruction pairs and the cost table before enabling any of them.

## Individual costs

These addresses refer to the bundled Restoration v110 layout. The US Rev 1
column identifies matching instruction sequences in the original executable.
The offsets vary by function. Check the loaded instructions before use.

| Operation | Restoration | US Rev 1 | What to check |
| --- | --- | --- | --- |
| Request amount | `2264d0` | `2262c0` | The amount in r1 becomes r5 before the balance check. |
| Elemental arrow selection | `226da8` | `226b98` | Fall back to an ordinary arrow when the scaled amount is unavailable. |
| Arrow or bubble reservation | `226e4c` | `226c3c` | Table values are 4, 4, 8, 2 for Fire, Ice, Light and bubble. |
| Deku bubble eligibility | `22f834` | `22f640` | Keep the Honey & Darling exception. DekUI restores the native item check through FixedControls. |
| Sword beam eligibility | `235d90` | `235b9c` | Check before spawning. The one-unit mode 7 request comes after the actor already exists. |
| Projectile reservation | `2265ec` | `2263dc` | Record the fraction when the request succeeds. |
| Spin reservation | `2266a8` | `226498` | Keep the fraction until payment. |
| Immediate payment | `2267a8` | `226598` | Advance the fraction when the sword beam spends magic. |
| Payment | `334ad0` | `334a98` | Subtract the existing reservation exactly once. |

Scale positive costs for request modes 0, 4 and 7 at the request, and use
the same calculation for the earlier eligibility checks. Modes 0 and 4
reserve the amount used by the HUD and payment routine. Mode 7 spends it
immediately. Preserve the reserved amount if the slider changes mid-draw.

## Quick spin magic cost

The slider stores 0–8 base units in `quick_spin_magic_units`. Off keeps the
free quick spin. Each step adds half a charged spin (1 unit). A legacy
`quick_spin_uses_magic` value of true maps to 2 units (1×), false to Off.

`Difficulty::SpinParameters` sets the high byte of the sword effect only
for a quick spin. The normal request applies the global multiplier once.
For example, a 4× quick spin at 2× global consumption costs 16 units.
Insufficient magic leaves the regular spin. Charged spins and sword beams
keep their own costs.

For example, at 2× with 8–15 magic, the original Light Arrow check still
selects a Light Arrow. A later 16-unit request fails, but the arrow is
already created. Check the cost at selection as well as reservation.

## Timed drains

| Operation | Restoration | US Rev 1 | Native behavior |
| --- | --- | --- | --- |
| Lens of Truth | `1713e4` | `171288` | One unit every 120 eligible updates. |
| Goron spike eligibility | `1f8688` | `1f8478` | Needs two units before the spike buildup. |
| Goron spikes and Zora barrier startup | `171460` | `171304` | State 10 takes two units and switches to state 11. |
| Spikes and barrier upkeep | `1714dc` | `171380` | One unit every 15 eligible updates. |
| Giant's Mask | `1715d4` | `171478` | One unit per interval. The game recalculates the interval. |

Goron spikes request mode 5 with amount 2, whereas the Zora barrier requests
the same mode with amount 0. Both pay the hardcoded startup charge. Scale
that charge once, clamp at zero, and keep the barrier usable on a partial
balance. Leave actions that normally cost nothing, including Restoration's
free swimming, alone.

Count elapsed time in quarter ticks separately from attack costs. Advance
the timer only on eligible updates. At 1.25× a 15-tick timer drains five
units in 60 updates. The native branches test for exactly zero, so any
whole tick past expiry is subtracted when the timer reloads.
Keep pickups, refills, capacity changes and unlimited magic independent.
The request checks available magic before it checks the unlimited flag, so
bypass scaling at the early checks too.

## Verification

The difficulty tests exercise each factor, both unlimited magic paths,
eligibility at balances from 0 to 96 and repeated timer expiry. Pass the
original and Restoration executable images as arguments to
`mm3d_difficulty_tests` to check both sets of instruction guards.

An isolated Dynarmic run exercised the hooks with native request and payment
routines across 5,820 combinations of mode, amount, factor and balance. It
also covered 485 Light Arrow selections, 15,520 quick-spin cases, timed
drains and Chateau Romani. UI and audio calls were stubbed.

For gameplay verification, compare the displayed cost with the actual
balance, cancel a charged attack, change the multiplier mid-draw and check
depletion during Twinmold. Check both meter sizes, Chateau Romani, free
swimming and the infinite magic cheat.
