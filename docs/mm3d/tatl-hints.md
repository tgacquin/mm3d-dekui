# Tatl's hints in Majora's Mask 3D

The strongest candidates for restoring puzzle discovery are the **Snowhead pillar** (`0253`), the **Great Bay waterwheel** (`0251`), and **Shiro** (`027C`). The first two already had shorter N64 clues. Shiro's proximity prompt is new, and Classic Stone Mask skips it. The **Octorok stepping-stone clue** (`0264`) was already in the original.

**Classic Tatl** filters 18 message IDs when Tatl selects an automatic message or a prompt. It also shortens the waterwheel, pillar and horse clues in the original regional dialogue. It defaults off and takes effect on restart. Compatible imported packs use the selected fan language for the shortened clues.

The Moon's Tear pickup starts a separate tutorial cutscene that bypasses normal hint selection. The US scene files contain two copies in `z2_00keikoku_info.zsi` and one in `z2_01keikoku_info.zsi`. Classic Tatl uses the game's repeat pickup path to skip the fade and the entire sequence (`0270`, `0271`, `0272`, `026A`). The normal pickup message and quest progress remain intact. Skipping the tutorial does not mark it as seen in the save.

Classic Tatl also skips the first-visit camera tour at the entrance to the poisoned Southern Swamp. The location banner, owl lesson, pond tutorial and clear swamp keep their usual behavior. The skip leaves the save's first-visit flag untouched.

**Disable Tatl reminders** hides regular D-pad prompts independently. It leaves forced conversations and notebook alarms alone. Classic Stone Mask controls Shiro's prompt, and either Classic Tatl or sword activation skips the owl statue hint.

All IDs are hexadecimal.

## What changed in existing hints

| ID | N64 clue | 3DS change |
| --- | --- | --- |
| `0201` | Launch and descend from a Deku Flower | Adds an explanation of switching camera views. |
| `0215`, `021D`, `021F` | Directs Link to the Great Fairy near the North Gate | The first two suggest asking children. The third names North Clock Town. |
| `0224` | Gives the exact time the tower opens | Suggests passing time instead. |
| `0230` | Refers to the princess as already helped | Reminds Link to help her before heading to the mountains. Check event order before changing it. |
| `023C` | Notices the stack | Adds a clue about its weight. |
| `023D` | Says to summon the giants at the tower | Reminds Link of the song taught by the first giant. |
| `0244` | Suggests using the Deku Flower | Names the upper Clock Tower door as the destination. |
| `0251` | Draws attention to the waterwheel | Explains that water from the pipe drives it. Keep the first observation for an N64-style clue. |
| `0253` | Notices the pillar's unusual color | Rules out pushing and suggests hitting it. Keep the color clue. |
| `0256`–`0259` | Warns of unresolved regional problems | Drops specific place names. The N64 reference only lists Japanese text for the canyon warning at `0259`. |
| `025E` | Hints at needing a horse | Spells out jumping the barrier. |

The N64 script already includes the compass directions to each region (`0231`–`0233`), a presence in the blizzard (`0237`), the Moon's Tear trade (`0242`), time warnings (`0245`–`0249`), carrying an egg (`024B`), summoning the unseen with a mask (`024E`), cracked rocks (`0250`), and what the wheel powers (`0252`). It also includes blasting snowballs, shooting through bars, using the Hookshot on a chest, standing on an Octorok and rolling on ice (`0260`–`0261`, `0263`–`0265`).

## All 32 additional entries in the main 3DS Tatl block

Some are variants, reactions or instructions for new features. The count describes text entries. It doesn't tell us how many times the game interrupts the player.

