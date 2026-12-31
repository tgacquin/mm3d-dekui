# Fan translations

In **General → Fan translation**, choose **Import translation folder...** and select the pack's `romfs`
folder (or its parent). **Use imported translation** enables the imported pack
on the next game restart. Turning it off restores the standard resource layers
on the next restart. Importing or toggling does not change an active dialogue or
purchase. Existing installations default to off.

The desktop importer accepts any language in USA-compatible MM3D GMSG v1 archives:
`message/us/use.gmsg`, `usf.gmsg`, and/or `uss.gmsg`. A pack can replace one or more
slots. At launch, DekUI uses your saved game language if the pack includes that
slot. Otherwise it uses the first available slot in English, French, Spanish order.
For example, a Polish pack that replaces English works even when your saved
language is Spanish. Disabling the pack
and restarting restores your saved language. This also works for packs whose
written language is unknown.

Authors need to convert packs for incompatible regions, changed message IDs,
or changed gameplay attributes first. DekUI normalizes a mismatch between the
filename and the archive's slot header locally.

When **Use imported translation** is checked, **Text, prompts, and artwork**
appears below it. New imports default to **Auto-detect**. DekUI
checks each message archive against known SHA-256 hashes. For an unfamiliar
hash, it samples dialogue locally. The import dialog shows the
result. If the evidence is weak or the slots disagree, DekUI uses **English
fallback** for its own labels and artwork. The imported dialogue stays in place.

You can override the result or choose **Auto-detect** for an existing import.
Existing selections stay unchanged until you choose a new setting or import a
pack. Restart the game to apply changes. Available languages are Brazilian
Portuguese, Russian, Polish, Arabic and Simplified Chinese. Chinese is experimental
and needs a compatible pack with its own font. The ACG cartridge and CIA update
are outside the scope of this importer.

The selection affects the imported slots only. With HD text enabled, lettering
follows the saved text resolution. With HD text disabled, localized art renders
at 1× and the saved resolution stays unchanged. Unknown textures and fonts keep
their original artwork. The settings interface stays in English.

The selected language supplies prompts and replacement text for these features.

- Single-screen instructions, including the selected stick-click controls.
- Classic Saving and its return notice.
- Classic Double Time questions.
- Classic Stone Mask, Tatl, Song of Soaring and Oceanside Spider House dialogue.
- All five changed Beneath the Well clues, Anju's check-in conversation and
  the related Notebook rumors. Classic Deku Palace keeps the pack's planting
  advice and removes the obsolete shortcut hint.
- Classic Koume and graveyard reward notes follow the active save's rewards.
  Switching to a save with the usual rewards restores the imported notes.
- Classic Bombers Quest. Compatible packs keep their own
  choices, farewell and Notebook notifications. The new lines follow the
  selected language regardless of which USA slot the pack uses. They require
  a supported language profile, the standard message count and compatible quest
  entries. If the pack already uses the new message IDs, Classic Bombers Quest
  stays unavailable and the imported dialogue is preserved.
- The 147 shopping/fee messages covered by 2× and 3× prices. Message price fields
  use the same existing price tables as standard DekUI, including the 500-rupee
  cap. Gameplay charge hooks are unchanged.

**Classic Bomber's Notebook pop-ups** use the imported text, even without
a language profile. At startup, DekUI checks the 192 notices and 62 rumors
in every imported message slot. Extra zero padding after a message is fine.
If any slot fails, the translation stays active and the game uses its usual
Notebook updates. You can turn pop-ups on or off under **Restoration** and
restart the game. Existing packs need no new import.

Disabling an individual feature restores that message's imported text. Runtime
writes recognize only the imported original and generated variants, validate all
text and attributes, and preflight all destinations. Unrecognized data is left
alone. The pack's font must cover the selected language.

Imported fonts (`message/**/*.gzf`) and menu textures (`menu/**/*.ctxb`) are kept
with the pack. Backups and unrelated files such as code/layout patches are not
imported. Translation files are supplied by the user and never shipped in DekUI.

## Storage and validation

Imports live under the existing configuration directory's
`mm3d-local/translations/`, separately from standard `load/mods` assets and
`presentation.json`. Each import gets a new UUID directory with original source
files, a prepared RomFS layer, and a SHA-256 manifest. `selection.json` selects and
enables the pack only after validation succeeds. The localized layer is rebuilt in temporary storage on each launch. A failed import leaves the
previous selection intact. Older packs are retained.

At game load, DekUI validates the original hashes, regenerates the expected
adaptations, and compares every prepared file before mounting the extra layer.
Tampering, missing files, or an adaptation change in a later release causes
fallback to standard resources and a log error; import again to regenerate it.
Standard updater checksums are unchanged. This layer only applies to the supported
USA MM3D title and its update, with LayeredFS enabled. Native game resources,
saves, controller bindings, and existing settings are not rewritten.

The folder picker is desktop-only. Android builds retain the runtime support,
but importing from Android storage has not been implemented or tested.

## Checks

Build `mm3d_translation_tests` and run it without arguments for synthetic tests.
Optionally pass a local translation folder to validate it without installing it
in the user's configuration. Tests import into temporary storage, exercise every
runtime variant and restoration, verify unrelated bytes, corrupt payloads and
attributes, test partial slots, failed-import rollback, tamper rejection, and
restart-only enable/disable behavior. The optional second argument selects the
profile number from 1 to 5 in dropdown order. The tests also validate sheet and
glyph dimensions at each HD scale.

For a separate Japanese Rev 1 setup, run
`mm3d_translation_tests --japan <cartridge.cci> <setup-root>/user/` to validate
the cartridge and exercise the message variants in a private memory fixture.
Japanese uses the original Japanese archive and a separate set of UTF-16
replacements. It does not use the USA translation importer.

## Japanese Rev 1 on desktop

The Japanese title selects its own language when the game starts. Use a separate
prepared game folder for each region. Launch the development build with the
absolute path to the prepared Japanese cartridge to select its user folder.
The editor configuration remains shared.

HD Text uses the saved resolution for the four Japanese dialogue pages, the
furigana page, menu and map lettering, minigames, day cards and boss titles.
Turning HD Text off keeps the native Japanese text and preserves the selected
resolution. A changed font page or an unrecognized texture stays native.
The overlays use the Japanese game’s original character order and metrics.
Japanese name entry starts with リンク. Use L/R or the tabs to switch between
hiragana, katakana and Latin input. 濁点, 半濁点 and 小文字 change the preceding
kana in place. B deletes one character. 決定 confirms up to eight characters.

The Japanese setup builds the control hints, prices and fees, classic saving,
Song of Double Time and closing message from the verified Japanese script.
The optional cartridge test also checks each font page and the ten UI texture
sheets at all five resolutions. It exercises the render helpers without
launching a game or reading a save.
