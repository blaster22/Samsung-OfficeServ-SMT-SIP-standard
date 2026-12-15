#!/bin/sh
# Avvio del pannello incorporato nell'immagine del Samsung SMT-i5210S.
set -e
umask 077
PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH

source_dir=/usr/share/smt-admin
store=/configs/smt-admin-web
revision=firmware-5210s-2
if [ -s "$source_dir/panel-version" ]; then
    revision=$(cat "$source_dir/panel-version")
fi

mkdir -p "$store/www/cgi-bin"
if [ "$(cat "$store/firmware-version" 2>/dev/null)" != "$revision" ]; then
    for path in smt-httpd panel.awk start.sh www/cgi-bin/index.cgi; do
        cp -p "$source_dir/$path" "$store/$path.next"
        mv "$store/$path.next" "$store/$path"
    done
    echo "$revision" > "$store/firmware-version.next"
    mv "$store/firmware-version.next" "$store/firmware-version"
fi

if [ ! -e "$store/keys.xml" ]; then
    extension=$(awk -F= '/^LineNumber=[0-9]+$/ { print $2; exit }' /configs/sip/line_0.conf 2>/dev/null || true)
    if [ -n "$extension" ]; then
        profile="/configs/sip/$extension-keys.xml"
        if [ -r "$profile" ] && grep -q '<KeyProfile' "$profile"; then
            cp "$profile" "$store/keys.xml.next"
            mv "$store/keys.xml.next" "$store/keys.xml"
        fi
    fi
fi

port=auto
if [ -r "$store/porta" ]; then
    preferred=$(cat "$store/porta")
    case "$preferred" in 80|8080|8091) port=$preferred ;; esac
fi

attempt=0
while [ "$attempt" -lt 24 ]; do
    if /bin/sh "$store/start.sh" "$port"; then
        echo 'Pannello avviato dal firmware.'
        exit 0
    fi
    attempt=$(expr "$attempt" + 1)
    sleep 5
done
echo 'Pannello non avviato nei primi due minuti.' >&2
exit 1