| ID | What Tatl adds | Treatment |
| --- | --- | --- |
| `0266`, `0267` | Return to the big Goron after passing or failing the Powder Keg exam | Keep the result. Review the directions separately. |
| `0268` | Identifies the figure causing the blizzard as the obstacle | Skip with Classic Tatl |
| `0269` | Reminds Link to collect a Great Fairy reward | Skip with Classic Tatl |
| `026A` | Redirects attention from the moon to Skull Kid at the Clock Tower | Skip during the Moon's Tear tutorial with Classic Tatl |
| `026B` | Explains touchscreen item assignment | Skip with Classic Tatl |
| `026C`, `026D`, `0281` | After Jim's taunt, suggests popping the balloon, visiting the Great Fairy or returning the Stray Fairy | Skip with Classic Tatl |
| `026E`, `026F` | Gives the five-hop limit for crossing water as a Deku Scrub | Skip with Classic Tatl |
| `0270` | Explains the Gear screen | Skip with Classic Tatl |
| `0271`, `0272` | Short reaction and a comment about the moon | Skip during the Moon's Tear tutorial with Classic Tatl |
| `0273` | Suggests a break and saving | Skip with Classic Tatl |
| `0274`, `0275` | Counts eggs remaining in the fortress and announces when all are collected | Skip with Classic Tatl |
| `0276` | Reminds Link about an appointment | Keep notebook alarms |
| `0277`–`0279` | Warns against flying, rolling or drinking while carrying Mystery Milk | Preserve explanations of action restrictions |
| `027A` | Explains looking down during Deku flight | Skip with Classic Tatl |
| `027B` | Reports missing the Bombers' deadline and directs Link back to their leader | Keep failure feedback. Compare the retry suggestion with `0241`. |
| `027C` | Reports hearing someone nearby when approaching hidden Shiro | Skipped with Classic Stone Mask enabled |
| `027D` | Suggests backing away to draw someone out | Review the trigger and camera before changing |
| `027E`, `027F` | Reports spoiled Mystery Milk, then suggests rewinding time | Preserve the spoilage notice. Review the rewind suggestion. |
| `0280` | Suggests using a larger explosion after a failed attempt | Skip with Classic Tatl |
| `0282` | Points to the statue behind the Clock Tower | Skip with Classic Tatl or sword activation |
| `0283`, `0284` | Suggests luring out more Garo and leads Link to Ikana Graveyard | Skip with Classic Tatl |
| `0285` | Explains setting a Bombers' Notebook alarm | Skip with Classic Tatl |

## Combat, targeting and other text

These entries are outside the main range. Check the caller before treating them as automatic interruptions. Players can ask for enemy advice, and some 3DS bosses have different mechanics.

| ID | Finding |
| --- | --- |
| `1903`, `191A` | The remake suggests hardening the jelly and makes dealing with Gomess's bats an explicit prerequisite. |
| `1928`, `192E` | One changes ranged advice to a suggestion to inspect the surroundings. Twinmold's clue now points to the eyes at its joints. |
| `1932`–`1934` | Revises the battle reminders, including reflecting light and matching tactics to range. |
| `1942`, `195B` | Deflecting Octorok rocks is original. Skullfish gain actual combat advice. |
| `195E`, `1963` | Direct attention to the eye or head and clearing bugs. |
| `1964` | Names bottling the scent explicitly. The original also advised collecting it and named the shop. |
| `1965`–`1967` | Extra guidance about footing, aiming, avoiding a shove and matching an opponent's size. |
| `1968`–`196A` | Extra advice about weak spots, transformations, nearby objects and spin attacks. |
| `196B`–`196D` | Two Moldbaby reactions and a scent reaction. |
| `0A3B`, `1639`, `1BB1` | Other candidate lines cover failing to keep up, losing a rematch and trying a different instrument. Speaker and trigger need confirmation. |
| `5205`, `5A54`, `5A56`, `5A57` | Alarm and fishing journal feedback. Preserve these features. |

## Shiro and the Stone Mask

With Classic Stone Mask on, the game skips Shiro's proximity hint before Tatl picks a target. The Lens of Truth and normal conversation remain available. The coastal NPC at `1091` retains the warning about fortress security and drops the second page pointing to a soldier there. The location-specific Gossip Stone at `20B5` directs players to the Road to Ikana. The Moon stone's `20E3` and `2112` refer to the Lens or the reward without naming a location, so both still work.

## Scope and references

Compared the stock US English 3DS file `romfs/message/us/use.gmsg` with the [N64 message table](https://wiki.cloudmodding.com/mm/Text_IDs_%280000-1000%29) and [Tatl transcript](https://zelda.mtwildwood.net/majoras-mask-n64/script/tatl/). The 3DS main block contains 130 populated entries, 98 through `0265` and 32 from `0266` through `0285`. Formatting, button labels and minor wording changes are omitted. An extra ID can restate an older idea. Text comparison alone cannot establish whether a message is mandatory, how often it fires or whether unchanged text gained a new trigger.

Additional references include [N64 enemy text](https://wiki.cloudmodding.com/mm/Text_IDs_%281000-2000%29), [Gossip Stone text](https://wiki.cloudmodding.com/mm/Text_IDs_%282000-3000%29), [the N64 Shiro actor](https://github.com/zeldaret/mm/blob/main/src/overlays/actors/ovl_En_Stone_heishi/z_en_stone_heishi.c) and [Gossip Stone message selection](https://github.com/zeldaret/mm/blob/main/src/overlays/actors/ovl_En_Gs/z_en_gs.c#L233-L240).
