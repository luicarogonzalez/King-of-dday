#!/bin/bash
# Kings of Normandy server loop (prod: /home/l/ddayserver/run.sh, inside screen "dday"). If the server dies it starts
# again 5 s later, and the time goes to crash.log. stop.sh ends the loop.
# The program is a copy of r1q2ded called ddayded: the deploy scripts of Vortex look for "r1q2ded" to stop theirs.
cd "$(dirname "$0")" || exit 1
rm -f stopping
while [ ! -e stopping ]; do
    ./ddayded +set dedicated 1 +set game dday +exec server.cfg
    code=$?
    [ -e stopping ] && break
    echo "$(date -u '+%F %T') UTC ddayded exited with code $code, restarting in 5 s" | tee -a crash.log
    sleep 5
done
rm -f stopping
