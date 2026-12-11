#!/usr/bin/env python3
"""Allowlisted Linux package; never copies local user data or installed mod directories."""
from bundle_restoration import copy_restoration
import argparse
from layout_migration import policy as verify_layout_policy
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ('graphical_setup.py','setup_game_folder.py','probe_rom.py','build_release_assets.py',
           'release_setup.py','restore_action_flips.py','stop_map_slides.py','clock_tower.py',
           'classic_owl_text.py','classic_localized_text.py','single_screen_text.py',
           'double_prices.py','european_dialogue.py','localized_prices.py','upgrade_game_resources.py','layout_migration.py','package_setup_check.py','player-defaults.json')


def stage_payload(root):
    """Stage the same verified setup files beside AppRun and in the portable archive."""
    verify_layout_policy(ROOT / 'resources/mm3d')
    shutil.copy2(ROOT / 'recomplauncher.json', root / 'recomplauncher.json')
    shutil.copy2(ROOT/'resources/mm3d/release-docs/README.md',root/'README.md')
    for name in ('CHANGELOG.md','CREDITS.md','KNOWN_ISSUES.md', 'INSTALL.md'):
        shutil.copy2(ROOT/'resources/mm3d/release-docs'/name, root/name)
    scripts=root/'tools/mm3d';scripts.mkdir(parents=True,exist_ok=True)
    for name in SCRIPTS: shutil.copy2(ROOT/'tools/mm3d'/name,scripts/name)
    for name in ('supported-rom.json','setup-fingerprints.json','layout-migration.json'):
        target=root/'resources/mm3d'/name;target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(ROOT/'resources/mm3d'/name,target)
    for owned in ('defaults', 'project-restoration'):
        directory = root / 'resources/mm3d' / owned
        if directory.exists():
            shutil.rmtree(directory)
    shutil.copytree(ROOT/'resources/mm3d/defaults',root/'resources/mm3d/defaults')
    shutil.copytree(ROOT/'resources/mm3d/text',root/'resources/mm3d/text',dirs_exist_ok=True)
    copy_restoration(ROOT, root / 'resources/mm3d/project-restoration')
    shutil.copy2(ROOT/'license.txt',root/'LICENSE.txt')
    notices=root/'licenses';notices.mkdir(exist_ok=True)
    # Include dependency license texts, never dependency source data/assets.
    for p in sorted((ROOT/'externals').rglob('*')):
        if p.is_file() and p.name.lower().startswith(('license','copying','copyright')) and p.stat().st_size<2_000_000:
            target=notices/p.relative_to(ROOT/'externals');target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,target)


def package(appimage, output):
    if output.exists(): raise ValueError('Refusing to overwrite package')
    with tempfile.TemporaryDirectory() as tmp:
        # Only run this on the AppImage just built by Dekui's release job.
        subprocess.run([str(appimage.resolve()), '--appimage-extract'], cwd=tmp,
                       stdout=subprocess.DEVNULL, check=True)
        root = Path(tmp) / 'squashfs-root'
        if (root/'recomplauncher.json').read_bytes() != (ROOT/'recomplauncher.json').read_bytes():
            raise ValueError('AppImage contains the wrong RecompLauncher manifest')
        output.parent.mkdir(parents=True, exist_ok=True)
        with tarfile.open(output, 'w:gz') as archive:
            archive.add(root, arcname='dekui')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('appimage', type=Path, nargs='?')
    parser.add_argument('output', type=Path, nargs='?')
    parser.add_argument('--appdir', type=Path)
    args = parser.parse_args()
    if args.appdir and not args.appimage and not args.output:
        if not (args.appdir / 'AppRun').exists():
            parser.error('Expected a deployed AppDir containing AppRun')
        stage_payload(args.appdir)
    elif args.appimage and args.output and not args.appdir:
        package(args.appimage, args.output)
    else:
        parser.error('Supply APPIMAGE OUTPUT or --appdir DIRECTORY')
