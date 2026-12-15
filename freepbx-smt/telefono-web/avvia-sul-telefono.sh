#!/bin/sh
# Avvio manuale del pannello installato in /configs/smt-admin-web.
set -e
umask 077
store=/configs/smt-admin-web
app=/var/tmp/smt-admin

network=$(ifconfig 2>/dev/null | awk '
    /^[^ \t]/ { iface=$1; mac="" }
    { for (i=1; i<NF; i++) if ($i=="HWaddr" || $i=="ether") mac=$(i+1) }
    /inet addr:/ {
        split($2, pieces, ":"); address=pieces[2]
        if (iface!="lo" && address !~ /^127\./ && length(address)) {
            data=address " " iface " " mac
            if (iface==wanted) { print data; found=1; exit }
            if (!length(first)) first=data
        }
    }
    END { if (!found && length(first)) print first }
' wanted="$(awk '$2=="00000000" { print $1; exit }' /proc/net/route)")
ip=${network%% *}
case "$ip" in
    ''|*[!0-9.]*) echo 'Indirizzo IPv4 non disponibile.'; exit 1 ;;
esac
interface_mac=${network#* }
interface=${interface_mac%% *}
mac=${interface_mac#* }
case "$interface" in
    ''|*[!A-Za-z0-9_.-]*) ;;
    *) if [ -r "/sys/class/net/$interface/address" ]; then
           mac=$(cat "/sys/class/net/$interface/address")
       fi ;;
esac

url() {
    if [ "$1" = 80 ]; then echo "http://$ip/"
    else echo "http://$ip:$1/"; fi
}

port_in_use() {
    hex=$(awk -v port="$1" 'BEGIN { printf ":%04X", port }')
    awk -v suffix="$hex" 'NR > 1 && $4=="0A" && $2 ~ (suffix "$") { found=1 } END { exit !found }' /proc/net/tcp
}

active=$(ps | awk '$5=="/var/tmp/smt-admin/smt-httpd" && $7 ~ /^(80|8080|8091)$/ { print $7; exit }')
if [ -n "$active" ] && port_in_use "$active"; then
    url "$active"
    exit 0
fi

if [ "$#" -gt 1 ]; then echo 'Specificare una sola porta.'; exit 1; fi
case "${1:-auto}" in
    auto)
        port=
        for candidate in 80 8080 8091; do
            if ! port_in_use "$candidate"; then port=$candidate; break; fi
        done
        [ -n "$port" ] || { echo 'Nessuna porta disponibile per il pannello.'; exit 1; }
        ;;
    80|8080|8091)
        port=$1
        if port_in_use "$port"; then echo "Porta $port già in uso."; exit 1; fi
        ;;
    *) echo 'Porte del pannello: 80, 8080 e 8091.'; exit 1 ;;
esac

mkdir -p "$app/www/cgi-bin"
echo "$mac" > "$app/lan-mac.next"
mv "$app/lan-mac.next" "$app/lan-mac"
if [ ! -e "$store/auth" ]; then
    # Credenziale iniziale admin:admin in Base64, letta dal server HTTP.
    echo 'YWRtaW46YWRtaW4=' > "$store/auth"
fi
if [ ! -e "$store/keys.xml" ]; then
    cat > "$store/keys.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8"?>
<KeyProfile>
  <programmable_button>
    <display charset="utf-8" />
  </programmable_button>
</KeyProfile>
XML
fi
if [ ! -s "$store/csrf" ]; then
    seed=$(cat /proc/sys/kernel/random/uuid 2>/dev/null) ||
        { echo 'Token CSRF assente. Caricare il file csrf nel pacchetto.'; exit 1; }
    echo "$seed" > "$store/csrf"
fi
for path in smt-httpd panel.awk keys.xml csrf www/cgi-bin/index.cgi; do
    cp -p "$store/$path" "$app/$path.next"
    mv "$app/$path.next" "$app/$path"
done
chmod 700 "$app/smt-httpd" "$app/www/cgi-bin/index.cgi"
chmod 600 "$store/auth" "$app/csrf"
"$app/smt-httpd" "$ip" "$port" </dev/null >/dev/null 2>&1
url "$port"
