#!/bin/sh
# Avviare dalla directory CGI, dietro autenticazione HTTP.
set -f
umask 077
export LC_ALL=C
app=/var/tmp/smt-admin
engine="$app/panel.awk"
cfg=/configs/sip
store=/configs/smt-admin-web
if [ -r "$store/config-dir" ]; then
    directory=$(cat "$store/config-dir")
    case "$directory" in
        *[!A-Za-z0-9_./-]*|*..*) ;;
        /configs/*) [ ! -d "$directory" ] || cfg=$directory ;;
    esac
fi

set --
for file in "$cfg/line_0.conf" "$cfg/cm.conf" "$cfg/lan0.conf" "$cfg/phone_info.conf" /etc/tz_list /var/tmp/cminfo; do
    if [ -r "$file" ]; then set -- "$@" "$file"; fi
done

lock="$app/save.lock"
yeastar_runner=/usr/share/smt-yeastar/start.sh
yeastar_refresh="$app/yeastar-refresh"
yeastar_history="$store/yeastar-history"
yeastar_history_readable=0
[ ! -r "$yeastar_history" ] || yeastar_history_readable=1
yeastar_history_error=
[ ! -r "$app/yeastar-log-status" ] || read -r yeastar_history_error < "$app/yeastar-log-status"
yeastar_log_page=0
yeastar_mode= yeastar_server= yeastar_status=
read_yeastar() {
    if [ -x "$yeastar_runner" ]; then
        yeastar_mode=auto
        if [ -r "$store/yeastar.conf" ]; then
            if grep -q '^Mode=manual$' "$store/yeastar.conf"; then yeastar_mode=manual; fi
            yeastar_server=$(awk -F= '$1=="Server" { print $2; exit }' "$store/yeastar.conf")
        fi
        yeastar_status=$(cat "$app/yeastar-status" 2>/dev/null)
    fi
}
read_yeastar
telnet_daemon=
if [ -x /bin/login ] && [ -r /proc/net/tcp ]; then
    for candidate in /usr/sbin/telnetd /sbin/telnetd /bin/telnetd; do
        if [ -x "$candidate" ]; then
            telnet_daemon=$candidate
            break
        fi
    done
fi

telnet_listening() {
    set -- /proc/net/tcp
    if [ -r /proc/net/tcp6 ]; then set -- "$@" /proc/net/tcp6; fi
    awk '$4=="0A" && $2 ~ /:1C37$/ { found=1; exit }
         END { exit !found }' "$@"
}

read_language() {
    awk -F= '
        /^\[/ { section=$0; sub(/[ \t\r]+$/, "", section) }
        section=="[Language]" && $1 ~ /^[ \t]*Language[ \t]*$/ {
            gsub(/[ \t\r"]/, "", $2)
            if (toupper($2)=="ITA") print "it"
        }
    ' "$cfg/phone_info.conf" 2>/dev/null
}

language=$(read_language)
say() {
    if [ "$language" = it ]; then echo "$1"
    else echo "$2"; fi
}

text_header() {
    echo 'Content-Type: text/plain; charset=utf-8'
    echo 'Cache-Control: no-store'
    echo
}

sync_clock() {
    port=$(awk -F= '
        /^\[/ { section=$0; sub(/[ \t\r]+$/, "", section) }
        section=="[NTP]" && $1 ~ /^Port[ \t]*$/ {
            sub(/^[ \t]+/, "", $2); sub(/[ \t\r]+$/, "", $2)
            if ($2 ~ /^[0-9]+$/ && $2+0>=1 && $2+0<=65535) printf "%d", $2
            exit
        }
    ' /etc/sip/ipc.conf) || return 1
    [ -n "$port" ] || return 1
    suffix=$(awk -v port="$port" 'BEGIN { printf ":%04X", port }')
    awk -v suffix="$suffix" '
        $2=="0100007F" suffix || $2=="00000000" suffix { found=1 }
        END { exit !found }
    ' /proc/net/udp && "$app/smt-httpd" --sync-ntp "$port"
}

export_backup() (
    if ! mkdir "$lock" 2>/dev/null; then
        text_header
        say 'Salvataggio in corso. Riprova tra poco.' 'A save is in progress. Try again shortly.'
        exit
    fi
    trap 'rm -r "$lock"' 0
    set --
    for path in "$cfg/line_0.conf" "$cfg/cm.conf" "$cfg/lan0.conf" "$cfg/phone_info.conf" "$app/keys.xml"; do
        if [ -r "$path" ]; then set -- "$@" "$path"; fi
    done
    if [ "$#" -eq 0 ] || ! awk '
        function record(line) { print line; size+=length(line)+1; if (size>65536) exit 1 }
        function close_file() {
            if (name=="phone_info.conf" && !has_clock) record("    <Line>[NTP_Serv]</Line>")
            if (name!="") record("  </File>")
        }
        BEGIN { record("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"); record("<SamsungBackup version=\"1\">") }
        FNR==1 {
            close_file()
            name=FILENAME; sub(/^.*\//,"",name); record("  <File name=\"" name "\">")
            include=0; has_clock=0
        }
        name=="phone_info.conf" {
            if ($0 ~ /^\[/) {
                include=($0 ~ /^\[(NTP_Serv|Language)\][ \t\r]*$/)
                if ($0 ~ /^\[NTP_Serv\][ \t\r]*$/) has_clock=1
            }
            if (!include) next
        }
        {
            sub(/\r$/, ""); gsub(/&/,"\\&amp;"); gsub(/</,"\\&lt;"); gsub(/>/,"\\&gt;")
            record("    <Line>" $0 "</Line>")
        }
        END { close_file(); record("</SamsungBackup>") }
    ' "$@" > "$lock/export"; then
        text_header
        say 'Il backup supera la dimensione prevista o i file non sono disponibili.' 'The backup is too large or the files are unavailable.'
        exit
    fi
    echo 'Content-Type: application/xml; charset=utf-8'
    echo 'Content-Disposition: attachment; filename="samsung-configurazione.xml"'
    echo 'Cache-Control: no-store'
    echo
    cat "$lock/export"
)

import_target() {
    case "$1" in
        line_0.conf|cm.conf|lan0.conf|phone_info.conf) echo "$cfg/$1" ;;
        keys.xml) echo "$store/keys.xml" ;;
        runtime-keys) echo "$app/keys.xml" ;;
    esac
}

import_settings() (
    text_header
    token=$(cat "$app/csrf") || exit
    if [ -z "$token" ] || [ "${SMT_UPLOAD_TOKEN:-}" != "$token" ]; then
        say 'Sessione scaduta. Ricarica la pagina e riprova.' 'Session expired. Reload the page and try again.'
        exit
    fi
    if ! mkdir "$lock" 2>/dev/null; then
        say 'Salvataggio in corso. Riprova tra poco.' 'A save is in progress. Try again shortly.'
        exit
    fi
    prepared= applied=
    cleanup_import() {
        for item in $applied; do
            target=$(import_target "$item")
            if ! cp -p "$lock/old-$item" "$target.web-import" || ! mv "$target.web-import" "$target"; then
                say 'Ripristino interrotto. Verifica la configurazione prima di riavviare.' 'Restore interrupted. Check the configuration before restarting.'
            fi
        done
        for item in $prepared; do
            target=$(import_target "$item")
            rm -f "$target.web-import"
        done
        rm -r "$lock"
    }
    trap cleanup_import 0
    trap 'exit 1' 1 2 15
    read_yeastar
    if [ "$yeastar_mode" = auto ]; then
        say 'Disattiva l’autoprovisioning Yeastar prima di importare una configurazione.' 'Disable Yeastar auto provisioning before importing a configuration.'
        exit
    fi
    operation=${QUERY_STRING#upload=}
    prepared_result=$(awk -v mode=upload -v upload="$operation" -v token="$token" \
        -v app="$app" -v cfg="$cfg" -f "$engine" - "$@") || prepared_result=
    if [ "$prepared_result" != ready ]; then
        say 'Il file non è valido per questo telefono. Controlla il formato e riprova.' 'The file is invalid for this phone. Check the format and try again.'
        exit
    fi
    for item in line_0.conf cm.conf lan0.conf phone_info.conf keys.xml runtime-keys; do
        if [ "$item" = runtime-keys ]; then source="$lock/import-keys.xml"
        else source="$lock/import-$item"; fi
        [ -f "$source" ] || continue
        target=$(import_target "$item")
        prepared="$prepared $item"
        if ! cp -p "$target" "$lock/old-$item" || ! cp "$source" "$target.web-import" ||
            ! chmod 600 "$target.web-import"; then
            say 'Impossibile preparare il ripristino.' 'Could not prepare the restore.'
            exit
        fi
    done
    for item in $prepared; do
        target=$(import_target "$item")
        if ! mv "$target.web-import" "$target"; then
            say 'Ripristino non riuscito.' 'Restore failed.'
            exit
        fi
        applied="$applied $item"
    done
    applied=
    if [ "$operation" = keys ]; then
        say 'Profilo tasti importato. Ricarica la pagina per vederlo.' 'Key profile imported. Reload the page to view it.'
    else
        say 'Backup ripristinato. Ricarica la pagina per vedere i tasti. Rete, VoIP, orario e lingua del display si applicano al riavvio.' 'Backup restored. Reload the page to view the keys. Network, VoIP, time and display language take effect after restart.'
    fi
)

upload_yeastar() (
    text_header
    token=$(cat "$app/csrf") || exit
    if [ -z "$token" ] || [ "${SMT_UPLOAD_TOKEN:-}" != "$token" ]; then
        say 'Sessione scaduta. Ricarica la pagina e riprova.' 'Session expired. Reload the page and try again.'
        exit
    fi
    if [ ! -x "$yeastar_runner" ] || ! mkdir "$lock" 2>/dev/null; then
        say 'Impostazioni occupate. Riprova tra poco.' 'Settings are busy. Try again shortly.'
        exit
    fi
    trap 'rm -r "$lock"' 0
    trap 'exit 1' 1 2 15
    if ! cat > "$lock/yeastar-edit" || [ ! -s "$lock/yeastar-edit" ] ||
        ! cp "$lock/yeastar-edit" "$store/yeastar-edited.xml.next" ||
        ! mv "$store/yeastar-edited.xml.next" "$store/yeastar-edited.xml"; then
        rm -f "$store/yeastar-edited.xml.next"
        say 'Impossibile salvare il profilo XML.' 'The XML profile could not be saved.'
        exit
    fi
    if [ "$QUERY_STRING" = upload=yeastar-apply ]; then
        if ! cp "$lock/yeastar-edit" "$store/yeastar-edit-apply.next" ||
            ! mv "$store/yeastar-edit-apply.next" "$store/yeastar-edit-apply"; then
            rm -f "$store/yeastar-edit-apply.next"
            say 'Copia salvata. Impossibile avviare l’applicazione.' 'Copy saved. The profile could not be queued.'
            exit
        fi
        rm -f "$store/yeastar-hold"
        sync
        trap - 0
        rm -r "$lock"
        if ! touch "$yeastar_refresh"; then
            say 'Copia salvata. Impossibile avviare l’applicazione.' 'Copy saved. The profile could not be queued.'
            exit
        fi
        say 'Copia salvata e in coda per l’applicazione. Controlla il log.' 'Copy saved and queued. Check the log.'
    else
        say 'Copia locale salvata.' 'Local copy saved.'
    fi
)

if [ "${REMOTE_USER:-}" = admin ]; then
    case "$REQUEST_METHOD:$QUERY_STRING" in
        GET:log=[0-9][0-9]) yeastar_log_page=${QUERY_STRING#log=} ;;
        GET:download=yeastar-log)
            echo 'Content-Type: text/plain; charset=utf-8'
            echo 'Content-Disposition: attachment; filename="yeastar-provisioning.log"'
            echo 'Cache-Control: no-store'
            echo 'X-Content-Type-Options: nosniff'
            echo
            [ ! -r "$yeastar_history" ] || cat "$yeastar_history"
            exit
            ;;
        GET:edit=yeastar-received|GET:edit=yeastar-local)
            text_header
            case "$QUERY_STRING" in
                edit=yeastar-received) file="$store/yeastar-received.xml" ;;
                *) file="$store/yeastar-edited.xml" ;;
            esac
            [ ! -r "$file" ] || cat "$file"
            exit
            ;;
        POST:upload=yeastar-save|POST:upload=yeastar-apply)
            [ "$CONTENT_TYPE" = application/octet-stream ] || exit
            upload_yeastar
            exit
            ;;
        GET:download=backup) export_backup; exit ;;
        POST:upload=keys|POST:upload=backup)
            [ "$CONTENT_TYPE" = application/octet-stream ] || exit
            import_settings "$@"
            exit
            ;;
    esac
fi

if [ "${REMOTE_USER:-}" = admin ] && [ "$REQUEST_METHOD" = GET ] &&
    [ "$QUERY_STRING" = download=keys ] && [ -f "$app/keys.xml" ]; then
    echo 'Content-Type: application/xml; charset=utf-8'
    echo 'Content-Disposition: attachment; filename="keys.xml"'
    echo 'Cache-Control: no-store'
    echo
    exec cat "$app/keys.xml"
fi

echo 'Content-Type: text/html; charset=utf-8'
echo 'Cache-Control: no-store'
echo 'X-Frame-Options: DENY'
echo 'Referrer-Policy: no-referrer'
echo

mac=
if [ "$REQUEST_METHOD" = GET ] && [ -r "$app/lan-mac" ]; then
    read -r mac < "$app/lan-mac"
fi
if [ "${REMOTE_USER:-}" != admin ]; then
    if [ "$REQUEST_METHOD" = GET ]; then
        exec awk -v mode=public -v app="$app" -v cfg="$cfg" -v mac="$mac" -f "$engine" "$@"
    fi
    say '<p>Accedi con l’account amministrativo per salvare.</p>' '<p>Sign in as an administrator to save changes.</p>'
    exit
fi
token=$(cat "$app/csrf") || exit
actions_config=
if [ -x /usr/share/smt-actions/agent ]; then actions_config="$store/actions.conf"; fi
actions_readable=0
if [ -n "$actions_config" ] && [ -r "$actions_config" ]; then actions_readable=1; fi
boot_caption= boot_display=0
if [ -r /usr/share/smt-remote/boot-display ]; then
    boot_display=1
    if [ -r "$store/boot-caption" ]; then read -r boot_caption < "$store/boot-caption"; fi
fi
set -- "$@" "$app/keys.xml" "$store/auth"

case "$REQUEST_METHOD" in
    GET) exec awk -v mode=view -v token="$token" -v app="$app" -v cfg="$cfg" \
        -v mac="$mac" -v actions_config="$actions_config" -v actions_readable="$actions_readable" \
        -v telnet_available="$telnet_daemon" -v boot_display="$boot_display" -v boot_caption="$boot_caption" \
        -v yeastar_mode="$yeastar_mode" \
        -v yeastar_server="$yeastar_server" -v yeastar_status="$yeastar_status" -v yeastar_history="$yeastar_history" \
        -v yeastar_history_readable="$yeastar_history_readable" -v yeastar_history_error="$yeastar_history_error" -v yeastar_log_page="$yeastar_log_page" -f "$engine" "$@" ;;
    POST) ;;
    *) exit ;;
esac
case "$CONTENT_LENGTH" in
    ''|*[!0-9]*) exit ;;
esac
[ "$CONTENT_LENGTH" -gt 0 ] && [ "$CONTENT_LENGTH" -le 16384 ] || exit
case "$CONTENT_TYPE" in
    application/x-www-form-urlencoded*) ;;
    *) exit ;;
esac

if ! mkdir "$lock" 2>/dev/null; then
    say '<p>Salvataggio in corso. Riprova tra poco.</p>' '<p>A save is in progress. Try again shortly.</p>'
    exit
fi
trap 'rm -r "$lock"' 0
trap 'exit 1' 1 2 15
read_yeastar
file=$(awk -v mode=save -v token="$token" -v app="$app" -v cfg="$cfg" \
    -v yeastar_mode="$yeastar_mode" -v actions_config="$actions_config" -v boot_display="$boot_display" \
    -f "$engine" - "$@") || exit
sync_requested= language_saved=
if [ "$file" = clock-sync ]; then
    file=phone_info.conf
    sync_requested=1
elif [ "$file" = phone-language ]; then
    file=phone_info.conf
    language_saved=1
fi
case "$file" in
    boot-caption)
        if [ "$boot_display" = 1 ] && [ -f "$lock/profile" ] &&
            cp "$lock/profile" "$store/boot-caption.next" && chmod 600 "$store/boot-caption.next" &&
            mv "$store/boot-caption.next" "$store/boot-caption"; then
            say '<p>Testo salvato. Il display lo userà al prossimo avvio.</p>' '<p>Text saved. The display will use it at the next startup.</p>'
        else
            rm -f "$store/boot-caption.next"
            say '<p>Impossibile salvare il testo di avvio.</p>' '<p>Could not save the startup text.</p>'
        fi
        ;;
    boot-caption-invalid)
        say '<p>Usa al massimo 10 lettere A–Z, cifre, spazi o trattini.</p>' '<p>Use at most 10 letters A–Z, digits, spaces or hyphens.</p>'
        ;;
    actions-saved)
        if [ -n "$actions_config" ] && [ -f "$lock/profile" ] &&
            cp "$lock/profile" "$actions_config.next" && chmod 600 "$actions_config.next" &&
            mv "$actions_config.next" "$actions_config"; then
            trap - 0
            rm -r "$lock"
            say '<p>Action URL salvati.</p>' '<p>Action URLs saved.</p>'
            say '<p><a href="/cgi-bin/index.cgi#actions">Torna agli Action URL</a></p>' '<p><a href="/cgi-bin/index.cgi#actions">Back to Action URLs</a></p>'
            exit 0
        else
            if [ -n "$actions_config" ]; then rm -f "$actions_config.next"; fi
            say '<p>Impossibile salvare gli Action URL.</p>' '<p>Could not save Action URLs.</p>'
        fi
        ;;
    actions-invalid)
        say '<p>Controlla indirizzo IPv4, porta e variabili degli URL HTTP.</p>' '<p>Check the IPv4 address, port and variables in the HTTP URLs.</p>'
        ;;
    yeastar-auto|yeastar-manual)
        if [ -x "$yeastar_runner" ] && [ -f "$lock/profile" ] &&
            cp "$lock/profile" "$store/yeastar.conf.next" &&
            chmod 600 "$store/yeastar.conf.next" &&
            mv "$store/yeastar.conf.next" "$store/yeastar.conf"; then
            if [ "$file" = yeastar-auto ]; then
                rm -f "$store/yeastar-hold"
                if touch "$yeastar_refresh"; then
                    say '<p>Autoprovisioning Yeastar attivato. Ricerca della centrale in corso.</p>' '<p>Yeastar auto provisioning enabled. Looking for the PBX.</p>'
                else
                    say '<p>Impostazioni salvate. Impossibile avviare la ricerca Yeastar.</p>' '<p>Settings saved. Could not launch Yeastar discovery.</p>'
                fi
            else
                rm -f "$store/yeastar-rollback/registration"
                say '<p>Configurazione manuale attivata.</p>' '<p>Manual configuration enabled.</p>'
            fi
        else
            rm -f "$store/yeastar.conf.next"
            say '<p>Impossibile salvare le impostazioni Yeastar.</p>' '<p>Could not save Yeastar settings.</p>'
        fi
        ;;
    yeastar-managed)
        say '<p>Disattiva l’autoprovisioning Yeastar prima di modificare account SIP, server o tasti.</p>' '<p>Disable Yeastar auto provisioning before changing the SIP account, servers, or keys.</p>'
        ;;
    auth)
        if [ -f "$lock/profile" ] && cp "$lock/profile" "$store/auth.next" &&
            chmod 600 "$store/auth.next" && mv "$store/auth.next" "$store/auth"; then
            say '<p>Password del pannello aggiornata. Accedi con quella nuova.</p>' '<p>Panel password updated. Sign in with the new password.</p>'
        else
            rm -f "$store/auth.next"
            say '<p>Impossibile salvare la password del pannello.</p>' '<p>Could not save the panel password.</p>'
        fi
        ;;
    password-error) say '<p>Controlla la password attuale e la conferma della nuova password.</p>' '<p>Check your current password and the new password confirmation.</p>' ;;
    maintenance-password-error)
        say '<p>La password del pannello è errata.</p>' '<p>The panel password is incorrect.</p>'
        ;;
    maintenance-telnet)
        if [ -z "$telnet_daemon" ]; then
            say '<p>Il servizio Telnet non è disponibile su questo firmware.</p>' '<p>The Telnet service is unavailable on this firmware.</p>'
        elif telnet_listening; then
            say '<p>La porta 7223 è già in ascolto.</p>' '<p>Port 7223 is already listening.</p>'
        elif "$telnet_daemon" -p 7223 -l /bin/login </dev/null >/dev/null 2>&1 && telnet_listening; then
            say '<p>Telnet attivo sulla porta 7223. Usa le credenziali Telnet del telefono.</p>' '<p>Telnet is listening on port 7223. Use the phone’s Telnet credentials.</p>'
        else
            say '<p>Impossibile avviare Telnet sulla porta 7223.</p>' '<p>Could not start Telnet on port 7223.</p>'
        fi
        ;;
    restart-normal|restart-setup)
        if [ -e /var/up_cmd_exe ]; then
            say '<p>Aggiornamento del firmware in corso: riavvio annullato.</p>' '<p>Firmware update in progress: restart cancelled.</p>'
        elif [ "$file" = restart-setup ] && ! { echo 1 > "$store/boot-setup-once" && chmod 600 "$store/boot-setup-once"; }; then
            rm -f "$store/boot-setup-once"
            say '<p>Impossibile preparare il menu di installazione.</p>' '<p>Could not prepare the setup menu.</p>'
        else
            [ "$file" = restart-setup ] || rm -f "$store/boot-setup-once"
            sync
            (sleep 3; sync; /sbin/reboot) </dev/null >/dev/null 2>&1 &
            if [ "$file" = restart-setup ]; then
                say '<p>Il telefono si riavvia tra pochi secondi e apre il menu di installazione. Per uscire usa la voce di riavvio del menu o spegni e riaccendi.</p>' '<p>The phone restarts in a few seconds and opens the setup menu. To leave it, use the menu restart item or power-cycle the phone.</p>'
            else
                say '<p>Il telefono si riavvia tra pochi secondi. Ricarica la pagina tra circa un minuto.</p>' '<p>The phone restarts in a few seconds. Reload the page in about a minute.</p>'
            fi
        fi
        ;;
    clock-address-error) say '<p>Inserisci un server NTP prima di sincronizzare.</p>' '<p>Enter an NTP server before syncing.</p>' ;;
    clock-rule-error) say '<p>Controlla le date dell’ora legale. Inizio e fine devono essere diversi.</p>' '<p>Check the daylight saving dates. Choose different start and end dates.</p>' ;;
    lan0.conf|cm.conf|line_0.conf|phone_info.conf)
        backup="$cfg/$file.web-backup"
        stage="$cfg/$file.web-next"
        if [ -f "$lock/profile" ] && [ -f "$cfg/$file" ] && cp "$cfg/$file" "$backup" &&
            chmod 600 "$backup" && cp "$lock/profile" "$stage" &&
            chmod 600 "$stage" && mv "$stage" "$cfg/$file"; then
            if [ "$language_saved" = 1 ]; then
                language=$(read_language)
                say '<p>Lingua salvata. Riavvia il telefono per aggiornare il display.</p>' '<p>Language saved. Restart the phone to update the display.</p>'
            elif [ "$sync_requested" = 1 ]; then
                if sync_clock; then
                    say '<p>Impostazioni salvate. Richiesta di sincronizzazione inviata al telefono.</p>' '<p>Settings saved. Synchronization requested.</p>'
                else
                    say '<p>Impostazioni salvate. Il client NTP non risponde al comando locale. Riprova o riavvia il telefono.</p>' '<p>Settings saved. The local NTP client is unavailable. Try again or restart the phone.</p>'
                fi
            else
                say '<p>Configurazione salvata. Verrà letta al riavvio del telefono.</p>' '<p>Settings saved. Restart the phone to apply them.</p>'
            fi
        else
            say '<p>Impossibile salvare la configurazione.</p>' '<p>Could not save the settings.</p>'
        fi
        ;;
    keys.xml)
        if [ -f "$store/start.sh" ]; then
            if ! cp "$lock/profile" "$store/keys.xml.next" ||
                ! mv "$store/keys.xml.next" "$store/keys.xml"; then
                rm -f "$store/keys.xml.next" "$lock/profile"
                say '<p>Impossibile salvare il profilo dei tasti in flash.</p>' '<p>Could not save the key profile to flash storage.</p>'
                exit 1
            fi
        fi
        if mv "$lock/profile" "$app/keys.xml"; then
            say '<p>Profilo dei tasti salvato. Puoi scaricarlo dalla pagina.</p>' '<p>Key profile saved. You can download it from the settings page.</p>'
        fi
        ;;
    keys-unchanged) say '<p>Il profilo dei tasti è già aggiornato.</p>' '<p>The key profile is already up to date.</p>' ;;
    *) say '<p>I dati non sono validi o il profilo è incompleto.</p>' '<p>The settings are invalid or the profile is incomplete.</p>' ;;
esac
rm -f "$lock/profile"
say '<p><a href="/cgi-bin/index.cgi">Torna alle impostazioni</a></p>' '<p><a href="/cgi-bin/index.cgi">Back to settings</a></p>'
