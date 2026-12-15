# Merge supported SIP1 and function keys into the Samsung configuration.
function notice(code, detail) {
    if (++notices>96) {
        if (notices==97) print "conversion-notices-limited|" >> report
        return
    }
    gsub(/\r/, "\\r", detail); gsub(/\n/, "\\n", detail); gsub(/\t/, "\\t", detail)
    gsub(/[[:cntrl:]]/, "?", detail)
    if (length(detail)>900) {
        print "detail-too-large|" code " (" length(detail) " bytes)" >> report
        return
    }
    print code "|" detail >> report
}

function decode(value,    result,pos,entity,key,n,c) {
    while ((pos=index(value,"&"))) {
        result=result substr(value,1,pos-1)
        value=substr(value,pos+1)
        pos=index(value,";")
        if (!pos) return result "&" value
        entity=substr(value,1,pos-1)
        if (entity in entities) result=result entities[entity]
        else if (entity ~ /^#[0-9]+$/ && (n=substr(entity,2)+0)>0 && n<128) result=result sprintf("%c",n)
        else result=result "&" entity ";"
        value=substr(value,pos+1)
    }
    return result value
}

function escape(value) {
    gsub(/&/,"\\&amp;",value); gsub(/</,"\\&lt;",value)
    gsub(/>/,"\\&gt;",value); gsub(/"/,"\\&quot;",value)
    return value
}

function attribute(tag,key,    offset,value) {
    if (!match(tag, "[ \t]" key "[ \t]*=[ \t]*(\"[^\"]*\"|'[^']*')")) return ""
    value=substr(tag,RSTART,RLENGTH)
    offset=match(value,/["']/)
    return decode(substr(value,offset+1,length(value)-offset-1))
}

function account(block,name,    open,close_tag,tag,end,value) {
    open="<" name "([ \t\r\n][^>]*)?>"
    close_tag="</" name ">"
    while (match(block,open)) {
        tag=substr(block,RSTART,RLENGTH)
        block=substr(block,RSTART+RLENGTH)
        if (attribute(tag,"idx")!~ /^(1)?$/) continue
        if (tag ~ /\/>$/) return ""
        end=index(block,close_tag)
        if (!end) break
        value=substr(block,1,end-1)
        if (value ~ /^<!\[CDATA\[.*\]\]>$/) return substr(value,10,length(value)-12)
        return decode(value)
    }
    return ""
}

function section(xml,tag,    end,body) {
    if (!match(xml,"<" tag "([ \t\r\n][^>]*)?>")) return ""
    body=substr(xml,RSTART+RLENGTH)
    end=index(body,"</" tag ">")
    return end ? substr(body,1,end-1) : ""
}

function dial_number(value,    end) {
    sub(/^<?[sS][iI][pP][sS]?:/,"",value)
    end=match(value,/[@>; \t]/)
    if (end) value=substr(value,1,end-1)
    if (length(value)>35 || value !~ /^[A-Za-z0-9+*#_.-]+$/) return ""
    return value
}

function parse_keys(block,    end,tag,pos,body,split_at,type,target,caption) {
    while (match(block,/<fkey[ \t\r\n][^>]*>/)) {
        tag=substr(block,RSTART,RLENGTH)
        block=substr(block,RSTART+RLENGTH)
        body=""
        if (tag !~ /\/>$/) {
            end=index(block,"</fkey>")
            if (!end) { notice("key-skipped","XML"); return }
            body=decode(substr(block,1,end-1))
            block=substr(block,end+7)
        }
        pos=attribute(tag,"idx")
        if (pos !~ /^[0-9]+$/) { notice("key-skipped",pos); continue }
        pos=pos+1
        gsub(/^[ \t\r\n]+|[ \t\r\n]+$/,"",body)
        split_at=match(body,/[ \t]/)
        type=tolower(split_at ? substr(body,1,split_at-1) : body)
        body=split_at ? substr(body,split_at+1) : ""
        sub(/^[ \t]+/,"",body)
        # Yeastar sends every D785 position: only configured keys beyond
        # the model's physical keys deserve a line in the history.
        if (pos>key_limit) {
            if (type!="" && type!="none") notice("key-over-limit",pos " " type (body!="" ? " " body : ""))
            continue
        }
        caption=attribute(tag,"label")
        if (length(caption)>100 || caption ~ /[[:cntrl:]]/) {
            notice("key-skipped",pos " label")
            continue
        }
        if (type=="" || type=="none") key_type[pos]=""
        else if (type=="line") key_type[pos]="CALLBTN"
        else if (type ~ /^(blf|speed|icom|dtmf|redirect)$/ && (target=dial_number(body))!="") {
            key_type[pos]=(type=="blf" ? "DSSBLF" : "SPD")
            number[pos]=(type=="redirect" ? "*31" : "") target
        } else {
            notice("key-skipped",pos " " type)
            continue
        }
        label[pos]=caption
        mapped_keys++
    }
}

function indexed(block,name,want,    open,tag,end) {
    open="<" name "([ \t\r\n][^>]*)?>"
    while (match(block,open)) {
        tag=substr(block,RSTART,RLENGTH)
        block=substr(block,RSTART+RLENGTH)
        if (attribute(tag,"idx")!=want || tag ~ /\/>$/) continue
        end=index(block,"</" name ">")
        return end ? decode(substr(block,1,end-1)) : ""
    }
    return ""
}

function one_line(value) {
    gsub(/[[:cntrl:]]/,"",value)
    gsub(/^[ \t]+|[ \t]+$/,"",value)
    return value
}

# Directory sources for smt-yeastar --phonebook. The LDAP password stays in
# this private file and never reaches the history.
function write_phonebook(settings,    path,host,base,user) {
    host=one_line(account(settings,"ldap_server"))
    base=one_line(account(settings,"ldap_base"))
    user=one_line(account(settings,"ldap_username"))
    if (base=="" || user=="") host=""
    path=out "/phonebook.conf"
    print "LdapServer=" host > path
    print "LdapPort=" one_line(account(settings,"ldap_port")) > path
    print "LdapBase=" base > path
    print "LdapUser=" user > path
    print "LdapPassword=" one_line(account(settings,"ldap_password")) > path
    print "LdapTls=" tolower(one_line(account(settings,"ldap_over_tls"))) > path
    print "Company=" one_line(indexed(settings,"extdir_url","1")) > path
    print "Personal=" one_line(indexed(settings,"extdir_url","2")) > path
    close(path)
}

function setting(file,group,key,value) {
    defined[file SUBSEP group SUBSEP key]=value
    sections[file SUBSEP group]=1
}

function missing(xml_key,file,group,key) {
    notice((local_value[file SUBSEP group SUBSEP key]!="") ? "field-retained" : "field-empty",xml_key)
}

function effective(file,group,key,    id) {
    id=file SUBSEP group SUBSEP key
    return (id in defined) ? defined[id] : local_value[id]
}

function flush_section(file,group,stage,seen,    k,keys,prefix) {
    prefix=file SUBSEP group SUBSEP
    for (k in defined) {
        if (index(k,prefix)!=1 || seen[k]) continue
        split(k,keys,SUBSEP)
        print keys[3] "=" defined[k] > stage
        seen[k]=1
    }
}

function write_ini(file,    j,row,ending,current,equals,key,value,stage,seen,groups,group,ids) {
    stage=out "/" file
    for (j=1;j<=lines[file];j++) {
        row=input[file SUBSEP j]
        ending=""
        if (sub(/\r$/,"",row)) ending="\r"
        if (row ~ /^\[[^]]+\][ \t]*$/) {
            if (current!="") flush_section(file,current,stage,seen)
            current=row; sub(/[ \t]+$/,"",current)
            groups[current]=1
        }
        equals=index(row,"=")
        if (equals) {
            key=substr(row,1,equals-1)
            gsub(/^[ \t]+|[ \t]+$/,"",key)
            key=file SUBSEP current SUBSEP key
            if (key in defined) {
                value=substr(row,equals+1)
                sub(/^[ \t]+/,"",value)
                row=substr(row,1,equals) (value ~ /^"/ ? "\"" defined[key] "\"" : defined[key])
                seen[key]=1
            }
        }
        printf "%s%s\n",row,ending > stage
    }
    if (current!="") flush_section(file,current,stage,seen)
    for (group in sections) {
        split(group,ids,SUBSEP)
        if (ids[1]!=file || groups[ids[2]]) continue
        print ids[2] > stage
        flush_section(file,ids[2],stage,seen)
    }
    close(stage)
}

function write_keys(    j,n,last,native,web,attrs,key,target,line,pos,block,native_slot,native_row,web_row) {
    native=out "/aom_0.conf"
    web=out "/keys.xml"
    if (old_native!="") {
        while ((getline line < old_native)>0) {
            sub(/\r$/,"",line)
            if (line ~ /^\[Button_[0-9]+\]/) {
                if (pos>0) native_row[pos]=block
                native_slot=1; pos=0; block=""
            } else if (native_slot) {
                if (line ~ /^Index=[0-9]+$/) pos=substr(line,7)+0
                block=block line "\n"
            }
        }
        if (pos>0) native_row[pos]=block
        close(old_native)
    }
    if (old_web!="") {
        while ((getline line < old_web)>0) {
            if (line !~ /^[ \t]*<button[ \t]/) continue
            pos=attribute(line,"index")
            if (pos ~ /^[0-9]+$/) web_row[pos+0]=line
        }
        close(old_web)
    }
    for (j=1;j<=key_limit;j++) {
        if ((j in key_type) ? key_type[j]!="" : (j in native_row)) { n++; last=j }
    }
    print "[Info]\nCharset=UTF-8\nCount=" n+0 "\nMaxIndex=" last+0 > native
    print "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<KeyProfile>\n  <programmable_button>\n    <display charset=\"utf-8\" />" > web
    n=0
    for (j=1;j<=key_limit;j++) {
        if (!(j in key_type)) {
            if (j in native_row) {
                printf "[Button_%02d]\n%s",++n,native_row[j] > native
            }
            if (j in web_row) print web_row[j] > web
            continue
        }
        key=key_type[j]
        if (key=="") continue
        n++
        target=number[j]
        printf "[Button_%02d]\nIndex=%d\nDisplay=%s\nLineNumber=%s\n",n,j,label[j],extension > native
        print "Blf_Id=" (key=="DSSBLF"?target:"") "\nBlf_Grp_Id=\nAttribute=" key "\nNum=" target > native
        print "Grp_Num=\nText=\nCode=0\nCallHistory=DISABLE\nDigitMap=DISABLE\nBaseNumber = " target > native
        attrs="attribute=\"" tolower(key) "\" code=\"0\""
        if (key=="DSSBLF") attrs=attrs " blf_id=\"" escape(target) "\""
        if (target!="") attrs=attrs " num=\"" escape(target) "\""
        printf "    <button index=\"%d\" line_num=\"%s\" display=\"%s\" %s />\n",j,escape(extension),escape(label[j]),attrs > web
    }
    print "  </programmable_button>\n</KeyProfile>" > web
    close(native); close(web)
}

function apply_line(xml_key, native_key, value, limit) {
    if (value=="") { missing(xml_key,"line_0.conf","[LineInfo]",native_key); return 0 }
    if (length(value)>limit || value ~ /[[:cntrl:]"\\]/) { notice("field-skipped",xml_key); return 0 }
    setting("line_0.conf","[LineInfo]",native_key,value)
    return 1
}

function apply_host(value,group,xml_key,    n,address,host,port,transport,options) {
    if (value=="") { missing(xml_key,"cm.conf",group,"Index0_Addr"); return }
    sub(/^<?[sS][iI][pP][sS]?:/,"",value)
    sub(/>$/,"",value)
    split(value,options,";")
    n=split(options[1],address,":")
    host=address[1]; port=address[2]
    if (n>2 || length(host)>253 || host !~ /^[A-Za-z0-9_.-]+$/) { notice("field-skipped",xml_key); return }
    setting("cm.conf",group,"Index0_Addr",host)
    setting("cm.conf",group,"Index0_Domain",host)
    if (port=="") missing(xml_key " port","cm.conf",group,"Index0_Port")
    else if (port ~ /^[0-9]+$/ && port>0 && port<=65535)
        setting("cm.conf",group,"Index0_Port",port)
    else notice("field-skipped",xml_key " port")
    transport=tolower(value)
    if (match(transport,/;transport=[a-z]+/)) {
        transport=substr(transport,RSTART+11,RLENGTH-11)
        if (transport ~ /^(udp|tcp|tls)$/) setting("cm.conf",group,"Index0_SignalType",toupper(transport))
        else notice("field-skipped",xml_key " transport")
    }
}

BEGIN {
    if (key_limit=="") key_limit=24
    if (report=="") report=out "/conversion-log"
    entities["amp"]="&"; entities["lt"]="<"; entities["gt"]=">"
    entities["quot"]="\""; entities["apos"]="'"
}
FILENAME==ARGV[1] {
    row=$0; sub(/\r$/,"",row)
    xml=xml row "\n"
    next
}
{
    file=FILENAME; sub(/^.*\//,"",file)
    position=++lines[file]
    input[file SUBSEP position]=$0
    row=$0; sub(/[ \t\r]+$/,"",row)
    if (row ~ /^\[[^]]+\]$/) current_section=row
    if (FNR==1 && row !~ /^\[/) current_section=""
    equals=index(row,"=")
    if (equals) {
        key=substr(row,1,equals-1); gsub(/^[ \t]+|[ \t]+$/,"",key)
        value=substr(row,equals+1); sub(/^[ \t]+/,"",value)
        if (value=="\"\"") value=""
        local_value[file SUBSEP current_section SUBSEP key]=value
    }
    if (file=="line_0.conf" && $0 ~ /^[ \t]*LineNumber[ \t]*=/) {
        existing=$0
        sub(/^[^=]*=[ \t]*/,"",existing)
        gsub(/^"|"[ \t\r]*$|\r$/,"",existing)
    }
}
END {
    if (xml ~ /<!DOCTYPE|<!ENTITY/) {
        notice("profile-unreadable","XML")
        close(report)
        exit
    }
    settings=section(xml,"phone-settings")
    if (settings=="") settings=xml
    extension=account(settings,"user_name")
    username=account(settings,"user_pname")
    password=account(settings,"user_pass")
    registrar=account(settings,"user_host")
    outbound=account(settings,"user_outbound")
    if (password!="") notice("sip-password",password)
    if (apply_line("user_name","LineNumber",extension,20))
        setting("line_0.conf","[LineInfo]","LineName",extension)
    else extension=existing
    apply_line("user_pname","Username",username,63)
    apply_line("user_pass","Password",password,96)
    apply_host(registrar,"[RegistrarServer]","user_host")
    apply_host(outbound,"[ProxyServer]","user_outbound")
    keys=section(xml,"functionKeys")
    if (keys=="") notice("field-missing","functionKeys")
    parse_keys(keys)
    for (j=1;j<=key_limit;j++) if (!(j in key_type)) notice("key-missing",j)
    if (mapped_keys) {
        if (length(extension)) setting("sl.conf","[SIPOptions]","SIP_OPTION_GENERAL_USE_SUBSCRIBE","1")
        # Without these cm.conf entries the Samsung UI neither loads aom_0.conf
        # nor subscribes BLF targets, so the keys stay inert. A change reboots.
        setting("cm.conf","[ServerOption]","Blf_Subscribe_Use","ENABLE")
        setting("cm.conf","[ServerOption]","Blf_Subscribe_Type","INDIVIDUAL")
        setting("cm.conf","[AomInfo]","BuiltIn_Filename","/configs/sip/aom_0.conf")
        if (local_value["cm.conf" SUBSEP "[AomInfo]" SUBSEP "Dev_Count"] !~ /^"?[0-9]+"?$/)
            setting("cm.conf","[AomInfo]","Dev_Count","0")
        write_keys()
    }
    write_phonebook(settings)
    for (group in sections) { split(group,fields,SUBSEP); files[fields[1]]=1 }
    for (file in files) write_ini(file)
    if (effective("line_0.conf","[LineInfo]","LineNumber")!="" &&
        effective("line_0.conf","[LineInfo]","Username")!="" &&
        effective("line_0.conf","[LineInfo]","Password")!="" &&
        effective("cm.conf","[RegistrarServer]","Index0_Addr")!="") {
        host=effective("cm.conf","[RegistrarServer]","Index0_Addr")
        gsub(/"/,"",host)
        path=out "/registration-target"
        print (host ~ /^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$/ ? host : "*") > path
        close(path)
    }
    close(report)
}
