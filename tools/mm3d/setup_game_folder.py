#!/usr/bin/env python3
"""Prepare a fresh portable user directory from game/mm3d.cci and supplied Restoration.
Never replaces an existing user directory. No keys, ROM or Restoration assets bundled.
"""
import argparse
import configparser
import json
from pathlib import Path
import shutil
import struct
import tempfile
from probe_rom import probe
from build_release_assets import build, RESOURCES
from release_setup import write
from upgrade_game_resources import NOTEBOOK, QT_CONFIG, READY, RESOURCE_VERSION, checked, publish
import layout_migration


def validate(rom):
    expected = json.loads((RESOURCES / 'supported-rom.json').read_text())
    required = ('Use a complete, decrypted USA, European or Japanese Rev 1 cartridge dump (.cci or .3ds) '
                'from a supported game card.')
    try:
        actual = probe(rom)
    except ValueError as error:
        raise ValueError(f'DekUI could not verify “{rom.name}”. {error} {required}') from error
    keys = ('program_id', 'remaster_version', 'main_partition_bytes', 'main_partition_sha256')
    for revision in (expected, *expected['additional_revisions']):
        if all(actual.get(key) == revision[key] for key in keys):
            return actual
    raise ValueError(f'DekUI could not verify “{rom.name}”. {required}')


def extract(rom, output, region='us'):
    # NCSD -> main NCCH -> standard IVFC level 3. Only required layout and message files are emitted.
    manifest = json.loads((RESOURCES / 'setup-fingerprints.json').read_text())
    wanted = {e['input'][6:] for e in manifest['files'] if e['input_root'] == 'original'}
    wanted.add('layout/Joker.Main.Play.gar')
    names = {'eu': ('eue', 'euf', 'eus', 'eug', 'eui'), 'jp': ('jpj',), 'us': ('use', 'usf', 'uss')}[region]
    wanted.update(f'message/{region}/{name}.gmsg' for name in names)
    with rom.open('rb') as stream:
        size = rom.stat().st_size
        def read(at, count):
            if at < 0 or count < 0 or at + count > size:
                raise ValueError('ROM bounds error')
            stream.seek(at); data = stream.read(count)
            if len(data) != count: raise ValueError('Short ROM read')
            return data
        base = struct.unpack('<I', read(0x120,4))[0] * 512
        rb, rn = struct.unpack('<II',read(base+0x1b0,8))
        start, length = base + rb*512 + 0x1000, rn*512-0x1000
        if length <= 0: raise ValueError('Invalid RomFS')
        def rr(at, count):
            if at < 0 or at+count > length: raise ValueError('RomFS bounds error')
            return read(start+at,count)
        h = struct.unpack('<10I',rr(0,40))
        if h[0] != 40: raise ValueError('Unsupported RomFS layout')
        dt, ft, payload = h[3], h[7], h[9]
        visited = set(); found = set()
        def directory(offset, parent, depth=0):
            if depth > 32 or offset in visited: raise ValueError('Cyclic/deep RomFS')
            visited.add(offset)
            _, sibling, child, file, _, n = struct.unpack('<6I',rr(dt+offset,24))
            if n > 1024: raise ValueError('Invalid directory name')
            name = rr(dt+offset+24,n).decode('utf-16le')
            path = parent + (name+'/' if name else '')
            seen_files = set()
            while file != 0xffffffff:
                if file in seen_files: raise ValueError('Cyclic file list')
                seen_files.add(file)
                _, nxt, data_at, data_len, _, n = struct.unpack('<IIQQII',rr(ft+file,32))
                if n > 1024: raise ValueError('Invalid file name')
                filename = path+rr(ft+file+32,n).decode('utf-16le')
                if filename in wanted:
                    if filename in found or data_len > 16*1024*1024: raise ValueError('Invalid asset')
                    write(output,'romfs/'+filename,rr(payload+data_at,data_len));found.add(filename)
                file = nxt
            while child != 0xffffffff:
                child = directory(child,path,depth+1)
            return sibling
        directory(0,'')
        if found != wanted: raise ValueError('Required game layouts missing')


