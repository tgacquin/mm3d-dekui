# Tatl's hints in Majora's Mask 3D

**Classic Tatl** skips all 32 entries added at the end of the main hint block (`0266`–`0285`) and four automatic messages requested elsewhere. It edits 12 older messages in English and in supported fan translations. The other official languages already omit the weight hint, so they need 11 edits. It defaults off and takes effect on restart. Combat advice is separate.

The Moon's Tear pickup starts a separate tutorial cutscene that bypasses normal hint selection. The US scene files contain two copies in `z2_00keikoku_info.zsi` and one in `z2_01keikoku_info.zsi`. Classic Tatl uses the game's repeat pickup path to skip the fade and the entire sequence (`0270`, `0271`, `0272`, `026A`). The normal pickup message and quest progress remain intact. Skipping the tutorial does not mark it as seen in the save.

Classic Tatl skips the flight reminder in the Deku Palace garden and the camera pan over the flower pads when leaving the palace. The Southern Swamp entrance tour remains intact.

**Disable Tatl reminders** hides regular D-pad prompts independently. Classic Tatl and Classic Stone Mask each suppress Shiro’s hint and targeting cue. Only Classic Stone Mask relocates him.

Romani, Anju and Gorman set the alarm lesson flag when they queue `0285`. Tatl discards that queue entry before starting a conversation. Player-set alarms use the standard `5205` alert in place of `0276` and keep the normal acknowledgement path.

All IDs are hexadecimal.

## What changed in existing hints

| ID | Classic Tatl behavior |
| --- | --- |
| `0201` | Keep launch and landing controls. Drop the camera lesson. German shares the last page between landing and the camera. |
| `0215`, `021D`, `021F` | Point to the Great Fairy's shrine by the North Gate. Keep the introduction before the directions. |
| `0224` | Give the Clock Tower opening time on the eve of the carnival. |
| `0230` | Keep the mountains as the next destination. Omit the princess instruction without assuming the rescue has already happened. |
| `023C` | Keep the observation about the stack and drop the weight hint. |
| `023D` | Keep the first and last pages about calling the giants. Remove the song reminder. |
| `0244` | Suggest the Deku Flower without naming the door. |
| `0251` | Keep the waterwheel observation. |
| `0253` | Keep the pillar color clue. |
| `025E` | Keep the horse hint and apology. |
| `0256`–`0259` | Leave the regional warnings alone. MM3D already omits some place names. |

The N64 script already includes the compass directions to each region (`0231`–`0233`), a presence in the blizzard (`0237`), the Moon's Tear trade (`0242`), time warnings (`0245`–`0249`), carrying an egg (`024B`), summoning the unseen with a mask (`024E`), cracked rocks (`0250`), and what the wheel powers (`0252`). It also includes blasting snowballs, shooting through bars, using the Hookshot on a chest, standing on an Octorok and rolling on ice (`0260`–`0261`, `0263`–`0265`).

## All 32 additional entries in the main 3DS Tatl block

Some are variants, reactions or instructions for new features. The count describes text entries. It doesn't tell us how many times the game interrupts the player.

| ID | What Tatl adds | Treatment |
| --- | --- | --- |
| `0266`, `0267` | Return to the big Goron after passing or failing the Powder Keg exam | Skip both messages. Exam state is unchanged. |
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
| `0276` | Reminds Link about an appointment | Use the standard player-set alarm |
| `0277`–`0279` | Warns against flying, rolling or drinking while carrying Mystery Milk | Skip the explanations. Restrictions still apply. |
| `027A` | Explains looking down during Deku flight | Skip with Classic Tatl |
| `027B` | Reports missing the Bombers' deadline and directs Link back to their leader | Skip the extra message. Keep the original `0241`. |
| `027C` | Reports hearing someone nearby when approaching hidden Shiro | Skip with either Classic Tatl or Classic Stone Mask |
| `027D` | Suggests backing away to draw someone out | Skip the follow-up. Keep the locked-door text. |
| `027E`, `027F` | Reports spoiled Mystery Milk, then suggests rewinding time | Skip both messages. The milk timer still runs. |
| `0280` | Suggests using a larger explosion after a failed attempt | Skip with Classic Tatl |
| `0282` | Points to the statue behind the Clock Tower | Skip with Classic Tatl or sword activation |
| `0283`, `0284` | Suggests luring out more Garo and leads Link to Ikana Graveyard | Skip with Classic Tatl |
| `0285` | Explains setting a Bombers' Notebook alarm | Skip with Classic Tatl |

