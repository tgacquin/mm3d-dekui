"""Install this release's authored presentation and retain supported player preferences."""
import hashlib
import json
from pathlib import Path

VERSION = 14
HUD_RESET_VERSION = 12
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
    harder_minigames_enabled
    harder_deku_playground harder_honey_darling harder_koume_targets harder_town_shooting_gallery harder_swamp_shooting_gallery
    harder_spirit_house
    harder_swordsman_school
    harder_doggy_racetrack
    harder_treasure_chest_shop
    harder_romani_ranch
    harder_fisherman
    harder_beaver_race
    red_potion_hearts blue_potion_hearts bottled_fairy_hearts temple_fairy_hearts weaker_enhanced_defense
    magic_consumption_multiplier quick_spin_uses_magic quick_spin_magic_units
    weaker_gilded_sword weaker_great_fairy_sword
    heart_drop_rate rupee_drop_rate magic_drop_rate ammo_drop_rate
    disable_heart_drops disable_rupee_drops disable_fairy_drops disable_magic_drops disable_ammo_pickups
    lose_rupees_on_death advance_six_hours_on_death hours_lost_on_death world_ends_on_death fast_time
    double_prices price_multiplier disable_bomber_approach disable_bomber_rumors sword_activate_owls classic_double_time classic_fairy_rewards classic_koume_rewards classic_bank classic_bombers classic_bomber_locations classic_stone_mask classic_stray_fairies classic_anju_kafei classic_boss_warps classic_soaring classic_tatl classic_deku_palace classic_deku_shrine classic_goron_elder project_restoration classic_well classic_spider_house classic_notebook_popups classic_saving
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


def is_hud_setting(key):
    # Avoid broad heart_, magic_ and rupee_ matches: drop rates and magic
    # consumption belong to Difficulty. HD text is part of the player HUD
    # preset, including its preference for custom text over generated text.
    return key in {'minimap', 'restoration_hud_scale', 'heart_brightness',
                   'magic_outer_roundness', 'rupee_leading_zeros', 'banners_native'} or key.startswith((
        'hd_', 'banner_0_', 'banner_1_', 'no_map_', 'heart_shadow_',
        'hud_', 'player_hud_', 'minimap_', 'minigame_hud_', 'dpad_', 'carrots_', 'carrot_shadow_',
        'heart_color_', 'heart_outline_', 'defense_heart_outline_', 'magic_bar_', 'magic_border_',
        'magic_shadow_', 'rupee_keys_', 'rupee_shadow_', 'rupee_bounce_'))


def migrate(raw, defaults, previous_version=0):
    if len(raw) > 1024 * 1024:
        raise ValueError('Presentation settings exceed the supported size; original retained')
    def invalid_constant(value):
        raise ValueError('Invalid non-finite setting: ' + value)
    old = json.loads(raw, parse_constant=invalid_constant)
    if not isinstance(old, dict) or type(old.get('version')) is not int or old['version'] != 1:
        raise ValueError('Unsupported presentation settings; original retained')
    if HUD_RESET_VERSION <= previous_version < VERSION:
        # These profiles already received the HUD reset. Refresh only unchanged
        # banner defaults and preserve any later slider edits.
        updated = {**defaults, **old}
        if isinstance(old.get('editor_layout_origin'), dict):
            updated['editor_layout_origin'] = old['editor_layout_origin'].copy()
        for layer in (updated, updated.get('editor_layout_origin')):
            if isinstance(layer, dict):
                if previous_version == HUD_RESET_VERSION:
                    for key in ('banner_0_brightness', 'banner_1_brightness'):
                        if layer.get(key) in (0.6, 0.6000000238418579):
                            layer[key] = defaults[key]
                for key in ('player_hud_time_banner_height', 'player_hud_time_banner_text_scale'):
                    if layer.get(key) == 1:
                        layer[key] = defaults[key]
    elif 8 <= previous_version < HUD_RESET_VERSION:
        # Reinstall both HUD layers and appearance together. A missing default
        # (e.g. use_n64_clock) means the loader should use its built-in value.
        replace = {key for key in old if is_hud_setting(key)}
        if previous_version < 10:
            replace.update({'dialogue_indicator_x', 'dialogue_indicator_japanese_y_offset',
                            'gear_1_y', 'inventory_bar_shadow_opacity', 'notebook_event_fade_rows'})
        if previous_version == 8:
            replace.update(key for key in defaults if key.startswith('file_select_particle'))
            replace.add('file_select_0_scale')
        updated = {**defaults, **{k: v for k, v in old.items() if k not in replace}}
        # The editor can also store an older copy of either layer.
        origin = old.get('editor_layout_origin')
        if isinstance(origin, dict):
            updated['editor_layout_origin'] = {
                k: v for k, v in origin.items() if k not in replace and not is_hud_setting(k)}
    else:
        updated = {**defaults, **{key: old[key] for key in PRESERVE if key in old}}
    # Ice Arrows now controls the Octorok visuals as well.
    updated.pop('classic_octoroks', None)
    updated.pop('classic_odolwa', None)
    return raw if old == updated else (json.dumps(updated, indent=2) + '\n').encode()


def baseline(data):
    return (json.dumps({'version': VERSION, 'defaults': data['current']}, indent=2)+'\n').encode()
