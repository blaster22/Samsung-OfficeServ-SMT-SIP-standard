#!/usr/bin/env python3
"""Ricostruisce la partizione MAIN dei Samsung SMT con un profilo verificato."""

import argparse
import hashlib
from pathlib import Path
import stat
import struct
import subprocess
import tarfile
import tempfile
import xml.etree.ElementTree as ET
import zipfile
import zlib


MAIN_P2 = "59322790ac25c3be85cfce38677dbf4c2728f0b23df45c8c3fc8285f728fcca0"
CALLMGR_P2 = "8f4943354fafbf9be31b2d291cd35bd50ceffcedc05638f934047b6db550708f"
DISPLAY_P2 = "583f95ea6fda5e0b7feedb1f7c0df4e6e640c8a6cc4ced0ddb3fe612e07a6aac"
MANIFEST = "rfu_smti5210S.xml"
CAVE_ADDRESS = 0x61C8E0
PANEL_BOOTSTRAP = Path(__file__).resolve().parents[2] / "server_upgrade_SCME/pilota-5210S/bootstrap-pannello.sh"
PANEL_FILES = {
    "smt-httpd": "smt-httpd-mipsel",
    "panel.awk": "panel.awk",
    "start.sh": "avvia-sul-telefono.sh",
    "www/cgi-bin/index.cgi": "index.cgi",
}
YEASTAR_KEYS = {"SMT-i5210S": 14, "SMT-i5220S": 24, "SMT-i5230": 24}
SERIES_RELEASE = "P18"
ACTIONS_RELEASE = "P32"
HOOKS = {
    "dnd_hook": (0x4F1C08, (0x8FC20068, 0x8C430210)),
    "forward_hook": (0x4F0658, (0x8FC30080, 0x3C020001)),
}
STOCK_PROFILES = {
    "SMT-i5220S": {
        "manifest": "rfu_smti5220S.xml",
        "aliases": ("rfu_smti5220.xml",),
        "stock_sha": "4eba0cc7d56b10c35d43b4d2374f7d5d87ae46459023f23588f6d5d13e7dc73f",
        "stock_header": b"i5220-V02.90",
        "version": "i5220S-V02.90",
        "header_version": b"i5220-V02.90",
        "manager_sha": "57b0434b0a6716c50f4574d442d7272c579edcb98da7a9717a686c86698cf952",
        "manager_cave": 0x61BA40,
        "manager_hooks": {
            "dnd_hook": (0x4F1BA0, (0x8FC20068, 0x8C430210)),
            "forward_hook": (0x4F05F0, (0x8FC30080, 0x3C020001)),
        },
        "forward_save": 0x4F0F60,
        "ui_sha": "46870733384eafd733e774d6fb02fa5a9672a530d8186cefce13e29d732c5533",
        "ui_cave": 0x7AE3B0,
        "ui_hooks": {"dnd_wait_hook": (0x4ED37C, (0x8F99B45C, 0x0320F809))},
        "ui_words": (
            (0x4FD0B8, 0x0320F809, 0x00000000),
            (0x4FCE5C, 0x24040040, 0x2404003D),
        ),
    },
    "SMT-i5230": {
        "manifest": "rfu_smti5230.xml",
        "aliases": (),
        "stock_sha": "a10210deb006486f7cffa9e3816963f5080aa64b9b0a1c06e0cef995213cee09",
        "stock_header": b"i5230-V02.90",
        "version": "i5230-V02.90",
        "header_version": b"i5230-V02.90",
        "manager_sha": "04924495133789eb9408d41c0bbdb6d307d2dff4355474b27f9ceaf760aae0b9",
        "manager_cave": 0x61CE30,
        "manager_hooks": {
            "dnd_hook": (0x4F1898, (0x8FC20068, 0x8C430210)),
            "forward_hook": (0x4F02E8, (0x8FC30080, 0x3C020001)),
        },
        "forward_save": 0x4F0C58,
        "ui_sha": "533c195fe0085d2d1e40ee1df28891625cc7fc2e0c5098e5fab3ec9402af9480",
        "ui_cave": 0x735A60,
        "ui_hooks": {"dnd_wait_hook": (0x4EBBA4, (0x8F99B0AC, 0x0320F809))},
        "ui_words": (
            (0x4FCF50, 0x0320F809, 0x00000000),
            (0x4FCBFC, 0x24040040, 0x2404003D),
        ),
    },
}


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def elf_header(data):
    if data[:6] != b"\x7fELF\x01\x01":
        raise ValueError("Il binario deve essere ELF32 little-endian.")
    return struct.unpack_from("<16sHHIIIIIHHHHHH", data)


