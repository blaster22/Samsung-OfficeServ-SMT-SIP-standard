#!/bin/sh
# Run from MAIN after the network drivers have loaded.
umask 077
PATH=/sbin:/bin:/usr/sbin:/usr/bin
LC_ALL=C
export PATH LC_ALL

assets=/usr/share/smt-yeastar
key_limit=24
if [ -r "$assets/key-limit" ]; then read -r key_limit < "$assets/key-limit"; fi
store=/configs/smt-admin-web
sip=/configs/sip
app=/var/tmp/smt-admin
work=/var/tmp/smt-yeastar
lock="$app/save.lock"
journal="$store/yeastar-rollback"
config="$store/yeastar.conf"
history="$store/yeastar-history"
received="$store/yeastar-received.xml"
edited="$store/yeastar-edited.xml"
queued="$store/yeastar-edit-apply"
trigger=${1:-boot}
mkdir -p "$store" "$app"
mkdir "$work" 2>/dev/null || exit 0
locked=
. "$assets/history.sh"
rm -f "$history_next"
history_measure || echo history-write-failed > "$app/yeastar-log-status"

setting() {
    awk -F= -v key="$1" '$1==key { print $2; exit }' "$config" 2>/dev/null
}

status() {
    echo "$1" > "$app/yeastar-status.next" &&
        mv "$app/yeastar-status.next" "$app/yeastar-status"
    log_event "$@"
}

target() {
    case "$1" in
        keys.xml) echo "$store/keys.xml" ;;
        yeastar-peer) echo "$store/yeastar-peer" ;;
        *) echo "$sip/$1" ;;
    esac
}

replace_file() {
    if cp "$1" "$2.yeastar-next" && chmod 600 "$2.yeastar-next" && mv "$2.yeastar-next" "$2"; then
        return 0
    fi
    rm -f "$2.yeastar-next"
    return 1
}

files="line_0.conf cm.conf sl.conf aom_0.conf keys.xml yeastar-peer"

restore_pending() {
    [ -f "$journal/pending" ] || return 0
    for file in $files; do
        dest=$(target "$file")
        if [ -f "$journal/missing-$file" ]; then
            rm -f "$dest" || return 1
        else
            cp -p "$journal/$file" "$dest.yeastar-next" &&
                mv "$dest.yeastar-next" "$dest" || return 1
        fi
    done
    rm -f "$journal/pending" "$journal/registration"
    sync
}

cleanup() {
    rm -f "$history_next"
    if [ "$locked" = yes ]; then
        restore_pending
        rm -r "$lock" 2>/dev/null
    fi
    for file in $files profile.xml provisioning-url conversion-log registration-target history-batch phonebook.conf phonebook-empty; do
        rm -f "$work/$file"
    done
    rm -r "$work" 2>/dev/null
}
trap cleanup 0
trap 'exit 1' 1 2 15

same_file() {
    [ -f "$2" ] &&
        awk 'FILENAME==ARGV[1] { lines[FNR]=$0; length1=FNR; next }
             { if (!(FNR in lines) || lines[FNR]!=$0) differs=1; length2=FNR }
             END { exit differs || length1!=length2 }' "$1" "$2"
}

lock_config() {
    if ! mkdir "$lock" 2>/dev/null; then return 1; fi
    locked=yes
    return 0
}

unlock_config() {
    rm -r "$lock" 2>/dev/null
    locked=
}

if [ -f "$journal/pending" ]; then
    lock_config || exit 1
    restore_pending || exit 1
    unlock_config
fi

# Yeastar directory -> Samsung system phonebook. Only changes and new
# failures reach the history, the hourly refresh is otherwise silent.
phonebook_refresh() {
    [ -r "$store/yeastar-phonebook" ] || return 0
    result=$("$assets/smt-yeastar" --phonebook "$store/yeastar-phonebook" "$store/yeastar-phonebook.cache")
    previous=$(cat "$app/yeastar-phonebook" 2>/dev/null)
    echo "$result" > "$app/yeastar-phonebook"
    case "$result" in
        updated\ *) log_event phonebook-updated "${result#updated }" ;;
        failed\ *) [ "$result" = "$previous" ] || log_event phonebook-failed "${result#failed }" ;;
    esac
}

