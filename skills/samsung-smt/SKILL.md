---
name: samsung-smt
description: Sviluppare, ricostruire, configurare e collaudare firmware SIP/SCME per telefoni Samsung SMT con Yeastar, FreePBX, pannello web, telecomando Windows, BLF, DND, inoltro, Action URL e RFU. Raccoglie anche i formati di provisioning, i file di configurazione e la diagnosi del banco.
---

# Samsung SMT su centralini SIP

## Dove trovare procedure e verifiche

- Per usare il telefono, parti dalla [guida illustrata](../../docs/samsung-smt-p18/LEGGIMI.md). Copre Yeastar, configurazione manuale, tasti, telecomando e Action URL. Usa indirizzi di documentazione e valori fittizi nei materiali da condividere.
- Per decidere cosa usare, cosa ricostruire e cosa collaudare, consulta la [base di conoscenza](references/base-di-conoscenza.md). Riunisce gli esiti e le decisioni dei lavori precedenti, con i limiti per modello e i controlli in ordine.
- Per SquashFS, layout RFU, file SIP, lingua e mappatura dei parametri Samsung e Yeastar, consulta il [riferimento tecnico su firmware e provisioning](references/firmware-crypto-provisioning.md).
- Per manutenzione di banco, apri `references/banco-locale.local.md` quando presente nel workspace originale. L’indice locale rimanda a note, deduzioni, configurazioni, registri e documenti di accesso per il compito specifico. È materiale riservato da conservare sul PC.
- Per modificare il progetto, parti dai sorgenti del [pannello web](../../freepbx-smt/telefono-web), dei [servizi firmware](../../freepbx-smt/firmware-servizi) e del [telecomando Windows](../../freepbx-smt/telecomando).
- Se usi la skill installata nel profilo Codex, i riferimenti interni sono nella cartella della skill. Cerca guida e sorgenti nel checkout aperto. Il file locale `references/workspace.local.md`, quando presente, indica il percorso del progetto originale.

## Riferimenti rapidi

- Il firmware usa una radice SquashFS in sola lettura. I dati persistenti stanno in `/configs`, con SIP in `/configs/sip` e pannello in `/configs/smt-admin-web`. Per P21 usa l’avvio integrato nel MAIN. Durante la manutenzione di revisioni precedenti, preserva il contratto di uscita dello script di convalida `/configs/fs_check.sh` perché un esito errato può cancellare la configurazione.
- Per le credenziali recuperate, consulta l’indice riservato del banco dal workspace originale. Le credenziali web e del telecomando, SIP, manutenzione Samsung e amministrazione del centralino appartengono a servizi diversi. Verifica validità, provenienza e modello prima dell’uso.

## Compatibilità da verificare

- Il **5220S** è il riferimento fisico per Yeastar PnP, 24 posizioni D785, LCD, LED e controllo della rotella. Il P18 ha scaricato e convertito un profilo Yeastar reale. Il risultato del collaudo di nuove revisioni va verificato nel registro.
- Il **5210S** usa le prime 14 posizioni D785 da P18. Stato di installazione, PnP, LED e rotella vanno confermati sul telefono. La porta 8077 e il display sono stati verificati con un firmware precedente.
- Il **5230** P23 è sperimentale. Usa 24 posizioni D785 e cinque tasti fisici per pagina. Il flusso dei due LCD è stato verificato con console simulata. I controlli sui telefoni ARM e VxWorks richiedono un porting separato.
- Prima di installare, verifica modello esatto, revisione, MAC, IP e firmware di partenza. Se il telefono sparisce, controlla DHCP e ARP per MAC e l’IP effettivo prima di attribuire il problema a SIP o all’ultimo aggiornamento. Su Asterisk e FreePBX la conferma della registrazione è nei contatti PJSIP.
- Per i rilasci usa file selezionati esplicitamente. Verifica che il materiale condiviso contenga solo sorgenti, profili dimostrativi, build previste e documentazione ripulita. Tratta credenziali, inventari reali, backup, log e schermate del banco come dati locali.

