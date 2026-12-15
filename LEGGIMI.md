# Samsung SMT Porting

🇬🇧 [English](README.md) · 🇮🇹 Italiano

[![Download](https://img.shields.io/github/downloads/blaster22/Samsung-OfficeServ-SMT-SIP-standard/latest/total?label=download)](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest) [![Telefoni aggiornati](https://img.shields.io/github/downloads/blaster22/Samsung-OfficeServ-SMT-SIP-standard/contatore/total?label=telefoni%20aggiornati&color=brightgreen)](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest)

> 🍺 **Ti ha fatto risparmiare un telefono, o una giornata di lavoro?** [**Offrimi una birra**](https://www.paypal.com/qrcodes/p2pqrc/KVCJL2UK9V7UG) su PayPal. Non è obbligatoria, ma è molto apprezzata.

**Dai una seconda vita ai tuoi telefoni Samsung.** I Samsung SMT-i5210S, SMT-i5220S e SMT-i5230 sono telefoni solidi, con display, tasti programmabili e una buona qualità audio. Spesso finiscono in un cassetto, o in discarica, solo perché il loro centralino è stato dismesso. Questo progetto li trasforma in telefoni SIP che funzionano con Yeastar, FreePBX e Asterisk.

Riutilizzare un telefono che funziona costa meno di comprarne uno nuovo e non aggiunge altri rifiuti elettronici alle discariche. Il telefono più sostenibile è quello che hai già sulla scrivania.

Il firmware aggiunge un pannello web, la configurazione automatica da Yeastar con tasti BLF e rubrica, un telecomando per Windows e gli Action URL per collegare sirene e luci alle chiamate.

## Immagini

<table>
<tr>
<td colspan="2" align="center"><img src="docs/samsung-smt-p18/immagini/21-display-p32.png" alt="Display del telefono dopo l’aggiornamento: interno registrato, data e tasti" width="420"><br><sub>Il display del telefono dopo l’aggiornamento: interno registrato sul centralino</sub></td>
</tr>
<tr>
<td width="50%"><a href="docs/samsung-smt-p18/immagini/16-telecomando-display-e-led.png"><img src="docs/samsung-smt-p18/immagini/16-telecomando-display-e-led.png" alt="Telecomando: display, LED e tasti di un SMT-i5220S in tempo reale"></a><br><sub>Telecomando: display, LED e tasti di un SMT-i5220S in tempo reale</sub></td>
<td width="50%"><a href="docs/samsung-smt-p18/immagini/10-samsung-manuale.png"><img src="docs/samsung-smt-p18/immagini/10-samsung-manuale.png" alt="Pannello web del telefono: account SIP e server"></a><br><sub>Pannello web del telefono: account SIP e server</sub></td>
</tr>
<tr>
<td><a href="docs/samsung-smt-p18/immagini/00-server-firmware.png"><img src="docs/samsung-smt-p18/immagini/00-server-firmware.png" alt="Server firmware incluso nel telecomando"></a><br><sub>Server firmware incluso nel telecomando</sub></td>
<td><a href="docs/samsung-smt-p18/immagini/11-samsung-tasti.png"><img src="docs/samsung-smt-p18/immagini/11-samsung-tasti.png" alt="Tasti programmabili con BLF e chiamata rapida"></a><br><sub>Tasti programmabili con BLF e chiamata rapida</sub></td>
</tr>
</table>

## Come si installa

1. Controlla sull’etichetta che il telefono sia un **SMT-i5210S**, **SMT-i5220S** o **SMT-i5230**.
2. Scarica il [telecomando per Windows](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/Samsung-SMT-Telecomando.exe): contiene già il firmware.
3. Avvia **Server firmware** nel telecomando, accendi il telefono tenendo premuto `*` e scegli **S/W Aggiorna** con l’indirizzo del PC.
4. Aspetta che il telefono si riavvii da solo, poi configuralo dal browser.

👉 [Installazione passo per passo](docs/samsung-smt-p18/LEGGIMI.md#installazione-in-breve), con le spiegazioni per chi non l’ha mai fatto.

## Scaricare solo il firmware (senza telecomando)

Il telecomando non serve se hai già un server TFTP o web, o se non usi Windows. Scarica lo ZIP del tuo telefono:

| Telefono | Firmware P32 | Stato |
| --- | --- | --- |
| SMT-i5210S | [⬇️ SMT-i5210S P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5210S-SCME-V02.90P32-Yeastar-Telecomando.zip) | Provato sul telefono: aggiornamento, SIP, rubrica Yeastar, tasti BLF, riavvio |
| SMT-i5220S | [⬇️ SMT-i5220S P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5220S-SCME-V02.90P32-Yeastar-Telecomando.zip) | Provato sul telefono: aggiornamento, SIP, tasto BLF, DND; rubrica e riavvio da provare |
| SMT-i5230 | [⬇️ SMT-i5230 P32](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SMT-i5230-SCME-V02.90P32-Yeastar-Telecomando.zip) | Sperimentale |

[Checksum SHA-256](https://github.com/blaster22/Samsung-OfficeServ-SMT-SIP-standard/releases/latest/download/SHA256SUMS.txt)

1. **Estrai** lo ZIP nella cartella principale di un qualsiasi server TFTP (per esempio [Tftpd64](https://pjo2.github.io/tftpd64/), gratuito, su Windows, o `tftpd-hpa` su Linux) oppure di un server web sulla porta 80. Il file `rfu_smti….xml` deve stare in quella cartella, accanto alla cartella `ITP-SERIES`: non rinominare e non spostare niente.
2. **Avvia il server** e consentilo nel firewall (il TFTP usa la porta UDP 69).
3. Accendi il telefono tenendo premuto `*`, scegli **S/W Aggiorna**, inserisci l’indirizzo del server e conferma. Il telefono scarica il firmware e si riavvia da solo.

Controlla il modello esatto e salva la configurazione prima di aggiornare. L’aggiornamento sostituisce l’immagine MAIN e mantiene il BOOT.

## Novità delle versioni

Il P32 aggiunge al pannello la sezione **Riavvio**: riavvio normale e riavvio nel menu di installazione, quello che si apre tenendo premuto `*` all’accensione. [Procedura](docs/samsung-smt-p18/LEGGIMI.md#backup-password-e-manutenzione)

Il P31 porta nella rubrica di sistema del Samsung gli interni e i contatti della Yeastar, letti via LDAP, e la rubrica personale dell’interno. Funziona solo con l’autoprovisioning attivo e si aggiorna da solo ogni ora. [Procedura](docs/samsung-smt-p18/LEGGIMI.md#rubrica-yeastar-sul-telefono) Il servizio Yeastar ora è compilato per MIPS32r1: la build MIPS32r2 del P30 si collegava a LDAP sulla porta 0.

Il P29 corregge tre problemi trovati sul 5210S con il P28. Quando scrive i tasti ricevuti da Yeastar, il convertitore imposta in `cm.conf` le voci che li attivano insieme ai BLF. Lo storico non registra più le posizioni D785 vuote oltre i tasti del modello. Il testo all’avvio viene mostrato dritto.

Il P28 riduce il tempo di **Reprovision** scrivendo insieme gli eventi di conversione. [Procedura e verifica da Yeastar](docs/samsung-smt-p18/LEGGIMI.md#riprovisioning-e-riavvio-dal-portale-yeastar)

Nel pannello Samsung, **Avvio → Testo all’avvio** personalizza la schermata di avvio del MAIN. [Procedura](docs/samsung-smt-p18/LEGGIMI.md#personalizzare-il-testo-allavvio)

Verifica il modello esatto e salva la configurazione prima di aggiornare. L’RFU aggiorna il MAIN e mantiene il BOOT.

## Uso e sviluppo

- [Guida illustrata](docs/samsung-smt-p18/LEGGIMI.md) per Yeastar, SIP manuale, tasti, DND, inoltro, telecomando e Shelly.
- [Cosa abbiamo capito sui Samsung SMT](docs/samsung-smt-p18/cosa-abbiamo-capito.md) per i risultati del progetto, i limiti delle prove e il contenuto della skill.
- [Telecomando Windows](freepbx-smt/telecomando/Samsung-SMT-Telecomando.exe) e [script di compilazione .NET Framework](freepbx-smt/telecomando/compila-windows.ps1). Il telecomando include **Server firmware** con i tre P32 su HTTP `80` e TFTP, e **Log telefono** per la diagnosi dal PC. [Aggiornamento dal firmware originale](docs/samsung-smt-p18/LEGGIMI.md#aggiornare-dal-firmware-samsung-originale-al-p32)
- **Samsung di fabbrica** nel server del telecomando offre il MAIN originale V02.90 per 5210S, 5220S e 5230. Si sceglie un modello alla volta e si aggiorna dal menu Samsung. [Ripartire dal firmware Samsung di fabbrica](docs/samsung-smt-p18/LEGGIMI.md#ripartire-dal-firmware-samsung-di-fabbrica)
- [Skill Samsung SMT](skills/samsung-smt/SKILL.md) e [pacchetto `.skill`](skills/mega-samsung-smt.skill) per manutenzione, compatibilità, build e diagnosi.
- [Servizi e ricostruttore RFU](freepbx-smt/firmware-servizi) e [sorgenti del pannello](freepbx-smt/telefono-web). La ricostruzione richiede il pacchetto Samsung di partenza del modello esatto e i tool `mksquashfs-lzma` e `unsquashfs-lzma` compatibili con il filesystem legacy.

## Avvertenze

Questo è un progetto indipendente e non ufficiale. Non è affiliato a Samsung, né approvato o supportato da Samsung. Samsung, OfficeServ e i nomi dei modelli sono marchi dei rispettivi proprietari e sono citati solo per indicare con quali telefoni funziona il progetto. I pacchetti firmware sono basati sul software Samsung originale di questi telefoni. Li installi a tuo rischio: il progetto è fornito senza alcuna garanzia.

## Licenza

Il codice e la documentazione del progetto sono distribuiti con [licenza MIT](LICENSE): puoi usarli, modificarli e condividerli liberamente, anche a scopo commerciale, purché mantieni l’avviso di copyright. La licenza non copre il software Samsung originale su cui sono costruiti i pacchetti firmware.