# Back to manual mode: empty the system phonebook and forget the sources.
phonebook_clear() {
    [ -f "$store/yeastar-phonebook" ] || [ -f "$store/yeastar-phonebook.cache" ] || return 0
    echo "LdapServer=" > "$work/phonebook-empty"
    "$assets/smt-yeastar" --phonebook "$work/phonebook-empty" "" >/dev/null
    rm -f "$work/phonebook-empty" "$store/yeastar-phonebook" "$store/yeastar-phonebook.cache" "$app/yeastar-phonebook"
    log_event phonebook-cleared
}

if [ "$trigger" = phonebook ]; then
    if [ "$(setting Mode)" = manual ]; then
        phonebook_clear
        exit 0
    fi
    phonebook_refresh
    exit 0
fi

remote_server=
case "$trigger" in
    remote-reboot|remote-reprovision)
        [ "$(setting Mode)" != manual ] || exit 0
        if [ -e /var/up_cmd_exe ]; then log_event remote-busy; exit 0; fi
        if [ "$trigger" = remote-reboot ]; then
            lock_config || { log_event remote-busy; exit 0; }
            status remote-reboot
            sync
            /sbin/reboot
            exit 0
        fi
        remote_server=$(awk -F= '$1=="Server" { print $2; exit }' "$store/yeastar-peer" 2>/dev/null)
        [ -n "$remote_server" ] || exit 0
        log_event remote-reprovision
        rm -f "$store/yeastar-hold"
        ;;
esac

