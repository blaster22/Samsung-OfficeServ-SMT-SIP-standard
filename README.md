# Samsung SMT Porting

🇬🇧 English · 🇮🇹 [Italiano](LEGGIMI.md)

[![Downloads](https://img.shields.io/github/downloads/blaster22/Samsung-OfficeServ-SMT-SIP-standard/latest/total?label=downloads)](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest) [![Phones flashed](https://img.shields.io/github/downloads/blaster22/Samsung-OfficeServ-SMT-SIP-standard/contatore/total?label=phones%20flashed&color=brightgreen)](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest)

> 🍺 **Did this save you a phone, or a day of work?** [**Buy me a beer**](https://www.paypal.com/qrcodes/p2pqrc/KVCJL2UK9V7UG) on PayPal. Not required, but much appreciated.

**Give your Samsung phones a second life.** The Samsung SMT-i5210S, SMT-i5220S and SMT-i5230 are solid desk phones, with a display, programmable keys and good audio. They often end up in a drawer, or in a landfill, just because the PBX they were built for has been retired. This project turns them into SIP phones that work with Yeastar, FreePBX and Asterisk.

Reusing a phone that still works costs less than buying a new one and keeps more electronic waste out of landfills. The most sustainable phone is the one already on your desk.

The firmware adds a web panel, automatic provisioning from Yeastar with BLF keys and phonebook, a Windows remote control and Action URLs to hook sirens and lights to your calls.

> Guide, panel and remote control are available in English and Italian. Menu names on the phone follow the language set on the phone.

## Screenshots

<table>
<tr>
<td colspan="2" align="center"><img src="docs/samsung-smt-p18/immagini/21-display-p32.png" alt="Phone display after the upgrade: extension registered, date and soft keys" width="420"><br><sub>The phone’s own display after the upgrade: extension registered on the PBX</sub></td>
</tr>
<tr>
<td width="50%"><a href="docs/samsung-smt-p18/immagini/16-telecomando-display-e-led.png"><img src="docs/samsung-smt-p18/immagini/16-telecomando-display-e-led.png" alt="Remote control: live display, LEDs and keys of an SMT-i5220S"></a><br><sub>Remote control: live display, LEDs and keys of an SMT-i5220S</sub></td>
<td width="50%"><a href="docs/samsung-smt-p18/immagini/10-samsung-manuale.png"><img src="docs/samsung-smt-p18/immagini/10-samsung-manuale.png" alt="Phone web panel: SIP account and server"></a><br><sub>Phone web panel: SIP account and server</sub></td>
</tr>
<tr>
<td><a href="docs/samsung-smt-p18/immagini/00-server-firmware.png"><img src="docs/samsung-smt-p18/immagini/00-server-firmware.png" alt="Firmware server built into the remote control"></a><br><sub>Firmware server built into the remote control</sub></td>
<td><a href="docs/samsung-smt-p18/immagini/11-samsung-tasti.png"><img src="docs/samsung-smt-p18/immagini/11-samsung-tasti.png" alt="Programmable keys with BLF and speed dial"></a><br><sub>Programmable keys with BLF and speed dial</sub></td>
</tr>
</table>

## How to install

1. Check the label under the phone: it must be an **SMT-i5210S**, **SMT-i5220S** or **SMT-i5230**. The 5230 is still experimental.
2. Download the [Windows remote control](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/Samsung-SMT-Telecomando.exe): the firmware is already inside it, and the menu at the top right switches it between English and Italian. If Windows shows “Windows protected your PC”, choose **More info → Run anyway**.
3. In the remote control open **Firmware server**, pick the PC’s address and press **Start server**. If Windows asks for network access, allow it.
4. Power the phone off and on while holding `*`, and release it when the Samsung logo appears. Choose **S/W Upgrade** (**S/W Aggiorna**), enter the PC’s address (if the keypad has no dot, `*` usually types one) and confirm.
5. Wait without unplugging anything: the phone downloads the firmware, writes it and restarts on its own. The version must read **V02.90P32**.
6. Open the phone’s address in a browser and set up your PBX.

👉 [Step-by-step installation](docs/samsung-smt-p18/README.md#quick-installation). The upgrade only replaces the phone’s main software, not its boot loader: if something goes wrong you can simply try again, and you can always [go back to the original Samsung firmware](docs/samsung-smt-p18/README.md#going-back-to-the-samsung-factory-firmware).

## Download the firmware only (without the remote control)

You don’t need the remote control if you already have a TFTP or web server, or you are not on Windows. Download the ZIP for your phone:

| Phone | Firmware P32 | Status |
| --- | --- | --- |
| SMT-i5210S | [⬇️ SMT-i5210S P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5210S-SCME-V02.90P32-Yeastar-Telecomando.zip) | Tested on the phone: upgrade, SIP, Yeastar phonebook, BLF keys, restart |
| SMT-i5220S | [⬇️ SMT-i5220S P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5220S-SCME-V02.90P32-Yeastar-Telecomando.zip) | Tested on the phone: upgrade, SIP, BLF key, DND; phonebook and restart still to be tested |
| SMT-i5230 | [⬇️ SMT-i5230 P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5230-SCME-V02.90P32-Yeastar-Telecomando.zip) | Experimental |

[SHA-256 checksums](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SHA256SUMS.txt)

1. **Unzip** the file into the main folder of any TFTP server (for example the free [Tftpd64](https://pjo2.github.io/tftpd64/) on Windows, or `tftpd-hpa` on Linux) or of a web server on port 80. The `rfu_smti….xml` file must sit in that main folder, next to the `ITP-SERIES` folder: don’t rename or move anything.
2. **Start the server** and allow it through the firewall (TFTP uses UDP port 69).
3. On the phone, power it on holding `*`, choose **S/W Upgrade**, enter the server’s address and confirm. It downloads the firmware and restarts on its own.

Check the exact model and save the configuration before upgrading. The upgrade replaces the MAIN image and keeps the BOOT.

## What’s new

**P32** adds a **Restart** section to the panel: normal restart and restart into the setup menu, the one that opens when you hold `*` at power-on. [Procedure](docs/samsung-smt-p18/README.md#backup-password-and-maintenance)

**P31** loads the Yeastar extensions and contacts, read over LDAP, plus the extension’s personal phonebook into the Samsung system phonebook. It works only with auto provisioning enabled and refreshes itself every hour. [Procedure](docs/samsung-smt-p18/README.md#yeastar-phonebook-on-the-phone) The Yeastar service is now built for MIPS32r1: the MIPS32r2 build in P30 connected to LDAP on port 0.

**P29** fixes three issues found on the 5210S with P28. When it writes the keys received from Yeastar, the converter sets the `cm.conf` entries that enable them together with the BLFs. The history no longer records empty D785 positions beyond the model’s keys. The boot text is shown the right way up.

**P28** shortens **Reprovision** by writing the conversion events together. [Procedure and check from Yeastar](docs/samsung-smt-p18/README.md#reprovision-and-restart-from-the-yeastar-portal)

In the Samsung panel, **Startup → Startup text** customises the MAIN boot screen. [Procedure](docs/samsung-smt-p18/README.md#customising-the-boot-text)

## Use and development

- [Illustrated guide](docs/samsung-smt-p18/README.md) for Yeastar, manual SIP, keys, DND, call forwarding, remote control and Shelly.
- [What we learned about the Samsung SMT phones](docs/samsung-smt-p18/what-we-learned.md): project results, test limits and what the skill contains.
- [Windows remote control](freepbx-smt/telecomando/Samsung-SMT-Telecomando.exe) and its [.NET Framework build script](freepbx-smt/telecomando/compila-windows.ps1). It includes **Firmware server**, serving the three P32 packages over HTTP `80` and TFTP, and **Phone log** for troubleshooting from the PC. [Upgrading from the original firmware](docs/samsung-smt-p18/README.md#upgrading-from-the-original-samsung-firmware-to-p32)
- **Samsung factory** in the remote control’s server offers the original V02.90 MAIN for the 5210S, 5220S and 5230. Pick one model at a time and upgrade from the Samsung menu. [Going back to the factory firmware](docs/samsung-smt-p18/README.md#going-back-to-the-samsung-factory-firmware)
- [Samsung SMT skill](skills/samsung-smt/SKILL.md) (Italian) and [`.skill` package](skills/mega-samsung-smt.skill) for maintenance, compatibility, builds and diagnostics.
- [Phone services and RFU rebuilder](freepbx-smt/firmware-servizi) and [web panel sources](freepbx-smt/telefono-web). Rebuilding requires the original Samsung package for the exact model and the `mksquashfs-lzma` and `unsquashfs-lzma` tools that support the legacy filesystem.

## Disclaimer

This is an independent, unofficial project. It is not affiliated with, endorsed by or supported by Samsung. Samsung, OfficeServ and the model names are trademarks of their owners and are used only to say which phones the project works with. The firmware packages are based on the original Samsung software for these phones. You flash them at your own risk: the project comes with no warranty.

## License

The project’s own code and documentation are released under the [MIT License](LICENSE): you can use, modify and share them freely, also commercially, as long as you keep the copyright notice. The license does not cover the original Samsung software that the firmware packages are built on.