def merge_qt_defaults(current, defaults):
    # Read section/key names, but keep the player's Qt values, comments and
    # line endings verbatim. QSettings can store opaque byte arrays here.
    def parse(data):
        parser = configparser.RawConfigParser(delimiters=('=',), strict=False)
        parser.optionxform = str
        parser.read_string(data.decode('utf-8-sig'))
        return parser

    existing = parse(current)
    template = parse(defaults)
    newline = b'\r\n' if b'\r\n' in current else b'\n'
    lines = current.splitlines(keepends=True)
    insertions = {}
    for section in template.sections():
        present = existing[section] if existing.has_section(section) else {}
        missing = []
        for key, value in template[section].items():
            if key in present:
                continue
            # A true Qt default flag would discard an explicitly chosen value.
            if key.endswith('\\default') and key.removesuffix('\\default') in present:
                value = 'false'
            missing.append(f'{key}={value}'.encode() + newline)
        if missing:
            insertions[section.encode()] = b''.join(missing)

    out = bytearray()
    for line in lines:
        out.extend(line)
        header = line.removeprefix(b'\xef\xbb\xbf').strip()
        if header.startswith(b'[') and header.endswith(b']'):
            extra = insertions.pop(header[1:-1], None)
            if extra:
                if not line.endswith(b'\n'):
                    out.extend(newline)
                out.extend(extra)
    for section, extra in insertions.items():
        if out and not out.endswith(b'\n'):
            out.extend(newline)
        out.extend(b'[' + section + b']' + newline + extra)
    return bytes(out)


def reset_player_volume(current, frontend):
    # QSettings also stores controller bindings and binary data in this file.
    # Remove only the F1 volume setting, keeping every other line byte-for-byte.
    lines = []
    audio = False
    for line in current.splitlines(keepends=True):
        header = line.removeprefix(b'\xef\xbb\xbf').strip()
        if header.startswith(b'[') and header.endswith(b']'):
            audio = header == b'[Audio]'
        if audio and b'=' in line and line.split(b'=', 1)[0].strip() in (b'volume', b'volume\\default'):
            continue
        lines.append(line)
    result = b''.join(lines)
    if 'Audio/volume' in frontend:
        value = json.dumps(frontend['Audio/volume']).encode()
        result = merge_qt_defaults(result, b'[Audio]\nvolume=' + value + b'\nvolume\\default=false\n')
    return result


def restored_settings(relative, current, source):
    try:
        if relative == NOTEBOOK:
            return source
        if relative == QT_CONFIG:
            current = reset_player_volume(current, layout_migration.player_defaults()['frontend'])
            return merge_qt_defaults(current, source)
        settings = json.loads(current)
        if not isinstance(settings, dict):
            raise ValueError('Expected a JSON object')
        # Older launcher manifests could write a partial profile before setup. A restored
        # full game profile also contains HUD/editor keys that must be reset.
        if 'version' in settings:
            return layout_migration.migrate(current, json.loads(source))
        defaults = json.loads(source)
        launcher_keys = layout_migration.PRESERVE | {'disable_tatl_reminders'}
        defaults.update({key: settings[key] for key in launcher_keys if key in settings})
        return current if defaults == settings else (json.dumps(defaults, indent=2) + '\n').encode()
    except (ValueError, configparser.Error) as error:
        raise ValueError(f'Could not read settings in {relative}: {error}') from error


def publish_restored(stage, user):
    # Publish missing files first. Back up and replace restored settings in
    # the same recoverable transaction as a normal upgrade, with readiness last.
    changes = {}
    for source in sorted(stage.rglob('*')):
        relative = source.relative_to(stage).as_posix()
        if relative == READY:
            continue
        target = checked(user, relative)
        if source.is_dir():
            target.mkdir(exist_ok=True)
        elif not target.exists():
            source.rename(target)
        elif target.is_file() and relative in (QT_CONFIG, layout_migration.CONFIG, NOTEBOOK):
            current = target.read_bytes()
            new = restored_settings(relative, current, source.read_bytes())
            if new != current:
                changes[relative] = new
        elif not target.is_file() or target.read_bytes() != source.read_bytes():
            raise ValueError('Existing file conflicts with first-time setup: ' + relative)
    changes[READY] = (stage / READY).read_bytes()
    publish(user, changes)


