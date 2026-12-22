# Classic Bombers

Classic Bombers supports English, French, Spanish, German, Italian and Japanese in the original regional versions of MM3D. Compatible [fan translations](fan-translations.md) also support Brazilian Portuguese, Russian, Polish, Arabic and experimental Simplified Chinese. Restart after enabling or disabling it. Returning to the title screen or playing the Song of Time keeps the current setting.

## Dialogue

Japanese allows three lines of 18 full-width characters per page. Other languages allow four lines. The layout test uses Jim's original blowgun line in `0719` as the English width limit (259 pixels) and reserves 224 pixels per line for other translations. It counts eight full cells for the name and five for the code.

The [supplemental messages](../../src/mm3d/classic_bomber_dialogue.h) use the US N64 wording. Square brackets mark red text, `\f` starts a new page, and MM3D supplies the player's name and five-digit code at runtime. The original MM3D rows remain available. Other languages use the local MM3D greetings, choices, pickup, popup and farewell alongside [adaptations of the US script](../../src/mm3d/classic_bomber_locales.h) for missing lines. The [fan dialogue](../../src/mm3d/classic_bomber_fan.h) supplies both greetings and the other new lines. It keeps the imported choice, Notebook instructions and farewell. Only the session copy changes.

Jim uses MM3D’s own Notebook instructions at both handoffs and when he repeats the rules. With **Disable Bomber rumors** on, he skips the page about sharing information. The last rule becomes number 2 in languages that number the rules. Check the button prompt with START and SELECT swapped, then turn rumors back on and restart to verify all three pages return.

**Disable Bomber rumors** works independently and also takes effect at the next game boot. It forces **Bombers don't approach automatically** on while retaining the player's separate preference. Turn it on with Classic Bombers off to keep the salesman's gift. Check manual conversations before and after joining, then try a transformed form. Ordinary dialogue should play without registering a rumor. Turn it off and restart to restore the previous approach preference. Existing rumors stay in the Notebook.

| Encounter | Messages | What to check |
|---|---|---|
| Clock Tower | `071C` copies `2053` | The salesman says farewell without handing over the Notebook. |
| Jim before joining | `071D` uses N64 `0719` | He talks about his blowgun without mentioning a Notebook. |
| Roaming Bomber | `073D` | Both pages play without a rumor or notification. |
| Balloon challenge | `0753–0759` | The choice uses MM3D's `070C`. Test declining, returning, accepting, failing and retrying. |
| Catching all five as a human | `0710–0711` | Jim should turn his head toward Link when he asks the player's name, then look forward for the group reply. His feet stay aligned with the row. His slot depends on the file's code. |
| Leaving the hideout as a human | `072F` or `0730`, then `0731–0734` | Jim approaches from the right. Check the alternate opening during hide-and-seek. |
| Both handoffs | `0715`, `0050`, `2163`, `0716` | Jim should keep watching Link as he holds the Notebook. On either route, dismiss the notification and check that the camera starts at the last item frame and eases back to Jim over 30 ticks, as in the Blast Mask handoff. Check all five lineup positions and both sides of the hideout exit for a short turn without a cut or spin. Blocked angles can still use the game’s fallback view. The rules should match the reminder at `0737`. |
| After hide-and-seek | `0717–0718` | The shot should hold through “Ready?” using the same FOV setting as other NPC conversations. The camera should switch when the Bombers turn to show their numbers. The code should match the current file. |
| After leaving the hideout | `0735` | Jim addresses Tatl. |
| Jim after joining this cycle | `071E` uses N64 `0736`, followed by MM3D's `0737–0738` | He recognizes the player by name. After a time reset, he forgets the meeting and the player keeps the Notebook. |

## Notebook checks

1. Start from a save before joining. Verify Select cannot open the Notebook and ordinary conversations do not interrupt play with Notebook popups.
2. Try both routes from that same starting point. Check the handoff order above. The popup should appear once, before Jim's rules, and stay closed at his farewell. Verify the completed **The Bombers' Code** entry has the correct password. MM3D has no separate Bombers row in its schedule.
3. Check that earlier progress and known schedule contacts are still visible. Scroll between a multi-step event, the code entry and back. Check every detail icon, including the leftmost one.
4. Speak to Jim in North Clock Town and get a rumor from another Bomber. Reopen the Notebook, save, reload and repeat after a Song of Time reset. The gift should happen once.
5. Change the setting during a conversation. Check that the current behavior remains in effect until the next game boot. Existing members should retain access either way.
6. Start with Tatl's alarm tutorial unseen. Before joining, arrange the 11:30 p.m. kitchen meeting with Anju. Tatl should stay quiet. Join the Bombers, then get Romani's 2 a.m. barn appointment. Tatl should explain alarms once. Gorman's request for milk after noon should then leave the tutorial silent.

MM3D stores ownership separately from the receipt event. Keep ownership for compatibility and let the game process event 47 itself. Marking it received at item acceptance skips the update that fills in the code entry.
