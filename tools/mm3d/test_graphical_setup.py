import configparser
import tempfile
import hashlib
import json
import unittest
from pathlib import Path
from unittest.mock import patch
from graphical_setup import prepare
import graphical_setup
from setup_game_folder import publish_restored, setup


class GraphicalSetupTests(unittest.TestCase):
    def test_regional_patch_staging(self):
        bundled = graphical_setup.RESOURCES / 'project-restoration'
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rom = root / 'game.cci'
            rom.write_bytes(b'fixture')
            for title, name in [('0004000000125500', 'code.bps'), ('0004000000125600', 'code.bps'),
                                ('00040000000D6E00', 'code-jp.bps')]:
                def check_stage(app, stage, game, copy_game):
                    self.assertEqual(list(stage.glob('*.bps')), [stage / name])
                    self.assertEqual((stage / name).read_bytes(), (bundled / name).read_bytes())
                with self.subTest(title=title), patch('graphical_setup.validate', return_value={'program_id': title}), \
                     patch('graphical_setup.setup', side_effect=check_stage) as setup_game:
                    prepare(root, rom, in_place=True)
                    other = 'code.bps' if name == 'code-jp.bps' else 'code-jp.bps'
                    with self.assertRaisesRegex(ValueError, 'not the supported version'):
                        prepare(root, rom, patch=bundled / other, in_place=True)
                    setup_game.assert_called_once()

    def test_existing_saves_preserved(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);(root/'user').mkdir();save=root/'user/save';save.write_bytes(b'keep')
            with self.assertRaisesRegex(ValueError,'already has user data'):
                prepare(root,root/'rom',root/'patch',root/'header',root/'hud')
            self.assertEqual(save.read_bytes(),b'keep')

    def test_bundled_inputs_are_verified_and_staged(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);resources=root/'resources';resources.mkdir()
            bundled=resources/'project-restoration';bundled.mkdir()
            hud=bundled/'romfs/layout';hud.mkdir(parents=True);rom=root/'game.3ds';rom.write_bytes(b'game')
            files=[]
            for name in ('code.bps','exheader.bin','Joker.Main.New.gar','Joker.Main.Play.gar','Joker.mfpj'):
                data=name.encode();path=(bundled if name in ('code.bps','exheader.bin') else hud)/name;path.write_bytes(data)
                files.append({'input_root':'restoration','input':name if path.parent==bundled else 'romfs/layout/'+name,
                              'input_sha256':hashlib.sha256(data).hexdigest()})
            (resources/'setup-fingerprints.json').write_text(json.dumps({'files':files}))
            def check_stage(app,stage,game,copy_game=True):
                self.assertEqual(app,root);self.assertEqual(game,rom)
                for entry in files:self.assertEqual((stage/entry['input']).read_bytes(),Path(entry['input']).name.encode())
            with patch.object(graphical_setup,'RESOURCES',resources),patch('graphical_setup.validate'),patch('graphical_setup.setup',side_effect=check_stage) as setup:
                prepare(root,rom);setup.assert_called_once()
                self.assertFalse(list(root.glob('.mm3d-inputs-*')))
                layout=hud/'Joker.Main.New.gar';original=layout.read_bytes();layout.write_bytes(b'corrupt')
                with self.assertRaisesRegex(ValueError,'not the supported version'):prepare(root,rom)
                layout.unlink()
                with self.assertRaisesRegex(ValueError,'must contain exactly one'):prepare(root,rom)
                layout.write_bytes(original)
                (bundled/'code.bps').write_bytes(b'wrong version')
                with self.assertRaisesRegex(ValueError,'not the supported version'):prepare(root,rom)
                (bundled/'code.bps').unlink()
                with self.assertRaisesRegex(ValueError,'missing'):prepare(root,rom)
                self.assertEqual(setup.call_count,1)

    def test_publish_failure_removes_only_new_game(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);rom=root/'original.cci';rom.write_bytes(b'original')
            with patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}), patch('setup_game_folder.extract',side_effect=lambda rom,out,region:out.mkdir(parents=True)), patch('setup_game_folder.build'), patch.object(Path,'rename',side_effect=OSError('disk failure')):
                with self.assertRaisesRegex(OSError,'disk failure'):
                    setup(root,root,rom)
            self.assertEqual(rom.read_bytes(),b'original')
            self.assertFalse((root/'game/mm3d.cci').exists())
            self.assertFalse((root/'user').exists())
            self.assertFalse(list(root.glob('.mm3d-setup-*')))

    def test_in_place_setup_never_copies_or_moves_game(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);rom=root/'My Game.3ds';rom.write_bytes(b'keep')
            with patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}),patch('setup_game_folder.extract',side_effect=lambda rom,out,region:out.mkdir(parents=True)),patch('setup_game_folder.build'):
                setup(root,root,rom,copy_game=False)
            self.assertEqual(rom.read_bytes(),b'keep')
            self.assertFalse((root/'game').exists())
            self.assertEqual(json.loads((root/'user/setup/ready.json').read_text())['resource_version'], 4)
            notebook=json.loads((root/'user/config/mm3d-local/notebook.json').read_text())
            self.assertEqual(notebook['source_archive'], 'setup/original/romfs/layout/Joker.Main.Play.SubMenu.gar')
            self.assertEqual(notebook['fade_source'], 'setup/original/romfs/layout/Joker.gar')
            self.assertFalse(list(root.glob('.mm3d-setup-*')))

    def test_restore_before_setup_and_retry(self):
        with tempfile.TemporaryDirectory() as tmp:
            user = Path(tmp) / 'user'
            save = user / 'sdmc' / 'slot'
            save.parent.mkdir(parents=True)
            save.write_bytes(b'player save')
            stage = Path(tmp) / 'stage'
            for name in ('config/first', 'config/second', 'setup/ready.json'):
                path = stage / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b'default')
            config = user / 'config/second'
            config.parent.mkdir()
            config.write_bytes(b'custom')
            with self.assertRaisesRegex(ValueError, 'conflicts'):
                publish_restored(stage, user)
            self.assertFalse((user / 'setup/ready.json').exists())
            self.assertEqual(config.read_bytes(), b'custom')
            config.unlink()
            publish_restored(stage, user)
            self.assertTrue((user / 'setup/ready.json').is_file())
            self.assertEqual(save.read_bytes(), b'player save')

    def test_launcher_leaves_game_settings_to_the_in_game_menu(self):
        manifest = Path(__file__).resolve().parents[2] / 'recomplauncher.json'
        data = json.loads(manifest.read_text())
        self.assertNotIn('settings', data)
        self.assertNotIn('config', data)

    def test_legacy_launcher_choices_and_portable_save_survive_first_setup(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'recompdata'
            user = root / 'user'
            rom = Path(tmp) / 'cartridge.cci'
            rom.write_bytes(b'fixture')
            ini = user / 'config/qt-config.ini'
            ini.parent.mkdir(parents=True)
            original = b'; controller mapping\r\n[Controls]\r\nButtonA=pad:1,code:%40\r\n'
            ini.write_bytes(original + b'[Renderer]\r\nresolution_factor=2\r\nuse_vsync=false')
            prefs = user / 'config/mm3d-local/presentation.json'
            prefs.parent.mkdir()
            prefs.write_text('{"widescreen": false, "disable_tatl_reminders": true, "custom": {"offset": 0}, "hud_player_layout": {"overall_scale": 3}}')
            save = user / 'sdmc/previous-slot'
            save.parent.mkdir()
            save.write_bytes(b'cycle save')

            with patch.dict('os.environ', RECOMPLAUNCHER='1'), patch('graphical_setup.validate'), \
                 patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}), patch('setup_game_folder.extract'), \
                 patch('setup_game_folder.build'):
                prepare(root, rom, in_place=True, upgrade_existing=True)
            self.assertTrue((user / 'setup/ready.json').is_file())
            self.assertEqual(save.read_bytes(), b'cycle save')
            self.assertTrue(ini.read_bytes().startswith(original))
            qt = configparser.RawConfigParser()
            qt.read(ini)
            self.assertEqual(qt.getint('Renderer', 'resolution_factor'), 2)
            self.assertFalse(qt.getboolean('Renderer', 'use_vsync'))
            self.assertFalse(qt.getboolean('Renderer', 'use_vsync\\default'))
            self.assertEqual(qt.getint('Renderer', 'graphics_api'), 2)
            self.assertEqual(qt.getint('Layout', 'layout_option'), 1)
            actual = json.loads(prefs.read_bytes())
            defaults = json.loads((graphical_setup.RESOURCES / 'defaults/presentation.json').read_bytes())
            authored = json.loads(Path(__file__).with_name('player-defaults.json').read_bytes())
            self.assertEqual(actual, {**defaults, **authored['presentation'], 'widescreen': True, 'disable_tatl_reminders': True})

    def test_launcher_restored_full_profile_uses_release_layout_and_backs_up(self):
        from setup_game_folder import layout_migration, notebook_defaults
        from upgrade_game_resources import NOTEBOOK, READY
        with tempfile.TemporaryDirectory() as tmp:
            user, stage = Path(tmp) / 'user', Path(tmp) / 'stage'
            defaults = {**layout_migration.policy(graphical_setup.RESOURCES)['current'],
                        **layout_migration.player_defaults()['presentation']}
            raw = json.dumps(dict(defaults, hud_player_layout={'overall_scale': .5},
                                  boss_title_scale=1.5, depth_of_field=True,
                                  classic_saving=True)).encode()
            for relative, previous, new in (
                    (layout_migration.CONFIG, raw, json.dumps(defaults).encode()),
                    (NOTEBOOK, b'{"events_x":700}', notebook_defaults())):
                for folder, content in ((user, previous), (stage, new)):
                    target = folder / relative
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_bytes(content)
            marker = stage / READY
            marker.parent.mkdir()
            marker.write_bytes(b'{"version":1}')
            publish_restored(stage, user)
            self.assertEqual(json.loads((user / layout_migration.CONFIG).read_bytes()),
                             {**defaults, 'classic_saving': True})
            self.assertEqual((user / NOTEBOOK).read_bytes(), notebook_defaults())
            backup, = (user / 'setup').glob('resource-upgrade-backup-*')
            self.assertEqual((backup / 'backup' / layout_migration.CONFIG).read_bytes(), raw)
            self.assertEqual((backup / 'backup' / NOTEBOOK).read_bytes(), b'{"events_x":700}')

    def test_invalid_launcher_settings_can_be_corrected_and_retried(self):
        with tempfile.TemporaryDirectory() as tmp:
            user, stage = Path(tmp) / 'user', Path(tmp) / 'stage'
            rel = 'config/mm3d-local/presentation.json'
            for root, content in [(stage, '{"widescreen": true}'), (user, 'broken')]:
                (root / rel).parent.mkdir(parents=True)
                (root / rel).write_text(content)
            marker = stage / 'setup/ready.json'
            marker.parent.mkdir()
            marker.write_text('{}')
            with self.assertRaisesRegex(ValueError, 'presentation.json'):
                publish_restored(stage, user)
            self.assertEqual((user / rel).read_text(), 'broken')
            self.assertFalse((user / 'setup/ready.json').exists())
            repaired = b'{ "widescreen": false }'
            (user / rel).write_bytes(repaired)
            publish_restored(stage, user)
            self.assertEqual(json.loads((user / rel).read_bytes()), {'widescreen': True})
            self.assertTrue((user / 'setup/ready.json').is_file())

    def test_existing_game_survives_failure(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);(root/'game').mkdir();rom=root/'game/mm3d.cci';rom.write_bytes(b'keep')
            with patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}), patch('setup_game_folder.extract',side_effect=ValueError('invalid')):
                with self.assertRaises(ValueError):setup(root,root,rom)
            self.assertEqual(rom.read_bytes(),b'keep')


if __name__=='__main__':unittest.main()
