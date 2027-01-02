import contextlib
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import upgrade_game_resources as upgrade
import setup_game_folder
import build_release_assets


class ResourceUpgradeTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.user = self.root/'user'
        self.rom = self.root/'game.3ds'
        self.rom.write_bytes(b'game')
        self.rom_hash = json.loads((setup_game_folder.RESOURCES/'supported-rom.json').read_text())['main_partition_sha256']
        self.put(upgrade.READY, json.dumps({'version': 1, 'rom_sha256': self.rom_hash, 'extra': 'keep'}).encode())
        # Realistic user trees: every byte must survive, including save states,
        # classic saves, customized HUD/layout files and texture packs.
        self.keep = {
            'sdmc/Nintendo 3DS/profile/title/save.bin': b'precious save',
            'nand/system.dat': b'nand', 'states/test.cst': b'state',
            'config/qt-config.ini': b'[Renderer]\nresolution_factor=7\n',
            'load/textures/'+upgrade.TITLE+'/custom.png': b'texture',
            'load/mods/'+upgrade.TITLE+'/romfs/layout/Joker.Main.New.gar': b'custom layout',
            'classic-save-test.bin': b'cycle/owl data',
        }
        for path, data in self.keep.items(): self.put(path, data)
        self.defaults = {**upgrade.layout_migration.policy(setup_game_folder.RESOURCES)['current'],
                         **upgrade.layout_migration.player_defaults()['presentation']}
        self.put(upgrade.layout_migration.CONFIG, json.dumps(self.defaults).encode())
        self.old = {name: b'original '+name.encode() for name in upgrade.MESSAGE_NAMES}
        self.new = {name: b'expanded '+name.encode() for name in upgrade.MESSAGE_NAMES}

    def put(self, relative, data):
        p = self.user/relative
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return p

    def snapshot(self):
        return {p.relative_to(self.user).as_posix(): p.read_bytes()
                for p in self.user.rglob('*') if p.is_file() and not p.is_symlink()}

    def assert_kept(self):
        for path, data in self.keep.items():
            self.assertEqual((self.user/path).read_bytes(), data, path)
        self.assertEqual(self.rom.read_bytes(), b'game')

    @contextlib.contextmanager
    def builders(self):
        def extract(rom, output, region):
            self.assertEqual(region, "us")
            for scene in upgrade.SCENES:
                p = output/scene
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'original scene')
            for name, data in self.old.items():
                p = output/'romfs/message/us'/name
                p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data)
        def build(original, restoration, output):
            for scene in upgrade.SCENES:
                p = output/scene
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b'updated scene')
            for name, data in self.new.items():
                p = output/'romfs/message/us'/name
                p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data)
        with patch.object(upgrade, 'MESSAGE_HASHES', {n: upgrade.digest(d) for n,d in self.new.items()}), \
             patch.object(setup_game_folder, 'validate', return_value={'program_id': upgrade.TITLE, 'main_partition_sha256': self.rom_hash}) as validate, \
             patch.object(setup_game_folder, 'extract', side_effect=extract) as extract_mock, \
             patch.object(build_release_assets, 'build', side_effect=build):
            yield validate, extract_mock

    def run_upgrade(self):
        upgrade.upgrade(self.root, self.rom, self.root/'restoration')

    def test_upgrade_preserves_user_data_and_is_idempotent(self):
        existing = upgrade.MESSAGE_PATHS[0]
        self.put(existing, self.old['use.gmsg'])
        with self.builders() as (_, extract):
            self.run_upgrade()
            self.assertEqual(extract.call_count, 1)
            before = self.snapshot()
            self.run_upgrade()
            self.assertEqual(extract.call_count, 1)
            self.assertEqual(before, self.snapshot())
        self.assert_kept()
        ready = json.loads((self.user/upgrade.READY).read_bytes())
        self.assertEqual(ready['resource_version'], upgrade.RESOURCE_VERSION)
        self.assertEqual(ready['extra'], 'keep')
        for name, relative in zip(upgrade.MESSAGE_NAMES, upgrade.MESSAGE_PATHS):
            self.assertEqual((self.user/relative).read_bytes(), self.new[name])
        backup, = (self.user/'setup').glob('resource-upgrade-backup-*')
        self.assertEqual((backup/'backup'/existing).read_bytes(), self.old['use.gmsg'])
        self.assertNotIn('resource_version', json.loads((backup/'backup'/upgrade.READY).read_bytes()))

    def test_version_two_receives_both_tower_files(self):
        marker = json.loads((self.user/upgrade.READY).read_bytes())
        marker.update(resource_version=2, layout_version=upgrade.layout_migration.VERSION)
        self.put(upgrade.READY, json.dumps(marker).encode())
        for name, relative in zip(upgrade.MESSAGE_NAMES, upgrade.MESSAGE_PATHS):
            self.put(relative, self.new[name])
        with self.builders():
            self.run_upgrade()
        for scene in upgrade.SCENES:
            self.assertEqual((self.user/'load/mods'/upgrade.TITLE/scene).read_bytes(), b'updated scene')
        self.assert_kept()

    def test_previous_release_dialogue_upgrades_without_resetting_current_settings(self):
        ready = json.loads((self.user/upgrade.READY).read_bytes())
        ready.update(resource_version=3, layout_version=upgrade.layout_migration.VERSION)
        self.put(upgrade.READY, json.dumps(ready).encode())
        config = (self.user/upgrade.layout_migration.CONFIG).read_bytes()
        previous = {name: b'previous release ' + name.encode() for name in upgrade.MESSAGE_NAMES}
        for name, relative in zip(upgrade.MESSAGE_NAMES, upgrade.MESSAGE_PATHS):
            self.put(relative, previous[name])
        with self.builders(), patch.object(upgrade, 'PRE_CREDIT_HASHES',
                {name: upgrade.digest(data) for name, data in previous.items()}):
            self.run_upgrade()
        self.assertEqual((self.user/upgrade.layout_migration.CONFIG).read_bytes(), config)
        for name, relative in zip(upgrade.MESSAGE_NAMES, upgrade.MESSAGE_PATHS):
            self.assertEqual((self.user/relative).read_bytes(), self.new[name])
        self.assert_kept()

    def test_all_previous_layout_versions_install_the_same_player_defaults_once(self):
        config = upgrade.layout_migration.CONFIG
        choices = dict(game_camera_fov=68, classic_saving=True, damage_multiplier=4, stick_click_controls=False)
        for revision in range(8):
            with self.subTest(revision=revision), self.builders():
                ready = json.loads((self.user/upgrade.READY).read_bytes())
                ready['layout_version'] = revision
                self.put(upgrade.READY, json.dumps(ready).encode())
                raw = json.dumps(dict(self.defaults, **{'player_hud_opacity': .5, 'file_select_header_y': 0,
                                       'song_list_x': 88, 'hud_player_layout': {'hearts_y': 32}}, **choices)).encode()
                self.put(config, raw)
                self.run_upgrade()
                self.assertEqual(json.loads((self.user/config).read_bytes()), {**self.defaults, **choices})
                backups = (self.user/'setup').glob('resource-upgrade-backup-*')
                self.assertTrue(any((p/'backup'/config).read_bytes() == raw for p in backups if (p/'backup'/config).exists()))
                ready = json.loads((self.user/upgrade.READY).read_bytes())
                self.assertEqual(ready['layout_version'], upgrade.layout_migration.VERSION)
                self.put(config, json.dumps(dict(self.defaults, song_list_x=67)).encode())
                before = self.snapshot()
                self.run_upgrade()
                self.assertEqual(self.snapshot(), before)
                self.assert_kept()

    def test_v8_resets_both_hud_layers_and_keeps_other_preferences(self):
        migration = upgrade.layout_migration
        ready = json.loads((self.user/upgrade.READY).read_bytes())
        self.put(upgrade.READY, json.dumps(dict(ready, layout_version=8)).encode())
        keep = {'controller_rumble': False}
        old = dict(keep, version=1, file_select_0_scale=.75, hud_authored_layout={'overall_scale': 1},
                   player_hud_hide_minimap=True, minimap_parchment=False, hud_player_layout={'hearts_y': 32},
                   hud_sun_pivot_x=2, hud_sun_pivot_y=-2,
                   editor_layout_origin={'file_select_0_scale': .65, 'hud_sun_pivot_x': 0,
                                         'hud_sun_pivot_y': 0, 'hud_player_layout': {'hearts_y': 5}})
        self.put(migration.CONFIG, json.dumps(old).encode())
        self.keep[upgrade.QT_CONFIG] += b'[Audio]\nvolume=0.42\n'
        qt = self.put(upgrade.QT_CONFIG, self.keep[upgrade.QT_CONFIG])
        notebook = self.put(upgrade.NOTEBOOK, b'{"custom":true}')
        with self.builders():
            self.run_upgrade()
            actual = json.loads((self.user/migration.CONFIG).read_bytes())
            self.assertEqual(actual, dict(self.defaults, **keep, editor_layout_origin={}))
            self.assertEqual(qt.read_bytes(), self.keep[upgrade.QT_CONFIG])
            self.assertEqual(notebook.read_bytes(), b'{"custom":true}')
            before = self.snapshot()
            self.run_upgrade()
            self.assertEqual(self.snapshot(), before)
        self.assert_kept()

    def test_v9_updates_editor_values_and_replaces_player_adjustments(self):
        migration = upgrade.layout_migration
        ready = json.loads((self.user/upgrade.READY).read_bytes())
        self.put(upgrade.READY, json.dumps(dict(ready, layout_version=9)).encode())
        keep = {'scale': 2, 'damage_multiplier': 4}
        old = dict(keep, version=1, carrots_final_hours_y=-6, dialogue_indicator_x=-173.1,
                   player_hud_use_n64_clock=True,
                   hud_player_layout={'carrots_x': 3, 'n64_carrots_y': 8, 'clock_x': -2},
                   magic_border_thickness=1.23, gear_1_y=27.2, notebook_event_fade_rows=.96,
                   hud_authored_layout={'hearts_y': 17, 'carrots_x': 0, 'n64_clock_scale': 1},
                   editor_layout_origin={'gear_1_y': 27.2, 'scale': 1})
        self.put(migration.CONFIG, json.dumps(old).encode())
        with self.builders():
            self.run_upgrade()
            actual = json.loads((self.user/migration.CONFIG).read_bytes())
            for key, value in keep.items():
                self.assertEqual(actual[key], value)
            self.assertEqual(actual['editor_layout_origin'], {'scale': 1})
            self.assertEqual(actual['hud_authored_layout'], self.defaults['hud_authored_layout'])
            self.assertEqual(actual['hud_player_layout'], self.defaults['hud_player_layout'])
            self.assertNotIn('player_hud_use_n64_clock', actual)
            for key in ('carrots_final_hours_y', 'dialogue_indicator_x', 'dialogue_indicator_japanese_y_offset',
                        'gear_1_y', 'inventory_bar_shadow_opacity', 'magic_border_thickness',
                        'notebook_event_fade_rows'):
                self.assertEqual(actual[key], self.defaults[key])
            before = self.snapshot()
            self.run_upgrade()
            self.assertEqual(self.snapshot(), before)

    def test_recent_profiles_get_fresh_hud_once_with_exact_backup(self):
        config = upgrade.layout_migration.CONFIG
        keep = dict(classic_bank=True, project_restoration={'goht': False}, mute_music=True,
                    fxaa=False, disable_aim_lock_on=False, heart_drop_rate=0,
                    magic_consumption_multiplier=2, rupee_drop_rate=1, temple_fairy_hearts=6,
                    game_camera_fov=76, controller_rumble=False, song_list_x=17)
        with self.builders() as (_, extract):
            self.run_upgrade()
            extract.reset_mock()
            for revision in range(8, upgrade.layout_migration.HUD_RESET_VERSION):
                with self.subTest(revision=revision):
                    ready = json.loads((self.user/upgrade.READY).read_bytes())
                    self.put(upgrade.READY, json.dumps(dict(ready, layout_version=revision)).encode())
                    old = dict(keep, version=1, player_hud_layout_version=2,
                               hud_player_layout={'hearts_y': 32, 'padding_all': 12, 'n64_carrots_y': 5},
                               hud_authored_layout={'dpad_x': 0, 'carrots_x': -3, 'n64_carrots_y': -70},
                               carrots_final_hours_y=-4, heart_shadow_x=9, no_map_y=1,
                               banner_0_brightness=.25, banner_1_brightness=.95, banners_native=False,
                               hd_font=False, hd_text_types={}, hd_custom_overrides=False,
                               hd_counter_extra_border=3, hd_prompt_digit_border=2,
                               player_hud_use_n64_clock=True, player_hud_opacity=.25,
                               player_hud_animate_clock=False, player_hud_bounce_rupees=False,
                               player_hud_magic_border_scale=.5, player_hud_time_banner_height=.7,
                               minimap_parchment=False, minimap_opacity=.1, hud_button_0_scale=2,
                               editor_layout_origin={'hud_player_layout': {}, 'carrots_x': 11,
                                                     'player_hud_opacity': .9, 'song_list_x': 3})
                    raw = json.dumps(old, indent=4).encode()
                    self.put(config, raw)
                    backups = set((self.user/'setup').glob('resource-upgrade-backup-*'))
                    self.run_upgrade()
                    backup, = set((self.user/'setup').glob('resource-upgrade-backup-*')) - backups
                    self.assertEqual((backup/'backup'/config).read_bytes(), raw)
                    expected = dict(self.defaults, **keep, editor_layout_origin={'song_list_x': 3})
                    self.assertEqual(json.loads((self.user/config).read_bytes()), expected)
                    self.assertEqual(json.loads((self.user/upgrade.READY).read_bytes())['layout_version'],
                                     upgrade.layout_migration.VERSION)
                    expected.update(hud_player_layout={'clock_x': -9, 'n64_carrots_y': 12},
                                    player_hud_use_n64_clock=True, hd_custom_overrides=False)
                    self.put(config, json.dumps(expected).encode())
                    before = self.snapshot()
                    self.run_upgrade()
                    self.assertEqual(self.snapshot(), before)
                    self.assert_kept()
            extract.assert_not_called()

    def test_banner_update_keeps_post_reset_hud_edits(self):
        config = upgrade.layout_migration.CONFIG
        ready = json.loads((self.user/upgrade.READY).read_bytes())
        self.put(upgrade.READY, json.dumps(dict(ready, layout_version=12)).encode())
        old = dict(self.defaults, banner_0_brightness=.6, banner_1_brightness=.6000000238418579,
                   editor_layout_origin={'banner_0_brightness': .6, 'banner_1_brightness': .8},
                   player_hud_location_banner_darkness=.4, player_hud_time_banner_darkness=.4,
                   player_hud_use_n64_clock=True, hud_player_layout={'clock_x': 9})
        self.put(config, json.dumps(old).encode())
        with self.builders():
            self.run_upgrade()
            expected = old.copy()
            for key in ('banner_0_brightness', 'banner_1_brightness'):
                expected[key] = self.defaults[key]
            expected['editor_layout_origin']['banner_0_brightness'] = self.defaults['banner_0_brightness']
            self.assertEqual(json.loads((self.user/config).read_bytes()), expected)
            before = self.snapshot()
            self.run_upgrade()
            self.assertEqual(self.snapshot(), before)

    def test_missing_profile_receives_new_player_defaults(self):
        config = upgrade.layout_migration.CONFIG
        (self.user/config).unlink()
        with self.builders():
            self.run_upgrade()
        self.assertEqual(json.loads((self.user/config).read_bytes()), self.defaults)

    def test_volume_resets_and_qt_bindings_remain_byte_identical(self):
        preserved = b'[Controls]\r\nbutton_a=engine:keyboard,code:82\r\n[Renderer]\r\nresolution_factor=5\r\n'
        audio = b'[Audio]\r\noutput_type=auto\r\n'
        raw = preserved + audio + b'volume=0.35\r\nvolume\\default=false\r\n'
        self.put(upgrade.QT_CONFIG, raw)
        with self.builders():
            self.run_upgrade()
        self.assertEqual((self.user/upgrade.QT_CONFIG).read_bytes(), preserved + audio)
        backup, = (self.user/'setup').glob('resource-upgrade-backup-*')
        self.assertEqual((backup/'backup'/upgrade.QT_CONFIG).read_bytes(), raw)

    def test_retired_sky_never_triggers_extraction(self):
        with self.builders() as (_, extract):
            self.run_upgrade()
            extract.reset_mock()
            ready = json.loads((self.user/upgrade.READY).read_bytes())
            ready['sky_version'] = 1
            self.put(upgrade.READY, json.dumps(ready).encode())
            for data in (None, b'corrupt obsolete sky'):
                if data is not None:
                    self.put(upgrade.LEGACY_SKY, data)
                before = self.snapshot()
                self.run_upgrade()
                extract.assert_not_called()
                self.assertEqual(before, self.snapshot())
        self.assert_kept()

    def test_upgrade_replaces_and_backs_up_legacy_notebook_config(self):
        config = {'source_archive': '/old/user/setup/original/romfs/layout/Joker.Main.Play.SubMenu.gar',
                  'fade_source': 'C:\\old\\user\\setup\\original\\romfs\\layout\\Joker.gar',
                  'scale': 1.23, 'other': 'preserve'}
        for name in ('Joker.Main.Play.SubMenu.gar', 'Joker.gar'):
            self.put('setup/original/romfs/layout/'+name, b'original layout')
        self.put(upgrade.NOTEBOOK, json.dumps(config).encode())
        with self.builders(): self.run_upgrade()
        result = json.loads((self.user/upgrade.NOTEBOOK).read_bytes())
        self.assertEqual(result, json.loads(setup_game_folder.notebook_defaults()))
        backup, = (self.user/'setup').glob('resource-upgrade-backup-*')
        self.assertEqual(json.loads((backup/'backup'/upgrade.NOTEBOOK).read_bytes()), config)
        self.assert_kept()

    def test_custom_dialogue_conflict_is_untouched(self):
        self.put(upgrade.MESSAGE_PATHS[1], b'custom translation')
        before = self.snapshot()
        with self.builders(), self.assertRaisesRegex(ValueError, 'Custom dialogue'):
            self.run_upgrade()
        after = self.snapshot(); after.pop('setup/resource-upgrade.lock', None)
        self.assertEqual(before, after)
        self.assertFalse((self.user/upgrade.PENDING).exists())

    def test_failed_build_changes_no_live_files(self):
        before = self.snapshot()
        with self.builders(), patch.object(build_release_assets, 'build', side_effect=OSError('disk full')), \
             self.assertRaisesRegex(OSError, 'disk full'):
            self.run_upgrade()
        after = self.snapshot(); after.pop('setup/resource-upgrade.lock', None)
        self.assertEqual(before, after)

    def test_interrupt_after_each_live_write_resumes_before_ready(self):
        real_write = upgrade.atomic_write
        # Interrupt before each of the three resource writes and the ready marker.
        for stop in range(4):
            with self.subTest(stop=stop):
                for relative in upgrade.MESSAGE_PATHS:
                    (self.user/relative).unlink(missing_ok=True)
                self.put(upgrade.READY, json.dumps({'version': 1, 'rom_sha256': self.rom_hash}).encode())
                count = 0
                def interrupted(path, data):
                    nonlocal count
                    if path in [self.user/p for p in (*upgrade.MESSAGE_PATHS, upgrade.READY)]:
                        count += 1
                        if count == stop+1: raise KeyboardInterrupt('simulated process stop')
                    real_write(path, data)
                with self.builders(), patch.object(upgrade, 'atomic_write', side_effect=interrupted), \
                     self.assertRaises(KeyboardInterrupt): self.run_upgrade()
                self.assertTrue((self.user/upgrade.PENDING).exists())
                self.assertNotIn('resource_version', json.loads((self.user/upgrade.READY).read_bytes()))
                self.assert_kept()
                with self.builders() as (_, extract):
                    self.run_upgrade()
                    extract.assert_not_called()
                self.assertFalse((self.user/upgrade.PENDING).exists())
                self.assertEqual(json.loads((self.user/upgrade.READY).read_bytes())['resource_version'], upgrade.RESOURCE_VERSION)
                self.assert_kept()

    def test_ready_written_but_cleanup_interrupted(self):
        real_rename = Path.rename
        def interrupted(path, target):
            if path == self.user/upgrade.PENDING: raise OSError('interrupted final rename')
            return real_rename(path, target)
        with self.builders(), patch.object(Path, 'rename', interrupted), self.assertRaises(OSError):
            self.run_upgrade()
        self.assertTrue((self.user/upgrade.PENDING).exists())
        with self.builders(): self.run_upgrade()
        self.assertFalse((self.user/upgrade.PENDING).exists())
        self.assert_kept()

    def test_corrupt_stage_and_user_changes_block_resume(self):
        with self.builders(), patch.object(upgrade, 'resume', side_effect=[None, OSError('stop')]), self.assertRaises(OSError):
            self.run_upgrade()
        stage = self.user/upgrade.PENDING/'new'/upgrade.MESSAGE_PATHS[0]
        original = stage.read_bytes(); stage.write_bytes(b'corrupt')
        with self.builders(), self.assertRaisesRegex(ValueError, 'checksum mismatch'): self.run_upgrade()
        stage.write_bytes(original)
        self.put(upgrade.MESSAGE_PATHS[0], b'new custom edit')
        with self.builders(), self.assertRaisesRegex(ValueError, 'File changed'): self.run_upgrade()
        self.assert_kept()

    def test_symlink_targets_rejected(self):
        outside = self.root/'outside'; outside.mkdir()
        target = self.user/'load/mods'/upgrade.TITLE/'romfs/message'
        try: target.symlink_to(outside, target_is_directory=True)
        except OSError: self.skipTest('Symlinks unavailable')
        with self.builders(), self.assertRaisesRegex(ValueError, 'symbolic link'): self.run_upgrade()
        self.assertEqual(list(outside.iterdir()), [])
        self.assert_kept()

    def test_unknown_version_and_wrong_game_rejected(self):
        for state in ({'version': 1, 'rom_sha256': self.rom_hash, 'resource_version': 99},
                      {'version': 1, 'rom_sha256': 'wrong'}, {'version': 99, 'rom_sha256': self.rom_hash}):
            self.put(upgrade.READY, json.dumps(state).encode())
            with self.builders() as (_, extract), self.assertRaises(ValueError): self.run_upgrade()
            extract.assert_not_called()
            self.assert_kept()

    def test_missing_current_resource_is_repaired(self):
        with self.builders():
            self.run_upgrade()
            (self.user/upgrade.MESSAGE_PATHS[1]).unlink()
            self.run_upgrade()
        self.assertEqual((self.user/upgrade.MESSAGE_PATHS[1]).read_bytes(), self.new['usf.gmsg'])
        self.assert_kept()

    def test_unknown_current_resource_is_not_overwritten(self):
        with self.builders():
            self.run_upgrade()
            self.put(upgrade.MESSAGE_PATHS[0], b'custom edit')
            with self.assertRaisesRegex(ValueError, 'modified or damaged'): self.run_upgrade()
        self.assertEqual((self.user/upgrade.MESSAGE_PATHS[0]).read_bytes(), b'custom edit')
        self.assert_kept()

    def test_generated_checksum_mismatch_is_not_installed(self):
        with self.builders(), patch.object(upgrade, 'MESSAGE_HASHES', dict.fromkeys(upgrade.MESSAGE_NAMES, 'bad')), \
             self.assertRaisesRegex(ValueError, 'Generated dialogue checksum'): self.run_upgrade()
        self.assertFalse((self.user/upgrade.PENDING).exists())
        self.assert_kept()

    def test_failed_backup_does_not_change_live_files(self):
        self.put(upgrade.MESSAGE_PATHS[0], self.old['use.gmsg'])
        before = self.snapshot()
        real_write = upgrade.atomic_write
        def disk_full(path, data):
            if 'backup' in path.parts: raise OSError('disk full while backing up')
            real_write(path, data)
        with self.builders(), patch.object(upgrade, 'atomic_write', side_effect=disk_full), self.assertRaises(OSError):
            self.run_upgrade()
        after = self.snapshot(); after.pop('setup/resource-upgrade.lock', None)
        self.assertEqual(before, after)
        self.assertFalse((self.user/upgrade.PENDING).exists())

    def test_atomic_replace_failure_retains_previous_file(self):
        target = self.put('atomic-test', b'old')
        with patch.object(upgrade.os, 'replace', side_effect=OSError('disk error')), self.assertRaises(OSError):
            upgrade.atomic_write(target, b'new')
        self.assertEqual(target.read_bytes(), b'old')

    def test_missing_metadata_rejected(self):
        (self.user/upgrade.READY).unlink()
        with self.builders(), self.assertRaises(OSError): self.run_upgrade()
        self.assert_kept()

    @unittest.skipIf(__import__('os').name == 'nt', 'POSIX lock contention test')
    def test_second_upgrader_cannot_write(self):
        with upgrade.locked(self.user), self.builders(), self.assertRaisesRegex(ValueError, 'Another Dekui'):
            self.run_upgrade()
        self.assert_kept()

    def test_deck_upgrade_and_backup_preserve_saves(self):
        fixture=Path(__file__).parent/'fixtures/beta2-upgraded-deck.json'
        raw=fixture.read_bytes();self.put(upgrade.layout_migration.CONFIG,raw)
        with self.builders(): self.run_upgrade()
        actual=json.loads((self.user/upgrade.layout_migration.CONFIG).read_bytes())
        self.assertAlmostEqual(actual['ocarina_prompt_x'],3.1,places=4)
        self.assertEqual(actual['damage_multiplier'],4)
        self.assertEqual(actual['player_hud_hide_minimap'], self.defaults['player_hud_hide_minimap'])
        backups=list((self.user/'setup').glob('resource-upgrade-backup-*'))
        self.assertEqual((backups[0]/'backup'/upgrade.layout_migration.CONFIG).read_bytes(),raw)
        before=self.snapshot()
        with self.builders():self.run_upgrade()
        self.assertEqual(before,self.snapshot());self.assert_kept()

    def test_version_one_install_upgrades_photo_without_rebuilding_resources(self):
        # The photo defaults changed after layout version 1 had already shipped.
        with self.builders() as (_, extract):
            self.run_upgrade()
            extract.reset_mock()
            ready = json.loads((self.user/upgrade.READY).read_bytes())
            ready['layout_version'] = 1
            self.put(upgrade.READY, json.dumps(ready).encode())
            original = json.loads((self.user/upgrade.layout_migration.CONFIG).read_bytes())
            original.update(gear_6_x=0, gear_6_y=0, gear_6_scale=1)
            raw = json.dumps(original).encode()
            self.put(upgrade.layout_migration.CONFIG, raw)
            self.run_upgrade()
            actual = json.loads((self.user/upgrade.layout_migration.CONFIG).read_bytes())
            defaults = json.loads((setup_game_folder.RESOURCES/'defaults/presentation.json').read_text())
            expected = dict(original)
            for key in ('gear_6_x', 'gear_6_y', 'gear_6_scale'):
                expected[key] = defaults[key]
            self.assertEqual(actual, expected)
            self.assertEqual(extract.call_count, 0)
            self.assertEqual(json.loads((self.user/upgrade.READY).read_bytes())['layout_version'],
                             upgrade.layout_migration.VERSION)
            backups = (self.user/'setup').glob('resource-upgrade-backup-*')
            self.assertTrue(any((p/'backup'/upgrade.layout_migration.CONFIG).read_bytes() == raw
                                for p in backups if (p/'backup'/upgrade.layout_migration.CONFIG).exists()))
            before = self.snapshot()
            self.run_upgrade()
            self.assertEqual(before, self.snapshot())
        self.assert_kept()

    def test_stock_profiles_retired_custom_profiles_preserved(self):
        policy=upgrade.layout_migration.policy(setup_game_folder.RESOURCES)
        stock='config/mm3d-local/hud/hearts.json';custom='config/mm3d-local/hud/loading.json'
        raw=b'old disabled profile';self.put(stock,raw);self.put(custom,b'custom enabled profile')
        policy['retired_profiles'][stock]=upgrade.digest(raw)
        with self.builders(),patch.object(upgrade.layout_migration,'policy',return_value=policy):self.run_upgrade()
        self.assertFalse((self.user/stock).exists())
        self.assertEqual((self.user/custom).read_bytes(),b'custom enabled profile')
        backup,=(self.user/'setup').glob('resource-upgrade-backup-*')
        self.assertEqual((backup/'backup'/stock).read_bytes(),raw)
        self.assert_kept()

    def test_bad_config_or_future_migration_changes_nothing(self):
        for key in ('layout_version',):
            self.put(upgrade.READY,json.dumps({'version':1,'rom_sha256':self.rom_hash,key:99}).encode())
            with self.builders(),self.assertRaisesRegex(ValueError,'Unsupported'):self.run_upgrade()
            self.assert_kept()
        self.put(upgrade.READY,json.dumps({'version':1,'rom_sha256':self.rom_hash}).encode())
        self.put(upgrade.layout_migration.CONFIG,b'{bad')
        before=self.snapshot()
        with self.builders(),self.assertRaises(ValueError):self.run_upgrade()
        self.assertEqual(before,self.snapshot())

    def test_resume_retirement_and_new_files_after_each_interruption(self):
        # Recover journals from older releases, including their retired sky write.
        # Include both deletion and writes; all originals have durable backups.
        stock='config/mm3d-local/hud/hearts.json'
        real_write=upgrade.atomic_write;real_unlink=Path.unlink
        for stop in range(4):
            self.put(stock,b'legacy');self.put(upgrade.layout_migration.CONFIG,b'old config')
            ready=b'{"version":1}';self.put(upgrade.READY,ready)
            (self.user/upgrade.LEGACY_SKY).unlink(missing_ok=True)
            changes={upgrade.layout_migration.CONFIG:b'new config',stock:None,upgrade.LEGACY_SKY:b'new sky',upgrade.READY:b'{"version":1,"layout_version":1}'}
            count=0
            def checkpoint(path):
                nonlocal count
                if path in [self.user/p for p in changes]:
                    count+=1
                    if count==stop+1:raise KeyboardInterrupt()
            def write(path,data):checkpoint(path);real_write(path,data)
            def unlink(path,*args,**kwargs):checkpoint(path);return real_unlink(path,*args,**kwargs)
            with patch.object(upgrade,'atomic_write',side_effect=write),patch.object(Path,'unlink',unlink),self.assertRaises(KeyboardInterrupt):upgrade.publish(self.user,changes)
            upgrade.resume(self.user)
            for name,data in changes.items():
                if data is None:self.assertFalse((self.user/name).exists())
                else:self.assertEqual((self.user/name).read_bytes(),data)
            self.assertFalse((self.user/upgrade.PENDING).exists())

    def test_no_nonlegacy_deletion_allowed(self):
        with self.assertRaisesRegex(ValueError,'non-legacy'):
            upgrade.publish(self.user,{upgrade.layout_migration.CONFIG:None,upgrade.READY:b'{}'})
        self.assert_kept()


if __name__ == '__main__': unittest.main()