## Pannello e modalità SIP

- Da P17, **Copia MAC** nella pagina pubblica copia l’indirizzo LAN reale. La pagina pubblica è in sola lettura. Usa **Accedi per modificare le impostazioni** per salvare.
- La configurazione è in `/configs/sip` e i dati web in `/configs/smt-admin-web`. Il backup `SamsungBackup` comprende SIP, rete, codec, tasti, orario e lingua e può contenere credenziali SIP. Conserva il backup fuori dai materiali da condividere. Password web, password SIP e credenziali Telnet hanno funzioni distinte.
- In manuale, compila **Account SIP** e **Registrar e proxy**, quindi riavvia. Usa il nome di registrazione del centralino come **Utente SIP**. Una password SIP vuota conserva il valore corrente. Il trasporto e la modalità DHCP/statica sono in sola lettura nel pannello.
- **Tasti** salva il profilo `KeyProfile` del pannello. Verifica la procedura del modello per caricarlo sui tasti fisici in modalità manuale. I tasti nativi applicati si leggono da `/configs/sip/aom_0.conf`. BLF usa `DSSBLF`, posizione `Index` e interno monitorato in `Blf_Id`. Serve una sottoscrizione attiva sul centralino.
- **Data e ora** salva NTP, fuso e regole DST. **Sincronizza ora** salva e invia subito la richiesta al client Samsung. **Lingua** aggiorna il pannello al salvataggio e il display al riavvio.
- Per la **Rubrica di sistema**, usa un [profilo Samsung di esempio](assets/sec_phonebook.xml) e il percorso di provisioning previsto dal firmware. La rubrica personale è separata. Con Yeastar, da P31 la rubrica di sistema si riempie da sola (vedi sotto).

## Autoprovisioning Yeastar nativo

