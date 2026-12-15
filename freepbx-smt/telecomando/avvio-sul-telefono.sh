#!/bin/sh
# Called by the Samsung userland startup script.
PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH
umask 077

store=/usr/share/smt-remote
[ -x "$store/agent" ] || exit 0
read -r model < "$store/model" || exit 1
/bin/sh "$store/migra.sh"
attempt=0
while [ "$attempt" -lt 60 ]; do
    ip=$(/sbin/ifconfig -a | awk '
        /^esw0[ \t]|^eth0[ \t]/ { serving=1; next }
        /^[^ \t]/ { serving=0 }
        serving && /inet addr:/ {
            address=$0
            sub(/^.*inet addr:/,"",address)
            sub(/[ \t].*$/,"",address)
            if (address ~ /^[0-9.]+$/ && address!="0.0.0.0") { print address; exit }
        }')
    [ -n "$ip" ] && exec "$store/agent" "$ip" "$model"
    attempt=$(expr "$attempt" + 1)
    sleep 2
done
exit 1
