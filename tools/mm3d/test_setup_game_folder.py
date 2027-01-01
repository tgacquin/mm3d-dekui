import configparser
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from setup_game_folder import setup, validate, extract


class GameFolderTests(unittest.TestCase):
    def test_setup_creates_empty_texture_folder(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);rom=root/'original.cci';rom.write_bytes(b'original')
            with patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}), patch('setup_game_folder.extract',
                    side_effect=lambda rom,out,region:out.mkdir(parents=True)), patch('setup_game_folder.build'):
                setup(root,root,rom)
            from setup_game_folder import RESOURCES
            defaults=json.loads((RESOURCES/'defaults/presentation.json').read_text())
            overrides=json.loads(Path(__file__).with_name("player-defaults.json").read_text())
            defaults.update(overrides["presentation"])
            actual=json.loads((root/'user/config/mm3d-local/presentation.json').read_text())
            for key,value in defaults.items():
                if key.startswith(('player_hud_', 'dungeon_map_', 'notebook_')) or key=='minimap_opacity':
                    self.assertEqual(actual[key],value,key)
            self.assertIs(actual['disable_aim_lock_on'], True)
            self.assertEqual(actual['player_hud_layout_version'],3)
            self.assertEqual(actual['hud_player_layout'],defaults['hud_player_layout'])
            self.assertTrue(actual['hud_authored_layout'])
            self.assertEqual(actual['hud_authored_layout'], defaults['hud_authored_layout'])
            textures=root/'user/load/textures/0004000000125500'
            self.assertTrue(textures.is_dir())
            self.assertEqual(list(textures.iterdir()),[])
            self.assertEqual(rom.read_bytes(),b'original')
            config = configparser.ConfigParser()
            config.read(root/'user/config/qt-config.ini')
            for key in ('use_hw_shader', 'async_shader_compilation'):
                self.assertEqual(config.getboolean('Renderer', key), overrides['frontend'].get('Renderer/'+key,False))
                self.assertFalse(config.getboolean('Renderer', key + '\\default'))
            self.assertEqual(config.getint('Renderer', 'graphics_api'), 2)


    def test_european_setup_uses_verified_region(self):
        from setup_game_folder import RESOURCES
        from upgrade_game_resources import upgrade
        manifest = json.loads((RESOURCES/'supported-rom.json').read_text())
        eu = manifest['additional_revisions'][0]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with patch('setup_game_folder.probe', return_value=eu), \
                 patch('setup_game_folder.extract') as extract_mock, patch('setup_game_folder.build') as build_mock:
                setup(root, root, root/'game.cci', copy_game=False)
            user = root/'user'
            self.assertEqual(extract_mock.call_args.args[-1], 'eu')
            self.assertEqual(build_mock.call_args.args[-1].name, eu['program_id'])
            self.assertTrue((user/'load/textures'/eu['program_id']).is_dir())
            self.assertFalse((user/'load/textures'/manifest['program_id']).exists())
            ready = json.loads((user/'setup/ready.json').read_bytes())
            self.assertEqual(ready['rom_sha256'], eu['main_partition_sha256'])
            with patch('setup_game_folder.probe', return_value=manifest), \
                 self.assertRaisesRegex(ValueError, 'Unrecognized game setup'):
                upgrade(root, root/'other-region.cci', root)
            self.assertEqual(ready, json.loads((user/'setup/ready.json').read_bytes()))
            with patch('setup_game_folder.probe', return_value={**eu, 'main_partition_sha256': manifest['main_partition_sha256']}):
                with self.assertRaisesRegex(ValueError, 'game.cci.*complete, decrypted'):
                    validate(root/'game.cci')

    def test_missing_rom(self):
        with tempfile.TemporaryDirectory() as t:
            with self.assertRaises(OSError): setup(Path(t),Path(t))
            self.assertFalse((Path(t)/'user').exists())

    def test_existing_user_preserved(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);(root/'user').mkdir();save=root/'user/save';save.write_bytes(b'keep')
            with patch('setup_game_folder.validate', return_value={'program_id': '0004000000125500', 'main_partition_sha256': 'test'}), self.assertRaises(ValueError): setup(root,root)
            self.assertEqual(save.read_bytes(),b'keep')

    def test_malformed_dump_names_the_file_and_explains_recovery(self):
        with tempfile.TemporaryDirectory() as folder:
            rom = Path(folder) / 'Bad Game.cci'
            rom.write_bytes(bytes(512))
            with self.assertRaisesRegex(ValueError, 'Bad Game.cci.*3DS cartridge image.*complete, decrypted'):
                validate(rom)

    def test_wrong_revision(self):
        with patch('setup_game_folder.probe',return_value={'program_id':'wrong'}):
            with self.assertRaises(ValueError):validate(Path('mm3d.cci'))

    def test_truncated_extraction(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);rom=root/'mm3d.cci';rom.write_bytes(b'NCSD')
            with self.assertRaises(ValueError):extract(rom,root/'output')
            self.assertFalse((root/'output').exists())


if __name__=='__main__':unittest.main()