- Su **Auto Provisioning → Phones** usa il MAC originale, **Snom**, **snomD785**, **YSDP_SnomD**, **PnP (In the Office)**, l’interno desiderato su **SIP1** e **Function Key Line → SIP1**. Le assegnazioni tasti sono in **Extension → Function Keys**. Verifica il limite per modello e usa BLF o chiamata rapida per il primo test.
- Il telefono invia il SIP `SUBSCRIBE` PnP con il MAC reale e l’identità Snom D785. Scarica l’XML direttamente da Yeastar, traduce SIP1 e tasti, applica i file nativi e verifica il registrar dopo il riavvio. Il ripristino usa la copia precedente se la registrazione fallisce.
- **Attiva autoprovisioning** è selezionato al primo avvio senza configurazione preesistente. Se la spunta è attiva, SIP, server e tasti sono gestiti dalla centrale. **IP centrale (opzionale)** limita la scoperta all’IPv4 scelto. Per tornare in manuale togli la spunta e salva.
- Da P26 usa **Auto Provisioning → Phones → Reprovision** per applicare un nuovo profilo e **Operations → Reboot** per riavviare. I comandi richiedono la modalità automatica e una centrale già associata via PnP. Sul 5210S sono stati verificati cambio interno, registrazione dopo il cambio e riavvio separato. [Passi di collaudo](../../docs/samsung-smt-p18/LEGGIMI.md#riprovisioning-e-riavvio-dal-portale-yeastar)
- Diagnosi per fasi. Conferma presenza del telefono sulla LAN, associazione del MAC, risposta PnP, XML convertito e registrazione SIP. Un LED BLF richiede anche il contatto monitorato e la notifica SIP. Un’etichetta visibile prova l’assegnazione, il LED va collaudato durante squillo e conversazione.

- Da P23 il convertitore applica i campi disponibili. I valori assenti conservano la configurazione locale oppure restano vuoti e una riga di log ne indica l’esito. I tasti senza equivalente Samsung vengono segnalati.
- Nel pannello amministrativo apri **Yeastar → Log provisioning** per seguire PnP, download, conversione e SIP. P25 conserva gli eventi più recenti entro 50 KiB o entro lo spazio libero meno 32 KiB, scegliendo il valore minore. L’interfaccia pagina gli eventi e permette il download autenticato. Link e password SIP rimangono consultabili nello storico. Per il materiale illustrativo usa valori dimostrativi.
- Da P29 il convertitore imposta in `cm.conf` `[AomInfo]` e `Blf_Subscribe_*` quando scrive i tasti (senza, i tasti restano inerti) e non registra le posizioni D785 vuote oltre il limite del modello.
- Da P28 gli eventi di conversione vengono scritti in blocco. Sul 5210S con P28 installato, la prova con profilo invariato è durata 23 secondi. Confronta richiesta, download ed esito nello storico. Se cambia il profilo SIP, verifica la registrazione dopo il riavvio.
- Da P31, con autoprovisioning attivo, il servizio Yeastar legge via LDAP interni e contatti aziendali e la rubrica personale Snom dell’interno e li scrive nella rubrica di sistema (`/var/tmp/sys_pbook.conf`, massimo 100 voci), all’avvio, dopo ogni provisioning e ogni ora. Nello storico: aggiornamento riuscito o errori `ldap-connect`, `ldap-bind`, `ldap-tls`, `http-personal`. In manuale non scarica nulla e svuota la rubrica ricevuta. [Procedura](../../docs/samsung-smt-p18/LEGGIMI.md#rubrica-yeastar-sul-telefono)
- **Editor profilo XML** carica l’ultimo XML Yeastar ricevuto o una copia locale. **Salva e applica copia locale** avvia una conversione singola. Per mantenere la gestione manuale disabilita prima la ricerca automatica.

## DND, inoltro e telecomando

- Il componente `smt-feature` usa i codici Yeastar quando il registrar coincide con il peer PnP o l’IP Yeastar impostato. Per FreePBX usa il profilo nativo con `*78` e `*79` per DND e `*72` più destinazione e `*73` per inoltro. Distingui sempre i preset dei tasti del pannello dai comandi nativi della rotella.
- La rotella destra attiva DND, il centro lo annulla. A sinistra apri **Devia tutto**, conferma il destinatario e verifica lo squillo sull’altro interno. Per il collaudo, ripristina lo stato iniziale a fine prova. Per FreePBX puoi verificare `database get DND <interno>` e `database get CF <interno>`.
- L’app WinForms usa utente e password del pannello e il servizio nativo TCP 8077. **Cerca telefoni** esplora le sottoreti collegate. Il saluto dell’agente identifica il modello. Il telecomando mostra LCD, nomi dei tasti, LED e rotella dove supportati e permette di agire con tastiera, mouse e cornetta virtuale. Usa **Menu**, **Log** e **Informazioni rete** per diagnosi. **Fisica** restituisce il selettore al telefono.
- Da P32 il pannello ha la sezione **Riavvio** (password del pannello): riavvio normale e riavvio nel menu di installazione, lo stesso di `*` all’accensione. Il menu sta in `ggsvca_ipp` e si apre quando la variabile d’ambiente `keyinfo` vale `6`; il pannello scrive `/configs/smt-admin-web/boot-setup-once` e `voice_app.rc` lo consuma avviando `ggsvca` con `keyinfo=6` una volta sola. Verificato sul 5210S.
- Verifica la reattività prima e dopo cambi al telecomando. Da P17 l’agente invia la risposta autenticata in un blocco e l’app dà precedenza ai comandi rispetto alle letture periodiche.

- Da P28, **Avvio → Testo all’avvio** personalizza il frame del logo del MAIN. Il campo accetta fino a 10 caratteri ASCII tra lettere, cifre, spazi e trattini. Svuota il valore per tornare alla schermata Samsung. Il P29 disegna il testo dritto (nel P28 era capovolto). La prima schermata «SAMSUNG» con barra di caricamento è del bootloader e non cambia.

## Action URL da P21

- Il pannello autenticato permette di collegare un URL HTTP GET IPv4 a ogni evento esposto. I campi vuoti disattivano i relativi invii. La configurazione resta in `/configs/smt-admin-web/actions.conf`. Il servizio nativo si avvia con il firmware e osserva la segnalazione SIP UDP del telefono. Usa P21, che gestisce il primo accesso con configurazione assente e usa il client HTTP del BusyBox di fabbrica.
- Per una sirena usa **Inizio squillo** per accendere e **Fine squillo** per spegnere. Questo secondo evento segue sia la risposta sia l’annullamento quando termina l’ultimo squillo. **Chiamata terminata / agganciata** segnala invece la fine della chiamata. **Occupato SIP** corrisponde alle risposte 486/600. Il cambio inattivo/occupato rappresenta lo stato delle chiamate.
- Le variabili disponibili sono `$event`, `$ip`, `$model`, `$call_id`, `$local_number`, `$remote_number` e `$duration`.
- Collauda dapprima su un ricevitore HTTP isolato. Verifica squillo, risposta, annullamento, fine chiamata, occupato e duplicati. Poi riporta nella guida e nel registro quali prove sono state fatte su hardware e quali con SIP simulato. Dai priorità al percorso di spegnimento prima di collegare una sirena.

## Ricostruzione e rilascio

- Nel **Server firmware**, scegli **Samsung di fabbrica** e il modello esatto per servire via RFU il MAIN V02.90 originale. Il BOOT è escluso dall’aggiornamento. Per provare il P23 con impostazioni vuote, completa il ripristino dal menu Samsung prima di ripetere l’aggiornamento. [Procedura da fabbrica](../../docs/samsung-smt-p18/LEGGIMI.md#ripartire-dal-firmware-samsung-di-fabbrica)

- Usa il ricostruttore `ricostruisci-p3.py` con i payload, l’ABI e la base del modello esatto. Mantieni i controlli su hash, indirizzi degli agganci e layout dell’immagine. Verifica riestrazione, proprietà e differenze previste, manifest e checksum RFU. I pacchetti della serie P18–P23 aggiornano il MAIN e mantengono il BOOT.
- Compila i servizi MIPS per **MIPS32r1** (`zig cc -target mipsel-linux-gnueabi.2.3.3 -mcpu=mips32 -Os -s`). I programmi di fabbrica non usano istruzioni r2 e sul telefono una build r2 può dare risultati sbagliati senza errori: nel P30 la porta LDAP risultava 0. In qemu le CPU r1 sono senza FPU e non avviano nemmeno il BusyBox di fabbrica: prova con `-cpu 24Kf` e controlla a parte l’assenza di istruzioni r2.
- Il BOOT (TI PSPBoot) è un’unica copia all’inizio della flash e l’RFU lo cancella e lo riscrive senza riserva: un errore rende il telefono irrecuperabile senza EJTAG. I pacchetti del progetto lasciano `BOOT Upgrade=N` e aggiornano solo il MAIN, che ha due immagini con controllo CRC. Partizioni, funzioni del psbl e rischi sono nel [riferimento di basso livello](references/firmware-crypto-provisioning.md#bootloader-e-flash).
- Collauda una build su un apparecchio raggiungibile prima di estenderla. Riporta nel registro pacchetto, versione avviata, stato SIP e funzioni effettivamente provate. Lo stato di una build offline resta distinto dal collaudo sul dispositivo.

## Centralino di test

- Per Asterisk in Docker o FreePBX verifica registrazione PJSIP, audio bidirezionale e stato DND e inoltro. Il riferimento tecnico raccoglie i controlli e le differenze emerse nel banco.
