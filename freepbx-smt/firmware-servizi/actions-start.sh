#!/bin/sh
# Start the built-in Action URL service after the LAN address is available.
PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH
umask 077

base=/usr/share/smt-actions
read -r model < "$base/model" || exit 1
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
    [ -n "$ip" ] && exec "$base/agent" "$ip" "$model" 5060
    attempt=$(expr "$attempt" + 1)
    sleep 2
done
exit 1
