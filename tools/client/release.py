"""Packs a version of the client and writes its numbers in the API: python release.py <version>
Afterwards, with the owner's OK: deploy/deploy-client.ps1, and scripts/deploy/deploy-api.ps1 of the Vortex repository."""
import json, os, re, subprocess, sys
version = sys.argv[1]; out = r'D:\2022\dday-release' + '\\' + version; API = r'D:\2022\Vortex-master\vrx-api\src\routes\launcher.ts'
subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pack_release.py'), version, out], check=True)
i = json.load(open(os.path.join(out, 'latest.json'))); t = open(API, encoding='utf-8', newline='').read(); mb = lambda z: round(z['bytes'] / 1048576)
new = 'const DDAY = {\n  version: "%s",\n  downloadMb: %d,\n  updateMb: %d,\n  sha256: "%s",\n  updateSha256: "%s",\n};' % (version, mb(i['full']), mb(i['update']), i['full']['sha256'], i['update']['sha256'])
t, n = re.subn(r'const DDAY = \{.*?\n\};', lambda m: new, t, flags=re.S); assert n == 1
open(API, 'w', encoding='utf-8', newline='').write(t); print('launcher.ts has the numbers of ' + version)
