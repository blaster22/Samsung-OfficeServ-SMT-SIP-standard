# Firmware, configurazione e provisioning Samsung SMT

## Immagine RFU e persistenza

Sui modelli Linux MIPS LE del progetto la radice è SquashFS in sola lettura. Le basi esaminate usano SquashFS 2.1 con blocchi LZMA. Sulla partizione scrivibile `/configs` restano account, rete, tasti e impostazioni del pannello. Nelle basi storiche `/configs/fs_check.sh` fa parte della convalida della partizione dati. Il firmware si aspetta il codice di uscita `98`. Un esito diverso può attivare la cancellazione della partizione. P21 integra l’avvio dei servizi nel MAIN.

Il manifest RFU deve corrispondere al modello. Controlla `Version`, `FileSize` e `Checksum` del MAIN e verifica che `BOOT Upgrade=N` per i pacchetti P21. Un aggiornamento storico tra SPP e SCME dipende da modello e versione di partenza. Per P21 usa la [procedura della guida](../../../docs/samsung-smt-p18/LEGGIMI.md#firmware-e-modelli) e il pacchetto del modello esatto. Mantieni alimentato il telefono fino al termine dell’aggiornamento.

## Bootloader e flash

Il BOOT dei modelli Linux MIPS LE è un TI PSPBoot (`psbl`) adattato da Samsung per il SoC TNETV1050/1057 con CPU 4KEc: 5210S V01.00 (56872 byte), 5220S V01.11 (120312 byte), 5230 V01.04 (56248 byte). È codice MIPS grezzo senza intestazione né firma, eseguito dall’inizio della flash. Analisi fatta sui file, senza flash su telefono.

| Partizione | Indirizzi NOR (16 MB) | Contenuto |
| --- | --- | --- |
| mtd2 | `0xb0000000–0xb0020000` | psbl, unica copia |
| mtd6 / img0 | `0xb0020000–0xb0720000` | prima immagine MAIN |
| mtd7 / img1 | `0xb0720000–0xb0e20000` | seconda immagine MAIN |
| mtd3 | `0xb0e20000–0xb0fc0000` | `/configs` |
| mtd4, mtd5 | `0xb0fc0000–0xb1000000` | ambiente del bootloader (`/dev/mtdblock/4` e `5`) |

- **All’accensione** il psbl esegue il POST, legge la tastiera e passa `keyinfo` al kernel, mostra la prima schermata e legge l’ambiente (`BOOTCFG`, `IMAGE_INDEX`, `HWA_0`, rete). Controlla il CRC del MAIN attivo e, se è rotto, cambia `IMAGE_INDEX` e riavvia dall’altra immagine. Offre TFTP failover e un monitor sulla seriale (ESC o tasto all’avvio, 115200 8N1) con `printenv`, `setenv`, `tftp`, `fmt`, `boot` e `memdump`.
- **Aggiornamento MAIN:** `ggsvca_ipp` scrive l’immagine inattiva e cambia indice solo alla fine. È il percorso dei pacchetti del progetto ed è protetto dal doppio MAIN.
- **Aggiornamento BOOT (`bootUpgrade`):** parte solo se la versione del manifest è diversa da quella installata. Scarica in `/var/dummyBoot`, controlla MD5 e dimensione del manifest, poi esegue `flash_eraseall /dev/mtd2` e `cp … /dev/mtdblock/2`. Non c’è copia di riserva né verifica dopo la scrittura: un’interruzione o un’immagine sbagliata lasciano il telefono senza bootloader. Il monitor seriale non basta, perché fa parte del psbl; serve EJTAG o un programmatore per la NOR.
- **Prima schermata «SAMSUNG».** Nel psbl 5220S il bitmap da 1024 byte uguale a `boot_image` di `ggsvca_ipp` è in chiaro a `0x199a0` e si potrebbe sostituire a parità di dimensione. Nei psbl 5210S e 5230 il bitmap non compare in nessuna forma (diretto, invertito, bit rovesciati, righe capovolte): prima va capita la routine LCD del psbl.
- **Versione.** Un psbl modificato che conserva la versione interna verrebbe riscritto a ogni RFU il cui manifest dichiara una versione diversa. I pacchetti del progetto restano con `BOOT Upgrade=N`.
- **Decisione attuale:** il BOOT non si modifica. Prima di qualsiasi prova servono un telefono sacrificabile, l’accesso seriale e un recupero EJTAG o NOR già provato.

## File effettivi e lingua

- `/configs/sip/line_0.conf` contiene l’account nella sezione `[LineInfo]`, con numero di linea, nome e identità di registrazione.
- `/configs/sip/cm.conf` configura registrar e proxy. Controlla `Index0_Addr`, `Index0_Domain`, `Index0_Port` e `Index0_SignalType` nelle rispettive sezioni. Alcune basi storiche comprendono anche `cm_scme.conf` e `sl_scme.conf`.
- `/configs/sip/aom_0.conf` contiene i tasti applicati. `DSSBLF`, `Index` e `Blf_Id` identificano tipo, posizione e interno monitorato. `keys.xml` è il profilo dei tasti del pannello.
- `/configs/sip/phone_info.conf` contiene impostazioni di sistema e lingua. Nelle prove storiche l’italiano persistente richiedeva preferenza nativa `LANGUAGE_TYPE=2` e `[Language] Language=ITA`. Nel P21 usa il pannello **Lingua**, riavvia e verifica il display.
- `/configs/smt-admin-web/` contiene i dati persistenti del pannello, tra cui `actions.conf`. `security.conf` è legato alla configurazione di accesso del firmware di fabbrica. Tratta i backup di questi percorsi come dati riservati, inclusi i valori in formati legacy.

## Parametri Samsung e formati Yeastar

Lo studio del firmware di fabbrica ha identificato i parametri DAL. L’identità SIP corrisponde a `dal_DeviceSipUaId`. Registrar, porta e trasporto corrispondono alla famiglia `dal_DeviceScmeSvr*`. `dal_DeviceDisplayNumber` rappresenta l’identità visualizzata. Questi nomi aiutano a leggere profili Samsung storici.

Nella Software Edition analizzata, i modelli di provisioning Yeastar usano template Go `text/template` e schemi della famiglia `YSDP_<Vendor><Model>.json`. Per leggere un template, distingui numero dell’interno, nome di autenticazione, nome mostrato, indirizzo del centralino, trasporto e tasti. Nel progetto sono state esaminate separatamente la famiglia di firmware appliance `37.x` e la Software Edition `83.x`. Il provisioning PnP di P21 usa il profilo generato dalla centrale e i file SIP Samsung. I formati di backup e App Center restano distinti dal profilo di provisioning.

Nel P21 il telefono usa l’identità Snom D785 per ottenere il profilo e converte i campi della linea SIP1 e dei tasti in `line_0.conf`, `cm.conf`, `sl.conf`, `aom_0.conf` e `keys.xml`. L’adattatore HTTP esterno era un’opzione preliminare. Per installare e diagnosticare l’implementazione corrente, usa il [flusso Yeastar PnP](../../../docs/samsung-smt-p18/LEGGIMI.md#autoprovisioning-passo-per-passo).

La rubrica di sistema Samsung è `/var/tmp/sys_pbook.conf` (voce `PBOOK_CONF` di `/etc/sip/config_list.conf`, su tmpfs). Il formato è INI: `[Info]` con `Count` e `Charset=UTF-8`, poi una sezione per voce (`[Contact_001]`, `[Contact_010]`, `[Contact_100]`) con `Index`, `Name` e `Num`; `Category` e `LineNumber` sono facoltativi. Il gestore chiamate legge al massimo 100 voci. Lo ricarica all’avvio e quando riceve su UDP `127.0.0.1:8700` (porta `[CM]` di `/etc/sip/ipc.conf`) il messaggio `CM/PROV prov2cm_noti_profile_update(int,str,str,str,int) 0 PHONEBOOK {} SUCCESS 0 `. Con `Count=0` cancella la rubrica. Se il telefono non è a riposo rimanda l’aggiornamento. La directory Yeastar è OpenLDAP con bind anonimo disattivato: si autentica con il DN `cn=<interno>,ou=users,dc=pbx,dc=com` e la password per interno del profilo D785. Gli interni sono in `ou=Extensions`, i contatti aziendali in `ou=Company Contacts`.

## Accessi e prove del centralino

L’accesso al pannello e al telecomando usa le credenziali web. La password di registrazione SIP proviene dal centralino. L’accesso di manutenzione Samsung e quello amministrativo di Yeastar o FreePBX hanno credenziali distinte. Nel workspace originale, l’indice locale del banco indica il registro delle credenziali recuperate e la documentazione di provenienza.

Su Asterisk o FreePBX verifica prima `pjsip show contacts`, poi effettua chiamate in entrambe le direzioni e verifica i flussi audio. In un ambiente Docker, se la registrazione è attiva ma manca audio, controlla l’indirizzo pubblicato nell’SDP e il percorso RTP. Per DND e inoltro verificati su FreePBX confronta lo stato sul telefono con `database get DND <interno>` e `database get CF <interno>`.
