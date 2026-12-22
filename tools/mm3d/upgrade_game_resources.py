"""Versioned, resumable upgrade of owned resources; preserves saves and backs up replaced settings."""
import contextlib
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile
import uuid
import layout_migration
import clock_tower

# Recovery-only path: old interrupted journals may contain this retired asset.
LEGACY_SKY = 'setup/file_select_sky.rgba'
RESOURCE_VERSION = 4
TITLE = '0004000000125500'
MESSAGE_NAMES = ('use.gmsg', 'usf.gmsg', 'uss.gmsg')
# Outputs verified against the compiled English/French/Spanish dialogue storage.
MESSAGE_HASHES = {'use.gmsg': '9ccf0e98960d76b7fb0c72be313a05a9403ddd948444959e49e21d55e5e23fe4', 'usf.gmsg': '651ce22f1687bf70065546aad86e9312307228ed5bf926afc0434633067260de', 'uss.gmsg': '71a6e0a15f43441f6f0076d7f61e98595892af6f48fc23a580b0c34a675b30e2'}
MESSAGE_PATHS = tuple('load/mods/'+TITLE+'/romfs/message/us/'+n for n in MESSAGE_NAMES)
JP_TITLE = '00040000000D6E00'
JP_MESSAGE_HASHES = {'jpj.gmsg': 'a6c02148534fcf0ce8f49b6f548ef5dd8f197c228470a7f1ddb65421904a96f3'}
JP_FOUR_LINE_SONG = '3ad56c7d3ec9b1b68140e678f53cd72175cfcd27d29994e32ea1cb06a9e878b7'
JP_MESSAGE_PATHS = ('load/mods/'+JP_TITLE+'/romfs/message/jp/jpj.gmsg',)
EU_TITLE = '0004000000125600'
EU_MESSAGE_HASHES = {
    'eue.gmsg': '75d51a208dbf80b06f6a0748d1d9be9a01c5cdc31bf893195a5cf23e54395080',
    'euf.gmsg': '3d011821fd47fffd1dbbffdad2220b49ceb4c028e119d60c5cb223844011cd24',
    'eus.gmsg': '92f0da481848e619b8b563087d7e871cc021b7a3fe054a7ecefa776ea949b52c',
    'eug.gmsg': 'd367b851964ada11922ba6d68a9eec7fd4dc4c4ca8ea3a5a9445fa2fdb2270f6',
    'eui.gmsg': 'ca26e4521de676cfc145e4dd1e4f7d9935382893148527a6b94ab1d95d150782',
}
EU_MESSAGE_PATHS = tuple('load/mods/'+EU_TITLE+'/romfs/message/eu/'+n for n in EU_MESSAGE_HASHES)
# Previously generated dialogue archives, before the remake ending sign-off.
PRE_CREDIT_HASHES = {
    'eue.gmsg': 'bd613025de1a45d073d2d71207dd042159b336381534d6269e9e7669e00f9d71',
    'euf.gmsg': 'a7de0529ae6332b5d1970b12df6c07397abd7304991746d2a9013e58e867adca',
    'eug.gmsg': 'e1e6004d1ac735e188f67293ac05d5cf255839d903678a1c2b256a1a0715308b',
    'eui.gmsg': '4279fd25cbfe98e213054fa0751f0b2060aaaf29f77c8190cb99cd81c3bb82b0',
    'eus.gmsg': 'c647fd64ef57ca654444e76d374f4a8402d8102e66de452243d21f401766cffe',
    'use.gmsg': '70bd72f961a6ff168604249b4c76f893f1cad6fbd9da0290e85f49cd319a1314',
    'usf.gmsg': 'b848188634a5bf6c9f2cd837102420dbe0a3275d7fd17bbe0057e8dcbd173a77',
    'uss.gmsg': '3310a03cf6d67a4ce7c054d7fff2b31fd309fcf966e91610f83ffdd92281a688',
}
# Notebook appearance uses a separate profile.
NOTEBOOK = 'config/mm3d-local/notebook.json'
QT_CONFIG = 'config/qt-config.ini'
READY = 'setup/ready.json'
PENDING = 'setup/resource-upgrade-pending'
RETIRED = frozenset('config/mm3d-local/'+p for p in (
    'hud/clock.json','hud/hearts.json','hud/hide_hud_signal.json','hud/loading.json',
    'notebook/event-notes-desc.json','notebook/event_notes_signal.json','notebook/notebook_bottom_bar.json',
    'notebook/notebook_events_context.json','notebook/notebook_open_signal.json',
    'title-screen/copyright.json','title-screen/press_start.json','title-screen/title_logo.json',
    'title-screen/title_logo_1.json','title-screen/version.json'))
