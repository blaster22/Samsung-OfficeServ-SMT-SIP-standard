function escaped(s) {
    gsub(/&/, "\\&amp;", s); gsub(/</, "\\&lt;", s); gsub(/>/, "\\&gt;", s)
    gsub(/"/, "\\&quot;", s)
    return s
}

function tr(italian,english) {
    return language=="en" ? english : italian
}

function decode(s,    out, i, c, a, b) {
    for (i=1; i<=length(s); i++) {
        c=substr(s,i,1)
        if (c=="%") {
            a=index("0123456789ABCDEF",toupper(substr(s,i+1,1)))-1
            b=index("0123456789ABCDEF",toupper(substr(s,i+2,1)))-1
            if (i+2>length(s) || a<0 || b<0 || 16*a+b<32 || 16*a+b==127) { valid=0; return "" }
            c=sprintf("%c",16*a+b); i+=2
        } else if (c=="+") c=" "
        out=out c
    }
    return out
}

function registered(key, title, type, group, file, section, attribute) {
    field[++count]=key; label[key]=title; kind[key]=type
    area[key]=group; filename[key]=file; namespace[key]=section; param[key]=attribute
}

function load(key,    id) {
    id=filename[key] SUBSEP "[" namespace[key] "]" SUBSEP param[key]
    if (id in config) { exists[key]=1; current[key]=config[id] }
}

function ipv4(value,    p,j) {
    if (split(value,p,".")!=4) return 0
    for (j=1;j<=4;j++) if (p[j] !~ /^[0-9]+$/ || length(p[j])>3 || p[j]+0>255) return 0
    return 1
}

function allowed(key,value,    t) {
    t=kind[key]
    if (t=="ip") return ipv4(value)
    if (t=="dns") return value=="" || ipv4(value)
    if (t=="host") return length(value)<=253 && value ~ /^[A-Za-z0-9][A-Za-z0-9.-]*$/
    if (t=="port") return value ~ /^[0-9]+$/ && value+0>=1 && value+0<=65535
    if (t=="extension") return value ~ /^[0-9]+$/ && length(value)<=16
    if (t=="switch") return value=="ENABLE" || value=="DISABLE"
    if (t=="priority") return value ~ /^[1-4]$/
    if (t=="mode") return value==current[key]
    if (t=="transport") return value==current[key]
    return length(value)<=64 && value ~ /^[ -~]*$/ && value !~ /["\\]/
}

function entry(key,    value,t) {
    if (!exists[key]) return
    t=kind[key]; value=current[key]
    if (mode=="public") {
        if (t!="password")
            printf "<dt>%s</dt><dd>%s</dd>\n",escaped(label[key]),escaped(value)
        return
    }
    printf "<label>%s ", escaped(label[key])
    if (t=="switch") {
        printf "<select name=\"%s\"><option%s>ENABLE</option><option%s>DISABLE</option></select>", key, (value=="ENABLE"?" selected":""), (value=="DISABLE"?" selected":"")
    } else {
        printf "<input name=\"%s\" type=\"%s\" value=\"%s\"%s>",key,(t=="password"?"password":"text"),(t=="password"?"":escaped(value)),(t=="mode"||t=="transport"?" readonly":"")
    }
    printf "</label>\n"
}

function start(group,title) {
    if (mode=="public") {
        printf "<section id=\"%s\"><h2>%s</h2><dl>",group,title
        return
    }
    printf "<section id=\"%s\"><h2>%s</h2><form method=\"post\" action=\"/cgi-bin/index.cgi\">",group,title
    printf "<input type=\"hidden\" name=\"section\" value=\"%s\"><input type=\"hidden\" name=\"token\" value=\"%s\">",group,escaped(token)
}

function page_head() {
    printf "<!doctype html><html lang=\"%s\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>%s</title>\n",language,tr("Configurazione Samsung","Samsung configuration")
    print "<style>"
    print "*{box-sizing:border-box}body{margin:0;background:#eef3f8;color:#182b3c;font:16px/1.45 system-ui,sans-serif}.wrap{max-width:62rem;margin:auto;padding:1rem}"
    print "header{background:#16334d;color:#fff;border-bottom:3px solid #418aa3}header .wrap{padding-top:1.35rem;padding-bottom:1.35rem}h1{margin:0 0 .45rem;font-size:1.55rem;letter-spacing:-.02em}h2{margin:0 0 .9rem;font-size:1.13rem}"
    print ".status{display:flex;gap:.4rem;flex-wrap:wrap}.badge{background:#294b67;color:#fff;border-radius:1rem;padding:.2rem .65rem;font-size:.84rem}.registered{background:#e2f5e9;color:#135b39}"
    print "section{background:#fff;border:1px solid #d9e3eb;border-radius:.65rem;padding:1rem;margin-bottom:.75rem;scroll-margin-top:1rem}"
    print "nav{display:flex;gap:.4rem;flex-wrap:wrap;margin-bottom:1rem}a{color:#184d79}nav a{background:#fff;border:1px solid #d9e3eb;border-radius:.4rem;padding:.3rem .6rem;text-decoration:none}"
    print "form{display:grid;gap:.75rem}label{display:grid;gap:.25rem;font-weight:600;min-width:0}input,select,button{font:inherit}input,select{width:100%;padding:.55rem .65rem;border:1px solid #b6c8d6;border-radius:.4rem;background:#fff;color:inherit}input[readonly]{background:#f1f5f8}"
    print "button,.action{display:inline-block;background:#174d76;color:#fff;border:0;border-radius:.4rem;padding:.6rem .85rem;text-decoration:none;font-weight:600;justify-self:start;align-self:end}a:focus-visible,button:focus-visible,input:focus-visible,select:focus-visible{outline:2px solid #197d9b;outline-offset:2px}"
    print "dl{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:.5rem .85rem;margin:0}dt{color:#3f586d}dd{margin:0;overflow-wrap:anywhere;font-weight:600}.hint{color:#3f586d;font-size:.9rem}.login{margin:0 0 1rem}"
    print "form.keys-form{display:block}.keys-table{width:100%;border-collapse:collapse;margin-bottom:1rem}.keys-table th,.keys-table td{text-align:left;padding:.35rem;border-bottom:1px solid #d9e3eb}.keys-table th[scope=row]{white-space:nowrap}.keys-table select{min-width:9rem}code{overflow-wrap:anywhere}"
    print ".mac-row{display:flex;align-items:end;gap:.45rem .65rem;flex-wrap:wrap}.mac-row input{width:20ch;font-family:monospace}.mac-row output{font-size:.9rem}"
    print "@media(max-width:42rem){.keys-table,.keys-table tbody{display:block}.keys-table thead{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}.keys-table tbody tr{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));padding:.35rem 0;border-bottom:1px solid #d9e3eb}.keys-table th,.keys-table td{border:0}.keys-table th[scope=row]{grid-column:1/-1}.keys-table td::before{display:block;content:attr(data-label);font-size:.84rem;color:#3f586d}.keys-table select{min-width:0}}"
    print "@media(min-width:42rem){form{grid-template-columns:repeat(2,minmax(0,1fr))}section{padding:1.2rem}h1{font-size:1.8rem}}"
    print "</style></head><body>"
}

function view_mac(    octet,format) {
    octet="[[:xdigit:]][[:xdigit:]]"
    format="^" octet ":" octet ":" octet ":" octet ":" octet ":" octet "$"
    print "<section class=\"mac-row\" aria-label=\"" tr("Indirizzo MAC","MAC address") "\">"
    if (mac !~ format || mac=="00:00:00:00:00:00") {
        print "<span>" tr("Indirizzo MAC non disponibile","MAC address unavailable") "</span></section>"
        return
    }
    print "<label>" tr("Indirizzo MAC","MAC address") "<input id=\"lan-mac\" readonly value=\"" toupper(mac) "\"></label>"
    print "<button type=\"button\" id=\"copy-mac\">" tr("Copia MAC","Copy MAC") "</button><output id=\"mac-copy-status\" role=\"status\" aria-live=\"polite\"></output></section>"
    print "<script>document.getElementById('copy-mac').addEventListener('click',async function(){"
    print "var field=document.getElementById('lan-mac'),status=document.getElementById('mac-copy-status'),copied=false;"
    print "try{if(navigator.clipboard){await navigator.clipboard.writeText(field.value);copied=true;}}catch(error){}"
    print "if(!copied){field.focus();field.select();try{copied=document.execCommand('copy');}catch(error){}if(copied)this.focus();}"
    print "status.textContent=copied?'" tr("Copiato","Copied") "':'" tr("Premi Ctrl+C per copiare il MAC selezionato.","Press Ctrl+C to copy the selected MAC.") "';});</script>"
}

function view(   i,g,key,value,number,sip_status,sip_response,groups,group,titles) {
    page_head()
    number=current["number"]
    for (i=1;i<=status_count;i++) {
        value=status[i]
        sub(/^[^=]*=[ \t]*/,"",value); gsub(/^"|"[ \t\r]*$|[ \t\r]+$/,"",value)
        if (status[i] ~ /^TELNUM/) number=value
        if (status[i] ~ /^REGSTATUS/) sip_status=value
        if (status[i] ~ /^REGRESPONSE/) sip_response=value
    }
    print "<header><div class=\"wrap\"><h1>" tr("Configurazione Samsung","Samsung configuration") "</h1><div class=\"status\">"
    if (length(number)) print "<span class=\"badge\">" tr("Interno","Extension") " " escaped(number) "</span>"
    if (sip_status=="REG") print "<span class=\"badge registered\">" tr("SIP registrato","SIP registered") "</span>"
    else if (sip_status=="UNREG") print "<span class=\"badge\">" tr("SIP non registrato","SIP unregistered") "</span>"
    else if (length(sip_status)) print "<span class=\"badge\">" tr("Stato SIP","SIP status") " " escaped(sip_status) "</span>"
    if (mode!="public" && sip_status!="REG" && sip_response ~ /^[3-6][0-9][0-9]$/)
        print "<span class=\"badge\">SIP " sip_response "</span>"
    print "</div></div></header><main class=\"wrap\">"
    if (mode=="public") print "<p class=\"login\"><a class=\"action\" href=\"/cgi-bin/index.cgi\">" tr("Accedi per modificare le impostazioni","Sign in to edit settings") "</a></p>"
    else {
        print "<nav aria-label=\"" tr("Impostazioni","Settings") "\">"
        if (length(yeastar_mode)) print "<a href=\"#yeastar\">Yeastar</a>"
        if (actions_config!="") print "<a href=\"#actions\">Action URL</a>"
        if (available["line"]) print "<a href=\"#line\">" tr("Account SIP","SIP account") "</a>"
        if (available["sip"]) print "<a href=\"#sip\">Server</a>"
        if (available["network"]) print "<a href=\"#network\">" tr("Rete","Network") "</a>"
        if (available["codec"]) print "<a href=\"#codec\">Codec</a>"
        if (input_count["phone_info.conf"]) {
            print "<a href=\"#clock\">" tr("Data e ora","Date and time") "</a>"
            print "<a href=\"#language\">" tr("Lingua","Language") "</a>"
        }
        if (boot_display==1) print "<a href=\"#boot-display\">" tr("Avvio","Startup") "</a>"
        print "<a href=\"#keys\">" tr("Tasti","Keys") "</a><a href=\"#backup\">Backup</a><a href=\"#files\">File</a><a href=\"#password\">Password</a>"
        print "<a href=\"#restart\">" tr("Riavvio","Restart") "</a>"
        if (telnet_available) print "<a href=\"#maintenance\">" tr("Manutenzione","Maintenance") "</a>"
        print "</nav>"
    }
    view_mac()
    if (mode!="public" && length(yeastar_mode)) view_yeastar()
    if (mode!="public" && actions_config!="") view_actions()
    split("line sip network codec",groups," ")
    titles["line"]=tr("Account SIP","SIP account"); titles["sip"]=tr("Registrar e proxy","Registrar and proxy")
    titles["network"]=tr("Rete, gateway e DNS","Network, gateway and DNS"); titles["codec"]=tr("Codec audio","Audio codecs")
    for (g=1; g<=4; g++) {
        group=groups[g]
        if (!available[group]) continue
        start(group,titles[group])
        for (i=1;i<=count;i++) {
            key=field[i]
            if (area[key]==group) entry(key)
        }
        if (mode=="public") print "</dl></section>"
        else print "<button>" tr("Salva impostazioni","Save settings") "</button></form></section>"
    }
    if (input_count["phone_info.conf"]) {
        view_clock()
        if (mode!="public") view_language()
    }
    if (mode=="public") {
        print "</main></body></html>"
        return
    }
    if (boot_display==1) {
        start("boot-display",tr("Testo all’avvio","Startup text"))
        print "<label>" tr("Testo del display","Display text") " <input name=\"boot_caption\" maxlength=\"10\" value=\"" escaped(boot_caption) "\"></label>"
        print "<p class=\"hint\">" tr("Fino a 10 lettere A–Z, cifre, spazi o trattini. Il campo vuoto usa il logo Samsung. Il testo si applica al riavvio.","Up to 10 letters A–Z, digits, spaces or hyphens. Leave blank for the Samsung logo. The text takes effect at startup.") "</p>"
        print "<button>" tr("Salva testo di avvio","Save startup text") "</button></form></section>"
    }
    view_keys()
    print "<section id=\"backup\"><h2>" tr("Backup e ripristino","Backup and restore") "</h2>"
    print "<p><a href=\"/cgi-bin/index.cgi?download=backup\">" tr("Scarica backup della configurazione","Download configuration backup") "</a></p>"
    print "<p class=\"hint\">" tr("Comprende rete, account e password SIP, server, codec, orario e tasti. Conserva il file in un luogo riservato. La password del pannello si gestisce nella sua sezione.","Includes network, SIP account and password, servers, codecs, time and keys. Store the file securely. Use the Password section to manage the panel password.") "</p>"
    upload_form("backup",tr("File di backup XML","XML backup file"),tr("Ripristina backup","Restore backup"),".xml,application/xml,text/xml,.smt-backup")
    print "<p class=\"hint\">" tr("Il ripristino sostituisce le impostazioni presenti nel file. Riavvia il telefono per applicare rete, VoIP e orario.","Restore replaces the settings included in the file. Restart the phone to apply network, VoIP and clock settings.") "</p></section>"
    print "<section id=\"files\"><h2>" tr("File sul telefono","Files on the phone") "</h2><dl>"
    print "<dt>" tr("Profilo XML dei tasti","Key profile XML") "</dt><dd><code>/configs/smt-admin-web/keys.xml</code></dd>"
    print "<dt>" tr("Copia usata dal pannello","Copy used by the panel") "</dt><dd><code>/var/tmp/smt-admin/keys.xml</code></dd>"
    if (input_count["line_0.conf"]) print "<dt>" tr("Account SIP","SIP account") "</dt><dd><code>" escaped(cfg "/line_0.conf") "</code></dd>"
    if (input_count["cm.conf"]) print "<dt>" tr("Registrar, proxy e codec","Registrar, proxy and codecs") "</dt><dd><code>" escaped(cfg "/cm.conf") "</code></dd>"
    if (input_count["lan0.conf"]) print "<dt>" tr("Indirizzo IP, gateway e DNS","IP address, gateway and DNS") "</dt><dd><code>" escaped(cfg "/lan0.conf") "</code></dd>"
    if (input_count["phone_info.conf"]) print "<dt>" tr("NTP, fuso orario e lingua","NTP, time zone and language") "</dt><dd><code>" escaped(cfg "/phone_info.conf") "</code></dd>"
    print "</dl><p class=\"hint\">" tr("Per assegnare i tasti fisici, scarica il profilo XML e caricalo nel firmware Samsung.","To assign the physical keys, download the XML profile and load it into the Samsung firmware.") "</p></section>"
    start("password",tr("Password del pannello","Panel password"))
    print "<label>" tr("Password attuale","Current password") " <input type=\"password\" name=\"current_web_password\" autocomplete=\"current-password\" required></label>"
    print "<label>" tr("Nuova password","New password") " <input type=\"password\" name=\"new_web_password\" autocomplete=\"new-password\" maxlength=\"64\" required></label>"
    print "<label>" tr("Conferma nuova password","Confirm new password") " <input type=\"password\" name=\"confirm_web_password\" autocomplete=\"new-password\" maxlength=\"64\" required></label>"
    print "<button>" tr("Cambia password","Change password") "</button></form></section>"
    start("restart",tr("Riavvio","Restart"))
    print "<label>" tr("Password del pannello","Panel password") " <input type=\"password\" name=\"current_web_password\" autocomplete=\"current-password\" maxlength=\"64\" required></label>"
    print "<div class=\"status\"><button name=\"restart\" value=\"normal\">" tr("Riavvia il telefono","Restart the phone") "</button>"
    print "<button name=\"restart\" value=\"setup\">" tr("Riavvia nel menu di installazione","Restart into the setup menu") "</button></div></form>"
    print "<p class=\"hint\">" tr("Il riavvio interrompe le chiamate in corso. Il menu di installazione è quello che si apre tenendo premuto * all’accensione, con S/W Aggiorna e le impostazioni di rete: si apre solo al prossimo avvio e i riavvii successivi tornano normali.","Restarting drops active calls. The setup menu is the one opened by holding * at power-on, with S/W Upgrade and network settings: it opens at the next startup only and later restarts are normal.") "</p></section>"
    if (telnet_available) {
        start("maintenance",tr("Manutenzione","Maintenance"))
        print "<label>" tr("Password del pannello","Panel password") " <input type=\"password\" name=\"current_web_password\" autocomplete=\"current-password\" maxlength=\"64\" required></label>"
        print "<button>" tr("Attiva Telnet","Enable Telnet") "</button></form>"
        print "<p class=\"hint\">" tr("Telnet usa la porta 7223 e le credenziali del telefono.","Telnet uses port 7223 and the phone’s credentials.") "</p></section>"
    }
    print "<p class=\"hint\">" tr("Una password SIP lasciata vuota conserva il valore corrente. Gli indirizzi di rete si applicano al riavvio.","Leave the SIP password blank to keep it. Network addresses take effect after restart.") "</p></main>"
    print "<script>document.querySelectorAll('form[data-upload]').forEach(function(form){"
    print "form.addEventListener('submit',async function(event){event.preventDefault();"
    print "var file=form.querySelector('input[type=file]').files[0], status=form.querySelector('output'), button=form.querySelector('button');"
    print "if(!file||!file.size||file.size>65536){status.textContent='" tr("Scegli un file da 1 a 64 KB.","Choose a file between 1 byte and 64 KB.") "';return;}"
    print "button.disabled=true;status.textContent='" tr("Caricamento in corso…","Uploading…") "';"
    printf "try{var reply=await fetch('/cgi-bin/index.cgi?upload='+form.dataset.upload,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-SMT-Token':'%s'},body:file});",escaped(token)
    print "status.textContent=reply.ok?await reply.text():'" tr("Caricamento rifiutato","Upload rejected") " (HTTP '+reply.status+').';"
    print "}catch(error){status.textContent='" tr("Connessione interrotta. Verifica le impostazioni prima di riprovare.","Connection lost. Check the settings before trying again.") "';}finally{button.disabled=false;}});});</script></body></html>"
}

function view_language() {
    start("language",tr("Lingua","Language"))
    print "<label>" tr("Lingua del telefono e del pannello","Phone and panel language") " <select name=\"phone_language\">"
    clock_option("ITA",tr("ITA","ENG"),"Italiano")
    clock_option("ENG",tr("ITA","ENG"),"English")
    print "</select></label><button>" tr("Salva lingua","Save language") "</button></form>"
    print "<p class=\"hint\">" tr("La lingua del pannello cambia subito. Riavvia il telefono per applicarla al display.","The panel language changes immediately. Restart the phone to apply it to the display.") "</p></section>"
}

function clock_value(name) {
    return config["phone_info.conf" SUBSEP "[NTP_Serv]" SUBSEP name]
}

function clock_zone(    name) {
    name=clock_value("User_Set")+0 ? clock_value("User_TimeZone") : clock_value("TimeZone")
    return length(name) ? name : "Europe/Rome"
}

function clock_option(value,selected,title) {
    printf "<option value=\"%s\"%s>%s</option>",escaped(value),(value==selected?" selected":""),escaped(title)
}

function clock_rule(month,week,day,time,    parts) {
    if (month !~ /^([1-9]|1[0-2])$/ || week !~ /^[1-5]$/ || day !~ /^[0-6]$/ ||
        time !~ /^([0-1][0-9]|2[0-3]):[0-5][0-9](:[0-5][0-9])?$/) return ""
    split(time,parts,":")
    return sprintf("M%d.%d.%d/%d:%d:%d",month,week,day,parts[1],parts[2],parts[3])
}

function read_clock_rule(rule,parts,    time) {
    if (rule !~ /^M[0-9]+\.[0-9]+\.[0-9]+\/[0-9]+:[0-9]+:[0-9]+$/) return ""
    split(substr(rule,2),parts,"[./:]")
    time=sprintf("%02d:%02d:%02d",parts[4],parts[5],parts[6])
    return clock_rule(parts[1],parts[2],parts[3],time)!="" ? time : ""
}

function view_clock_rule(prefix,title,rule,fallback,    parts,time,i,months,weeks,days) {
    time=read_clock_rule(rule,parts)
    if (!length(time)) time=read_clock_rule(fallback,parts)
    split(tr("Gennaio Febbraio Marzo Aprile Maggio Giugno Luglio Agosto Settembre Ottobre Novembre Dicembre",
             "January February March April May June July August September October November December"),months," ")
    split(tr("Prima Seconda Terza Quarta Ultima","First Second Third Fourth Last"),weeks," ")
    split(tr("Domenica Lunedì Martedì Mercoledì Giovedì Venerdì Sabato","Sunday Monday Tuesday Wednesday Thursday Friday Saturday"),days," ")
    printf "<fieldset><legend>%s</legend><label>%s <select name=\"%s_month\">",title,tr("Mese","Month"),prefix
    for (i=1;i<=12;i++) clock_option(i,parts[1],months[i])
    printf "</select></label><label>%s <select name=\"%s_week\">",tr("Settimana","Week"),prefix
    for (i=1;i<=5;i++) clock_option(i,parts[2],weeks[i])
    printf "</select></label><label>%s <select name=\"%s_day\">",tr("Giorno","Day"),prefix
    for (i=0;i<7;i++) clock_option(i,parts[3],days[i+1])
    printf "</select></label><label>%s <input type=\"time\" step=\"1\" name=\"%s_time\" value=\"%s\"></label></fieldset>\n",tr("Ora locale","Local time"),prefix,time
}

function view_clock(    zone,refresh,season,offset,i,name) {
    zone=clock_zone()
    refresh=clock_value("Refresh")
    if (refresh !~ /^[0-9]+$/ || refresh+0<1 || refresh+0>1440) refresh=60
    offset=clock_value((clock_value("User_Set")+0 ? "User_Offset" : "OffSet"))
    season="keep"
    if (clock_value("DST_Mode")=="ENABLE") {
        if (clock_value("DST_StartTime") ~ /^M/ && clock_value("DST_EndTime") ~ /^M/ &&
            clock_value("DST_BiasTime") ~ /^0?1:0?0:0?0$/)
            season="auto"
    } else if (zone in zone_offset && offset ~ /^-?[0-9]+$/) {
        if (offset+0==zone_offset[zone]) season="standard"
        if (offset+0==zone_offset[zone]+60) season="summer"
    } else if (!length(clock_value("DST_Mode")) && !length(offset) && zone=="Europe/Rome") season="auto"
    start("clock",tr("Data e ora","Date and time"))
    if (mode=="public") {
        printf "<dt>%s</dt><dd>%s</dd><dt>%s</dt><dd>%s</dd></dl></section>\n",tr("Server NTP","NTP server"),escaped(clock_value("Addr1")),tr("Fuso orario","Time zone"),escaped(zone)
        return
    }
    printf "<label>%s <input name=\"ntp_primary\" maxlength=\"127\" value=\"%s\"></label>\n",tr("Server NTP","NTP server"),escaped(clock_value("Addr1"))
    printf "<label>%s <input name=\"ntp_secondary\" maxlength=\"127\" value=\"%s\"></label>\n",tr("Server NTP secondario","Secondary NTP server"),escaped(clock_value("Addr2"))
    printf "<label>%s <input name=\"ntp_refresh\" type=\"number\" min=\"1\" max=\"1440\" value=\"%d\" required></label>\n",tr("Intervallo (minuti)","Interval (minutes)"),refresh
    print "<label>" tr("Fuso orario","Time zone") " <select name=\"clock_zone\">"
    if (!(zone in zone_offset) && zone!="Europe/Rome") clock_option(zone,zone,zone)
    if (!("Europe/Rome" in zone_offset)) clock_option("Europe/Rome",zone,tr("Roma (Europe/Rome)","Rome (Europe/Rome)"))
    for (i=1;i<=zone_count;i++) {
        name=zone_name[i]
        clock_option(name,zone,(name=="Europe/Rome"?tr("Roma (Europe/Rome)","Rome (Europe/Rome)"):name))
    }
    print "</select></label><label>" tr("Ora legale e solare","Daylight saving time") " <select name=\"clock_season\">"
    if (season=="keep") clock_option("keep",season,tr("Mantieni l’impostazione attuale","Keep current setting"))
    clock_option("auto",season,tr("Cambio automatico","Automatic"))
    clock_option("standard",season,tr("Ora solare fissa","Always use standard time"))
    clock_option("summer",season,tr("Ora legale fissa","Always use daylight saving time"))
    print "</select></label>"
    view_clock_rule("dst_start",tr("Inizio ora legale","Daylight saving time starts"),clock_value("DST_StartTime"),"M3.5.0/2:0:0")
    view_clock_rule("dst_end",tr("Ritorno all’ora solare","Standard time resumes"),clock_value("DST_EndTime"),"M10.5.0/3:0:0")
    print "<button>" tr("Salva data e ora","Save date and time") "</button><button name=\"clock_action\" value=\"sync\">" tr("Sincronizza ora","Sync now") "</button></form>"
    print "<p class=\"hint\">" tr("Le date di cambio si usano in modalità automatica. «Sincronizza ora» salva e contatta subito il server NTP.","Automatic mode uses the dates above. Sync now saves the settings and contacts the NTP server immediately.") "</p></section>"
}

function ntp_address(value,    labels,n,j) {
    if (value=="" || ipv4(value)) return 1
    if (length(value)>127 || value !~ /[A-Za-z]/) return 0
    n=split(value,labels,".")
    for (j=1;j<=n;j++)
        if (length(labels[j])<1 || length(labels[j])>63 ||
            labels[j] !~ /^[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?$/) return 0
    return 1
}

function write_phone_fields(section,stage,changes,snapshots,    key,parts) {
    if (section in snapshots) {
        printf "%s",snapshots[section] > stage
        return
    }
    for (key in changes) {
        split(key,parts,SUBSEP)
        if (parts[1]==section) print parts[2] "=" changes[key] > stage
    }
}

function write_phone_profile(stage,changes,snapshots,    file,line,i,p,name,section,parts,edits,seen) {
    file="phone_info.conf"
    for (name in changes) {
        split(name,parts,SUBSEP)
        edits[parts[1]]=1
    }
    for (name in snapshots) edits[name]=1
    for (i=1;i<=input_count[file];i++) {
        line=input_line[file SUBSEP i]
        if (line ~ /^\[/) {
            if (section in edits && !(section in seen)) {
                write_phone_fields(section,stage,changes,snapshots)
                seen[section]=1
            }
            section=line
            sub(/^\[/,"",section); sub(/\][ \t]*$/,"",section)
            if (section in seen) continue
        } else if (section in edits) {
            if (section in seen || section in snapshots) continue
            if ((p=index(line,"="))) {
                name=substr(line,1,p-1); gsub(/^[ \t]+|[ \t]+$/,"",name)
                if ((section SUBSEP name) in changes) continue
            }
        }
        print line > stage
    }
    if (section in edits && !(section in seen)) {
        write_phone_fields(section,stage,changes,snapshots)
        seen[section]=1
    }
    for (section in edits) {
        if (section in seen) continue
        print "\n[" section "]" > stage
        write_phone_fields(section,stage,changes,snapshots)
    }
    close(stage)
}

function save_phone_section(section,settings,    name,changes,snapshots) {
    for (name in settings) changes[section SUBSEP name]=settings[name]
    write_phone_profile(app "/save.lock/profile",changes,snapshots)
}

function save_language(    choice,settings) {
    choice=form["phone_language"]
    if (!input_count["phone_info.conf"] || (choice!="ITA" && choice!="ENG")) return
    settings["Language"]=choice
    save_phone_section("Language",settings)
    print "phone-language"
}

function save_clock(    file,zone,season,offset,settings,sync_now,first,last) {
    file="phone_info.conf"
    if (!input_count[file] || !("ntp_primary" in form) || !("ntp_secondary" in form) ||
        !ntp_address(form["ntp_primary"]) || !ntp_address(form["ntp_secondary"]) ||
        form["ntp_refresh"] !~ /^[0-9][0-9]?[0-9]?[0-9]?$/ ||
        form["ntp_refresh"]+0<1 || form["ntp_refresh"]+0>1440) return
    zone=form["clock_zone"]; season=form["clock_season"]
    sync_now=(form["clock_action"]=="sync")
    if (sync_now && form["ntp_primary"]=="" && form["ntp_secondary"]=="" && clock_value("Addr3")=="") {
        print "clock-address-error"
        return
    }
    if (season=="keep") {
        if (zone!=clock_zone()) return
    } else {
        if (season!="auto" && season!="standard" && season!="summer") return
        if (!(zone in zone_offset) && zone!="Europe/Rome") return
        offset=(zone in zone_offset ? zone_offset[zone] : 60)
        settings["User_Set"]=1
        settings["User_TimeZone"]=zone
        settings["User_Offset"]=offset+(season=="summer" ? 60 : 0)
        settings["DST_Mode"]=(season=="auto"?"ENABLE":"DISABLE")
        if (season=="auto") {
            first=clock_rule(form["dst_start_month"],form["dst_start_week"],form["dst_start_day"],form["dst_start_time"])
            last=clock_rule(form["dst_end_month"],form["dst_end_week"],form["dst_end_day"],form["dst_end_time"])
            if (!length(first) || !length(last) || first==last) { print "clock-rule-error"; return }
            settings["DST_StartTime"]=first
            settings["DST_EndTime"]=last
            settings["DST_BiasTime"]="1:0:0"
        }
    }
    settings["Addr1"]=form["ntp_primary"]; settings["Addr2"]=form["ntp_secondary"]
    settings["Refresh"]=form["ntp_refresh"]+0
    save_phone_section("NTP_Serv",settings)
    print (sync_now?"clock-sync":file)
}

function upload_form(type,title,action,accept) {
    printf "<form data-upload=\"%s\"><label>%s<input type=\"file\" accept=\"%s\" required></label><button>%s</button><output role=\"status\" aria-live=\"polite\"></output></form>",type,title,accept,action
}

function basic(password,    letters,raw,output,i,a,b,c) {
    letters="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    raw="admin:" password
    for (i=1;i<=length(raw);i+=3) {
        a=octet[substr(raw,i,1)]+0
        b=octet[substr(raw,i+1,1)]+0
        c=octet[substr(raw,i+2,1)]+0
        output=output substr(letters,int(a/4)+1,1) substr(letters,(a%4)*16+int(b/16)+1,1)
        output=output (i+1<=length(raw)?substr(letters,(b%16)*4+int(c/64)+1,1):"=")
        output=output (i+2<=length(raw)?substr(letters,(c%64)+1,1):"=")
    }
    return output
}

function confirm_web_password(password,    i) {
    if (!length(password) || length(password)>64 || password ~ /[[:cntrl:]]/) return 0
    for (i=32;i<=255;i++) octet[sprintf("%c",i)]=i
    return basic(password)==auth_current
}

function save_password(    new_password,stage) {
    new_password=form["new_web_password"]
    if (!confirm_web_password(form["current_web_password"]) ||
        !length(new_password) || length(new_password)>64 || new_password ~ /[[:cntrl:]]/ ||
        new_password!=form["confirm_web_password"]) {
        print "password-error"
        return
    }
    stage=app "/save.lock/profile"
    print basic(new_password) > stage
    close(stage)
    print "auth"
}

function key_schema(    model) {
    model=toupper(current["hardware"])
    gsub(/[^A-Z0-9]/,"",model)
    if (model ~ /^(SMT)?I310[05][A-Z0-9]*$/) key_limit=5
    else if (model ~ /^(SMT)?I5210[A-Z0-9]*$/) key_limit=14
    else if (model ~ /^(SMT)?I5220[A-Z0-9]*$/) key_limit=24
    else if (model ~ /^(SMT)?I5230[A-Z0-9]*$/) key_limit=30
    else if (model ~ /^(SMT)?I5243[A-Z0-9]*$/) key_limit=14
    else if (model ~ /^(SMT)?I5343[A-Z0-9]*$/) key_limit=10
    else if (model ~ /^(SMT)?I5264[A-Z0-9]*$/) key_limit=64
    else { key_limit=(highest_key>0?highest_key:1); model_unknown=1 }
    key_types="empty callbtn blf urban speed dnd_on dnd_off cf_on cf_off pickup vms intercom group conference parking paging code"
    key_labels["empty"]=tr("Vuoto","Empty"); key_labels["callbtn"]=tr("Linea di chiamata","Line key")
    key_labels["blf"]=tr("Interno / BLF","Extension / BLF"); key_labels["urban"]=tr("Urbana condivisa / BLF","Shared trunk / BLF")
    key_labels["speed"]=tr("Chiamata rapida","Speed dial"); key_labels["pickup"]=tr("Presa chiamata","Call pickup")
    key_labels["vms"]=tr("Messaggi vocali","Voicemail"); key_labels["code"]=tr("Codice funzione","Feature code")
    key_labels["intercom"]=tr("Citofono / cancello","Door phone / gate"); key_labels["group"]=tr("Gruppo di squillo","Ring group")
    key_labels["conference"]=tr("Sala conferenza","Conference room"); key_labels["parking"]=tr("Parcheggio / recupero","Park / retrieve")
    key_labels["paging"]=tr("Annuncio / interfono","Paging / intercom")
    dial_choices="speed|pickup|intercom|group|conference|parking|paging|code"
    preset["dnd_on"]="*78"; key_labels["dnd_on"]=tr("DND attiva","Enable DND")
    preset["dnd_off"]="*79"; key_labels["dnd_off"]=tr("DND disattiva","Disable DND")
    preset["cf_on"]="*72"; key_labels["cf_on"]=tr("Inoltro attiva","Enable forwarding")
    preset["cf_off"]="*73"; key_labels["cf_off"]=tr("Inoltro disattiva","Disable forwarding")
}

function xml_attribute(line,name,    value) {
    if (!match(line,"[ \t]" name "=\"[^\"]*\"")) return ""
    value=substr(line,RSTART+length(name)+3,RLENGTH-length(name)-4)
    gsub(/&quot;/,"\"",value); gsub(/&apos;/,"\047",value)
    gsub(/&lt;/,"<",value); gsub(/&gt;/,">",value); gsub(/&amp;/,"\\&",value)
    return value
}

function read_key(line,    pos,attribute,value,parts,t,count) {
    if (line !~ /^[ \t]*<button[ \t]/) return 0
    value=xml_attribute(line,"index")
    if (value !~ /^[0-9]+$/ || value+0<1 || value+0>256) return 0
    pos=value+0
    key_original[pos]=line
    if (pos>highest_key) highest_key=pos
    attribute=xml_attribute(line,"attribute")
    key_caption[pos]=xml_attribute(line,"display")
    value=xml_attribute(line,"num")
    if (attribute=="callbtn" || attribute=="vms") key_type[pos]=attribute
    else if (attribute=="dssblf") {
        count=split(value,parts,"[|]")
        key_destination[pos]=parts[1]
        if (count==4 && parts[3]==parts[1] && parts[4]==parts[1]) {
            key_type[pos]="blf"; key_pickup[pos]=parts[2]
        } else if (count==1) {
            key_type[pos]=(tolower(key_caption[pos]) ~ /^urbana/ || line ~ /<!-- panel:urban -->[ \t]*$/ ? "urban" : "blf")
        } else key_type[pos]="keep"
    } else if (attribute=="spd") {
        key_type[pos]=(value ~ /^\*/ ? "code" : "speed")
        key_destination[pos]=value
        for (t in preset) if (value==preset[t]) key_type[pos]=t
        if (match(line,"<!-- panel:(" dial_choices ") -->[ \t]*$")) {
            t=substr(line,RSTART+11,RLENGTH-11)
            sub(/ -->[ \t]*$/,"",t)
            key_type[pos]=t
        }
    } else key_type[pos]="keep"
    return pos
}

function view_keys(    pos,n,options,i,t,kind,dest) {
    print "<section id=\"keys\"><h2>" tr("Tasti programmabili","Programmable keys") "</h2>"
    printf tr("<p class=\"hint\">%s · %d posizioni del profilo%s</p>","<p class=\"hint\">%s · %d key positions%s</p>"),escaped(current["hardware"]),key_limit,(model_unknown?tr(" (modello da verificare)"," (unverified model)"):"")
    printf "<form class=\"keys-form\" method=\"post\" action=\"/cgi-bin/index.cgi\"><input type=\"hidden\" name=\"section\" value=\"keys\"><input type=\"hidden\" name=\"token\" value=\"%s\">",escaped(token)
    print "<table class=\"keys-table\"><thead><tr><th>" tr("Tasto","Key") "</th><th>" tr("Funzione","Function") "</th><th>" tr("Etichetta","Label") "</th><th>" tr("Numero o codice","Number or code") "</th><th>" tr("Codice di presa","Pickup code") "</th></tr></thead><tbody>"
    n=split(key_types,options," ")
    for (pos=1;pos<=key_limit;pos++) {
        kind=(pos in key_type?key_type[pos]:"empty")
        dest=key_destination[pos]
        printf "<tr><th scope=\"row\">%s %d</th><td data-label=\"%s\"><select name=\"kind%d\" aria-label=\"%s %d\">",tr("Tasto","Key"),pos,tr("Funzione","Function"),pos,tr("Funzione tasto","Key function"),pos
        if (kind=="keep") print "<option value=\"keep\" selected>" tr("Funzione attuale","Current function") "</option>"
        for (i=1;i<=n;i++) {
            t=options[i]
            printf "<option value=\"%s\"%s>%s</option>",t,(t==kind?" selected":""),key_labels[t]
        }
        printf "</select></td><td data-label=\"%s\"><input name=\"caption%d\" aria-label=\"%s %d\" maxlength=\"40\" value=\"%s\"></td>",tr("Etichetta","Label"),pos,tr("Etichetta tasto","Key label"),pos,escaped(key_caption[pos])
        printf "<td data-label=\"%s\"><input name=\"dest%d\" aria-label=\"%s %d\" inputmode=\"tel\" maxlength=\"24\" value=\"%s\"></td>",tr("Numero o codice","Number or code"),pos,tr("Numero o codice tasto","Key number or code"),pos,escaped(dest)
        printf "<td data-label=\"%s\"><input name=\"pickup%d\" aria-label=\"%s %d\" inputmode=\"tel\" maxlength=\"24\" value=\"%s\"></td></tr>\n",tr("Codice di presa","Pickup code"),pos,tr("Presa tasto","Key pickup code"),pos,escaped(key_pickup[pos])
    }
    print "</tbody></table><button>" tr("Salva profilo tasti","Save key profile") "</button></form>"
    print "<p class=\"hint\">" tr("Per un interno con LED scegli BLF. Il codice di presa è facoltativo per BLF e va configurato anche sul centralino. Le urbane condivise richiedono un interno di servizio e un hint sul centralino.","Use BLF for an extension with an indicator light. You can add a pickup code configured on the PBX. Shared trunks require a service extension and a hint on the PBX.") "</p>"
    print "<p class=\"hint\">" tr("Per park, citofono, conferenza, gruppi e altre funzioni del centralino usa il numero o il codice previsto dal PBX. I predefiniti DND e inoltro usano i codici FreePBX già collaudati.","Use the number or code assigned by the PBX for parking, door phones, conferences, groups and other features. The DND and call forwarding presets use the FreePBX feature codes.") "</p>"
    print "<p><a href=\"/cgi-bin/index.cgi?download=keys\">" tr("Scarica keys.xml","Download keys.xml") "</a></p>"
    upload_form("keys",tr("Profilo Samsung KeyProfile","Samsung KeyProfile file"),tr("Importa profilo tasti","Import key profile"),".xml,application/xml,text/xml")
    print "</section>"
}

function key_button(pos,type,cap,dest,pickup,    attrs,number,marker) {
    if (type=="empty") return ""
    if (type=="callbtn") attrs="attribute=\"callbtn\" code=\"0\""
    else if (type=="vms") attrs="attribute=\"vms\""
    else if (type=="blf" || type=="urban") {
        number=type=="blf" && length(pickup) ? dest "|" pickup "|" dest "|" dest : dest
        attrs="attribute=\"dssblf\" blf_id=\"" dest "\" num=\"" number "\" call_history=\"0\" digit_map=\"0\""
    } else attrs="attribute=\"spd\" num=\"" dest "\" call_history=\"0\" digit_map=\"0\""
    if (type=="urban" || type ~ ("^(" dial_choices ")$")) marker=" <!-- panel:" type " -->"
    return "    <button index=\"" pos "\" line_num=\"" current["number"] "\" display=\"" escaped(cap) "\" " attrs " />" marker
}

function save_key(    pos,cap,num,pickup,kind,line,seen,stage,i,changed,fieldname,replacement,edited) {
    if (current["number"] !~ /^[0-9]+$/) return
    for (fieldname in form) {
        if (fieldname !~ /^kind[0-9]+$/) continue
        pos=substr(fieldname,5)+0
        if (pos<1 || pos>key_limit) return
        kind=form[fieldname]
        if (kind=="keep") continue
        if (!(kind in key_labels)) return
        cap=form["caption" pos]; num=form["dest" pos]; pickup=form["pickup" pos]
        if (kind in preset) num=preset[kind]
        if (kind=="callbtn" || kind=="vms" || kind=="empty") num=""
        if (kind!="blf") pickup=""
        if (length(cap)>40 || cap ~ /[[:cntrl:]]/) return
        if (length(num)>24 || (length(num) && num !~ /^\+?[0-9*#]+$/)) return
        if ((kind=="blf" || kind=="urban") && num !~ /^[0-9]+$/) return
        if (kind ~ ("^(" dial_choices ")$") && !length(num)) return
        if (length(pickup) && (length(pickup)>24 || pickup !~ /^[0-9*#]+$/)) return
        if (kind=="empty" && !(pos in key_original)) continue
        if (kind==key_type[pos] && cap==key_caption[pos] &&
            num==key_destination[pos] && pickup==key_pickup[pos]) continue
        if (kind!="empty" && !length(cap)) cap=key_labels[kind]
        replacement[pos]=key_button(pos,kind,cap,num,pickup)
        edited[pos]=1
        changed++
    }
    if (!changed) { print "keys-unchanged"; return }
    stage=app "/save.lock/profile"
    for (i=1;i<=key_count;i++) {
        line=key_xml[i]
        pos=key_position[i]
        if (pos in edited) {
            if (length(replacement[pos])) print replacement[pos] > stage
            delete edited[pos]
            continue
        }
        if (line ~ /^[ \t]*<\/programmable_button>/) {
            for (pos=1;pos<=key_limit;pos++)
                if (pos in edited && length(replacement[pos])) print replacement[pos] > stage
            seen=1
        }
        print line > stage
    }
    close(stage)
    if (seen) print "keys.xml"
}

function action_schema() {
    action_count=split("startup registered unregistered registration_failed incoming ring_start ring_stop outgoing established terminated busy missed idle_busy busy_idle hold resume transfer mwi dnd_on dnd_off forward_on forward_off",action_id," ")
    action_label["startup"]=tr("Avvio completato","Setup completed")
    action_label["registered"]=tr("Account SIP registrato","Registration succeeded")
    action_label["unregistered"]=tr("Registrazione SIP disattivata","Registration disabled")
    action_label["registration_failed"]=tr("Registrazione SIP fallita","Registration failed")
    action_label["incoming"]=tr("Chiamata in ingresso","Incoming call")
    action_label["ring_start"]=tr("Inizio squillo","Ringing started")
    action_label["ring_stop"]=tr("Fine squillo","Ringing stopped")
    action_label["outgoing"]=tr("Chiamata in uscita","Outgoing call")
    action_label["established"]=tr("Chiamata risposta","Call established")
    action_label["terminated"]=tr("Chiamata terminata / agganciata","Call terminated")
    action_label["busy"]=tr("Occupato SIP","SIP busy")
    action_label["missed"]=tr("Chiamata persa","Missed call")
    action_label["idle_busy"]=tr("Da inattivo a occupato in chiamata","Idle to busy on a call")
    action_label["busy_idle"]=tr("Da occupato a inattivo","Busy to idle")
    action_label["hold"]=tr("Chiamata in attesa","Call held")
    action_label["resume"]=tr("Chiamata ripresa","Call resumed")
    action_label["transfer"]=tr("Trasferimento SIP accettato","SIP transfer accepted")
    action_label["mwi"]=tr("Notifica segreteria","Message waiting indication")
    action_label["dnd_on"]=tr("DND attivato","DND enabled")
    action_label["dnd_off"]=tr("DND disattivato","DND disabled")
    action_label["forward_on"]=tr("Inoltro incondizionato attivato","Unconditional forwarding enabled")
    action_label["forward_off"]=tr("Inoltro incondizionato disattivato","Unconditional forwarding disabled")
}

function view_actions(    line,i,p,key) {
    action_schema()
    while (actions_readable && (getline line < actions_config)>0) {
        p=index(line,"=")
        key=substr(line,1,p-1)
        if (p && (key in action_label)) action_url[key]=substr(line,p+1)
    }
    if (actions_readable) close(actions_config)
    start("actions","Action URL")
    print "<p class=\"hint\" style=\"grid-column:1/-1\">" tr("Il telefono invia una richiesta HTTP GET quando si verifica un evento. Lascia vuoti gli eventi che vuoi disattivare. Inserisci un URL HTTP con un indirizzo IPv4.","The phone sends an HTTP GET request when an event occurs. Leave fields blank to disable those events. Use HTTP URLs with an IPv4 address.") "</p>"
    for (i=1;i<=action_count;i++) {
        key=action_id[i]
        printf "<label>%s<input type=\"text\" inputmode=\"url\" maxlength=\"200\" name=\"act_%s\" value=\"%s\"></label>\n",action_label[key],key,escaped(action_url[key])
    }
    print "<p class=\"hint\" style=\"grid-column:1/-1\">" tr("Variabili facoltative","Optional variables") " <code>$event $ip $model $call_id $local_number $remote_number $duration</code></p>"
    print "<button>" tr("Salva Action URL","Save Action URLs") "</button></form></section>"
}

function allowed_action(value,    endpoint,path,parts,port,varname) {
    if (value=="") return 1
    if (length(value)>200 || value !~ /^http:\/\/[0-9.]+(:[0-9]+)?\// || value !~ /^[!-~]+$/ || value ~ /[#"<>\\]/) return 0
    endpoint=substr(value,8)
    path=substr(endpoint,index(endpoint,"/"))
    sub(/\/.*/,"",endpoint)
    split(endpoint,parts,":")
    port=parts[2]
    if (!ipv4(parts[1]) || (port!="" && (port+0<1 || port+0>65535))) return 0
    while (match(path,/\$[A-Za-z0-9_]+/)) {
        varname=substr(path,RSTART+1,RLENGTH-1)
        if (varname !~ /^(event|ip|model|call_id|local_number|remote_number|duration)$/) return 0
        path=substr(path,1,RSTART-1) substr(path,RSTART+RLENGTH)
    }
    return index(path,"$")==0
}

function save_actions(    i,key,value,stage) {
    if (actions_config=="") return
    action_schema()
    for (i=1;i<=action_count;i++) {
        key=action_id[i]
        if (!("act_" key in form) || !allowed_action(form["act_" key])) { print "actions-invalid"; return }
    }
    stage=app "/save.lock/profile"
    printf "%s", "" > stage
    for (i=1;i<=action_count;i++) {
        key=action_id[i]; value=form["act_" key]
        if (value!="") print key "=" value > stage
    }
    close(stage)
    print "actions-saved"
}

function yeastar_explain(code) {
    if (code=="manual") return tr("Configurazione manuale attiva.","Manual configuration enabled.")
    if (code=="applied") return tr("Profilo Yeastar applicato.","Yeastar profile applied.")
    if (code=="downloaded") return tr("Profilo scaricato dal centralino.","Profile downloaded from the PBX.")
    if (code=="registering") return tr("Registrazione SIP su Yeastar in corso.","Registering with Yeastar.")
    if (code=="registration-failed") return tr("Registrazione Yeastar fallita. Configurazione precedente ripristinata.","Yeastar registration failed. The previous configuration was restored.")
    if (code=="rejected-xml") return tr("Profilo rifiutato: formato XML o sezione SIP assente.","Profile rejected: invalid XML or missing SIP section.")
    if (code=="rejected-sip") return tr("Profilo rifiutato: account SIP1, credenziali, indirizzo/porta del registrar o trasporto non compatibili.","Profile rejected: incompatible SIP1 account, credentials, registrar address/port, or transport.")
    if (code=="rejected-keys") return tr("Profilo rifiutato: tipo, destinazione o posizione di un tasto non compatibile.","Profile rejected: incompatible key type, destination or position.")
    if (code=="rejected-config") return tr("Profilo rifiutato: configurazione SIP locale incompleta o campi duplicati.","Profile rejected: incomplete local SIP configuration or duplicate fields.")
    if (code=="rejected") return tr("Profilo Yeastar non compatibile.","Yeastar profile could not be applied.")
    if (code=="download-failed") return tr("Risposta PnP ricevuta, ma il download del profilo è fallito.","PnP replied, but the profile download failed.")
    if (code=="config-busy") return tr("Profilo ricevuto. La configurazione è occupata: riprova dopo il salvataggio.","Profile received. Settings are busy: try again after saving finishes.")
    if (code=="discovery-error") return tr("Ricerca PnP interrotta. Verifica la connessione del telefono.","PnP discovery stopped. Check the phone network connection.")
    if (code=="waiting") return tr("Nessuna risposta PnP valida. Verifica sottorete, MAC e assegnazione SIP1 in Yeastar.","No valid PnP reply. Check subnet, MAC and SIP1 assignment in Yeastar.")
    if (code=="searching" || code=="") return tr("Ricerca della centrale Yeastar.","Looking for the Yeastar PBX.")
    if (code=="pnp-attempt") return tr("Tentativo PnP","PnP attempt")
    if (code=="provisioning-url") return tr("Link di provisioning ricevuto","Received provisioning URL")
    if (code=="sip-password") return tr("Password SIP ricevuta","Received SIP password")
    if (code=="field-missing") return tr("Campo assente nel profilo","Field absent from profile")
    if (code=="field-empty") return tr("Campo assente nel profilo, lasciato vuoto","Field absent from profile, left blank")
    if (code=="field-retained") return tr("Campo assente nel profilo, mantenuto il valore locale","Field absent from profile, kept the local value")
    if (code=="field-skipped") return tr("Campo non rappresentabile sul telefono","Field cannot be represented on this phone")
    if (code=="key-missing") return tr("Posizione tasto assente nel profilo","Key position absent from profile")
    if (code=="key-skipped") return tr("Tasto non applicabile","Key could not be applied")
    if (code=="phonebook-updated") return tr("Rubrica Yeastar caricata nella rubrica di sistema, contatti","Yeastar directory loaded into the system phonebook, contacts")
    if (code=="phonebook-cleared") return tr("Configurazione manuale: rubrica Yeastar rimossa dal telefono.","Manual configuration: Yeastar directory removed from the phone.")
    if (code=="phonebook-failed") return tr("Aggiornamento della rubrica Yeastar non riuscito","Yeastar directory update failed")
    if (code=="key-over-limit") return tr("Tasto configurato oltre i tasti del modello, ignorato","Configured key beyond this model's keys, ignored")
    if (code=="detail-too-large") return tr("Dettaglio troppo lungo per lo storico","Detail too large for the history")
    if (code=="conversion-notices-limited") return tr("Limite dei messaggi diagnostici per questo profilo raggiunto.","Diagnostic message limit reached for this profile.")
    if (code=="profile-unreadable") return tr("Il file contiene dichiarazioni XML non supportate.","The file contains unsupported XML declarations.")
    if (code=="profile-save-failed") return tr("Impossibile salvare la copia del profilo.","Could not save the profile copy.")
    if (code=="conversion-error") return tr("Errore di lettura o scrittura durante la conversione.","Read or write error during conversion.")
    if (code=="local-profile") return tr("Applicazione del profilo XML locale.","Applying the local XML profile.")
    if (code=="remote-reprovision") return tr("Riprovisioning richiesto da Yeastar.","Reprovision requested by Yeastar.")
    if (code=="remote-reboot") return tr("Riavvio richiesto da Yeastar.","Reboot requested by Yeastar.")
    if (code=="remote-busy") return tr("Comando Yeastar rinviato per manutenzione in corso.","Yeastar command deferred during maintenance.")
    if (code=="no-changes") return tr("Profilo elaborato. Nessuna modifica alle impostazioni.","Profile processed. Settings already up to date.")
    if (code=="account-incomplete") return tr("Impostazioni ricevute applicate. L’account SIP è incompleto.","Received settings applied. The SIP account is incomplete.")
    return ""
}

function view_yeastar_editor() {
    print "<details><summary>" tr("Editor profilo XML","XML profile editor") "</summary>"
    print "<p><button type=\"button\" id=\"yeastar-received\">" tr("Carica ultimo profilo ricevuto","Load last received profile") "</button> <button type=\"button\" id=\"yeastar-local\">" tr("Carica copia locale","Load local copy") "</button></p>"
    print "<textarea id=\"yeastar-xml\" rows=\"16\" style=\"width:100%;font-family:monospace\" spellcheck=\"false\" aria-label=\"XML\"></textarea>"
    print "<p><button type=\"button\" id=\"yeastar-save\">" tr("Salva copia locale","Save local copy") "</button> <button type=\"button\" id=\"yeastar-apply\">" tr("Salva e applica copia locale","Save and apply local copy") "</button></p>"
    print "<p id=\"yeastar-edit-result\" role=\"status\"></p></details><script>"
    print "(function(){var xml=document.getElementById('yeastar-xml'),result=document.getElementById('yeastar-edit-result');"
    print "function wire(id,url,save){var button=document.getElementById(id);button.addEventListener('click',async function(){button.disabled=true;try{"
    print "var data=save?new TextEncoder().encode(xml.value):null;if(save&&(!data.length||data.length>131072)){result.textContent='" tr("Inserisci un XML tra 1 e 131072 byte.","Enter an XML file between 1 and 131072 bytes.") "';return;}"
    print "var response=await fetch('/cgi-bin/index.cgi?'+url,save?{method:'POST',headers:{'Content-Type':'application/octet-stream','X-SMT-Token':'" escaped(token) "'},body:data}:{cache:'no-store'});"
    print "if(!response.ok)throw Error(response.status);var body=await response.text();if(save){result.textContent=body;}else if(body){xml.value=body;result.textContent='';}else{result.textContent='" tr("Nessuna copia disponibile.","No copy available.") "';}"
    print "}catch(error){result.textContent='" tr("Operazione non riuscita.","Operation failed.") "';}finally{button.disabled=false;}});}"
    print "wire('yeastar-received','edit=yeastar-received',false);wire('yeastar-local','edit=yeastar-local',false);wire('yeastar-save','upload=yeastar-save',true);wire('yeastar-apply','upload=yeastar-apply',true);})();</script>"
}

function view_yeastar_history(    line,event,details,message,page,total,first,last,pos,rows,head,bytes) {
    print "<details open id=\"yeastar-log\"><summary>" tr("Log provisioning","Provisioning log") "</summary>"
    print "<p class=\"hint\">" tr("Fino a 50 KiB. Quando lo spazio si riduce, gli eventi più recenti sostituiscono quelli più vecchi.","Up to 50 KiB. When space runs low, newer events replace older ones.") "</p><ul>"
    if (yeastar_history_error=="history-low-space") print "<li>" tr("Scrittura dello storico sospesa per lasciare spazio alle impostazioni.","History writes paused to leave space for settings.") "</li>"
    else if (yeastar_history_error!="") print "<li>" tr("Impossibile aggiornare lo storico. Controlla lo spazio disponibile.","Could not update the history. Check available storage.") "</li>"
    if (yeastar_history_readable) {
        head=1
        while ((getline line < yeastar_history)>0) {
            if (length(line)>1024) line=substr(line,1,1020) " ..."
            total++
            rows[total]=line
            bytes+=length(line)+1
            while (bytes>51200) {
                bytes-=length(rows[head])+1
                delete rows[head]
                head++
            }
        }
        close(yeastar_history)
        page=yeastar_log_page+0
        if (total && page>int((total-head)/30)) page=int((total-head)/30)
        last=total-page*30
        first=(last-29>head ? last-29 : head)
        for (pos=first;pos<=last;pos++) {
            line=rows[pos]
            split(line,event,"[|]")
            message=yeastar_explain(event[2])
            details=substr(line,length(event[1])+length(event[2])+3)
            if (message=="" || event[1] !~ /^[0-9 :.-]+$/) print "<li><code>" escaped(line) "</code></li>"
            else print "<li><time>" escaped(event[1]) "</time> · " message (details!="" ? " <code>" (event[2]=="registration-failed" ? "SIP " : "") escaped(details) "</code>" : "") "</li>"
        }
    }
    if (!total) print "<li>" tr("Nessun evento registrato.","No events recorded.") "</li>"
    print "</ul><p>"
    if (page>0) print "<a href=\"/cgi-bin/index.cgi?log=" (page-1) "#yeastar-log\">" tr("Più recenti","Newer") "</a> "
    if (first>head && page<99) print "<a href=\"/cgi-bin/index.cgi?log=" (page+1) "#yeastar-log\">" tr("Più vecchi","Older") "</a> "
    if (total) print "<a href=\"/cgi-bin/index.cgi?download=yeastar-log\">" tr("Scarica storico","Download history") "</a>"
    print "</p></details>"
}

function view_yeastar(    message) {
    start("yeastar","Yeastar")
    print "<label><input type=\"checkbox\" name=\"yeastar_auto\" value=\"1\"" (yeastar_mode=="auto" ? " checked" : "") "> " tr("Attiva autoprovisioning","Enable auto provisioning") "</label>"
    print "<label>" tr("IP centrale (opzionale)","PBX IP (optional)") " <input name=\"yeastar_server\" value=\"" escaped(yeastar_server) "\"></label>"
    message=yeastar_explain(yeastar_status!="" ? yeastar_status : (yeastar_mode=="manual" ? "manual" : ""))
    print "<p>" message "</p><button>" tr("Salva e applica","Save and apply") "</button></form>"
    view_yeastar_editor()
    view_yeastar_history()
    print "</section>"
}

function save_yeastar(    server,octet,i,stage,manual) {
    if (!length(yeastar_mode)) return
    server=form["yeastar_server"]
    if (length(server)) {
        if (split(server,octet,".")!=4) return
        for (i=1;i<=4;i++) if (octet[i] !~ /^[0-9]+$/ || length(octet[i])>3 || octet[i]+0>255) return
        if (octet[1]+0==0 || octet[1]+0==127 || octet[1]+0>=224) return
        server=(octet[1]+0) "." (octet[2]+0) "." (octet[3]+0) "." (octet[4]+0)
    }
    if (("yeastar_auto" in form) && form["yeastar_auto"]!="1") return
    manual=form["yeastar_auto"]!="1"
    stage=app "/save.lock/profile"
    print "Mode=" (manual ? "manual" : "auto") > stage
    print "Server=" server > stage
    close(stage)
    print (manual ? "yeastar-manual" : "yeastar-auto")
}

function save(    section,i,key,target,stage,line,ns,p,name,old,replacement,changed,caption) {
    if (!valid || !length(token) || form["token"]!=token) return
    section=form["section"]
    if (section=="yeastar") { save_yeastar(); return }
    if (section=="actions") { save_actions(); return }
    if (section=="boot-display" && boot_display==1) {
        if (!("boot_caption" in form)) return
        caption=form["boot_caption"]
        gsub(/^ +| +$/,"",caption)
        if (length(caption)>10 || caption ~ /[^A-Za-z0-9 -]/) { print "boot-caption-invalid"; return }
        stage=app "/save.lock/profile"
        print toupper(caption) > stage
        close(stage)
        print "boot-caption"
        return
    }
    if (yeastar_mode=="auto" && (section=="line" || section=="sip" || section=="keys")) {
        print "yeastar-managed"
        return
    }
    if (section=="password") { save_password(); return }
    if (section=="restart") {
        if (form["restart"]!="normal" && form["restart"]!="setup") return
        if (!confirm_web_password(form["current_web_password"])) print "maintenance-password-error"
        else print "restart-" form["restart"]
        return
    }
    if (section=="maintenance") {
        if (!confirm_web_password(form["current_web_password"])) print "maintenance-password-error"
        else print "maintenance-telnet"
        return
    }
    if (section=="keys") { save_key(); return }
    if (section=="clock") { save_clock(); return }
    if (section=="language") { save_language(); return }
    for (i=1;i<=count;i++) {
        key=field[i]
        if (area[key]!=section || !(key in form)) continue
        if (!exists[key] || !allowed(key,form[key])) return
        if (kind[key]=="password" && form[key]=="") continue
        if (form[key]==current[key]) continue
        target=filename[key]
        replacement[namespace[key] SUBSEP param[key]]=form[key]
        changed++
    }
    if (!changed) return
    stage=app "/save.lock/profile"
    for (i=1;i<=input_count[target];i++) {
        line=input_line[target SUBSEP i]
        if (line ~ /^\[/) ns=substr(line,2,length(line)-2)
        p=index(line,"=")
        if (p) {
            name=substr(line,1,p-1); gsub(/^[ \t]+|[ \t]+$/, "", name)
            key=ns SUBSEP name
            if (key in replacement) {
                old=substr(line,p+1); sub(/^[ \t]+/, "", old)
                line=substr(line,1,p) (old ~ /^"/ ? "\"" replacement[key] "\"" : replacement[key])
            }
        }
        print line > stage
    }
    close(stage)
    print target
}

function parse_key_import(xml,    phase,tag,comment,until_close,element,attributes,name,value,quote,pos,index_limit,has_display,started,rows,rendered,row_open,seen) {
    sub(/^\357\273\277/,"",xml)
    index_limit=model_unknown?256:key_limit
    while (length(xml)) {
        sub(/^[[:space:]]+/,"",xml)
        if (!length(xml)) break
        if (substr(xml,1,4)=="<!--") {
            until_close=index(xml,"-->")
            if (!until_close) return ""
            comment=substr(xml,5,until_close-5)
            if (index(comment,"--")) return ""
            if (rows && phase==2 && comment ~ /^[ ]panel:[a-z_]+[ ]$/ && row_open) {
                rendered=rendered " <!--" comment "-->\n"
                row_open=0
            }
            xml=substr(xml,until_close+3)
            continue
        }
        if (row_open) { rendered=rendered "\n"; row_open=0 }
        if (!started && match(xml,/^<\?xml[[:space:]][^<>]*\?>/)) {
            tag=toupper(substr(xml,1,RLENGTH))
            if (tag ~ /ENCODING/ && tag !~ /ENCODING[[:space:]]*=[[:space:]]*("UTF-8"|\047UTF-8\047)/) return ""
            xml=substr(xml,RLENGTH+1); started=1; continue
        }
        started=1
        if (!match(xml,/^<[^<>]+>/)) return ""
        tag=substr(xml,1,RLENGTH); xml=substr(xml,RLENGTH+1)
        if (phase==0 && tag ~ /^<KeyProfile[[:space:]]*>$/) { phase=1; continue }
        if (phase==1 && tag ~ /^<programmable_button[[:space:]]*>$/) { phase=2; continue }
        if (phase==2 && tag ~ /^<\/programmable_button[[:space:]]*>$/) { phase=3; continue }
        if (phase==3 && tag ~ /^<\/KeyProfile[[:space:]]*>$/) { phase=4; continue }
        if (phase!=2 || !match(tag,/^<(button|display)[[:space:]]/)) return ""
        element=substr(tag,2,RLENGTH-2)
        attributes=substr(tag,RLENGTH)
        for (name in seen) delete seen[name]
        pos=0
        tag="    <" element
        while (match(attributes,/^[[:space:]]+[A-Za-z_][A-Za-z_0-9.-]*[[:space:]]*=[[:space:]]*/)) {
            name=substr(attributes,1,RLENGTH); attributes=substr(attributes,RLENGTH+1)
            sub(/^[[:space:]]+/,"",name); sub(/[[:space:]]*=.*/,"",name)
            if (name in seen) return ""
            seen[name]=1
            quote=substr(attributes,1,1)
            if (quote!="\"" && quote!="\047") return ""
            until_close=index(substr(attributes,2),quote)
            if (!until_close) return ""
            value=substr(attributes,2,until_close-1); attributes=substr(attributes,until_close+2)
            gsub(/[\t\r\n]/," ",value)
            comment=value
            gsub(/&(amp|quot|apos|lt|gt);/,"",comment)
            if (comment ~ /[&<>]/ || length(value)>300) return ""
            gsub(/"/,"\\&quot;",value)
            if (name=="index") {
                if (value !~ /^[0-9]+$/ || value+0<1 || value+0>index_limit) return ""
                pos=value+0
            }
            tag=tag " " name "=\"" value "\""
        }
        if (attributes !~ /^[[:space:]]*\/>$/) return ""
        if (element=="display") {
            if (has_display || rows || !("charset" in seen)) return ""
            has_display=1
            # The generated profile is always stored as UTF-8.
            continue
        }
        if (!pos || (pos in imported_position) || !("attribute" in seen)) return ""
        imported_position[pos]=1
        rendered=rendered tag " />"
        row_open=1; rows++
    }
    if (phase!=4) return ""
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<KeyProfile>\n  <programmable_button>\n    <display charset=\"utf-8\" />\n" rendered "  </programmable_button>\n</KeyProfile>\n"
}

function add_legacy_backup_line(line,    file) {
    if (FNR==1) { backup_valid=(line=="SMT-BACKUP-1"); return }
    if (line ~ /^@(line_0\.conf|cm\.conf|lan0\.conf|keys\.xml)$/) {
        file=substr(line,2)
        if (file in restore_data) backup_valid=0
        restore_file=file; restore_data[file]=""
    } else if (substr(line,1,1)=="|" && length(restore_file)) {
        restore_data[restore_file]=restore_data[restore_file] substr(line,2) "\n"
    } else backup_valid=0
}

function add_backup_xml(line,    file,payload,entities) {
    if (FNR==1) {
        sub(/^\357\273\277/,"",line)
        backup_valid=(line ~ /^<\?xml[[:space:]]+version="1\.0"[[:space:]]+encoding="UTF-8"[[:space:]]*\?>$/)
        return
    }
    sub(/^[ \t]+/,"",line); sub(/[ \t]+$/,"",line)
    if (!length(line)) return
    if (!backup_root && line=="<SamsungBackup version=\"1\">") { backup_root=1; return }
    if (backup_root!=1) { backup_valid=0; return }
    if (!length(restore_file)) {
        if (line=="</SamsungBackup>") { backup_root=2; return }
        if (line ~ /^<File name="(line_0\.conf|cm\.conf|lan0\.conf|phone_info\.conf|keys\.xml)">$/) {
            file=substr(line,13,length(line)-14)
            if (file in restore_data) backup_valid=0
            restore_file=file; restore_data[file]=""
            return
        }
    } else {
        if (line=="</File>") { restore_file=""; return }
        if (line ~ /^<Line>[^<>]*<\/Line>$/) {
            payload=substr(line,7,length(line)-13)
            entities=payload; gsub(/&(amp|lt|gt|quot|apos);/,"",entities)
            if (index(entities,"&")) { backup_valid=0; return }
            gsub(/&lt;/,"<",payload); gsub(/&gt;/,">",payload); gsub(/&quot;/,"\"",payload)
            gsub(/&apos;/,"\047",payload); gsub(/&amp;/,"\\&",payload)
            restore_data[restore_file]=restore_data[restore_file] payload "\n"
            return
        }
    }
    backup_valid=0
}

function valid_native_backup(file,data,    marker,lines,total,i,name,value,section,expected,hardware) {
    expected=(file=="cm.conf"?"[Version]":(file=="line_0.conf"?"[LineInfo]":"[Properties]"))
    total=split(data,lines,"\n")
    for (i=1;i<=total;i++) {
        value=lines[i]
        sub(/^[ \t]+/,"",value); sub(/[ \t]+$/,"",value)
        if (!length(value) || value ~ /^[#;]/) continue
        if (value ~ /^\[[^][]+\]$/) {
            section=value
            if (section==expected) marker=1
            continue
        }
        if (!match(value,/^[A-Za-z_0-9][A-Za-z_0-9.-]*[ \t]*=/)) return 0
        name=substr(value,1,RLENGTH-1); sub(/[ \t]+$/,"",name)
        value=substr(value,RLENGTH+1); sub(/^[ \t]+/,"",value)
        if (section=="[Version]" && name=="HW") { gsub(/"/,"",value); hardware=value }
    }
    return marker && (file!="cm.conf" || !length(current["hardware"]) || hardware==current["hardware"])
}

function read_phone_backup(data,snapshots,    lines,n,i,section,line) {
    n=split(data,lines,"\n")
    for (i=1;i<=n;i++) {
        line=lines[i]
        sub(/^[ \t]+|[ \t]+$/,"",line); sub(/[ \t]+$/,"",line)
        if (line ~ /^\[(NTP_Serv|Language)\]$/) {
            section=substr(line,2,length(line)-2)
            if (section in snapshots) return 0
            snapshots[section]=""
        } else {
            if (!length(section)) return 0
            if (!length(line) || line ~ /^[#;]/) continue
            if (!match(line,/^[A-Za-z_0-9][A-Za-z_0-9.-]*[ \t]*=/)) return 0
            if (section=="Language" && line !~ /^Language[ \t]*=[ \t]*("[A-Z][A-Z][A-Z]"|[A-Z][A-Z][A-Z])$/) return 0
            snapshots[section]=snapshots[section] lines[i] "\n"
        }
    }
    return length(section)>0
}

function prepare_import(    file,profile,stage,changes,snapshots) {
    if (!length(token) || ENVIRON["SMT_UPLOAD_TOKEN"]!=token) return
    if (upload=="keys") restore_data["keys.xml"]=upload_xml
    else if (!backup_valid || (!backup_legacy && backup_root!=2) || !("keys.xml" in restore_data)) return
    profile=parse_key_import(restore_data["keys.xml"])
    if (!length(profile)) return
    restore_data["keys.xml"]=profile
    for (file in restore_data) {
        if (file=="keys.xml") continue
        if (!input_count[file]) return
        if (file=="phone_info.conf") {
            if (!read_phone_backup(restore_data[file],snapshots)) return
        } else if (!valid_native_backup(file,restore_data[file])) return
    }
    for (file in restore_data) {
        stage=app "/save.lock/import-" file
        if (file=="phone_info.conf") {
            write_phone_profile(stage,changes,snapshots)
        } else {
            printf "%s",restore_data[file] > stage
            close(stage)
        }
    }
    print "ready"
}

function schema(     i,s,l,key) {
    registered("hardware",tr("Modello","Model"),"text","","cm.conf","Version","HW")
    registered("number",tr("Interno","Extension"),"extension","line","line_0.conf","LineInfo","LineNumber")
    registered("name",tr("Nome visualizzato","Display name"),"text","line","line_0.conf","LineInfo","LineName")
    registered("username",tr("Utente SIP","SIP username"),"text","line","line_0.conf","LineInfo","Username")
    registered("password",tr("Nuova password SIP","New SIP password"),"password","line","line_0.conf","LineInfo","Password")
    for (i=1;i<=2;i++) {
        s=(i==1?"RegistrarServer":"ProxyServer"); l=(i==1?"Registrar":"Proxy")
        registered("address" i,l tr(" indirizzo"," address"),"host","sip","cm.conf",s,"Index0_Addr")
        registered("domain" i,l tr(" dominio"," domain"),"host","sip","cm.conf",s,"Index0_Domain")
        registered("port" i,l tr(" porta"," port"),"port","sip","cm.conf",s,"Index0_Port")
        registered("transport" i,l tr(" trasporto"," transport"),"transport","sip","cm.conf",s,"Index0_SignalType")
    }
    registered("netmode",tr("Modalità rete (1 = DHCP)","Network mode (1 = DHCP)"),"mode","network","lan0.conf","Properties","Mode")
    registered("ip",tr("Indirizzo IP","IP address"),"ip","network","lan0.conf","Properties","IPADDR")
    registered("mask",tr("Maschera","Subnet mask"),"ip","network","lan0.conf","Properties","SUBNET")
    registered("gateway","Gateway","ip","network","lan0.conf","Properties","GATEWAY")
    registered("dns1",tr("DNS primario","Primary DNS"),"dns","network","lan0.conf","Properties","DNS_1")
    registered("dns2",tr("DNS secondario","Secondary DNS"),"dns","network","lan0.conf","Properties","DNS_2")
    for (i=0;i<4;i++) {
        key="codec" i
        registered(key "_name",key,"text","codec","cm.conf","AudioCodec","Index" i "_Name")
        load(key "_name"); count--
        registered(key,current[key "_name"],"switch","codec","cm.conf","AudioCodec","Index" i "_Mode")
        registered(key "_priority",current[key "_name"] tr(" priorità"," priority"),"priority","codec","cm.conf","AudioCodec","Index" i "_Priority")
    }
    for (i=1;i<=count;i++) {
        key=field[i]
        load(key)
        if (exists[key]) available[area[key]]=1
    }
}

BEGIN { valid=1 }

mode=="upload" && FILENAME=="-" {
    sub(/\r$/, "")
    if (upload=="keys") upload_xml=upload_xml $0 "\n"
    else {
        if (FNR==1) backup_legacy=($0=="SMT-BACKUP-1")
        if (backup_legacy) add_legacy_backup_line($0)
        else add_backup_xml($0)
    }
    next
}

mode=="save" && FILENAME=="-" {
    if (FNR!=1) { valid=0; next }
    saw_form=1
    n=split($0,parts,"&")
    for (i=1;i<=n;i++) {
        p=index(parts[i],"=")
        if (!p) {valid=0; continue}
        k=substr(parts[i],1,p-1)
        if (k !~ /^[a-zA-Z0-9_]+$/ || (k in form)) {valid=0; continue}
        form[k]=decode(substr(parts[i],p+1))
    }
    next
}

FILENAME ~ /\/keys\.xml$/ { key_xml[++key_count]=$0; next }
FILENAME ~ /\/auth$/ { if (FNR==1) auth_current=$0; next }

FILENAME ~ /\/cminfo$/ {
    if ($0 ~ /^(TELNUM|REGSTATUS|REGRESPONSE)[ \t]*=[ \t]*"?[A-Za-z0-9_-]+"?[ \t\r]*$/) status[++status_count]=$0
    next
}

FILENAME ~ /\/tz_list$/ {
    n=split($0,clock_parts,"[|]")
    if (n<2 || clock_parts[1] !~ /^[+-][0-9][0-9]:[0-5][0-9]$/ ||
        clock_parts[2] !~ /^[A-Za-z][A-Za-z0-9_+-]*(\/[A-Za-z0-9_+-]+)*$/ ||
        clock_parts[2] in zone_offset) next
    zone_name[++zone_count]=clock_parts[2]
    clock_sign=(substr(clock_parts[1],1,1)=="-"?-1:1)
    zone_offset[clock_parts[2]]=clock_sign*(60*substr(clock_parts[1],2,2)+substr(clock_parts[1],5,2))
    next
}

FILENAME ~ /\/(cm|line_0|lan0|phone_info)\.conf$/ {
    if (FNR==1) { section=""; file=FILENAME; sub(/^.*\//,"",file) }
    sub(/\r$/, "")
    row=++input_count[file]
    input_line[file SUBSEP row]=$0
    if ($0 ~ /^\[/) { section=$0; sub(/[ \t]+$/,"",section); next }
    p=index($0,"=")
    if (!p) next
    attribute=substr($0,1,p-1); sub(/[ \t]+$/, "", attribute); sub(/^[ \t]+/, "", attribute)
    value=substr($0,p+1); sub(/^[ \t]+/, "", value); sub(/[ \t]+$/, "", value)
    if (value ~ /^".*"$/) value=substr(value,2,length(value)-2)
    config[file SUBSEP section SUBSEP attribute]=value
}

END {
    if (mode=="public" || length(token)) {
        language=(toupper(config["phone_info.conf" SUBSEP "[Language]" SUBSEP "Language"])=="ITA"?"it":"en")
        schema()
        key_schema()
        for (i=1;i<=key_count;i++) key_position[i]=read_key(key_xml[i])
        if (model_unknown) key_limit=(highest_key>0?highest_key:1)
        if (mode=="view" || mode=="public") view()
        if (mode=="save" && saw_form) save()
        if (mode=="upload") prepare_import()
    }
}
