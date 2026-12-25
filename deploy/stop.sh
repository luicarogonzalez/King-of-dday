#!/bin/bash
# Stops the Kings of Normandy server and waits for it: on SIGTERM the game leaves everybody's progress saved.
cd "$(dirname "$0")" || exit 1
pgrep -x ddayded > /dev/null || { screen -S dday -X quit > /dev/null 2>&1; rm -f stopping; exit 0; }
touch stopping
pkill -TERM -x ddayded
for i in $(seq 1 20); do pgrep -x ddayded > /dev/null || { sleep 1; exit 0; }; sleep 1; done
echo "ddayded did not stop"
exit 1