if [ -s "$journal/registration" ]; then
    expected=$(cat "$journal/registration")
    attempt=0
    while [ "$attempt" -lt 36 ]; do
        if awk -F= -v expected="$expected" '
            /^\[/ { section=$0; sub(/\r$/, "", section) }
            section=="[LINE_0]" { value=$2; gsub(/[ \t\r"]/, "", value) }
            section=="[LINE_0]" && $1 ~ /^REGSTATUS[ \t]*$/ { registered=(value=="REG") }
            section=="[LINE_0]" && $1 ~ /^CURREGSVRADDR[ \t]*$/ { correct=(value==expected) }
            END { exit !(registered && (correct || expected=="*")) }
        ' /var/tmp/cminfo 2>/dev/null; then
            rm -f "$journal/registration"
            sync
            status applied
            [ -f "$queued" ] || [ "$trigger" = remote-reprovision ] || exit 0
            break
        fi
        sleep 5
        attempt=$(expr "$attempt" + 1)
    done
    if [ -s "$journal/registration" ]; then
        lock_config || exit 1
        echo failed > "$store/yeastar-hold" &&
            echo pending > "$journal/pending" || exit 1
        sync
        restore_pending || exit 1
        response=$(awk -F= '
        /^\[/ { section=$0; sub(/\r$/, "", section) }
        section=="[LINE_0]" && $1 ~ /^REGRESPONSE[ \t]*$/ {
            value=$2; gsub(/[ \t\r"]/, "", value)
            if (value ~ /^[1-6][0-9][0-9]$/) print value
            exit
        }
    ' /var/tmp/cminfo 2>/dev/null)
        status registration-failed "$response"
        unlock_config
        /sbin/reboot
        exit 0
    fi
fi
if [ "$(setting Mode)" = manual ] && [ ! -f "$queued" ]; then status manual; exit 0; fi
if [ -f "$store/yeastar-hold" ] && [ ! -f "$queued" ]; then status registration-failed; exit 0; fi

status searching
attempt=0
failure=waiting
local_edit=
acquired=
export SMT_YEASTAR_URL_FILE="$work/provisioning-url"
while [ "$attempt" -lt 24 ]; do
    [ ! -f "$app/yeastar-reboot" ] || exit 0
    if [ -f "$queued" ]; then
        if lock_config; then
            cp "$queued" "$work/profile.xml" || { status profile-save-failed; exit 1; }
            local_edit=yes
            acquired=yes
            log_event local-profile
            break
        fi
        status config-busy
        attempt=$(expr "$attempt" + 1)
        sleep 5
        continue
    fi
    [ "$(setting Mode)" != manual ] || { status manual; exit 0; }
    attempt=$(expr "$attempt" + 1)
    log_event pnp-attempt "$attempt"
    rm -f "$SMT_YEASTAR_URL_FILE"
    if [ -n "$remote_server" ]; then host=$remote_server
    else host=$(setting Server); fi
    if [ -n "$host" ]; then
        server=$("$assets/smt-yeastar" "$work/profile.xml" "$host")
    else
        server=$("$assets/smt-yeastar" "$work/profile.xml")
    fi
    fetch_result=$?
    if [ -r "$SMT_YEASTAR_URL_FILE" ]; then
        read -r url < "$SMT_YEASTAR_URL_FILE"
        log_event provisioning-url "$url"
    fi
    if [ -n "$server" ]; then
        if lock_config; then acquired=yes; break; fi
        status config-busy
        server=
    else
        case "$fetch_result" in
            4) failure=download-failed ;;
            3) failure=waiting ;;
            *) failure=discovery-error ;;
        esac
        status "$failure"
    fi
    sleep 5
done
[ -n "$acquired" ] || exit 0

if [ -z "$local_edit" ]; then
    [ "$(setting Mode)" != manual ] || { status manual; exit 0; }
    log_event downloaded
    replace_file "$work/profile.xml" "$received" || log_event profile-save-failed
    echo "Server=$server" > "$work/yeastar-peer"
fi

set -- "$work/profile.xml"
for file in line_0.conf cm.conf sl.conf; do
    if [ -r "$sip/$file" ]; then set -- "$@" "$sip/$file"; fi
done
old_native= old_web=
[ ! -r "$sip/aom_0.conf" ] || old_native="$sip/aom_0.conf"
[ ! -r "$store/keys.xml" ] || old_web="$store/keys.xml"
awk -v out="$work" -v key_limit="$key_limit" -v old_native="$old_native" -v old_web="$old_web" \
    -f "$assets/profile.awk" "$@" || { status conversion-error; exit 1; }
log_conversion_events "$work/conversion-log"

changed= restart= check_registration=
for file in $files; do
    [ -f "$work/$file" ] || continue
    dest=$(target "$file")
    if ! same_file "$work/$file" "$dest"; then
        changed="$changed $file"
        case "$file" in *.conf) restart=yes ;; esac
        case "$file" in line_0.conf|cm.conf) check_registration=yes ;; esac
    fi
done
if [ -n "$changed" ]; then
    mkdir -p "$journal" || exit 1
    for file in $files; do
        dest=$(target "$file")
        if [ -e "$dest" ]; then
            cp -p "$dest" "$journal/$file" && rm -f "$journal/missing-$file" || exit 1
        else
            echo missing > "$journal/missing-$file" || exit 1
        fi
    done
    echo pending > "$journal/pending" || exit 1
    sync
    for file in $changed; do
        replace_file "$work/$file" "$(target "$file")" || exit 1
    done
    if [ "$check_registration" = yes ]; then
        if [ -s "$work/registration-target" ]; then
            cp "$work/registration-target" "$journal/registration" || exit 1
        else
            check_registration=incomplete
        fi
    fi
    sync
    rm -f "$journal/pending" || exit 1
    sync
fi
if [ -f "$work/phonebook.conf" ] && ! same_file "$work/phonebook.conf" "$store/yeastar-phonebook"; then
    replace_file "$work/phonebook.conf" "$store/yeastar-phonebook" || log_event phonebook-failed settings
fi
if [ -r "$store/keys.xml" ] && ! same_file "$store/keys.xml" "$app/keys.xml"; then
    replace_file "$store/keys.xml" "$app/keys.xml" || exit 1
fi
[ -z "$local_edit" ] || rm -f "$queued"
if [ "$check_registration" = yes ]; then status registering
elif [ "$check_registration" = incomplete ]; then status account-incomplete
elif [ -n "$changed" ]; then status applied
else status no-changes; fi
unlock_config
if [ "$restart" = yes ]; then
    sleep 2
    if [ -n "$local_edit" ] || [ "$(setting Mode)" != manual ]; then /sbin/reboot; fi
fi
