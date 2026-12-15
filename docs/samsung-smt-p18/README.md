# Samsung SMT with Yeastar, remote control and Action URL

🇬🇧 English · 🇮🇹 [Italiano](LEGGIMI.md)

> 🍺 **Did this save you a phone, or a day of work?** [**Buy me a beer**](https://www.paypal.com/qrcodes/p2pqrc/KVCJL2UK9V7UG) on PayPal. Not required, but much appreciated.

**Give your Samsung phones a second life.** The Samsung SMT-i5210S, SMT-i5220S and SMT-i5230 are solid desk phones, with a display, programmable keys and good audio. They often end up in a drawer, or in a landfill, just because the PBX they were built for has been retired. This project turns them into SIP phones that work with Yeastar, FreePBX and Asterisk.

Reusing a phone that still works costs less than buying a new one and keeps more electronic waste out of landfills. The most sustainable phone is the one already on your desk.

## Quick installation

You don’t need to be technical. All you need is the phone, a Windows PC on the **same network** and a few minutes.

1. **Check the model.** The label under the phone must read **SMT-i5210S**, **SMT-i5220S** or **SMT-i5230**. The 5230 is still experimental.
2. **Download the remote control.** Open [Samsung-SMT-Telecomando.exe](../../freepbx-smt/telecomando/Samsung-SMT-Telecomando.exe) and press **Download**. The firmware is already inside the program: there is nothing else to download. If Windows shows “Windows protected your PC”, choose **More info → Run anyway**. The language menu at the top right switches between English and Italian.
3. **Start the server.** In the remote control open **Firmware server**, pick the PC’s address and press **Start server**. If Windows asks for network access, press **Allow**. Leave the window open: the log box shows what is happening.
4. **Open the phone’s setup menu.** Unplug and replug the power while holding the `*` key, and release it when the Samsung logo appears. If the phone already runs this firmware you can use the web panel instead: **Restart → Restart into the setup menu**.
5. **Start the upgrade.** Choose **S/W Upgrade** (**S/W Aggiorna** on an Italian display), type the PC address shown in the remote control (if the keypad has no dot, `*` usually types one) and confirm **Upgrade**.
6. **Wait without unplugging anything.** The phone downloads the firmware, writes it and restarts on its own. The remote control’s log shows the progress. Don’t cut the power until the phone has restarted.
7. **Done.** The phone information must show version **V02.90P32**. Now open the phone’s address in a browser (for example `http://192.0.2.21/`) and set up the PBX: with Yeastar follow the [automatic configuration](#auto-provisioning-step-by-step), with other PBXs the [manual SIP account](#sip-account-and-server).

Something wrong? The [full instructions](#upgrading-from-the-original-samsung-firmware-to-p32) explain each step and the special cases, and the [quick troubleshooting](#quick-troubleshooting) helps with the most common problems. The upgrade only replaces the phone’s main software, not its boot loader: if something goes wrong you can try again, and at any time you can [go back to the original Samsung firmware](#going-back-to-the-samsung-factory-firmware).

PASSWORD RECOVERY - Samsung SMT-i5220S firmware SCME V02.90
============================================================

ENCRYPTION SCHEME (worked out from the /bin binary of the firmware)
- The values in /etc/security/security.conf are base64 of 1 AES-128-ECB block.
- AES-128 key (fixed, the same on every device):  @SamsungProfile@
  (built as "@" + "Samsung" + VAL_SALT("Profile") + '@' padding to 16 bytes)
- Shell access: telnetd listens on port 7223 (BusyBox ash).

PLAIN-TEXT PASSWORDS (factory defaults of the firmware)

  root  (/etc/passwd) = tkskdl9     <-- telnet/console login as root

  TELNET              = tkskdl9

  USER                = 1234

  ADMIN               = *153#

  WEB_USER            = 1234qwer

  WEB_ADMIN           = samsung2013

  WEB_ADMIN_INIT      = samsung*#2013   (alternative "factory" value)

  USER_INIT           = pAs9

  ADMIN_INIT          = 71539

  TLS_CERT            = jschun

  HOTSPOT             = samsung*#

  WEB_ADMIN_INFO      = samsung
  
  SPP_LOGIN           = 1234

NOTES
- These are the DEFAULT values contained in the firmware. If they were changed
  on a device, that device's security.conf has different values, which can be
  decrypted with the same @SamsungProfile@ key.
- The root password doesn't change with the configuration: tkskdl9.

## Upgrading from the original Samsung firmware to P32

The **Firmware server** of the Windows remote control contains the three P32 packages. The phone requests the RFU manifest for its model over HTTP or TFTP and then downloads the MAIN image. The PC can use any IPv4 address reachable on the phone’s subnet. In the Samsung menu you enter the PC’s actual IPv4 address. [Samsung guide to the upgrade from the phone](https://centratel.net/wp-content/uploads/SMT-i_Series_Quick_Reference_Doc_05_1011.pdf#page=10) · [Samsung guide to moving from OfficeServ to SCME](https://download.ortemir.kiev.ua/VoIP_Equipment/Samsung/SCMe/Manuals/Administration/SCM%20Quick%20Installation%20Guide%20V1.0%20201310.pdf#page=79)

1. **Read model and version.** Check the label and **Phone Info → Version**. The P32 packages are for the **SMT-i5210S**, **SMT-i5220S** and **SMT-i5230**. The **S** suffix is part of the model. The 5230 P32 is experimental. Write down the current version and keep a backup of the settings if your installation offers one.
2. **Connect PC and phone to the same network.** In **Network Info** read the phone’s IP and subnet mask. In the example the PC is `192.0.2.40` and the Samsung is `192.0.2.21` with mask `255.255.255.0`. Replace these addresses with yours. If the PC has several network interfaces, pick the one that reaches the Samsung’s network.
3. **Start the server.** Open **Samsung-SMT-Telecomando.exe → Firmware server**. Select the **PC IPv4** and press **Start server**. The firmware images are inside the executable. HTTP starts on TCP port `80`, which you can change. TFTP stays on UDP port `69`, with transfers on UDP `12000–12007`. If the Windows firewall blocks the PC, allow these connections on the phones’ private network. If TCP `80` is busy, free the port once the transfers are over, or choose another HTTP port and use TFTP on the phone.
4. **Open the Samsung upgrade menu.** On many OfficeServ revisions the administration menu opens if you hold `*` while powering the phone on and release it when the Samsung logo appears. Select the language if asked, then **S/W Upgrade**. On SCME, open **Phone Info** and type the technician PIN to reach **S/W Upgrade → Upgrade Server**. On the bench 5210S and 5220S the factory PIN described in the [initial credentials](#initial-credentials-and-phone-pin) was used. Menu entries depend on the revision. [Samsung manual with S/W Upgrade screens](https://plexuscomms.com.au/wp-content/uploads/SMT-i5220_User_Manual.pdf#page=11)
5. **Enter the server and start the user upgrade.** In **TFTP Server** or **Upgrade Server** enter the PC’s IPv4, for example `192.0.2.40`. Some Samsung keypads use `*` to type the dot. If the menu uses **HTTP** and asks only for the IP, keep `80` in the remote control. If the menu uses **TFTP**, the IP is enough. Start **User Upgrade**, also called **Upgrade**, and confirm. **Recovery Upgrade** is the manufacturer’s recovery procedure.
6. **Watch the log and let the phone finish.** Wait for the requests for the manifest and the MAIN file. In the remote control the log shows IP, model, file name and progress. Keep PC and Samsung powered and wait until the phone has finished writing and restarts. The completion line in the log confirms the download. The version on the display after the restart confirms that P32 is running.
7. **Check the first boot.** Check `V02.90P32` and the current IP in **Phone Info**. Open the panel in a browser, for example `http://192.0.2.21/`. On a new configuration use the [initial panel credentials](#initial-credentials-and-phone-pin). For Yeastar continue with the [step-by-step configuration](#auto-provisioning-step-by-step).

![Remote control firmware server with the three packages and a sample transfer](immagini/00-server-firmware.png)

The screenshot shows the P21 server in Italian. The current executable offers P32 and an English interface.

### Going back to the Samsung factory firmware

1. If you want to keep the bench settings, download the backup from the Samsung panel before flashing.
2. In the remote control open **Firmware server → Firmware to serve** and select **Samsung factory** for the exact model. **SMT-i5210S**, **SMT-i5220S** and **SMT-i5230** are available.
3. Choose the PC IPv4 and start the server. From the Samsung **S/W Upgrade** menu run the manual upgrade over TFTP or HTTP. In factory mode the catalogue offers version **V02.90** for the selected model. It writes the original MAIN and keeps the BOOT. Upgrade-at-boot mode is reserved for the project catalogue.
4. After the restart check **Phone Info** for **V02.90**. To reset network, SIP and keys, run the settings reset from the Samsung menu of your revision and read the phone’s IP again.
5. When the phone has finished, stop the server. Select **Project firmware P32**, restart the server and upgrade the Samsung. To test from a clean configuration, start from the [Yeastar procedure](#auto-provisioning-step-by-step) before loading a backup.

### If the original firmware needs an intermediate step

- **The phone stays on `MAIN: Ready` and the server sees no requests.** Check IP, VLAN, firewall and protocol. On the 5210S with P16 the menu tried `http://192.0.2.40/rfu_smti5210S.xml`, that is TCP `80`, while the server listened for HTTP on `8880`. The phone failed before downloading the MAIN. For an HTTP menu that asks only for the IP use `80`. If you set TFTP, check UDP `69`. In testing, an explicit RFU retry over TFTP completed the move from P16 to P21.
- **A 5220S asks for `rfu_smti5220.xml`.** Check on the label that it really is an **SMT-i5220S**. Stop the server once the transfers are over, write the phone’s IP in **5220S IP with legacy RFU name**, restart the server and try again. The alias applies only to that IP. The 5220S firmware stays distinct from the 5220 without the S.
- **The menu asks for an HTTP port or directory.** Use the PC’s IPv4, the port set in the app and `/models/MODEL`, for example `/models/SMT-i5220S`. With port `80` the example URL is `http://192.0.2.40/models/SMT-i5220S`. Add `:PORT` to the IP only if you configured another port and the menu lets you specify it.
- **The phone downloads the file but rejects the image.** Some OfficeServ revisions require moving to an original Samsung SCME package first, following the path for that model and starting version. Complete the official move first, check that the phone boots into SCME, then repeat for this firmware. Keep the starting Samsung archive at hand. [Samsung procedure for the OfficeServ–SCME conversion](https://download.ortemir.kiev.ua/VoIP_Equipment/Samsung/SCMe/Manuals/Administration/SCM%20Quick%20Installation%20Guide%20V1.0%20201310.pdf#page=79)

### Offering the upgrade at boot

For an SCME Samsung that supports the boot profile, stop the server after the transfers, select **Offer upgrade at boot (sec_boot.xml)** and restart it. In the technician menu you can set a TFTP **Boot Profile Server** on the PC, directory `/profiles`. Alternatively use **Copy DHCP 43** and set the string on your existing DHCP server, limiting it to the Samsung phones you want to upgrade. The example is `sec,tftp://192.0.2.40/profiles`. The phone compares the version and picks the entry for its model. A different version can trigger an upgrade even to an older version, so use this mode only on phones you have identified. After delivering the MAIN, the server stops offering the boot upgrade to that IP until the server is restarted. The upgrade from the menu stays available for another attempt. A separate tick includes the 5230 at boot. Its package is always available for the manual upgrade. [Samsung guide to boot profiles and DHCP option 43](https://studylib.net/doc/8541682/3.-generation-of-provision-profile-files)

**Open catalogue** shows the packages per model in the PC’s browser. The flash itself is always started from the Samsung upgrade menu. HTTP and TFTP transfers were verified with test clients, and the P16 → P21 move over TFTP on a real 5210S. The first full move from each OfficeServ revision should be verified on that device.

On the 5210S and 5220S the transfer from **S/W Upgrade** over TFTP, the boot and the SIP registration after the upgrade were verified with P28. In the server log, the initial MAIN check can be followed by a second request for the full file. Wait for **UPGRADE OK** or for the new version in **Phone Info** before stopping the server.

## Using this guide

This guide covers the customised Samsung SMT firmware. The panel, the Yeastar client and the remote control service run inside the phone. On a LAN you only need the Samsung, the PBX and, for the remote control, the Windows app.

The notes in [What we learned about the Samsung SMT phones](what-we-learned.md) collect the formats found in the firmware, test results, per-model limits and the reasoning behind the port.

The examples use addresses reserved for documentation. Replace them with your own addresses while configuring.

- Yeastar P‑Series Software Edition `192.0.2.10`, sample admin portal `https://192.0.2.10:8088/`.
- Samsung A `192.0.2.21`, extension `201`, sample MAC `02:00:00:00:00:21`.
- Phone B `192.0.2.22`, extension `202`, used to test calls and BLF.
- Mask `255.255.255.0`. PBX and phones are on the same subnet for local PnP.

The Samsung and Windows screenshots show the project’s interfaces, in Italian, with demo sessions. The Yeastar screenshots include anonymised crops of the portal and cards showing the menu paths.

## Firmware and models

- **SMT-i5220S P32**. Same features as the 5210S P32. With P29 the RFU upgrade over TFTP, boot, SIP registration and a call from the BLF key were verified on the phone. Yeastar phonebook and restart buttons still need testing on this model. Handles 24 D785 positions, LED reading and the jog dial. Earlier versions also passed PnP and Action URL tests on real calls.
- **SMT-i5210S P32**. RFU upgrade, boot, SIP registration, [Yeastar phonebook](#yeastar-phonebook-on-the-phone) (since P31) and [restart from the panel](#backup-password-and-maintenance), including into the setup menu, verified on the phone. With P29 a call from a key received from Yeastar and Reprovision were also verified. Imports the first 14 D785 positions. A **Reprovision** sent from Yeastar completed in 51 seconds on the bench with an unchanged profile.
- **SMT-i5230 P32**. Experimental package, with 24 imported positions and five physical keys per page. The flow of the two LCDs was verified with a simulated console. Boot, keys, LEDs, jog dial, Action URLs and calls still need testing on a phone.

To install, use the `P32-Yeastar-Telecomando` RFU ZIP for the exact model. If a project firmware is already installed, first download the XML backup from the panel. Use the Samsung RFU upgrade procedure and wait for the restart and the version check. The project packages update the MAIN and keep the BOOT. On a phone in use, the Yeastar mode already chosen stays in the configuration.

## Customising the boot text

1. Sign in to the Samsung panel with the web credentials.
2. Open **Startup → Startup text**. Enter up to 10 characters: letters A–Z, digits, spaces and hyphens. The firmware shows letters in upper case.
3. Press **Save startup text** and restart when the phone is idle. The text appears on the boot screen drawn by the MAIN. To get the Samsung text back, clear the field, save and restart.

The text replaces the logo of the second boot stage. The first screen, “SAMSUNG” with the progress bar, belongs to the boot loader and stays as it is, because the project packages don’t update the BOOT. Up to 7 characters the text uses the larger font. From 8 to 10 characters it uses a smaller one, to fit the 128 pixels of the display. P28 showed the text upside down, P29 shows it the right way up.

## Auto provisioning step by step

### 1. Copy the MAC from the Samsung

Open the Samsung panel, for example `http://192.0.2.21/`. At the top you find **MAC address**. Press **Copy MAC**. If the browser selects the field and asks you to press `Ctrl+C`, use that shortcut.

![Samsung page with MAC address and Copy MAC button](immagini/01-samsung-copia-mac.png)

### 2. Save a backup

Press **Sign in to edit settings** and use the phone’s web credentials. Go to **Backup and restore → Download configuration backup**. Keep the XML somewhere private, because it can contain the SIP credentials.

![Backup and restore area of the Samsung panel](immagini/02-samsung-backup.png)

### 3. Open Auto Provisioning → Phones on Yeastar

Sign in to the Yeastar portal and open **Auto Provisioning → Phones**. If the MAC row already exists, open it with **Edit**. Otherwise choose **Add → Add**. If the D785 is missing from the list, open **Auto Provisioning → Resource Repository → Default Templates** and download the template for that model. PnP discovery starts from a request sent by the phone on the LAN. [Yeastar guide to local PnP](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/auto-provision-ip-phones-in-local-network-pnp-method.html) · [Guide to the default templates](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/update-a-default-auto-provisioning-template.html)

![Paths to open or add a phone on Yeastar](immagini/03-yeastar-phones.png)

### 4. Set the Snom model and the Samsung MAC

In **IP Phone**, select **Vendor → Snom** and **Model → snomD785**. In **MAC Address** paste the MAC of your Samsung. On an existing card, model and MAC may be locked because they identify the device.

![Yeastar card with Snom D785 and a sample MAC](immagini/04-yeastar-modello.png)

### 5. Choose template and method

In **Options**, choose **Template → YSDP_SnomD** and **Provisioning Method → PnP (In the Office)**. Yeastar generates the **Provisioning Link** and delivers it to the phone through PnP. The LAN test uses the link generated by the PBX during discovery.

![Yeastar options with the YSDP_SnomD template and PnP in the Office](immagini/05-yeastar-opzioni.png)

### 6. Assign the extension to SIP1

In **Assign Extension**, select extension `201` on **SIP1**. Set **Function Key Line** to **SIP1** and leave **Phonebook Line** on **SIP1**. Add only one line for this flow. Press **Save** and, if the portal asks, **Apply**.

![Sample extension 201 on SIP1 and line selection](immagini/06-yeastar-assegna-interno.png)

### 7. Add a test BLF key

On Yeastar open **Extension and Trunk → Extension**, edit `201` and select **Function Keys**. Set the first position to **Type → BLF**, **Value → 202** and **Label → Desk B**. Save. To check the LED as well, `202` must be registered and reachable. A position explicitly left empty clears that key. Missing positions keep the local assignments. [Yeastar guide to function keys](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/auto-provision-function-keys-for-phones.html)

![Example BLF key for extension 202](immagini/06b-yeastar-blf.png)

### 8. Enable provisioning from the Samsung panel

In the signed-in panel open **Yeastar**. Leave **Enable auto provisioning** ticked and press **Save and apply**. On first boot with a new configuration, automatic mode is already selected. Saving restarts the search. Leave **PBX IP (optional)** empty for the first test on the same LAN.

![Samsung panel with auto provisioning selected](immagini/07-samsung-pnp.png)

If you have several PBXs or want to narrow the search, fill the field with the PBX’s IPv4, for example `192.0.2.10`. Press **Save and apply** again. The firmware keeps using PnP.

![Samsung panel with the optional Yeastar IP](immagini/08-samsung-pnp-server.png)

### 9. Check that the profile is applied and registered

If the SIP configuration or the native keys change, the phone may restart. When it is reachable again, look for **Yeastar profile applied**, **Extension 201** and **SIP registered**. On Yeastar check the status in **Auto Provisioning → Phones** or **Extension and Trunk → Extension**. Check the **Desk B** label if you configured the BLF.

![Samsung panel with the Yeastar profile applied and SIP registered](immagini/09-samsung-profilo-applicato.png)

![Where to check the extension registration on Yeastar](immagini/09b-yeastar-verifica.png)

### Reprovision and restart from the Yeastar portal

Since P26 the firmware accepts both commands in automatic mode, after the first PnP pairing with the PBX. Both are started from **Auto Provisioning → Phones** on the Samsung’s MAC row.

1. To change the extension, open **Edit**, choose the new extension on **SIP1** in **Assign Extension** and save. For example, use **203** instead of **201** while **202** stays the phone you use for the BLF.
2. On the same row press **Reprovision** and confirm if asked. The Samsung downloads the profile again. If native settings change, the phone restarts to apply them. Wait until the new extension shows on the display and is registered in **Extension and Trunk → Extension**.
3. To restart the phone without changing the assignment, open the **Operations** menu on the same row and choose **Reboot**. When it is back, check that the same extension is registered. [Yeastar procedure for remote reboot](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/reboot-provisioned-ip-phones-or-gateways.html)
4. Since P28 the conversion events are saved together. On the bench 5210S it took 23 seconds from the local request to the result, with an unchanged profile and the PBX already paired. If the profile changes the native SIP settings, wait for the restart and the registration.
5. For troubleshooting, open **Yeastar → Provisioning log** on the Samsung. Look for **Reprovision requested by Yeastar** or **Reboot requested by Yeastar**. For **Reprovision** also check download, application and registration. If the command entry is missing, check the MAC of the row, automatic mode, the first PnP pairing and UDP traffic to the port announced by the phone.

### Reading the history and editing the XML profile

1. Sign in to the Samsung panel and open **Yeastar → Provisioning log**. The history survives restarts and keeps the most recent events. Use **Older**, **Newer** or **Download history**. Look in order for the PnP reply, the download, the conversion and the SIP registration. If the PBX replies without delivering the file, check the MAC row and the link on the PBX card.
2. A **Field absent from profile, left blank** line means the value is missing on the phone too. **Kept the local value** means the field was already filled in. For example, a profile with only the extension and the registrar leaves the SIP password empty on a new configuration. A numeric **SIP 403** or **SIP 504** reply helps tell a rejected registration from a server response problem.
3. To inspect or edit the XML, open **XML profile editor → Load last received profile**. Edit the fields you need. You can also paste a Snom XML profile from the PBX.
4. Use **Save local copy** to resume later with **Load local copy**. Use **Save and apply local copy** to run the conversion right away. If native settings change, the phone restarts. Check the result in **Provisioning log**.
5. With auto provisioning enabled, a later profile received from the PBX can update the fields it manages. To run the phone from the local copy, untick **Enable auto provisioning** and save before applying the copy.

The received link and SIP password can be read in the admin panel and in the file downloaded from the same session. Use demo data when you share screenshots, backups or examples.

#### History limit and rotation

| Situation | Behaviour since P25 |
| --- | --- |
| The history fills up | The maximum is **50 KiB**. The oldest events are removed to make room for new ones. Rotation leaves about 20% headroom to avoid rewriting the file at every event. |
| Settings storage runs low | Before writing, the phone uses the smaller of **50 KiB** and **free space minus 32 KiB**. With 45 KiB left, the cap is 13 KiB. When the reserve uses up the usable space, the panel reports that writing is paused. |
| Restart or error during a rotation | The phone prepares a copy on the same filesystem and swaps it in a single operation. If the preparation fails, the previous copy stays. At the next event it discards any incomplete last line. |
| Huge message or noisy profile | The log replaces overly large details with a diagnosis and limits the repetitive messages produced by converting a single profile. |
| The panel slows down with many events | Each page shows up to 30 events. Downloading the history stays available from the signed-in panel. |


Call `202` from the Samsung and try the reverse call. While ringing and talking, watch the BLF key on the phone or, on the models tested for LED reading, in the remote control. Also check the return to idle.

In the P29 tests the BLF keys started calls in both directions. On the 5220S the key LED blinked red while ringing, was red during the call and steady red while the monitored extension was in DND. At rest the LED was off. Local DND on the 5220S blocked ringing and the phone received calls again after it was cleared. The driver reported the change of the local indicator. The physical colour of that indicator needs a visual check.

### Yeastar phonebook on the phone

Since P31, with **Enable auto provisioning** ticked, the Samsung copies the PBX contacts into the **system phonebook**. The Samsung firmware has no LDAP client, so the project’s service reads the directory and writes the system phonebook file in the phone’s format.

1. On Yeastar enable the PBX’s **LDAP** server and add the company contacts you want on the phones. The D785 profile of each extension carries the LDAP server, base and credentials of the extension and the address of its Snom personal phonebook.
2. The phone reads the extensions and company contacts over LDAP, then the extension’s personal phonebook. The name comes from `displayName`, then first and last name, then `cn`. Each number becomes an entry. Mobile and home numbers get the suffix ` mobile` and ` home` (` cell` and ` casa` in Italian). Duplicate numbers are discarded. The system phonebook holds up to **100 entries** and names up to 31 bytes.
3. It refreshes at boot, after every provisioning or **Reprovision**, and then every hour. The phone reloads the phonebook only if it changed. If it is on a call, it applies the change when it is idle again.
4. **Yeastar → Provisioning log** shows **Yeastar directory loaded into the system phonebook** with the number of contacts. An error is logged only once until it changes, and the phone keeps the previous phonebook: `ldap-connect` (server or port unreachable), `ldap-bind` (credentials rejected), `ldap-tls` (LDAP over TLS not supported, leave it disabled) and `http-personal` (personal phonebook could not be downloaded).
5. If you untick **Enable auto provisioning** the phone stops downloading contacts. It clears the system phonebook received from Yeastar and logs **Manual configuration: Yeastar directory removed from the phone**. The phone’s personal phonebook is separate and is not touched.

The extension’s LDAP password stays in a private file on the phone and never appears in the history. On the bench 5210S, P31 loaded the extensions and the company contact created on Yeastar.

## What happens inside the firmware

1. The client reads the real MAC from the active interface and announces itself on the LAN as `Snom snomD785` in the SIP PnP request. Yeastar matches the request to the MAC card.
2. Yeastar provides the profile URL and the Samsung downloads the XML directly from the PBX. The converter translates SIP1 and the key assignments into `line_0.conf`, `cm.conf`, `sl.conf`, `aom_0.conf` and `keys.xml`. A BLF becomes a Samsung `DSSBLF`. For the first test use line, BLF and speed dial. A missing position keeps the local assignment. Each Snom type without a Samsung equivalent is reported in the history and the other positions are processed.
3. The firmware keeps the previous files, applies the profile and checks the SIP registration. If the check fails, it restores the previous files. To try again, fix the profile or the assignment and press **Save and apply**.
4. Since P26 the native service keeps open the UDP port 17778 announced in PnP. It handles the restart and reprovision SIP messages of the paired PBX. Retransmissions of the same command don’t repeat the operation.
5. The DND and forwarding component uses the Yeastar codes when the active registrar matches the acquired PBX or the Yeastar IP you set. The phone keeps its menus and local jog dial handling.
6. Since P31 the Yeastar service reads the LDAP directory and the Snom personal phonebook given in the profile and writes `/var/tmp/sys_pbook.conf`, the Samsung system phonebook file. Then it asks the call manager to reload it with a message on internal UDP port 8700. A copy stays in the settings and is reloaded at boot only in automatic mode.
7. Since P32 the panel’s **Restart into the setup menu** writes `/configs/smt-admin-web/boot-setup-once`. At the next boot `voice_app.rc` deletes it and starts the Samsung interface with `keyinfo=6`, the same value the boot loader passes when `*` is held: the setup menu opens once and later boots are normal.

## Web panel and manual configuration

### SIP account and server

In **Yeastar**, untick **Enable auto provisioning** and press **Save and apply**. In **SIP account** enter extension number, display name and SIP credentials. On Yeastar you find **Registration Name** and **Registration Password** in **Extension and Trunk → Extension → User → Extension Information**. Copy them into **SIP username** and **New SIP password**. If you leave the SIP password empty, the phone keeps the one already set. [Yeastar guide to manual registration](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/set-up-a-sip-phone.html)

Save the **SIP account** section. In **Registrar and proxy**, enter addresses, domains and ports of your PBX, for example `192.0.2.10` and `5060` for SIP over UDP. Save the section and restart. The transport is shown read-only in the panel. Manual registration also works with FreePBX, using the credentials and server of that system.

![Manual mode and forms for SIP account, registrar and proxy](immagini/10-samsung-manuale.png)

### Keys, BLF and XML profiles

In manual mode open **Keys**. For a BLF choose **Extension / BLF** and enter label and monitored extension. The pickup code is optional and depends on the PBX. For a phone, a group, a door phone or a conference room use the number assigned by the PBX. For DND, forwarding, parking, pickup, paging and other programmed services check your PBX’s codes. The panel’s DND and forwarding presets use the FreePBX codes. On Yeastar use **Feature code** with the code defined by the PBX when you program a shortcut manually.

Press **Save key profile**. You can export with **Download keys.xml** or import a **Samsung KeyProfile** file. Saving manually updates the XML. To apply the physical keys in manual mode, load the profile through the Samsung provisioning path supported by the model. With Yeastar PnP, the converter also writes the native key file directly.

![Samsung key editor with BLF and speed dial](immagini/11-samsung-tasti.png)

### Network, codecs, date, time and language

- **Network, gateway and DNS.** Check the address or set IP, mask, gateway and DNS as your installation requires. DHCP or static mode is shown read-only. After the restart, connect to the phone’s actual address.
- **Audio codecs.** Check the enabled codecs and their priority. Use codecs shared by phone and PBX.

![Network, gateway, DNS and codec panel](immagini/12-samsung-rete-codec.png)

- **Date and time.** Set primary and secondary NTP, interval, time zone and daylight saving rules. **Save date and time** stores the values. **Sync now** saves and immediately sends a request to the NTP server.
- **Language.** Choose Italiano or English and save. The panel changes immediately, the phone display after a restart.

![NTP, time zone and language settings](immagini/13-samsung-orario-lingua.png)

### Initial credentials and phone PIN

- **Panel and Windows remote control.** On a new installation, open **Sign in to edit settings** with user `admin` and password `admin`. The firmware keeps the credentials already set during an upgrade. At first sign-in set your own password in **Panel password** and then use the same credentials in the remote control.
- **Keypad PIN.** Samsung gives `1234` as the initial PIN of the user menus **Security** and **Network Info** in the **SMT-i5220 OfficeServ** manual. If it was changed, use the PIN configured on your phone. [Samsung SMT-i5220 user manual, Security and Network Info sections](https://manualzz.com/doc/1911751/samsung-officeserv-smt-i5220-user-manual)
- **SIP account.** Use the registration name and password assigned to the extension by the PBX. Yeastar provisioning applies these values from the profile. In manual mode you enter them in **SIP account**.

### Backup, password and maintenance

- **Backup and restore.** Use the `SamsungBackup` XML for network, SIP, codecs, date, time, language and keys. After restoring network or SIP, restart and check the IP and the registration.
- **Panel password.** Enter the current one and the new one twice. The new password also applies to the remote control from the next connection.
- **Restart.** Since P32 the **Restart** section asks for the panel password and offers two buttons. **Restart the phone** restarts after about 3 seconds. **Restart into the setup menu** restarts and opens the menu you get by holding `*` at power-on, with **S/W Upgrade** and the network settings. It applies to that boot only: to leave, use the menu’s restart entry or power the phone off and on. During a firmware upgrade the restart is refused.
- **Maintenance → Enable Telnet.** Shown on builds that offer it. Confirm the web password in the panel to start the diagnostic service. Telnet access uses its own separate credentials.
- **Phonebook.** The **Directory** key opens the personal entries and, if configured through Samsung provisioning, the system phonebook. The latter uses a `sec_phonebook.xml` file in Samsung format. With Yeastar, since P31 the system phonebook contains the PBX extensions and contacts ([details](#yeastar-phonebook-on-the-phone)).

![Password change and maintenance in the web panel](immagini/14-samsung-password-manutenzione.png)

## Windows remote control

### 1. Find the model and connect

Open `Samsung-SMT-Telecomando.exe` from the project. The menu at the top right switches the interface between English and Italian; the remote control restarts to apply it. Press **Find phones** and select the phone found. You can also type the IP by hand, for example `192.0.2.21`. The firmware reports the model and the app selects the key layout. If needed, you can choose the profile manually. For the first sign-in the app fills **User** with `admin` and **Web password** with `admin`. If you changed the password on the Samsung, enter the current one. Press **Connect**. The native service uses TCP `8077` on the LAN.

![Windows remote control with the sample Samsung selected](immagini/15-telecomando-connessione.png)

### 2. Use display, keys and LEDs

The window shows the phone’s display and clickable buttons. **Off-hook** and **On-hook** control the handset. Use the keypad, the arrows and **OK** to enter digits and navigate. The `F1`–`F3` or `F1`–`F4` keys, depending on the model, run the functions shown on the bottom line of the display. The window adapts when resized.

On models that support it, the remote control mirrors the state sent to the LED driver. It also receives the labels of the configured keys from the firmware. A click on a programmed key sends the same command as the physical key. To read a long label, hover over the key. On the 5230 the second LCD shows the active key page in the experimental profile.

![Display and LEDs in the remote control during a demo call](immagini/16-telecomando-display-e-led.png)

### 3. Navigate the menus and troubleshoot

Use **Menu → Settings → Network Info** to read IP and network data. Use **Log** and the arrows to browse the available entries. When the phone asks for a PIN or a password on its display, use the real or the remote keypad. The field mask depends on the Samsung menu.

#### Read the full logs from the PC

1. In the Samsung web panel open **Maintenance → Enable Telnet** if the service is closed. Maintenance access uses TCP `7223` and credentials separate from the web ones.
2. In the remote control open **Phone log**. Check the IPv4. The suggested maintenance user is `root`. Enter the phone’s Telnet password, choose the log type and press **Read log**. The password is asked for every read.
3. **RFU upgrade** filters the events in the current and rotated system logs. Look for the **Connecting to** line to see IP and port, then **UPGRADE OK** for the result. **System**, **Yeastar** and **Action URL** are also available. Times come from the phone’s clock.
4. **Save log** exports the displayed text on request. The file can contain network or extension data. Keep it with your private bench material.

![Phone log window with sample RFU events](immagini/20-telecomando-log-telefono.png)

![Browsing the network information from the remote control](immagini/17-telecomando-menu.png)

### 4. Test DND, forwarding and calls

- **DND.** On the 5220S move the selector to the right, check **Do Not Disturb** on the display and try an incoming call. Move the selector back to the centre and check that the phone rings again.
- **Forwarding.** Move the selector to the left, open **Forward all**, enter `202` and confirm. Call `201` and check that `202` rings. Cancel forwarding from the menu or by moving the selector back to the centre where supported.
- **Remote jog dial.** If available, use the three selector buttons in the app. **Physical** hands control back to the phone. A physical movement can override the remote command.
- **Calls.** Try ringing, answer, hold, resume, transfer and hang-up between `201` and `202`. Use the phone’s buttons or the matching actions in the app.

![DND active on the display and selector to the right](immagini/18-telecomando-dnd.png)

## Action URL since P21

The phone can call an HTTP GET URL when a call changes state or another available event occurs. The service runs inside the firmware and watches SIP over UDP on local port `5060`. HTTP requests are sent separately from telephony. The panel accepts an IPv4 address, an optional port and a path, up to 200 characters per URL. Empty fields leave those events disabled.

### Connect a Shelly to ringing

1. Sign in to the Samsung panel and open **Action URL**. Use a LAN address of your Shelly. In the example the relay is `192.0.2.45` and the channel is `0`.
2. In **Ringing started** enter `http://192.0.2.45/rpc/Switch.Set?id=0&on=true`.
3. In **Ringing stopped** enter `http://192.0.2.45/rpc/Switch.Set?id=0&on=false`. The event fires when the last ringing stops, for example when you answer or the caller hangs up.
4. Press **Save Action URLs**. Call the Samsung, check that the relay switches on and off, then repeat letting the caller hang up while it rings. For Shelly Gen1 use the equivalent paths `/relay/0?turn=on` and `/relay/0?turn=off`. [Shelly Gen2 Switch API](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/) · [Shelly Gen1 API](https://shelly-api-docs.shelly.cloud/gen1/)

![Action URL in the Samsung panel with sample Shelly URLs for ringing start and stop](immagini/19-samsung-action-url.png)

### Choose the event

- **Incoming call** reports the incoming request. **Ringing started** follows the Samsung’s SIP `180` reply. For the relay use the ringing events.
- **Call established** reports the connection. **Call terminated** reports the end of the call or attempt. **Missed call** reports a cancel or timeout while ringing.
- **SIP busy** matches `486` or `600`. **Idle to busy on a call** and **Busy to idle** mark the start of the first call and the end of the last one, even with several active calls.
- The panel also offers boot, registration result, outgoing call, hold, resume, SIP transfer, message waiting and DND or forwarding commands confirmed by the PBX. The events follow SIP signalling and the commands handled by the firmware component. Physical events such as handset off-hook without a call and mute need the matching integration with the Samsung interface.

A URL can include `$event`, `$ip`, `$model`, `$call_id`, `$local_number`, `$remote_number` and `$duration`. The phone replaces the variables and URL-encodes the values. For example, a demo receiver can use `http://192.0.2.40/summary?event=$event&seconds=$duration` for finished calls. Numbers and call ID are filled in for events linked to a call.

On a real 5220S the HTTP delivery was verified for an answered and hung-up call and for a call cancelled while ringing. **SIP busy**, hold and resume were verified with an isolated SIP flow. The HTTP tests used a test receiver. Before putting a Shelly into service, check on your installation that the relay switches off in both cases and, if needed, also set the device’s **Auto Off** timer.

## Quick troubleshooting

- **The panel can’t be reached.** Check that the phone is on, that the LAN port has link and that the IP matches the one in **Network Info**. Look for the MAC in your DHCP table.
- **Yeastar profile waiting for assignment.** Check same LAN, MAC, D785 model, `YSDP_SnomD`, PnP method and extension on SIP1. Press **Save and apply** on the Samsung again.
- **Yeastar profile could not be applied.** Check the template and try again with SIP1 and a single simple key type. On the 5210S configure the first 14 positions.
- **Registration failed.** Check the extension status on the PBX, port and transport. In manual mode check extension number, registration name and SIP password separately. In automatic mode check that the firmware went back to the previous configuration before trying again.
- **The remote control connects and the display shows “Connecting to Server”.** The Windows connection to the phone works. Check the SIP registration in the panel and, in automatic mode, the Yeastar status.
- **The BLF has its label but the LED doesn’t change.** Check that `202` is online, the `BLF` type, the monitored number and the subscription on the PBX. Compare the LED on the real phone with the one shown in the app for your model.