def notebook_defaults():
    settings = json.loads((RESOURCES/'defaults/notebook.json').read_text())
    settings['source_archive'] = 'setup/original/romfs/layout/Joker.Main.Play.SubMenu.gar'
    settings['fade_source'] = 'setup/original/romfs/layout/Joker.gar'
    return (json.dumps(settings, indent=2)+'\n').encode()


def apply_player_defaults(stage):
    """Apply F3 choices to the unpublished first-run profile."""
    defaults = layout_migration.player_defaults()
    if defaults['presentation']:
        path = stage / layout_migration.CONFIG
        presentation = json.loads(path.read_text())
        presentation.update(defaults['presentation'])
        path.write_text(json.dumps(presentation, indent=2) + '\n')
    if defaults['frontend']:
        path = stage / 'config/qt-config.ini'
        config = configparser.ConfigParser(interpolation=None)
        config.read(path)
        for setting, value in defaults['frontend'].items():
            section, key = setting.split('/')
            if not config.has_section(section):
                config.add_section(section)
            config[section][key] = json.dumps(value)
            config[section][key + '\\default'] = 'false'
        with path.open('w') as stream:
            config.write(stream, space_around_delimiters=False)


def setup(root, restoration, selected_rom=None, copy_game=True, restored=False):
    rom = selected_rom or root/'game/mm3d.cci'
    layout_policy = layout_migration.policy(RESOURCES)
    revision = validate(rom)
    title = revision['program_id']
    region = {'0004000000125600': 'eu', '00040000000D6E00': 'jp', '0004000000125500': 'us'}[title]
    output = root/'user'
    if output.exists() and not restored: raise ValueError('user directory already exists; refusing to replace settings or saves')
    destination = root/'game/mm3d.cci'
    if copy_game and destination.exists() and destination.resolve() != rom.resolve():
        if validate(destination)['main_partition_sha256'] != revision['main_partition_sha256']:
            raise ValueError('The existing game copy is from another region. Use a separate folder.')
    stage = Path(tempfile.mkdtemp(prefix='.mm3d-setup-',dir=root))
    installed_rom = False
    try:
        original = stage/'setup/original'
        extract(rom, original, region)
        mod_root=stage/'load/mods'/title
        build(original,restoration,mod_root)
        write(stage, layout_migration.BASELINE, layout_migration.baseline(layout_policy))
        (stage/'load/textures'/title).mkdir(parents=True)
        shutil.copytree(RESOURCES/'defaults',stage/'config/mm3d-local')
        write(stage, 'config/qt-config.ini', b'[Layout]\nlayout_option=1\nlayout_option\\default=false\n[Renderer]\nuse_hw_shader=false\nuse_hw_shader\\default=false\nasync_shader_compilation=false\nasync_shader_compilation\\default=false\nuse_vsync=true\nuse_vsync\\default=true\nresolution_factor=4\nresolution_factor\\default=false\ngraphics_api=2\ngraphics_api\\default=false\n')
        apply_player_defaults(stage)
        (stage/'config/mm3d-local/notebook.json').write_bytes(notebook_defaults())
        (stage/'setup/ready.json').write_text(json.dumps({'version':1,'resource_version':RESOURCE_VERSION,'layout_version':layout_migration.VERSION,'rom_sha256':revision['main_partition_sha256']})+'\n')
        if copy_game and not destination.exists():
            shutil.copyfile(rom, stage/'game-copy.cci')
            if validate(stage/'game-copy.cci')['main_partition_sha256'] != revision['main_partition_sha256']:
                raise ValueError('Game changed during setup')
            destination.parent.mkdir(parents=True, exist_ok=True)
            # Exclusive creation prevents an overlapping setup from replacing a ROM.
            with destination.open('xb') as target:
                installed_rom = True
                with (stage/'game-copy.cci').open('rb') as source:
                    shutil.copyfileobj(source, target)
            (stage/'game-copy.cci').unlink()
        if restored:
            publish_restored(stage, output)
        else:
            stage.rename(output)
    except BaseException:
        if installed_rom:
            destination.unlink(missing_ok=True)
        raise
    finally:
        if stage.exists(): shutil.rmtree(stage)
    return output


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,required=True)
    p.add_argument('--restoration',type=Path,required=True)
    a=p.parse_args()
    try: print('Prepared:',setup(a.root,a.restoration))
    except (ValueError,OSError) as error: p.exit(1,str(error)+'\n')
