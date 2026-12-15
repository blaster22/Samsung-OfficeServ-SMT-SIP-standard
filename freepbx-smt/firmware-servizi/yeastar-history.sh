# Persistent provisioning history. start.sh serializes writers with its work directory.
history_limit=51200
history_reserve_kib=32
history_detail_limit=900
history_next="$history.next"
history_bytes=0
history_incomplete=0
history_needs_measure=1

history_measure() {
    history_needs_measure=1
    history_bytes=0
    history_incomplete=0
    if [ -e "$history" ]; then
        [ -f "$history" ] && [ -r "$history" ] || return 1
        if [ -s "$history" ]; then
            history_bytes=$(awk '{ bytes+=length($0)+1 } END { print bytes+0 }' "$history") || return 1
            case "$history_bytes" in ''|*[!0-9]*) return 1 ;; esac
            history_tail=$(tail -c 1 "$history") || return 1
            if [ -n "$history_tail" ]; then history_incomplete=1; fi
        fi
    fi
    history_needs_measure=0
}

history_capacity() {
    capacity=$(df -k "$store" 2>/dev/null | awk -v reserve="$history_reserve_kib" -v limit="$history_limit" '
        $4 ~ /^[0-9]+$/ {
            available=($4-reserve)*1024
            print (available<=0 ? 0 : (available<limit ? available : limit))
            exit
        }')
    case "$capacity" in ''|*[!0-9]*) return 1 ;; esac
}

history_write_records() {
    if [ "$#" -gt 0 ]; then
        cat "$1"
    else
        echo "$record"
    fi
}

history_rotate() {
    # Leave room for several appends before copying the file again.
    if [ -s "$history" ]; then
        awk -v limit="$capacity" -v pending="$record_bytes" -v partial="$history_incomplete" '
            function retain(line, bytes) {
                bytes=length(line)+1
                if (bytes>keep || bytes>1024) return
                last++
                rows[last]=line
                size+=bytes
                while (size>keep) {
                    size-=length(rows[first])+1
                    delete rows[first]
                    first++
                }
            }
            BEGIN { first=1; keep=limit-int(limit/5)-pending }
            { if (NR>1) retain(previous); previous=$0 }
            END {
                if (NR && !partial) retain(previous)
                for (i=first;i<=last;i++) print rows[i]
            }
        ' "$history" > "$history_next" || return 1
    else
        : > "$history_next" || return 1
    fi
    if [ "$record_bytes" -gt 0 ]; then
        history_write_records "$@" >> "$history_next" || return 1
    fi
    sync && mv "$history_next" "$history" && sync && history_measure
}

history_ready() {
    if [ "$history_needs_measure" = 1 ] && ! history_measure; then
        echo history-write-failed > "$app/yeastar-log-status"
        return 1
    fi
    if ! history_capacity; then
        echo history-write-failed > "$app/yeastar-log-status"
        return 1
    fi
    return 0
}

history_append() {
    projected=$(awk -v old="$history_bytes" -v new="$record_bytes" 'BEGIN { print old+new }')
    if [ "$projected" -gt "$capacity" ] || [ "$history_incomplete" = 1 ]; then
        if ! history_rotate "$@"; then
            rm -f "$history_next"
            echo history-write-failed > "$app/yeastar-log-status"
            return 0
        fi
    elif [ "$record_bytes" -gt 0 ]; then
        if ! history_write_records "$@" >> "$history"; then
            history_needs_measure=1
            echo history-write-failed > "$app/yeastar-log-status"
            return 0
        fi
        history_bytes=$projected
    fi
    if [ "$record_bytes" -eq 0 ]; then
        echo history-low-space > "$app/yeastar-log-status"
    else
        rm -f "$app/yeastar-log-status"
    fi
    return 0
}

log_event() {
    history_ready || return 0
    detail=${2:-}
    if [ "${#detail}" -gt "$history_detail_limit" ]; then
        record="$(date '+%Y-%m-%d %H:%M:%S')|detail-too-large|$1 (${#detail} bytes)"
    else
        record="$(date '+%Y-%m-%d %H:%M:%S')|$1|$detail"
    fi
    record_bytes=$(expr "${#record}" + 1)
    if [ "$record_bytes" -gt "$capacity" ]; then
        record_bytes=0
    fi
    history_append
}

log_conversion_events() {
    [ -s "$1" ] || return 0
    history_ready || return 0
    batch="$work/history-batch"
    timestamp=$(date '+%Y-%m-%d %H:%M:%S')
    # The converter already writes one sanitized event per line. Keep the
    # newest complete rows within capacity and write them together to flash.
    record_bytes=$(awk -v stamp="$timestamp" -v limit="$capacity" -v batch="$batch" '
        BEGIN { first=1 }
        {
            line=stamp "|" $0
            bytes=length(line)+1
            if (bytes>limit || bytes>1024) next
            last++
            rows[last]=line
            size+=bytes
            while (size>limit) {
                size-=length(rows[first])+1
                delete rows[first]
                first++
            }
        }
        END {
            for (i=first;i<=last;i++) print rows[i] > batch
            if (size && close(batch)!=0) exit 1
            print size+0
        }
    ' "$1") || {
        echo history-write-failed > "$app/yeastar-log-status"
        return 0
    }
    history_append "$batch"
}
