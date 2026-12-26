"""Packs a version of the client: python release.py <version>
Leaves the two zips, latest.json and launcher.json (what the launcher of quake2.cl says and downloads for this game) in
D:\\2022\\dday-release\\<version>. Afterwards, with the owner's OK: deploy/deploy-client.ps1 -Version <version>"""
import json, os, subprocess, sys
version = sys.argv[1]; here = os.path.dirname(os.path.abspath(__file__)); out = r'D:\2022\dday-release' + '\\' + version
if '--card-only' not in sys.argv: subprocess.run([sys.executable, os.path.join(here, 'pack_release.py'), version, out], check=True)
i = json.load(open(os.path.join(out, 'latest.json'))); assert i['version'] == version
card = json.load(open(os.path.join(here, 'launcher.json'), encoding='utf-8')); bucket = 'https://storage.googleapis.com/quake2cl-downloads/dday/'
mb = lambda z: round(z['bytes'] / 1048576)
card.update(latestVersion=version, downloadUrl=bucket + i['full']['name'], updateUrl=bucket + i['update']['name'], downloadMb=mb(i['full']), updateMb=mb(i['update']),
	sha256=i['full']['sha256'], updateSha256=i['update']['sha256'])
json.dump(card, open(os.path.join(out, 'launcher.json'), 'w', encoding='utf-8', newline='\n'), indent=1, ensure_ascii=False); print('launcher.json of ' + version)