## Automatic messages outside the main block

These four IDs are absent from the US N64 message table. The US, European and Japanese MM3D builds use the same IDs and request sites. Classic Tatl handles them independently of the shrine restoration and difficulty settings.

| ID | Trigger | What Classic Tatl skips |
| --- | --- | --- |
| `0A3B` | Falling behind the Deku Butler | Takes the branch for a previously seen reminder at `414780`. The race continues its normal failure handling. The game only records event `125` if this message actually appears. |
| `1639` | Losing a Secret Shrine rematch | Discards the scolding from Tatl’s queue. The game records event `12F` when it queues the message at `1F6BEC`. |
| `1BB1` | Playing the Song of Healing in the wrong form for Darmani, Pamela’s father, Kamaro or Mikau | Skips the cue and message writes. All four actors still clear their pending flags. The original wrong-instrument message `0FB6` remains available. |
| `354D` | Romani is taken during the ranch defense | Discards the follow-up from Tatl’s queue. The ranch event and flag updates after `1F6C3C` still run. |

The comparison also found an apparent gap at `0259`. The US N64 text table omits that ID, but [the N64 hint actor](https://github.com/zeldaret/mm/blob/main/src/overlays/actors/ovl_Elf_Msg6/z_elf_msg6.c#L112-L119) selects it when Twinmold’s remains are missing and the canyon flag is set. MM3D retains that branch. Classic Tatl leaves it alone.

## Combat, targeting and other text

These entries are outside the main range. Check the caller before treating them as automatic interruptions. Players can ask for enemy advice, and some 3DS bosses have different mechanics.

| ID | Finding |
| --- | --- |
| `1900`, `1920`, `192F` | A fallback response, a Gold Skulltula description and a prompt to attack. These are in the targeting block. Their presence alone does not establish an automatic interruption. |
| `1903`, `191A` | The remake suggests hardening the jelly and makes dealing with Gomess's bats an explicit prerequisite. |
| `1928`, `192E` | One changes ranged advice to a suggestion to inspect the surroundings. Twinmold's clue now points to the eyes at its joints. |
| `1932`–`1934` | Revises the battle reminders, including reflecting light and matching tactics to range. |
| `1942`, `195B` | Deflecting Octorok rocks is original. Skullfish gain actual combat advice. |
| `195E`, `1963` | Direct attention to the eye or head and clearing bugs. |
| `1964` | Names bottling the scent explicitly. The original also advised collecting it and named the shop. |
| `1965`–`1967` | Extra guidance about footing, aiming, avoiding a shove and matching an opponent's size. |
| `1968`–`196A` | Extra advice about weak spots, transformations, nearby objects and spin attacks. |
| `196B`–`196D` | Two Moldbaby reactions and a scent reaction. |
| `5205`, `5A54`, `5A56`, `5A57` | Alarm and fishing journal feedback. Preserve these features. |

## Shiro and the Stone Mask

With either Classic Tatl or Classic Stone Mask on, the game skips Shiro's proximity hint before Tatl picks a target. The Lens of Truth and normal conversation remain available. With Classic Stone Mask on, the coastal NPC at `1091` retains the warning about fortress security and drops the second page pointing to a soldier there. The location-specific Gossip Stone at `20B5` directs players to the Road to Ikana. The Moon stone's `20E3` and `2112` refer to the Lens or the reward without naming a location, so both still work.

## Scope and references

Compared the stock US English 3DS file `romfs/message/us/use.gmsg` with the [N64 message table](https://wiki.cloudmodding.com/mm/Text_IDs_%280000-1000%29) and [Tatl transcript](https://zelda.mtwildwood.net/majoras-mask-n64/script/tatl/). The 3DS main block contains 130 populated entries, 98 through `0265` and 32 from `0266` through `0285`. Formatting, button labels and minor wording changes are omitted. An extra ID can restate an older idea. Text comparison alone cannot establish whether a message is mandatory, how often it fires or whether unchanged text gained a new trigger.

Additional references include [N64 enemy text](https://wiki.cloudmodding.com/mm/Text_IDs_%281000-2000%29), [Gossip Stone text](https://wiki.cloudmodding.com/mm/Text_IDs_%282000-3000%29), [the N64 Shiro actor](https://github.com/zeldaret/mm/blob/main/src/overlays/actors/ovl_En_Stone_heishi/z_en_stone_heishi.c) and [Gossip Stone message selection](https://github.com/zeldaret/mm/blob/main/src/overlays/actors/ovl_En_Gs/z_en_gs.c#L233-L240).