def payload(blob, cave_address, hooks):
    header = elf_header(blob)
    sections = [struct.unpack_from("<10I", blob, header[6] + i * header[11]) for i in range(header[12])]
    names = sections[header[13]]
    names = blob[names[4]:names[4] + names[5]]

    def name_from(table, index):
        return table[index:table.index(b"\0", index)].decode()

    text = next(section for section in sections if name_from(names, section[0]) == ".text")
    if text[3] != cave_address or not text[5]:
        raise ValueError("L'indirizzo del codice collegato è diverso da quello verificato.")
    symbols = next(section for section in sections if section[1] == 2)
    strings = sections[symbols[6]]
    strings = blob[strings[4]:strings[4] + strings[5]]
    entries = {}
    for offset in range(symbols[4], symbols[4] + symbols[5], symbols[9]):
        name, value = struct.unpack_from("<II", blob, offset)
        symbol = name_from(strings, name)
        if symbol in hooks:
            if not cave_address <= value < cave_address + text[5] or value % 4:
                raise ValueError("Punto d'ingresso MIPS non valido.")
            entries[symbol] = value
    if entries.keys() != hooks.keys():
        raise ValueError("Manca un punto d'ingresso della rotella.")
    return blob[text[4]:text[4] + text[5]], entries


def patch_elf(original, hook_blob, expected_sha, cave_address, hooks, jump=0x08000000):
    if sha256(original) != expected_sha:
        raise ValueError("Il binario nativo non corrisponde al P2 verificato.")
    code, entries = payload(hook_blob, cave_address, hooks)
    patched = bytearray(original)
    header = elf_header(patched)
    segments = [(offset, struct.unpack_from("<8I", patched, offset))
                for offset in range(header[5], header[5] + header[9] * header[10], header[9])]
    index, executable = next((index, segment) for index, segment in segments if segment[0] == 1 and segment[6] == 5)
    _, offset, address, _, files, memory, _, _ = executable
    cave = cave_address - address + offset
    limit = min(segment[1] for _, segment in segments if segment[0] == 1 and segment[1] > offset)
    if files != memory or cave < offset + files or cave + len(code) > limit or any(patched[cave:cave + len(code)]):
        raise ValueError("Lo spazio riservato del segmento eseguibile non è utilizzabile.")
    for symbol, (native, expected) in hooks.items():
        location = native - address + offset
        if struct.unpack_from("<II", patched, location) != expected or (native + 4) >> 28 != entries[symbol] >> 28:
            raise ValueError(f"Istruzioni inattese per {symbol}.")
        struct.pack_into("<II", patched, location, jump | ((entries[symbol] >> 2) & 0x03FFFFFF), 0)
    patched[cave:cave + len(code)] = code
    new_size = cave + len(code) - offset
    struct.pack_into("<II", patched, index + 16, new_size, new_size)
    return patched


def snapshot(root):
    result = {}
    for path in root.rglob("*"):
        status = path.lstat()
        if stat.S_ISLNK(status.st_mode):
            value = str(path.readlink())
        elif stat.S_ISREG(status.st_mode):
            value = sha256(path.read_bytes())
        else:
            value = status.st_rdev
        result[path.relative_to(root).as_posix()] = (status.st_mode, status.st_uid, status.st_gid, value)
    return result


