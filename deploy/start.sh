#!/bin/bash
# Kings of Normandy server in screen session "dday" (prod: /home/l/ddayserver/start.sh; user l's crontab runs it @reboot and
# deploy/deploy-server.ps1 after an upload).
cd "$(dirname "$0")" || exit 1
for i in $(seq 1 30); do pg_isready -q -h localhost && break; sleep 2; done
bash ./stop.sh
[ -f /tmp/dday.log ] && mv -f /tmp/dday.log /tmp/dday.old.log
screen -dmS dday -L -Logfile /tmp/dday.log bash "$PWD/run.sh"
