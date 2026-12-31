"""Install this release's authored presentation and retain supported player preferences."""
import hashlib
import json
from pathlib import Path

VERSION = 10
CONFIG = 'config/mm3d-local/presentation.json'
BASELINE = 'setup/layout-baseline.json'
RESOURCE = 'layout-migration.json'

# FOV was in 1.1.0's Graphics tab. The hide-prompts checkbox, although under
# Controls, is a HUD visibility preference and resets with the rest of the HUD.
PRESERVE = frozenset("""
    interpolation_60fps interpolation_cpu_vertices actor_draw_distance prop_draw_distance
    game_camera_fov cutscene_camera_fov disable_fog
    stick_click_controls single_screen_text
    damage_multiplier boss_damage_multiplier limit_repeat_chest_rupees special_rupee_drop_rate reduce_curiosity_payouts
    reduce_light_arrow_rewards
    harder_deku_playground harder_honey_darling harder_koume_targets harder_town_shooting_gallery harder_swamp_shooting_gallery
    harder_spirit_house
    harder_swordsman_school
    harder_doggy_racetrack
    harder_treasure_chest_shop
    red_potion_hearts blue_potion_hearts bottled_fairy_hearts weaker_enhanced_defense
    magic_consumption_multiplier quick_spin_uses_magic
    heart_drop_rate rupee_drop_rate magic_drop_rate ammo_drop_rate
    disable_heart_drops disable_rupee_drops disable_fairy_drops disable_magic_drops disable_ammo_pickups
    lose_rupees_on_death advance_six_hours_on_death world_ends_on_death fast_time
    double_prices price_multiplier disable_bomber_approach disable_bomber_rumors sword_activate_owls classic_double_time classic_fairy_rewards classic_koume_rewards classic_bank classic_bombers classic_bomber_locations classic_stone_mask classic_stray_fairies classic_anju_kafei classic_boss_warps classic_soaring classic_tatl classic_deku_palace classic_goron_elder project_restoration classic_well classic_spider_house classic_notebook_popups classic_saving
""".split())


def policy(resources):
    data = json.loads((resources/RESOURCE).read_text())
    current = json.loads((resources/'defaults/presentation.json').read_text())
    if data['version'] != VERSION or data['current'] != current:
        raise ValueError('Layout defaults changed without an updated migration policy')
    actual = {p.relative_to(resources/'defaults').as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
              for p in (resources/'defaults').rglob('*') if p.is_file()}
    if actual != data['profile_hashes']:
        raise ValueError('Layout profiles changed without an updated migration policy')
    return data


def player_defaults():
    settings = json.loads(Path(__file__).with_name('player-defaults.json').read_text())
    if settings.get('version') != 1 or not all(isinstance(settings.get(key), dict)
                                                for key in ('presentation', 'frontend')):
        raise ValueError('Invalid player defaults')
    return settings


def migrate(raw, defaults, previous_version=0):
    if len(raw) > 1024 * 1024:
        raise ValueError('Presentation settings exceed the supported size; original retained')
    def invalid_constant(value):
        raise ValueError('Invalid non-finite setting: ' + value)
    old = json.loads(raw, parse_constant=invalid_constant)
    if not isinstance(old, dict) or type(old.get('version')) is not int or old['version'] != 1:
        raise ValueError('Unsupported presentation settings; original retained')
    if previous_version in (8, 9):
        # The editor's base layout and the player's adjustments are separate.
        authored = {'carrots_final_hours_y', 'dialogue_indicator_x', 'dialogue_indicator_japanese_y_offset',
                    'gear_1_y', 'inventory_bar_shadow_opacity', 'magic_border_thickness',
                    'notebook_event_fade_rows', 'hud_authored_layout'}
        if previous_version == 8:
            authored.update(key for key in defaults if key.startswith('file_select_particle'))
            authored.update({'file_select_0_scale', 'hud_sun_pivot_x', 'hud_sun_pivot_y',
                             'rupee_bounce_height_px', 'rupee_bounce_duration_ms'})
        updated = {**defaults, **old, **{key: defaults[key] for key in authored}}
        if previous_version == 9:
            # Only these placements changed in the authored layer since v9.
            layout = old.get('hud_authored_layout')
            if isinstance(layout, dict):
                changed = ('carrots_x', 'clock_x', 'n64_clock_y', 'n64_clock_scale')
                updated['hud_authored_layout'] = {
                    **layout, **{k: defaults['hud_authored_layout'][k] for k in changed}}
        origin = old.get('editor_layout_origin')
        if isinstance(origin, dict):
            updated['editor_layout_origin'] = {k: v for k, v in origin.items() if k not in authored}
    else:
        updated = {**defaults, **{key: old[key] for key in PRESERVE if key in old}}
    # Ice Arrows now controls the Octorok visuals as well.
    updated.pop('classic_octoroks', None)
    return raw if old == updated else (json.dumps(updated, indent=2) + '\n').encode()


def baseline(data):
    return (json.dumps({'version': VERSION, 'defaults': data['current']}, indent=2)+'\n').encode()
