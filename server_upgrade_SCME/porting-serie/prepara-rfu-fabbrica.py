#!/usr/bin/env python3
"""Crea i pacchetti per ripristinare il MAIN Samsung originale via RFU."""

import hashlib
import tarfile
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path


ORIGINALS = {
    "SMT-i5210S": "1c4af6f50982b943387fa2838a503add00f4dbda1e877fa8fac2aab7fc29986f",
    "SMT-i5220S": "950d9b5eecf9301a3cdb241edb1881686896e367781b595bf63fcec402005e65",
    "SMT-i5230": "a476fa624118f8d38c031d86570d8b4c337eba5b1626d8d963d63a56b0158afc",
}


def build(model, digest, source, output):
    suffix = model.removeprefix("SMT-")
    package = source / model / f"{suffix}_SCME_V02.90_20161213.tar.gz"
    if hashlib.sha256(package.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Archivio Samsung inatteso per {model}")

    manifest_name = f"rfu_smt{suffix}.xml"
    image_path = f"ITP-SERIES/sec_smt-{suffix}/{suffix}_pkg-{suffix}-V02.90.bin"
    with tarfile.open(package, "r:gz") as archive:
        manifest = ET.fromstring(archive.extractfile(f"{model}/{manifest_name}").read())
        image = archive.extractfile(f"{model}/{image_path}").read()
    main = manifest.find('.//Partition[@Type="MAIN"]')
    boot = manifest.find('.//Partition[@Type="BOOT"]')
    if (main.findtext("Path") != image_path or main.findtext("Version") != f"{suffix}-V02.90"
        or main.findtext("Upgrade") != "Y" or int(main.findtext("FileSize")) != len(image)
        or main.findtext("Checksum") != hashlib.md5(image).hexdigest()):
        raise ValueError(f"MAIN Samsung non valido per {model}")
    boot.find("Upgrade").text = "N"
    xml = ET.tostring(manifest, encoding="utf-8", xml_declaration=True, short_empty_elements=False)

    target = output / f"{model}-SCME-V02.90-fabbrica.zip"
    temporary = target.with_suffix(".tmp")
    with zipfile.ZipFile(temporary, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in ((manifest_name, xml), (image_path, image)):
            entry = zipfile.ZipInfo(name)
            archive.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    with zipfile.ZipFile(temporary) as archive:
        if archive.testzip() is not None or archive.read(image_path) != image:
            raise ValueError(f"Verifica dello ZIP non riuscita per {model}")
    temporary.replace(target)
    print(hashlib.sha256(target.read_bytes()).hexdigest(), target.name)


if __name__ == "__main__":
    output = Path(__file__).resolve().parent
    for model, digest in ORIGINALS.items():
        build(model, digest, output.parents[1] / "Firmware_SCME_52xx", output)