SCENES = tuple('romfs/scenes/' + name for name in (clock_tower.SCENE, clock_tower.ROOM))
SCENE_PATHS = tuple(f'load/mods/{title}/{scene}' for title in (TITLE, EU_TITLE, JP_TITLE) for scene in SCENES)
ALLOWED = frozenset((*SCENE_PATHS, *MESSAGE_PATHS, *EU_MESSAGE_PATHS, *JP_MESSAGE_PATHS, NOTEBOOK, QT_CONFIG, READY, layout_migration.CONFIG, layout_migration.BASELINE, LEGACY_SKY, *RETIRED))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def checked(user, relative):
    # Reject even internal symlinks: installation ownership must be unambiguous.
    if user.is_symlink() or not user.is_dir():
        raise ValueError('The user folder must be a real directory; it was not changed.')
    path = user
    for part in relative.split('/'):
        if part in ('', '.', '..') or '\\' in part or ':' in part:
            raise ValueError('Invalid upgrade path')
        path = path/part
        if path.is_symlink():
            raise ValueError('Upgrade refuses a symbolic link: '+relative)
    return path


def flush_directory(path):
    if os.name != 'nt':
        fd = os.open(path, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix='.dekui-write-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, path)
        flush_directory(path.parent)
    finally:
        Path(name).unlink(missing_ok=True)


@contextlib.contextmanager
def locked(user):
    path = checked(user, 'setup/resource-upgrade.lock')
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('a+b') as stream:
        if os.name == 'nt':
            import msvcrt
            if path.stat().st_size == 0:
                stream.write(b'0'); stream.flush()
            stream.seek(0)
            # Nonblocking: another startup must not launch against partial data.
            try:
                msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
            except OSError as error:
                raise ValueError('Another Dekui resource upgrade is running. Close it and retry.') from error
        else:
            import fcntl
            try:
                fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError as error:
                raise ValueError('Another Dekui resource upgrade is running. Close it and retry.') from error
        try:
            yield
        finally:
            if os.name == 'nt':
                stream.seek(0); msvcrt.locking(stream.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                fcntl.flock(stream, fcntl.LOCK_UN)


def resume(user):
    pending = checked(user, PENDING)
    if not pending.exists():
        return
    journal = json.loads(checked(user, PENDING+'/journal.json').read_bytes())
    if journal.get('version') not in (2, 3, RESOURCE_VERSION) or journal.get('root') != str(user.resolve()):
        raise ValueError('An interrupted upgrade belongs to a different location/version. Restore the folder to its previous location and retry; backups were retained.')
    entries = journal.get('files', [])
    names = [row['path'] for row in entries]
    if not names or len(names) != len(set(names)) or not set(names) <= ALLOWED or names[-1] != READY:
        raise ValueError('Invalid upgrade journal; backups were retained.')
    # Preflight EVERY entry before writing any. A retry permits only old/new bytes.
    prepared = []
    for row in entries:
        name = row['path']
        target = checked(user, name)
        new = checked(user, PENDING+'/new/'+name).read_bytes() if row['new'] is not None else None
        if new is None and name not in RETIRED:
            raise ValueError('Upgrade refuses to remove a non-legacy file')
        if new is not None and digest(new) != row['new']:
            raise ValueError('Staged upgrade checksum mismatch; backups were retained: '+name)
        if row['old'] is not None:
            old = checked(user, PENDING+'/backup/'+name).read_bytes()
            if digest(old) != row['old']:
                raise ValueError('Upgrade backup checksum mismatch: '+name)
        current = digest(target.read_bytes()) if target.exists() else None
        if current not in (row['old'], row['new']):
            raise ValueError('File changed during upgrade; refusing to overwrite: '+name)
        prepared.append((target, new))
    for target, new in prepared:
        if new is None:
            target.unlink(missing_ok=True)
            flush_directory(target.parent)
        elif not target.exists() or target.read_bytes() != new:
            atomic_write(target, new)
    # Ready marker is written last, and startup also checks pending is gone.
    backup = pending.parent/('resource-upgrade-backup-'+uuid.uuid4().hex)
    pending.rename(backup)
    flush_directory(backup.parent)


def publish(user, changes):
    # Create complete durable backups and staged data before changing live files.
    stage = Path(tempfile.mkdtemp(prefix='.resource-upgrade-', dir=user/'setup'))
    try:
        entries = []
        for name, new in changes.items():
            if name not in ALLOWED:
                raise ValueError('Upgrade attempted an unowned path: '+name)
            target = checked(user, name)
            old = target.read_bytes() if target.exists() else None
            if old is not None:
                atomic_write(stage/'backup'/name, old)
            if new is None and name not in RETIRED:
                raise ValueError('Upgrade refuses to remove a non-legacy file')
            if new is not None:
                atomic_write(stage/'new'/name, new)
            entries.append({'path': name, 'old': digest(old) if old is not None else None,
                            'new': digest(new) if new is not None else None})
        if not entries or entries[-1]['path'] != READY:
            raise ValueError('Upgrade must publish readiness last')
        atomic_write(stage/'journal.json', (json.dumps({'version': RESOURCE_VERSION,
                     'root': str(user.resolve()), 'files': entries}, indent=2)+'\n').encode())
        pending = checked(user, PENDING)
        if pending.exists():
            raise ValueError('An upgrade is already pending')
        stage.rename(pending)
        flush_directory(pending.parent)
    finally:
        if stage.exists():
            shutil.rmtree(stage)
    resume(user)


def upgrade(root, rom, restoration):
    # Imports here avoid a setup/upgrader import cycle.
    from setup_game_folder import validate, extract, RESOURCES
    from build_release_assets import build
    user = root/'user'
    with locked(user):
        revision = validate(rom)
        expected_rom = revision['main_partition_sha256']
        region, hashes, paths = {
            TITLE: ('us', MESSAGE_HASHES, MESSAGE_PATHS),
            EU_TITLE: ('eu', EU_MESSAGE_HASHES, EU_MESSAGE_PATHS),
            JP_TITLE: ('jp', JP_MESSAGE_HASHES, JP_MESSAGE_PATHS),
        }[revision['program_id']]
        ready = json.loads(checked(user, READY).read_bytes())
        if ready.get('version') != 1 or ready.get('rom_sha256') != expected_rom:
            raise ValueError('Unrecognized game setup. Existing user data was not replaced.')
        version = ready.get('resource_version', 1)
        if type(version) is not int or not 1 <= version <= RESOURCE_VERSION:
            raise ValueError('Unsupported resource version; refusing to downgrade or replace user data.')
        layout_policy = layout_migration.policy(RESOURCES)
        for key, maximum in (('layout_version', layout_migration.VERSION),):
            v = ready.get(key, 0)
            if type(v) is not int or not 0 <= v <= maximum:
                raise ValueError('Unsupported '+key+'; refusing to downgrade user data')
        resume(user)
        ready = json.loads(checked(user, READY).read_bytes())
        changes = {}
        previous_layout_version = ready.get('layout_version', 0)
        if previous_layout_version < layout_migration.VERSION:
            config = checked(user, layout_migration.CONFIG)
            player_defaults = layout_migration.player_defaults()
            defaults = {**layout_policy['current'], **player_defaults['presentation']}
            old = config.read_bytes() if config.exists() else b'{"version":1}'
            new = layout_migration.migrate(old, defaults, previous_layout_version)
            if new != old or not config.exists():
                changes[layout_migration.CONFIG] = new
            changes[layout_migration.BASELINE] = layout_migration.baseline(layout_policy)
            if previous_layout_version < 8:
                from setup_game_folder import notebook_defaults, reset_player_volume
                qt = checked(user, QT_CONFIG)
                old_qt = qt.read_bytes() if qt.exists() else b''
                new_qt = reset_player_volume(old_qt, player_defaults['frontend'])
                if new_qt != old_qt:
                    changes[QT_CONFIG] = new_qt
                notebook = checked(user, NOTEBOOK)
                new_notebook = notebook_defaults()
                if not notebook.exists() or notebook.read_bytes() != new_notebook:
                    changes[NOTEBOOK] = new_notebook
            if previous_layout_version < 3:
                for relative, sha in layout_policy['retired_profiles'].items():
                    target = checked(user, relative)
                    if target.is_file() and digest(target.read_bytes().replace(b'\r\n', b'\n')) == sha:
                        changes[relative] = None  # Exact disabled stock profiles only; backed up first.
            ready['layout_version'] = layout_migration.VERSION
        scene_prefix = 'load/mods/' + revision['program_id'] + '/'
        missing = any(not checked(user, p).is_file() for p in
                      (*paths, *(scene_prefix + scene for scene in SCENES)))
        # Only the Japanese preview shipped the four-line Double Time question.
        old_jp = region == 'jp' and not missing and digest(checked(user, paths[0]).read_bytes()) == JP_FOUR_LINE_SONG
        if ready.get('resource_version', 1) < RESOURCE_VERSION or missing or old_jp:
            with tempfile.TemporaryDirectory(prefix='.resource-build-', dir=user/'setup') as tmp:
                stage = Path(tmp)
                extract(rom, stage/'original', region)
                build(stage/'original', restoration, stage/'mods')
                # build() has already verified the generated scenes against the manifest.
                for scene in SCENES:
                    new = (stage/'mods'/scene).read_bytes()
                    relative = scene_prefix + scene
                    target = checked(user, relative)
                    current = target.read_bytes() if target.exists() else None
                    if current == new:
                        continue
                    if current is not None and current != (stage/'original'/scene).read_bytes():
                        raise ValueError('Custom Clock Tower scene conflicts with this update: '+str(target))
                    changes[relative] = new
                for name, relative in zip(hashes, paths):
                    new = (stage/'mods/romfs/message'/region/name).read_bytes()
                    if digest(new) != hashes[name]:
                        raise ValueError('Generated dialogue checksum mismatch: '+name)
                    original = (stage/'original/romfs/message'/region/name).read_bytes()
                    target = checked(user, relative)
                    current = target.read_bytes() if target.exists() else None
                    previous = JP_FOUR_LINE_SONG if region == 'jp' else PRE_CREDIT_HASHES[name]
                    if current is not None and current not in (original, new) and digest(current) != previous:
                        raise ValueError('Custom dialogue resource conflicts with this update: '+str(target)+'. Back it up and move that file out of the mods folder, then retry. Saves and settings were not replaced.')
                    changes[relative] = new
        else:
            for name, relative in zip(hashes, paths):
                if digest(checked(user, relative).read_bytes()) != hashes[name]:
                    raise ValueError('Installed dialogue is modified or damaged: '+relative+'. Back up and move that file out of the mods folder, then retry. It was not overwritten.')
        if changes:
            ready['resource_version'] = RESOURCE_VERSION
            changes.pop(READY, None)  # Readiness must be the final transaction entry.
            changes[READY] = (json.dumps(ready, indent=2)+'\n').encode()
            publish(user, changes)
