import plistlib
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import package_macos


class MacPackageTests(unittest.TestCase):
    def test_actual_setup_payload_without_local_assets(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);app=root/'build/bundle/input.app'
            license_path=root/'build/externals/MoltenVK/LICENSE'
            license_path.parent.mkdir(parents=True)
            license_path.write_text('MoltenVK license fixture')
            for name in ('MacOS/azahar','PlugIns/platforms/libqcocoa.dylib'):
                p=app/'Contents'/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(b'fixture')
            (app/'Contents/Info.plist').write_bytes(plistlib.dumps({}))
            captured=root/'captured'
            def run(args,**kwargs):
                if args[0]=='ditto':shutil.copytree(Path(args[-2]),captured)
                elif args[0]!='codesign':raise AssertionError(args)
            with patch.object(package_macos,'verify_dependencies'),patch.object(package_macos,'install'),patch.object(package_macos.subprocess,'run',side_effect=run):
                package_macos.package(app,root/'out.zip',root/'python.tar.gz')
            subprocess.run([sys.executable,'-E','-s',str(captured/'tools/mm3d/package_setup_check.py')],check=True,capture_output=True)
            self.assertEqual((captured/'recomplauncher.json').read_bytes(), (package_macos.ROOT/'recomplauncher.json').read_bytes())
            info = plistlib.loads((captured/'Dekui.app/Contents/Info.plist').read_bytes())
            release = package_macos.version().split('-', 1)[0]
            self.assertEqual(info['CFBundleShortVersionString'], release)
            self.assertEqual(info['CFBundleVersion'], release)
            self.assertFalse((captured/'user').exists())
            self.assertEqual((captured/'licenses/MoltenVK/LICENSE').read_bytes(),license_path.read_bytes())
            self.assertFalse(list(captured.rglob('*.rgba')))
