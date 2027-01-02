import json
from pathlib import Path
import shutil
import tempfile
import unittest
import layout_migration as migration
from setup_game_folder import RESOURCES


class LayoutMigrationTests(unittest.TestCase):
    def setUp(self):
        self.policy = migration.policy(RESOURCES)
        self.defaults = {**self.policy['current'], **migration.player_defaults()['presentation']}

    def test_released_layout_is_replaced_as_a_unit(self):
        old = dict(self.defaults, player_hud_layout_version=2, player_hud_magic_width=8,
                   player_hud_hide_minimap=True, player_hud_mirror_item_buttons=False,
                   file_select_header_y=0, file_select_0_scale=.81, notebook_buttons_scale=2,
                   song_list_x=123, without_scarecrow_song_list_x=-12, editor_layout_origin={'song_list_x': 10},
                   player_hud_filtering=0, hud_player_layout={'overall_scale': .3})
        for inputs in (old, {'version': 1}, self.defaults):
            new = migration.migrate(json.dumps(inputs).encode(), self.defaults)
            self.assertEqual(json.loads(new), self.defaults)
            self.assertEqual(migration.migrate(new, self.defaults), new)

    def test_preserve_supported_preferences_and_default_missing_fields(self):
        choices = {'classic_saving': True, 'classic_fairy_rewards': True, 'classic_koume_rewards': True, 'classic_bombers': True,
                   'disable_bomber_rumors': True, 'classic_bomber_locations': True, 'classic_anju_kafei': True, 'classic_boss_warps': True,
                   'classic_notebook_popups': True, 'classic_stray_fairies': True, 'classic_soaring': True,
                   'classic_deku_palace': True, 'classic_deku_shrine': True, 'classic_goron_elder': True, 'classic_well': True, 'classic_spider_house': True,
                   'classic_tatl': True, 'classic_bank': True, 'project_restoration': {'goht': False, 'ice_arrows': True},
                   'boss_damage_multiplier': 3, 'limit_repeat_chest_rupees': True,
                   'weaker_gilded_sword': True, 'weaker_great_fairy_sword': True,
                   'harder_minigames_enabled': False,
                   'harder_deku_playground': True, 'harder_honey_darling': True, 'harder_koume_targets': True,
                   'harder_town_shooting_gallery': True, 'harder_swamp_shooting_gallery': True,
                   'harder_doggy_racetrack': True,
                   'harder_romani_ranch': True,
                   'harder_fisherman': True,
                   'harder_beaver_race': True,
                   'harder_spirit_house': True, 'harder_treasure_chest_shop': True,
                   'harder_swordsman_school': True, 'quick_spin_uses_magic': True, 'magic_consumption_multiplier': 1.25,
                   'special_rupee_drop_rate': 3, 'reduce_curiosity_payouts': True, 'reduce_light_arrow_rewards': True,
                   'heart_drop_rate': 0, 'rupee_drop_rate': 4, 'magic_drop_rate': 7, 'ammo_drop_rate': 10,
                   'stick_click_controls': False, 'disable_fog': True,
                   'single_screen_text': False, 'game_camera_fov': 68, 'prop_draw_distance': 2.5,
                   'interpolation_60fps': False, 'damage_multiplier': 4, 'red_potion_hearts': 3}
        old = {'version': 1, **choices, 'show_performance': True, 'mute_music': True,
               'controller_rumble': False, 'ambient_occlusion': True, 'depth_of_field_focus': 4000, 'bloom_sky_only': False,
               'widescreen': False, 'form_camera_distance_percent': {'goron': 73}}
        self.assertEqual(json.loads(migration.migrate(json.dumps(old).encode(), self.defaults)),
                         {**self.defaults, **choices})

    def test_day_night_dimensions_after_hud_reset(self):
        for revision in (12, 13):
            old = dict(self.defaults, player_hud_time_banner_height=1,
                       player_hud_time_banner_text_scale=1, player_hud_use_n64_clock=True,
                       editor_layout_origin={'player_hud_time_banner_height': .75,
                                             'player_hud_time_banner_text_scale': 1})
            updated = json.loads(migration.migrate(json.dumps(old).encode(), self.defaults, revision))
            self.assertAlmostEqual(updated['player_hud_time_banner_height'], .88)
            self.assertAlmostEqual(updated['player_hud_time_banner_text_scale'], .95)
            self.assertTrue(updated['player_hud_use_n64_clock'])
            self.assertEqual(updated['editor_layout_origin']['player_hud_time_banner_height'], .75)
            self.assertAlmostEqual(updated['editor_layout_origin']['player_hud_time_banner_text_scale'], .95)
            updated.update(player_hud_time_banner_height=.8, player_hud_time_banner_text_scale=1.1)
            raw = json.dumps(updated).encode()
            self.assertEqual(migration.migrate(raw, self.defaults, revision), raw)

    def test_quick_spin_keeps_legacy_and_slider_preferences(self):
        for key, value in [('quick_spin_uses_magic', True), ('quick_spin_magic_units', 0),
                           ('quick_spin_magic_units', 3), ('quick_spin_magic_units', 8)]:
            old = json.dumps({'version': 1, key: value}).encode()
            for version in (0, *range(8, migration.VERSION)):
                updated = json.loads(migration.migrate(old, self.defaults, version))
                self.assertEqual(updated[key], value)

    def test_death_time_keeps_legacy_and_slider_preferences(self):
        for key, value in [('advance_six_hours_on_death', True), ('hours_lost_on_death', 0),
                           ('hours_lost_on_death', 4)]:
            old = json.dumps({'version': 1, key: value}).encode()
            for version in (0, *range(8, migration.VERSION)):
                updated = json.loads(migration.migrate(old, self.defaults, version))
                self.assertEqual(updated[key], value)

    def test_experimental_odolwa_setting_is_dropped(self):
        for version in (0, *range(8, migration.VERSION)):
            for enabled in (True, False):
                options = {'odolwa': enabled, 'goht': False}
                old = {'version': 1, 'classic_odolwa': True, 'project_restoration': options}
                updated = json.loads(migration.migrate(json.dumps(old).encode(), self.defaults, version))
                self.assertEqual(updated['project_restoration'], options)
                self.assertNotIn('classic_odolwa', updated)

    def test_ice_arrows_supersedes_old_octorok_setting(self):
        for version in (0, *range(8, migration.VERSION)):
            for ice in (True, False):
                options = {'ice_arrows': ice, 'goht': False}
                old = {'version': 1, 'classic_octoroks': not ice, 'project_restoration': options}
                updated = json.loads(migration.migrate(json.dumps(old).encode(), self.defaults, version))
                self.assertEqual(updated['project_restoration'], options)
                self.assertNotIn('classic_octoroks', updated)

    def test_reject_corrupt_and_future_config(self):
        for raw in (b'{', b'[]', b'{"version":999}', b'{"version":true}', b'{"version":1,"song_list_x":NaN}'):
            with self.assertRaises(ValueError):
                migration.migrate(raw, self.defaults)

    def test_release_gate_rejects_unreviewed_defaults_and_profiles(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            shutil.copytree(RESOURCES/'defaults', root/'defaults')
            shutil.copy2(RESOURCES/migration.RESOURCE, root/migration.RESOURCE)
            migration.policy(root)
            p = root/'defaults/presentation.json'
            raw = p.read_bytes()
            p.write_text(json.dumps(dict(self.defaults, song_list_x=999)))
            with self.assertRaises(ValueError):
                migration.policy(root)
            p.write_bytes(raw)
            (root/'defaults/rogue.json').write_text('{}')
            with self.assertRaises(ValueError):
                migration.policy(root)

    def test_retired_profiles_are_explicitly_allowlisted(self):
        from upgrade_game_resources import RETIRED
        self.assertEqual(set(self.policy['retired_profiles']), set(RETIRED))
        for p in (RESOURCES/'defaults').rglob('*.json'):
            self.assertNotIn('config/mm3d-local/'+p.relative_to(RESOURCES/'defaults').as_posix(), RETIRED)
