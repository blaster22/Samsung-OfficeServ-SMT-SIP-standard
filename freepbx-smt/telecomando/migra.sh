#!/bin/sh
# Remove only the previous stand-alone telecomando installed by this project.
legacy=/configs/smt-remote
boot=/configs/bin/initvp
next=$boot.smt-firmware-next

if [ -f "$boot" ] && [ ! -L "$boot" ] && grep -q '^# Samsung SMT telecomando$' "$boot"; then
    if awk '
        $0 == "# Samsung SMT telecomando" {
            count++
            a = (getline first); b = (getline second); c = (getline third)
            d = (getline fourth); e = (getline fifth)
            if (a < 1 || b < 1 || c < 1 || d < 1 || e < 1 ||
                first !~ /^\(unset LD_PRELOAD; \/bin\/sh \/configs\/smt-remote\/start.sh\) <\/dev\/null >\/(dev\/null|var\/tmp\/smt-remote.log) 2>&1 &$/ ||
                (second != "if [ -r /configs/smt-remote/smt-ui.so ] && [ -s /configs/smt-remote/key ]; then" &&
                 second != "if [ -r /configs/smt-remote/smt-ui.so ] && [ -x /configs/smt-remote/agent ]; then") ||
                third != "    LD_PRELOAD=\"${LD_PRELOAD:+$LD_PRELOAD }/configs/smt-remote/smt-ui.so\"" ||
                fourth != "    export LD_PRELOAD" || fifth != "fi") invalid=1
            next
        }
        { print }
        END { if (count != 1 || invalid) exit 1 }
    ' "$boot" > "$next" && /bin/sh -n "$next" && chmod 755 "$next"; then
        mv "$next" "$boot"
    else
        rm -f "$next"
    fi
fi

if [ -f "$legacy/agent" ] || [ -f "$legacy/key" ]; then
    ps | awk '$5=="/configs/smt-remote/agent" && $1 ~ /^[0-9]+$/ {print $1}' |
        while read pid; do kill "$pid" 2>/dev/null; done
    rm -f "$legacy/agent" "$legacy/start.sh" "$legacy/smt-ui.so" "$legacy/key" \
          "$legacy/key.next" "$legacy/initvp.precedente" "$legacy/initvp.fabbrica" \
          /var/tmp/smt-remote-install/key /var/tmp/smt-remote-lab/key
    sleep 1
fi
exit 0