def squash(program, *arguments, cwd):
    completed = subprocess.run([str(program), *map(str, arguments)], cwd=cwd,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if completed.returncode:
        raise RuntimeError(completed.stdout[-3500:])


def embed_panel(root, source):
    assets = {target: (source / name).read_bytes() for target, name in PANEL_FILES.items()}
    if elf_header(assets["smt-httpd"])[2] != 8 or b"--sync-ntp" not in assets["smt-httpd"]:
        raise ValueError("Il server del pannello deve essere MIPS e supportare il comando SNTP.")
    if b"clock-sync" not in assets["panel.awk"] or b"--sync-ntp" not in assets["www/cgi-bin/index.cgi"]:
        raise ValueError("Il motore e la CGI del pannello devono provenire dalla stessa revisione NTP.")
    assets["bootstrap.sh"] = PANEL_BOOTSTRAP.read_bytes()
    fingerprint = hashlib.sha256()
    for name in sorted(assets):
        fingerprint.update(name.encode("ascii") + b"\0" + hashlib.sha256(assets[name]).digest())
    revision = "panel-" + fingerprint.hexdigest()
    assets["panel-version"] = (revision + "\n").encode("ascii")
    changed = set()
    for name, data in assets.items():
        relative = Path("usr/share/smt-admin") / name
        path = root / relative
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
            changed.add(relative.as_posix())
    return changed, revision


def panel_release(panel):
    engine_source = (panel / "panel.awk").read_bytes()
    cgi_source = (panel / "index.cgi").read_bytes()
    engine = b"maintenance-telnet" in engine_source
    cgi = b"maintenance-telnet)" in cgi_source
    if engine != cgi:
        raise ValueError("Il motore e la CGI del pannello hanno revisioni diverse.")
    if not engine:
        return "P8"
    engine_rejects_default = b"maintenance-default-password" in engine_source
    cgi_rejects_default = b"maintenance-default-password)" in cgi_source
    if engine_rejects_default != cgi_rejects_default:
        raise ValueError("Il motore e la CGI del pannello hanno revisioni Telnet diverse.")
    return "P9" if engine_rejects_default else "P10"


def embed_remote(root, remote, model):
    if model not in YEASTAR_KEYS:
        raise ValueError(f"Telecomando non disponibile per {model}.")
    relative = Path("usr/share/smt-remote")
    folder = root / relative
    folder.mkdir(mode=0o755)
    changed = {relative.as_posix(), "etc/sys_init.rc", "etc/voice_app.rc"}
    model_path = folder / "model"
    model_path.write_bytes((model + "\n").encode("ascii"))
    model_path.chmod(0o644)
    changed.add((relative / "model").as_posix())
    for name, source, mode in (
        ("agent", "smt-remote-mipsel", 0o755),
        ("smt-ui.so", "smt-ui-mipsel.so", 0o644),
        ("start.sh", "avvio-sul-telefono.sh", 0o755),
        ("migra.sh", "migra.sh", 0o755),
    ):
        contents = (remote / source).read_bytes()
        if name in ("agent", "smt-ui.so") and elf_header(contents)[2] != 8:
            raise ValueError(f"Il binario {name} deve essere MIPS.")
        path = folder / name
        path.write_bytes(contents if name in ("agent", "smt-ui.so") else contents.replace(b"\r\n", b"\n"))
        path.chmod(mode)
        changed.add((relative / name).as_posix())
        if name == "smt-ui.so" and b"/configs/smt-admin-web/boot-caption\0" in contents:
            capability = folder / "boot-display"
            capability.write_bytes(b"1\n")
            capability.chmod(0o644)
            changed.add((relative / capability.name).as_posix())
    init = root / "etc/sys_init.rc"
    script = init.read_bytes()
    anchor = b". /etc/kernel_drivers.rc LOAD\n"
    if script.count(anchor) != 1:
        raise ValueError("Sequenza di avvio non riconosciuta per il telecomando.")
    launch = (
        b"\n# Telecomando integrato nel firmware\n"
        b"(unset LD_PRELOAD; /bin/sh /usr/share/smt-remote/start.sh) </dev/null >/dev/null 2>&1 &\n"
    )
    init.write_bytes(script.replace(anchor, anchor + launch))

    voice = root / "etc/voice_app.rc"
    script = voice.read_bytes()
    anchor = b"        app_op /var/ggsvca_ipp /var/ggsvca_ipp \n"
    if script.count(anchor) != 1:
        raise ValueError("Avvio dell'interfaccia Samsung non riconosciuto.")
    voice.write_bytes(script.replace(anchor, (
        b"        start_smt_ui() {\n"
        # Riavvio nel menu di installazione chiesto dal pannello: ggsvca apre
        # il menu di setup quando keyinfo vale 6, come con * tenuto premuto.
        b"            if [ -f /configs/smt-admin-web/boot-setup-once ]; then\n"
        b"                rm -f /configs/smt-admin-web/boot-setup-once\n"
        b"                sync\n"
        b"                keyinfo=6 LD_PRELOAD=/usr/share/smt-remote/smt-ui.so /var/ggsvca_ipp\n"
        b"            else\n"
        b"                LD_PRELOAD=/usr/share/smt-remote/smt-ui.so /var/ggsvca_ipp\n"
        b"            fi\n"
        b"        }\n"
        b"        app_op /var/ggsvca_ipp start_smt_ui\n"
    )))
    return changed


def embed_yeastar(root, executable, model):
    relative = Path("usr/share/smt-yeastar")
    folder = root / relative
    folder.mkdir(mode=0o755)
    data = executable.read_bytes()
    if elf_header(data)[2] != 8:
        raise ValueError("Il client Yeastar deve essere un eseguibile MIPS.")
    sources = Path(__file__).resolve().parent
    changed = {relative.as_posix(), "etc/sys_init.rc"}
    for name, content, mode in (
        ("smt-yeastar", data, 0o755),
        ("start.sh", (sources / "yeastar-start.sh").read_bytes().replace(b"\r\n", b"\n"), 0o755),
        ("history.sh", (sources / "yeastar-history.sh").read_bytes().replace(b"\r\n", b"\n"), 0o644),
        ("profile.awk", (sources / "yeastar-profile.awk").read_bytes().replace(b"\r\n", b"\n"), 0o644),
        ("key-limit", f"{YEASTAR_KEYS[model]}\n".encode("ascii"), 0o644),
    ):
        path = folder / name
        path.write_bytes(content)
        path.chmod(mode)
        changed.add((relative / name).as_posix())
    init = root / "etc/sys_init.rc"
    script = init.read_bytes()
    anchor = b". /etc/kernel_drivers.rc LOAD\n"
    if script.count(anchor) != 1:
        raise ValueError("Sequenza di avvio non riconosciuta per il provisioning Yeastar.")
    launch = b"/usr/share/smt-yeastar/smt-yeastar --manage >/var/tmp/smt-yeastar.log 2>&1 &\n"
    init.write_bytes(script.replace(anchor, anchor + b"\n" + launch))
    return changed


def embed_actions(root, executable, model):
    relative = Path("usr/share/smt-actions")
    data = executable.read_bytes()
    if elf_header(data)[2] != 8:
        raise ValueError("Il servizio Action URL deve essere un eseguibile MIPS.")
    folder = root / relative
    folder.mkdir(mode=0o755)
    assets = {
        "agent": (data, 0o755),
        "start.sh": (Path(__file__).with_name("actions-start.sh").read_bytes().replace(b"\r\n", b"\n"), 0o755),
        "model": ((model + "\n").encode("ascii"), 0o644),
    }
    for name, (content, mode) in assets.items():
        target = folder / name
        target.write_bytes(content)
        target.chmod(mode)
    init = root / "etc/sys_init.rc"
    script = init.read_bytes()
    anchor = b". /etc/kernel_drivers.rc LOAD\n"
    if script.count(anchor) != 1:
        raise ValueError("Sequenza di avvio non riconosciuta per Action URL.")
    launch = b"/bin/sh /usr/share/smt-actions/start.sh >/var/tmp/smt-actions.log 2>&1 &\n"
    init.write_bytes(script.replace(anchor, anchor + b"\n" + launch))
    return {relative.as_posix(), "etc/sys_init.rc", *((relative / name).as_posix() for name in assets)}


def build_stock(model, base, feature, hooks, tools, output, display, panel, yeastar=None, remote=None, actions=None):
    profile = STOCK_PROFILES[model]
    manifest_name = profile["manifest"]
    with tarfile.open(base, "r:*") as archive:
        manifest_path = f"{model}/{manifest_name}"
        manifest = ET.fromstring(archive.extractfile(manifest_path).read())
        boot = manifest.find('.//Partition[@Type="BOOT"]')
        main = manifest.find('.//Partition[@Type="MAIN"]')
        stock_path = main.findtext("Path")
        image = bytearray(archive.extractfile(f"{model}/{stock_path}").read())
    if (sha256(image) != profile["stock_sha"]
            or image[:16].rstrip(b"\0") != profile["stock_header"]
            or int(main.findtext("FileSize")) != len(image)
            or hashlib.md5(image).hexdigest() != main.findtext("Checksum")
            or struct.unpack_from(">I", image, 0x10)[0] != zlib.crc32(image[0x14:])):
        raise ValueError(f"MAIN originale inatteso per {model}.")
    offset, size = struct.unpack_from(">II", image, 0x28)
    if image[offset:offset + 4] != b"hsqs" or offset + size != len(image):
        raise ValueError("Area SquashFS inattesa.")
    if b"phone-language" not in (panel / "panel.awk").read_bytes():
        raise ValueError("La build richiede gli asset bilingui del pannello.")
    release = panel_release(panel)
    if yeastar is not None:
        if release != "P10":
            raise ValueError("Il provisioning Yeastar richiede il pannello compatibile con P10.")
        release = SERIES_RELEASE
    if remote is not None:
        release = SERIES_RELEASE
    if actions is not None:
        if remote is None or yeastar is None:
            raise ValueError("Action URL richiede anche Yeastar e telecomando.")
        release = ACTIONS_RELEASE
    hook_blob = hooks.read_bytes()
    hook_code, _ = payload(hook_blob, profile["manager_cave"], profile["manager_hooks"])
    if struct.pack("<I", 0x08000000 | (profile["forward_save"] >> 2)) not in hook_code:
        raise ValueError("Il payload non contiene il ritorno al salvataggio nativo.")

    with tempfile.TemporaryDirectory(prefix=f"smt-{model.lower()}-") as temp:
        work = Path(temp)
        squashfs = work / "original.sfs"
        squashfs.write_bytes(image[offset:])
        squash(tools / "unsquashfs-lzma", squashfs, cwd=work)
        root = work / "squashfs-root"
        original = snapshot(root)

        manager = root / "sbin/callmgr"
        manager.write_bytes(patch_elf(manager.read_bytes(), hook_blob, profile["manager_sha"],
                                      profile["manager_cave"], profile["manager_hooks"]))
        display_path = root / "sbin/ggsvca_ipp"
        ui = patch_elf(display_path.read_bytes(), display.read_bytes(), profile["ui_sha"],
                       profile["ui_cave"], profile["ui_hooks"], jump=0x0C000000)
        for address, expected, replacement in profile["ui_words"]:
            file_offset = address - 0x400000
            if struct.unpack_from("<I", ui, file_offset)[0] != expected:
                raise ValueError(f"Istruzione UI inattesa a {address:#x}.")
            struct.pack_into("<I", ui, file_offset, replacement)
        display_path.write_bytes(ui)

        directories = ("usr/share/smt-feature", "usr/share/smt-admin", "usr/share/smt-admin/www",
                       "usr/share/smt-admin/www/cgi-bin")
        for name in directories:
            (root / name).mkdir(mode=0o755)
        sender = root / directories[0] / "smt-feature"
        sender.write_bytes(feature.read_bytes())
        sender.chmod(0o755)
        files, revision = embed_panel(root, panel)
        for name in ("bootstrap.sh", "start.sh", "smt-httpd", "www/cgi-bin/index.cgi"):
            (root / directories[1] / name).chmod(0o755)

        init = root / "etc/sys_init.rc"
        script = init.read_bytes()
        anchor = b". /etc/kernel_drivers.rc LOAD\n"
        if script.count(anchor) != 1 or b"telnetd -p 7223\n" not in script:
            raise ValueError("Sequenza di avvio originale inattesa.")
        launch = b"/bin/sh /usr/share/smt-admin/bootstrap.sh >/var/tmp/smt-admin-autostart.log 2>&1 &\n"
        init.write_bytes(script.replace(anchor, anchor + b"\n" + launch))
        extra_files = set()
        if yeastar is not None:
            extra_files.update(embed_yeastar(root, yeastar, model))
        if remote is not None:
            extra_files.update(embed_remote(root, remote, model))
        if actions is not None:
            extra_files.update(embed_actions(root, actions, model))

        modified = snapshot(root)
        changed = {name for name in modified.keys() | original.keys() if modified.get(name) != original.get(name)}
        allowed = {*directories, *files, *extra_files, "sbin/callmgr", "sbin/ggsvca_ipp", "etc/sys_init.rc",
                   "usr/share/smt-feature/smt-feature"}
        if changed != allowed:
            raise ValueError(f"Differenze inattese nel filesystem: {sorted(changed ^ allowed)}")
        rebuilt = work / "modified.sfs"
        squash(tools / "mksquashfs-lzma", root, rebuilt, "-le", "-b", "65536", "-noappend", cwd=work)
        check = work / "check"
        check.mkdir()
        squash(tools / "unsquashfs-lzma", rebuilt, cwd=check)
        if snapshot(check / "squashfs-root") != modified:
            raise ValueError("Il nuovo SquashFS non coincide con l'albero modificato.")
        filesystem = rebuilt.read_bytes()
    if len(filesystem) > size:
        raise ValueError("Il filesystem modificato supera lo spazio del MAIN.")

    image[offset:] = filesystem.ljust(size, b"\0")
    image[:16] = (profile["header_version"] + release.encode("ascii")).ljust(16, b"\0")
    struct.pack_into(">I", image, 0x10, zlib.crc32(image[0x14:]))
    directory, stock_filename = stock_path.rsplit("/", 1)
    version = profile["version"] + release
    prefix = stock_filename.split("_pkg-", 1)[0]
    path = f"{directory}/{prefix}_pkg-{version}-servizi.bin"
    boot.find("Upgrade").text = "N"
    main.find("Version").text = version
    main.find("Path").text = path
    main.find("Checksum").text = hashlib.md5(image).hexdigest()
    manifest_bytes = ET.tostring(manifest, encoding="UTF-8", xml_declaration=True)
    temp_zip = output.with_suffix(".zip.next")
    with zipfile.ZipFile(temp_zip, "w", zipfile.ZIP_DEFLATED) as archive:
        for name in (manifest_name, *profile["aliases"]):
            archive.writestr(name, manifest_bytes)
            archive.writestr(f"{directory}/{name}", manifest_bytes)
        archive.writestr(path, image)
    with zipfile.ZipFile(temp_zip) as archive:
        if archive.testzip() is not None or archive.read(path) != image:
            raise ValueError("Verifica del pacchetto RFU fallita.")
    temp_zip.replace(output)
    print(f"{model} {version} · MAIN SHA-256 {sha256(image)}")
    print(f"RFU MD5 {main.findtext('Checksum')} · SquashFS {len(filesystem)}/{size} byte")
    print(f"Revisione del pannello {revision}")


def build(base, feature, hooks, tools, output, display=None, active_label=False, panel=None,
          forward_display=False, remote=None, yeastar=None, actions=None):
    if active_label and not display:
        raise ValueError("La dicitura DND richiede il collegamento al gestore del display.")
    if panel and not active_label:
        raise ValueError("Il P6 richiede anche tutte le modifiche della rotella del P5.")
    bilingual = panel and b"phone-language" in (panel / "panel.awk").read_bytes()
    if forward_display:
        if not bilingual:
            raise ValueError("La revisione dell'inoltro richiede il pannello bilingue.")
        code, _ = payload(hooks.read_bytes(), CAVE_ADDRESS, HOOKS)
        if struct.pack("<I", 0x08000000 | (0x4F0FC8 >> 2)) not in code:
            raise ValueError("L'aggancio deve raggiungere il salvataggio locale dell'inoltro.")
        version = "i5210S-V02.90" + panel_release(panel)
    elif panel:
        if bilingual:
            raise ValueError("Il pannello bilingue appartiene al P8. Aggiungi --forward-display.")
        version = "i5210S-V02.90P6"
    elif active_label:
        version = "i5210S-V02.90P5"
    else:
        version = "i5210S-V02.90P4" if display else "i5210S-V02.90P3"
    if remote is not None or yeastar is not None:
        if not forward_display:
            raise ValueError("I servizi integrati richiedono il pannello bilingue e --forward-display.")
        version = "i5210S-V02.90" + SERIES_RELEASE
    if actions is not None:
        if remote is None or yeastar is None:
            raise ValueError("Action URL richiede anche Yeastar e telecomando.")
        version = "i5210S-V02.90" + ACTIONS_RELEASE
    with zipfile.ZipFile(base) as archive:
        manifest = ET.fromstring(archive.read(MANIFEST))
        main = manifest.find('.//Partition[@Type="MAIN"]')
        boot = manifest.find('.//Partition[@Type="BOOT"]')
        image = bytearray(archive.read(main.findtext("Path")))
    if boot.findtext("Upgrade") != "N" or sha256(image) != MAIN_P2:
        raise ValueError("L'archivio di partenza non corrisponde al P2 del solo MAIN.")
    offset, size = struct.unpack_from(">II", image, 0x28)
    if image[offset:offset + 4] != b"hsqs" or offset + size != len(image):
        raise ValueError("Area SquashFS inattesa.")

    with tempfile.TemporaryDirectory(prefix="smt-i5210s-p3-") as temp:
        directory = Path(temp)
        extracted = directory / "original"
        extracted.mkdir()
        from_image = directory / "p2.sfs"
        from_image.write_bytes(image[offset:offset + size])
        squash(tools / "unsquashfs-lzma", from_image, cwd=extracted)
        root = extracted / "squashfs-root"
        original = snapshot(root)
        manager = root / "sbin/callmgr"
        manager.write_bytes(patch_elf(manager.read_bytes(), hooks.read_bytes(), CALLMGR_P2, CAVE_ADDRESS, HOOKS))
        if display:
            ui = root / "sbin/ggsvca_ipp"
            patched = patch_elf(ui.read_bytes(), display.read_bytes(), DISPLAY_P2, 0x730270,
                                {"dnd_wait_hook": (0x4E960C, (0x8F99B06C, 0x0320F809))}, jump=0x0C000000)
            # Il comando viene eseguito nel collegamento della schermata. Salta
            # la richiesta originale, che altrimenti attiverebbe il DND due volte.
            previous_send = 0x4F8910 - 0x400000
            if struct.unpack_from("<I", patched, previous_send)[0] != 0x0320F809:
                raise ValueError("Chiamata DND originale inattesa.")
            struct.pack_into("<I", patched, previous_send, 0)
            if active_label:
                # draw_dnd_display, modo attivo. La stringa 0x40 in italiano è
                # «Impostazione DND...», mentre 0x3d è l'etichetta localizzata DND.
                label_argument = 0x4F85C4 - 0x400000
                if struct.unpack_from("<I", patched, label_argument)[0] != 0x24040040:
                    raise ValueError("Argomento della dicitura DND inatteso.")
                struct.pack_into("<I", patched, label_argument, 0x2404003D)
            ui.write_bytes(patched)
        folder = root / "usr/share/smt-feature"
        folder.mkdir(mode=0o755)
        sender = folder / "smt-feature"
        sender.write_bytes(feature.read_bytes())
        sender.chmod(0o755)
        expected = {"sbin/callmgr", "usr/share/smt-feature", "usr/share/smt-feature/smt-feature"}
        if display:
            expected.add("sbin/ggsvca_ipp")
        if panel:
            panel_changes, revision = embed_panel(root, panel)
            expected.update(panel_changes)
        if yeastar is not None:
            expected.update(embed_yeastar(root, yeastar, "SMT-i5210S"))
        if remote is not None:
            expected.update(embed_remote(root, remote, "SMT-i5210S"))
        if actions is not None:
            expected.update(embed_actions(root, actions, "SMT-i5210S"))
        modified = snapshot(root)
        affected = {name for name in modified.keys() | original.keys() if modified.get(name) != original.get(name)}
        if affected != expected:
            raise ValueError(f"Albero modificato oltre ai file previsti: {sorted(affected)}")
        rebuilt = directory / "p3.sfs"
        squash(tools / "mksquashfs-lzma", root, rebuilt, "-le", "-b", "65536", "-noappend", cwd=directory)
        verified = directory / "verify"
        verified.mkdir()
        squash(tools / "unsquashfs-lzma", rebuilt, cwd=verified)
        if snapshot(verified / "squashfs-root") != modified:
            raise ValueError("L'albero riestratto non corrisponde alla build.")
        filesystem = rebuilt.read_bytes()
    if len(filesystem) > size:
        raise ValueError("Il filesystem non entra nello spazio riservato.")

    image[offset:] = filesystem.ljust(size, b"\0")
    image[:16] = version.encode("ascii").ljust(16, b"\0")
    struct.pack_into(">I", image, 0x10, zlib.crc32(image[0x14:]))
    path = f"ITP-SERIES/sec_smt-i5210S/i5210S_pkg-{version}-servizi.bin"
    main.find("Version").text = version
    main.find("Path").text = path
    main.find("FileSize").text = str(len(image))
    main.find("Checksum").text = hashlib.md5(image).hexdigest()
    profile = ET.tostring(manifest, encoding="UTF-8", xml_declaration=True)
    folder_name = path.rsplit("/", 1)[0]
    temp_zip = output.with_suffix(".zip.next")
    with zipfile.ZipFile(temp_zip, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr(MANIFEST, profile)
        archive.writestr(f"{folder_name}/{MANIFEST}", profile)
        archive.writestr(path, image)
    with zipfile.ZipFile(temp_zip) as archive:
        if archive.testzip() is not None or archive.read(path) != image:
            raise ValueError("Il pacchetto RFU non ha superato la verifica.")
    temp_zip.replace(output)
    print(f"{version} SHA-256 {sha256(image)}")
    print(f"RFU MD5 {main.findtext('Checksum')} · SquashFS {len(filesystem)} byte")
    if panel:
        print(f"Revisione del pannello {revision}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("base", "feature", "hooks", "tools", "output"):
        parser.add_argument(arg, type=lambda s: Path(s).resolve())
    parser.add_argument("--display", type=lambda s: Path(s).resolve())
    parser.add_argument("--active-label", action="store_true")
    parser.add_argument("--panel", type=lambda s: Path(s).resolve(),
                        help="Directory dei sorgenti e del binario del pannello da integrare nel P6.")
    parser.add_argument("--forward-display", action="store_true",
                        help="Integra il salvataggio locale dell'inoltro e il pannello bilingue.")
    parser.add_argument("--model", choices=STOCK_PROFILES,
                        help="Usa il pacchetto originale e il porting verificato del modello.")
    parser.add_argument("--yeastar", type=lambda s: Path(s).resolve(),
                        help="Integra il client MIPS del provisioning Yeastar nel MAIN.")
    parser.add_argument("--remote", type=lambda s: Path(s).resolve(),
                        help="Integra il telecomando MIPS nel MAIN del telefono.")
    parser.add_argument("--actions", type=lambda s: Path(s).resolve(),
                        help="Integra Action URL nel MAIN del telefono.")
    args = vars(parser.parse_args())
    model = args.pop("model")
    if model:
        if not args["display"] or not args["panel"]:
            parser.error("--model richiede --display e --panel")
        args.pop("active_label")
        args.pop("forward_display")
        build_stock(model, **args)
    else:
        build(**args)
