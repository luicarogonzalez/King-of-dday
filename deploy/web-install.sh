#!/bin/bash
# The web page and its two pieces of nginx, on the production machine. deploy/deploy-web.ps1 uploads it and runs it:
#   sudo bash web-install.sh <folder with dist/, web.conf and api.conf>
# If nginx does not accept the result, everything of nginx goes back to what it was.
set -e
new=$1; www=${WWW:-/var/www/kings-of-normandy}; etc=${ETC:-/etc/nginx}; site=$etc/sites-available/vrx-web; keep=$(mktemp -d)
[ -f "$new/dist/index.html" ] && [ -f "$new/web.conf" ] && [ -f "$new/api.conf" ] || { echo "there is no page in $new"; exit 1; }

# the files first and the page that names them last; the old ones stay a month
mkdir -p "$www/assets"
cp -r "$new/dist/assets/." "$www/assets/"
for f in "$new"/dist/*; do [ -f "$f" ] && [ "$(basename "$f")" != index.html ] && cp "$f" "$www/"; done
cp "$new/dist/index.html" "$www/index.html.new"; mv "$www/index.html.new" "$www/index.html"
find "$www/assets" -type f -mtime +30 | while read -r f; do [ -f "$new/dist/assets/$(basename "$f")" ] || rm -f "$f"; done
chmod -R a+rX "$www"

mkdir -p "$etc/quake2.cl.d" "$etc/api.quake2.cl.d"
cp -p "$site" "$keep/site"
for d in quake2.cl.d api.quake2.cl.d; do [ -f "$etc/$d/kings-of-normandy.conf" ] && cp -p "$etc/$d/kings-of-normandy.conf" "$keep/$d"; done
cp "$new/web.conf" "$etc/quake2.cl.d/kings-of-normandy.conf"
cp "$new/api.conf" "$etc/api.quake2.cl.d/kings-of-normandy.conf"
chmod 644 "$etc"/*quake2.cl.d/kings-of-normandy.conf
# the site takes what there is in those two folders: once
grep -q "$etc/quake2.cl.d/" "$site" || sed -i "s#^\( *\)server_name quake2\.cl .*#&\n\1include $etc/quake2.cl.d/*.conf;#" "$site"
grep -q "$etc/api.quake2.cl.d/" "$site" || sed -i "s#^\( *\)server_name api\.quake2\.cl .*#&\n\1include $etc/api.quake2.cl.d/*.conf;#" "$site"

if [ "$(grep -c "quake2.cl.d/\*.conf;" "$site")" = 2 ] && nginx -t; then
	${RELOAD:-systemctl reload nginx}
	echo "web page ready in $www"
else
	cp -p "$keep/site" "$site"
	for d in quake2.cl.d api.quake2.cl.d; do if [ -f "$keep/$d" ]; then cp -p "$keep/$d" "$etc/$d/kings-of-normandy.conf"; else rm -f "$etc/$d/kings-of-normandy.conf"; fi; done
	echo "ERROR: nginx does not accept it: its files are as they were"; exit 1
fi
