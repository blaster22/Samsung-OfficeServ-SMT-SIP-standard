# Samsung SMT con Yeastar, telecomando e Action URL

🇬🇧 [English](README.md) · 🇮🇹 Italiano

> 🍺 **Ti ha fatto risparmiare un telefono, o una giornata di lavoro?** [**Offrimi una birra**](https://www.paypal.com/qrcodes/p2pqrc/KVCJL2UK9V7UG) su PayPal. Non è obbligatoria, ma è molto apprezzata.

**Dai una seconda vita ai tuoi telefoni Samsung.** I Samsung SMT-i5210S, SMT-i5220S e SMT-i5230 sono telefoni solidi, con display, tasti programmabili e una buona qualità audio. Spesso finiscono in un cassetto, o in discarica, solo perché il loro centralino è stato dismesso. Questo progetto li trasforma in telefoni SIP che funzionano con Yeastar, FreePBX e Asterisk.

Riutilizzare un telefono che funziona costa meno di comprarne uno nuovo e non aggiunge altri rifiuti elettronici alle discariche. Il telefono più sostenibile è quello che hai già sulla scrivania.

## Installazione in breve

Non serve essere tecnici. Bastano il telefono, un PC Windows collegato alla **stessa rete** e pochi minuti.

1. **Controlla il modello.** Sull’etichetta sotto il telefono deve esserci **SMT-i5210S**, **SMT-i5220S** o **SMT-i5230**. Il 5230 è ancora sperimentale.
2. **Scarica il telecomando.** Apri [Samsung-SMT-Telecomando.exe](../../freepbx-smt/telecomando/Samsung-SMT-Telecomando.exe) e premi **Download**. Il firmware è già dentro il programma: non serve scaricare altro. Se Windows mostra «Windows ha protetto il PC», scegli **Ulteriori informazioni → Esegui comunque**. Il menu della lingua in alto a destra passa tra italiano e inglese.
3. **Avvia il server.** Nel telecomando apri **Server firmware**, scegli l’indirizzo del PC e premi **Avvia server**. Se Windows chiede il permesso per la rete, premi **Consenti**. Lascia la finestra aperta: nel riquadro del log vedrai cosa succede.
4. **Apri il menu di installazione del telefono.** Stacca e riattacca l’alimentazione tenendo premuto il tasto `*`, e lascialo quando compare il logo Samsung. Se sul telefono c’è già questo firmware puoi usare invece il pannello web: **Riavvio → Riavvia nel menu di installazione**.
5. **Avvia l’aggiornamento.** Scegli **S/W Aggiorna** (o **S/W Upgrade**), scrivi l’indirizzo del PC che vedi nel telecomando (se il tastierino non ha il punto, di solito si scrive con `*`) e conferma **Aggiorna**.
6. **Aspetta senza staccare niente.** Il telefono scarica il firmware, lo scrive e si riavvia da solo. Nel telecomando il log mostra l’avanzamento. Non togliere la corrente finché il telefono non si è riavviato.
7. **Fatto.** Nelle informazioni del telefono la versione deve essere **V02.90P32**. Ora apri nel browser l’indirizzo del telefono (per esempio `http://192.0.2.21/`) e configura il centralino: con Yeastar segui la [configurazione automatica](#autoprovisioning-passo-per-passo), con altri centralini l’[account SIP manuale](#account-e-server-sip).

Qualcosa non va? Le [istruzioni complete](#aggiornare-dal-firmware-samsung-originale-al-p32) spiegano ogni passo e i casi particolari, e la [diagnosi rapida](#diagnosi-rapida) aiuta con i problemi più comuni. L’aggiornamento cambia solo il programma del telefono, non il suo avvio: se qualcosa va storto si riprova, e in qualsiasi momento puoi [tornare al firmware Samsung originale](#ripartire-dal-firmware-samsung-di-fabbrica).

RECUPERO PASSWORD - Samsung SMT-i5220S firmware SCME V02.90
============================================================

SCHEMA DI CIFRATURA (ricavato dal binario /bin del firmware)
- I valori in /etc/security/security.conf sono base64 di 1 blocco AES-128-ECB.
- Chiave AES-128 (fissa, valida su tutti gli apparecchi):  @SamsungProfile@
  (costruita come "@" + "Samsung" + VAL_SALT("Profile") + padding '@' a 16 byte)
- Accesso shell: telnetd attivo sulla porta 7223 (BusyBox ash).

PASSWORD IN CHIARO (default di fabbrica del firmware)

  root  (/etc/passwd) = tkskdl9     <-- login telnet/console come root

  TELNET              = tkskdl9

  USER                = 1234

  ADMIN               = *153#

  WEB_USER            = 1234qwer

  WEB_ADMIN           = samsung2013

  WEB_ADMIN_INIT      = samsung*#2013   (valore "di fabbrica" alternativo)

  USER_INIT           = pAs9

  ADMIN_INIT          = 71539

  TLS_CERT            = jschun

  HOTSPOT             = samsung*#

  WEB_ADMIN_INFO      = samsung
  
  SPP_LOGIN           = 1234

NOTE
- Questi sono i valori DEFAULT contenuti nel firmware. Se su un apparecchio
  sono stati cambiati, il file security.conf dell'apparecchio avra' valori
  diversi, decifrabili con la stessa chiave @SamsungProfile@.
- La password del root non cambia con la configurazione: tkskdl9.

<a id="aggiornare-dal-firmware-samsung-originale-al-p21"></a>
<a id="aggiornare-dal-firmware-samsung-originale-al-p23"></a>
<a id="aggiornare-dal-firmware-samsung-originale-al-p25"></a>
<a id="aggiornare-dal-firmware-samsung-originale-al-p26"></a>
<a id="aggiornare-dal-firmware-samsung-originale-al-p27"></a>

## Aggiornare dal firmware Samsung originale al P32

Il **Server firmware** del telecomando Windows include i tre pacchetti P32. Il telefono richiede via HTTP o TFTP il manifest RFU del suo modello e poi scarica il MAIN. Il PC può usare un IPv4 raggiungibile sulla stessa sottorete del telefono. Nel menu Samsung si inserisce l’IPv4 effettivo del PC. [Guida Samsung alla procedura dal telefono](https://centratel.net/wp-content/uploads/SMT-i_Series_Quick_Reference_Doc_05_1011.pdf#page=10) · [Guida Samsung al passaggio da OfficeServ a SCME](https://download.ortemir.kiev.ua/VoIP_Equipment/Samsung/SCMe/Manuals/Administration/SCM%20Quick%20Installation%20Guide%20V1.0%20201310.pdf#page=79)

1. **Leggi modello e versione.** Controlla la targhetta e **Informazioni telefono → Versione**. I pacchetti P32 sono per **SMT-i5210S**, **SMT-i5220S** e **SMT-i5230**. Il suffisso **S** fa parte del modello. Il 5230 P32 è sperimentale. Annotati la versione attuale e conserva un backup delle impostazioni disponibile sulla tua installazione.
2. **Collega PC e telefono alla stessa rete.** In **Informazioni rete** leggi IP e maschera del telefono. Nell’esempio il PC è `192.0.2.40` e il Samsung è `192.0.2.21` con maschera `255.255.255.0`. Sostituisci questi indirizzi con i tuoi. Se il PC ha più interfacce, scegli quella che raggiunge la rete del Samsung.
3. **Avvia il server.** Apri **Samsung-SMT-Telecomando.exe → Server firmware**. Seleziona l’**IPv4 del PC** e premi **Avvia server**. I firmware sono dentro l’eseguibile. HTTP parte sulla porta TCP `80`, modificabile. TFTP resta attivo sulla porta UDP `69`, con i trasferimenti su UDP `12000–12007`. Se il firewall Windows blocca il PC, consenti queste connessioni sulla rete privata dei telefoni. Se TCP `80` è occupata, libera la porta dopo la fine dei trasferimenti oppure scegli un’altra porta HTTP e usa TFTP sul telefono.
4. **Apri il menu di aggiornamento del Samsung.** Su molte revisioni OfficeServ il menu amministrativo si apre tenendo premuto `*` mentre riaccendi il telefono e rilasciandolo all’apparire del logo Samsung. Seleziona la lingua se richiesta, poi **S/W Upgrade**. Su SCME, apri **Info Telefono** e digita il PIN tecnico per accedere a **S/W Aggiorna → Server Aggiorna**. Sui 5210S e 5220S del banco è stato usato il PIN di fabbrica descritto nelle [credenziali iniziali](#credenziali-iniziali-e-pin-del-telefono). Le voci dipendono dalla revisione. [Manuale Samsung con schermate di S/W Upgrade](https://plexuscomms.com.au/wp-content/uploads/SMT-i5220_User_Manual.pdf#page=11)
5. **Indica il server e avvia l’aggiornamento utente.** In **TFTP Server** o **Upgrade Server** inserisci l’IPv4 del PC, per esempio `192.0.2.40`. Alcuni tastierini Samsung usano `*` per inserire il punto. Se il menu usa **HTTP** e chiede solo l’IP, lascia `80` nel telecomando. Se il menu usa **TFTP**, basta l’IP. Avvia **User Upgrade**, chiamato anche **Upgrade** o **Aggiorna**, e conferma. **Recovery Upgrade** è la procedura di ripristino del produttore.
6. **Leggi il log e lascia finire il telefono.** Attendi le richieste del manifest e del file MAIN. Nel telecomando il log riporta IP, modello, nome del file e avanzamento. Tieni accesi PC e Samsung e aspetta che il telefono finisca la scrittura e si riavvii. Il completamento nel log conferma il download. La versione sul display dopo il riavvio conferma l’avvio del P32.
7. **Verifica il primo avvio.** Controlla `V02.90P32` e l’IP corrente su **Informazioni telefono**. Apri il pannello nel browser, per esempio `http://192.0.2.21/`. Su una configurazione nuova usa le [credenziali iniziali del pannello](#credenziali-iniziali-e-pin-del-telefono). Per Yeastar prosegui con la [configurazione passo per passo](#autoprovisioning-passo-per-passo).

![Server firmware del telecomando con i tre pacchetti e un trasferimento dimostrativo](immagini/00-server-firmware.png)

La schermata illustra il server della versione P21. L’eseguibile attuale offre il P32.

### Ripartire dal firmware Samsung di fabbrica

1. Se vuoi conservare le impostazioni del banco, scarica il backup dal pannello Samsung prima del flash.
2. Nel telecomando apri **Server firmware → Firmware da servire** e seleziona **Samsung di fabbrica** per il modello esatto. Sono disponibili **SMT-i5210S**, **SMT-i5220S** e **SMT-i5230**.
3. Scegli l’IPv4 del PC e avvia il server. Dal menu **S/W Upgrade** del Samsung esegui l’aggiornamento manuale via TFTP o HTTP. Il catalogo in modalità fabbrica offre la versione **V02.90** per il modello selezionato. Scrive il MAIN originale e mantiene il BOOT. La modalità di aggiornamento automatico all’avvio è riservata al catalogo del progetto.
4. Al riavvio controlla **Info Telefono** e verifica **V02.90**. Per azzerare rete, SIP e tasti, esegui il ripristino delle impostazioni dal menu Samsung previsto dalla tua revisione e leggi di nuovo l’IP assegnato al telefono.
5. Quando il telefono ha finito, ferma il server. Seleziona **Firmware del progetto P32**, riavvia il server e aggiorna il Samsung. Per il collaudo da configurazione pulita, parti dalla [procedura Yeastar](#autoprovisioning-passo-per-passo) prima di ricaricare un backup.

### Se il firmware originale richiede un passaggio intermedio

- **Il telefono resta su `MAIN: Ready` e il server non vede richieste.** Verifica l’IP, la VLAN, il firewall e il protocollo. Nel 5210S P16 il menu tentava `http://192.0.2.40/rfu_smti5210S.xml`, cioè TCP `80`, mentre il server ascoltava HTTP su `8880`. Il telefono falliva prima di scaricare il MAIN. Per un menu HTTP che chiede solo l’IP usa `80`. Se imposti TFTP, verifica UDP `69`. Nel collaudo il rilancio RFU esplicito via TFTP ha completato il passaggio da P16 a P21.
- **Un 5220S chiede `rfu_smti5220.xml`.** Controlla sulla targhetta che sia proprio un **SMT-i5220S**. Ferma il server a trasferimenti conclusi, scrivi l’IP del telefono in **IP del 5220S con nome RFU legacy**, riavvia il server e riprova. L’alias vale solo per quell’IP. Il firmware del 5220S rimane distinto dal 5220 senza S.
- **Il menu prevede porta o directory HTTP.** Usa l’IPv4 del PC, la porta impostata nell’app e `/models/MODELLO`, per esempio `/models/SMT-i5220S`. Con la porta `80` l’URL di esempio è `http://192.0.2.40/models/SMT-i5220S`. Aggiungi `:PORTA` all’IP solo se hai configurato una porta diversa e il menu consente di specificarla.
- **Il telefono scarica il file ma rifiuta l’immagine.** Alcune revisioni OfficeServ richiedono il passaggio a un pacchetto Samsung SCME originale, con il percorso previsto per quel modello e versione di partenza. Completa prima il passaggio ufficiale, controlla il riavvio in SCME e poi ripeti per il P28. Il catalogo del telecomando contiene i P28. Mantieni a portata di mano l’archivio Samsung di partenza. [Procedura Samsung per la conversione OfficeServ–SCME](https://download.ortemir.kiev.ua/VoIP_Equipment/Samsung/SCMe/Manuals/Administration/SCM%20Quick%20Installation%20Guide%20V1.0%20201310.pdf#page=79)

### Offrire l’aggiornamento all’avvio

Per un Samsung SCME compatibile con il profilo di avvio, ferma il server dopo i trasferimenti, seleziona **Offri aggiornamento all’avvio (sec_boot.xml)** e riavvialo. Nel menu tecnico puoi indicare un **Boot Profile Server** TFTP sul PC, directory `/profiles`. In alternativa usa **Copia DHCP 43** e imposta la stringa sul DHCP esistente, limitandola ai Samsung destinati all’aggiornamento. L’esempio è `sec,tftp://192.0.2.40/profiles`. Il telefono confronta la versione e seleziona la voce del proprio modello. Una versione diversa può provocare un aggiornamento anche verso una versione precedente, quindi usa questa modalità sui telefoni che hai identificato. Dopo aver consegnato il MAIN, il server sospende l’offerta di avvio per quell’IP fino al prossimo avvio del server. L’aggiornamento dal menu resta disponibile per riprovare. Per includere il 5230 all’avvio c’è una spunta separata. Il suo pacchetto è sempre disponibile per l’aggiornamento manuale. [Guida Samsung ai profili di avvio e all’opzione DHCP 43](https://studylib.net/doc/8541682/3.-generation-of-provision-profile-files)

**Apri catalogo** mostra nel browser del PC i pacchetti per modello. L’avvio del flash resta nel menu di aggiornamento Samsung. Sono stati verificati i trasferimenti HTTP e TFTP con client di prova e il passaggio P16 → P21 via TFTP sul 5210S fisico. Il primo passaggio completo da ogni revisione OfficeServ a P28 va verificato sul relativo apparecchio.

Sul 5210S e sul 5220S sono stati verificati il trasferimento P28 da **S/W Aggiorna** via TFTP, l’avvio e la registrazione SIP dopo l’aggiornamento. Nel log del server, il controllo iniziale del MAIN può essere seguito da una seconda richiesta del file completo. Attendi **UPGRADE OK** oppure la versione nuova in **Info Telefono** prima di fermare il server.

## Guida all’uso

Guida per il firmware Samsung SMT personalizzato. Il pannello, il client Yeastar e il servizio del telecomando sono integrati nel telefono. Per l’uso in LAN bastano il Samsung, la centrale e, se serve il telecomando, l’app Windows.

Le note [Cosa abbiamo capito sui Samsung SMT](cosa-abbiamo-capito.md) raccolgono formati trovati nel firmware, risultati dei collaudi, limiti per modello e deduzioni che hanno guidato il porting.

Gli esempi usano indirizzi riservati alla documentazione. Sostituiscili con gli indirizzi del tuo impianto durante la configurazione.

- Yeastar P‑Series Software Edition `192.0.2.10`, portale amministrativo di esempio `https://192.0.2.10:8088/`.
- Samsung A `192.0.2.21`, interno `201`, MAC di esempio `02:00:00:00:00:21`.
- Telefono B `192.0.2.22`, interno `202`, usato per testare chiamate e BLF.
- Maschera `255.255.255.0`. Centrale e telefoni sono nella stessa sottorete per il PnP locale.

Le immagini Samsung e Windows usano le interfacce del progetto con sessioni dimostrative. Le immagini Yeastar comprendono ritagli anonimizzati del portale e schede orientative per i percorsi di menu.

## Firmware e modelli

- **SMT-i5220S P32**. Contiene le stesse funzioni del 5210S P32. Nel P29 sono stati verificati sul telefono aggiornamento RFU via TFTP, avvio, registrazione SIP e chiamata dal tasto BLF. Rubrica Yeastar e tasti di riavvio vanno ancora collaudati su questo modello. Gestisce 24 posizioni D785, lettura LED e rotella. Nelle versioni precedenti sono stati collaudati anche il PnP e gli Action URL su chiamate reali.
- **SMT-i5210S P32**. Aggiornamento RFU, avvio, registrazione SIP, [rubrica Yeastar](#rubrica-yeastar-sul-telefono) (dal P31) e [riavvio dal pannello](#backup-password-e-manutenzione), anche nel menu di installazione, verificati sul telefono. Nel P29 sono stati verificati anche la chiamata dal tasto ricevuto da Yeastar e il Reprovision. Importa le prime 14 posizioni D785. Un **Reprovision** inviato da Yeastar ha completato la verifica in 51 secondi sul banco con il profilo invariato.
- **SMT-i5230 P32**. Pacchetto sperimentale, con 24 posizioni importate e cinque tasti fisici per pagina. Il flusso dei due LCD è stato verificato con console simulata. Serve il collaudo sul telefono per avvio, tasti, LED, rotella, Action URL e telefonia.

Per installare, usa lo ZIP RFU `P32-Yeastar-Telecomando` del modello esatto. Con un firmware del progetto già installato, scarica prima il backup XML dal pannello. Usa la procedura di aggiornamento RFU Samsung e attendi il riavvio e la conferma della versione. I pacchetti del progetto aggiornano il MAIN e mantengono il BOOT. Sul sistema in uso, la modalità Yeastar già scelta rimane in configurazione.

## Personalizzare il testo all’avvio

1. Accedi al pannello del Samsung con le credenziali web.
2. Apri **Avvio → Testo all’avvio**. Inserisci fino a 10 caratteri, usando lettere A–Z, cifre, spazi e trattini. Il firmware visualizza le lettere in maiuscolo.
3. Premi **Salva** e riavvia quando il telefono è libero. Il testo compare nella schermata di avvio gestita dal MAIN. Per ripristinare il testo Samsung, svuota il campo, salva e riavvia.

Il testo sostituisce il logo della seconda fase dell’avvio. La prima schermata, «SAMSUNG» con la barra di caricamento, è del bootloader e resta invariata, perché i pacchetti del progetto non aggiornano il BOOT. Fino a 7 caratteri il testo usa i caratteri più grandi. Da 8 a 10 caratteri usa una dimensione minore, per stare nei 128 punti del display. Il P28 mostrava il testo capovolto, il P29 lo mostra dritto.

## Autoprovisioning passo per passo

### 1. Copia il MAC dal Samsung

Apri il pannello del Samsung, per esempio `http://192.0.2.21/`. In alto trovi **Indirizzo MAC**. Premi **Copia MAC**. Se il browser seleziona il campo e ti chiede di premere `Ctrl+C`, usa quella scorciatoia.

![Pagina Samsung con indirizzo MAC e pulsante Copia MAC](immagini/01-samsung-copia-mac.png)

### 2. Salva un backup

Premi **Accedi per modificare le impostazioni** e usa le credenziali web del telefono. Vai in **Backup e ripristino → Scarica backup della configurazione**. Conserva l’XML in una posizione privata perché può contenere le credenziali SIP.

![Area Backup e ripristino del pannello Samsung](immagini/02-samsung-backup.png)

### 3. Apri Auto Provisioning → Phones su Yeastar

Accedi al portale Yeastar e apri **Auto Provisioning → Phones**. Se vedi già la riga del MAC, aprila con **Edit**. Altrimenti scegli **Add → Add**. Se D785 manca dalla lista, apri **Auto Provisioning → Resource Repository → Default Templates** e scarica il template per quel modello. La scoperta PnP parte da una richiesta del telefono sulla LAN. [Guida Yeastar al PnP locale](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/auto-provision-ip-phones-in-local-network-pnp-method.html) · [Guida ai template di serie](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/update-a-default-auto-provisioning-template.html)

![Percorsi per aprire o aggiungere un telefono su Yeastar](immagini/03-yeastar-phones.png)

### 4. Indica il modello Snom e il MAC Samsung

In **IP Phone**, seleziona **Vendor → Snom** e **Model → snomD785**. In **MAC Address** incolla il MAC del tuo Samsung. In una scheda esistente modello e MAC possono essere bloccati perché identificano il dispositivo.

![Scheda Yeastar con Snom D785 e MAC di esempio](immagini/04-yeastar-modello.png)

### 5. Scegli il template e il metodo

In **Options**, scegli **Template → YSDP_SnomD** e **Provisioning Method → PnP (In the Office)**. Yeastar genera il **Provisioning Link** e lo consegna al telefono via PnP. La prova in LAN usa il link generato dalla centrale durante la scoperta.

![Opzioni Yeastar con template YSDP_SnomD e PnP in the Office](immagini/05-yeastar-opzioni.png)

### 6. Assegna l’interno a SIP1

In **Assign Extension**, seleziona l’interno `201` su **SIP1**. Imposta **Function Key Line** su **SIP1** e lascia **Phonebook Line** su **SIP1**. Aggiungi una sola linea per questo flusso. Premi **Save** e, se il portale lo richiede, **Apply**.

![Interno di esempio 201 su SIP1 e selezione delle linee](immagini/06-yeastar-assegna-interno.png)

### 7. Aggiungi un tasto BLF di prova

Su Yeastar apri **Extension and Trunk → Extension**, modifica `201` e seleziona **Function Keys**. Assegna alla prima posizione **Type → BLF**, **Value → 202** e **Label → Postazione B**. Salva. Per verificare anche il LED, il `202` deve essere registrato e raggiungibile. Una posizione esplicitamente vuota azzera quel tasto. Le posizioni assenti lasciano le assegnazioni locali. [Guida Yeastar ai tasti funzione](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/auto-provision-function-keys-for-phones.html)

![Esempio di tasto BLF verso l’interno 202](immagini/06b-yeastar-blf.png)

### 8. Attiva il provisioning dal pannello Samsung

Nel pannello autenticato apri **Yeastar**. Lascia selezionato **Attiva autoprovisioning** e premi **Salva e applica**. Al primo avvio, con una configurazione nuova, la modalità automatica è già selezionata. Il salvataggio rilancia la ricerca. Lascia vuoto **IP centrale (opzionale)** per la prima prova sulla stessa LAN.

![Pannello Samsung con autoprovisioning selezionato](immagini/07-samsung-pnp.png)

Se hai più centrali o vuoi circoscrivere la ricerca, compila il campo con l’IPv4 della centrale, per esempio `192.0.2.10`. Premi **Salva e applica** di nuovo. Il firmware continua a usare il PnP.

![Pannello Samsung con IP opzionale Yeastar](immagini/08-samsung-pnp-server.png)

### 9. Verifica l’applicazione e la registrazione

Se cambia la configurazione SIP o dei tasti nativi, il telefono può riavviarsi. Quando torna raggiungibile, cerca **Profilo Yeastar applicato**, **Interno 201** e **SIP registrato**. Su Yeastar controlla lo stato da **Auto Provisioning → Phones** o da **Extension and Trunk → Extension**. Verifica l’etichetta **Postazione B** se hai configurato il BLF.

![Pannello Samsung con profilo Yeastar applicato e SIP registrato](immagini/09-samsung-profilo-applicato.png)

![Dove verificare la registrazione dell’interno su Yeastar](immagini/09b-yeastar-verifica.png)

### Riprovisioning e riavvio dal portale Yeastar

Il firmware P26 riceve i due comandi in modalità automatica, dopo la prima associazione PnP alla centrale. Entrambi si lanciano da **Auto Provisioning → Phones** sulla riga del MAC del Samsung.

1. Per cambiare l’interno, apri **Edit**, scegli il nuovo interno su **SIP1** in **Assign Extension** e salva. Per esempio, usa **203** al posto di **201** mentre **202** resta il telefono che usi per il BLF.
2. Sulla stessa riga premi **Reprovision** e conferma se richiesto. Il Samsung scarica nuovamente il profilo. Se cambiano le impostazioni native, il telefono si riavvia per applicarle. Attendi che il nuovo interno compaia sul display e risulti registrato su **Extension and Trunk → Extension**.
3. Per riavviare il telefono senza modificare l’assegnazione, apri il menu **Operations** della stessa riga e scegli **Reboot**. Al ritorno verifica che lo stesso interno sia registrato. [Procedura Yeastar per il riavvio remoto](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/reboot-provisioned-ip-phones-or-gateways.html)
4. Da P28 gli eventi di conversione vengono salvati insieme. Sul 5210S del banco sono trascorsi 23 secondi dalla richiesta locale al risultato, con profilo invariato e centrale già associata. Se il profilo cambia le impostazioni SIP native, attendi il riavvio e la registrazione.
5. Per la diagnosi, apri **Yeastar → Log provisioning** sul Samsung. Cerca **Riprovisioning richiesto da Yeastar** o **Riavvio richiesto da Yeastar**. Per **Reprovision** verifica anche il download, l’applicazione e la registrazione. Se manca la voce del comando, controlla il MAC della riga, la modalità automatica, la prima associazione PnP e il traffico UDP verso la porta annunciata dal telefono.

### Leggere lo storico e modificare il profilo XML

1. Accedi al pannello del Samsung e apri **Yeastar → Log provisioning**. Lo storico sopravvive al riavvio e conserva gli eventi più recenti. Usa **Più vecchi**, **Più recenti** o **Scarica storico**. Cerca nell’ordine la risposta PnP, il download, la conversione e la registrazione SIP. Se la centrale risponde senza consegnare il file, verifica la riga del MAC e il link nella scheda della centrale.
2. Una riga **Campo assente nel profilo, lasciato vuoto** indica un valore mancante anche sul telefono. **Mantenuto il valore locale** indica che il campo era già compilato. Per esempio, un profilo con solo l’interno e il registrar lascia la password SIP vuota su una configurazione nuova. Una risposta numerica **SIP 403** o **SIP 504** aiuta a distinguere il rifiuto della registrazione da un problema di risposta del server.
3. Per ispezionare o modificare l’XML, apri **Editor profilo XML → Carica ultimo profilo ricevuto**. Modifica i campi di interesse. Puoi anche incollare un profilo Snom XML dalla centrale.
4. Usa **Salva copia locale** per riprendere il lavoro in seguito con **Carica copia locale**. Usa **Salva e applica copia locale** per eseguire la conversione subito. Se cambiano le impostazioni native, il telefono si riavvia. Controlla il risultato in **Log provisioning**.
5. Con l’autoprovisioning attivo, un profilo successivo ricevuto dalla centrale può aggiornare i campi che governa. Per gestire il telefono dalla copia locale, togli la spunta **Attiva autoprovisioning** e salva prima di applicare la copia.

Link e password SIP ricevuti sono leggibili nel pannello amministrativo e nel file scaricabile dalla stessa sessione. Usa dati dimostrativi quando condividi screenshot, backup o esempi.

#### Limite e rotazione dello storico

| Situazione | Comportamento da P25 |
| --- | --- |
| Lo storico si riempie | Il limite massimo è **50 KiB**. Gli eventi più vecchi vengono rimossi per lasciare spazio ai successivi. La rotazione lascia circa il 20% di margine per evitare di riscrivere il file a ogni evento. |
| Lo spazio delle impostazioni scarseggia | Prima di scrivere il telefono usa il minore tra **50 KiB** e **spazio libero meno 32 KiB**. Se restano 45 KiB, il tetto è 13 KiB. Quando la riserva esaurisce lo spazio utilizzabile, il pannello segnala la sospensione. |
| Riavvio o errore durante una rotazione | Il telefono prepara una copia sullo stesso filesystem e la sostituisce in un’unica operazione. Se la preparazione fallisce resta la copia precedente. Al prossimo evento utile scarta l’eventuale riga finale incompleta. |
| Messaggio enorme o profilo rumoroso | Il log sostituisce i dettagli troppo grandi con una diagnosi e limita i messaggi ripetitivi prodotti dalla conversione di un singolo profilo. |
| Il pannello rallenta con tanti eventi | Ogni pagina mostra fino a 30 eventi. Il download dello storico rimane disponibile dal pannello autenticato. |


Chiama `202` dal Samsung e prova la chiamata inversa. Durante squillo e conversazione osserva il tasto BLF sull’apparecchio o, sui modelli collaudati per la lettura LED, nel telecomando. Prova anche il ritorno allo stato inattivo.

Nel collaudo P29 i tasti BLF hanno avviato chiamate in entrambe le direzioni. Sul 5220S il LED del tasto ha mostrato rosso intermittente durante lo squillo, rosso in conversazione e rosso fisso mentre l’interno monitorato era in DND. A riposo il LED era spento. Il DND locale sul 5220S ha bloccato lo squillo e il telefono ha ripreso a ricevere chiamate dopo il ripristino. Il driver ha segnalato il cambio di stato dell’indicatore locale. Il colore fisico di quell’indicatore richiede una verifica a vista.

### Rubrica Yeastar sul telefono

Da P31, con **Attiva autoprovisioning** spuntato, il Samsung copia nella **Rubrica di sistema** i contatti della centrale. Il firmware Samsung non ha un client LDAP, quindi il servizio del progetto legge la directory e scrive il file della rubrica di sistema nel formato del telefono.

1. Su Yeastar abilita il server **LDAP** della centrale e aggiungi i contatti aziendali che vuoi vedere sui telefoni. Il profilo D785 di ogni interno riceve server, base e credenziali LDAP dell’interno e l’indirizzo della sua rubrica personale Snom.
2. Il telefono legge via LDAP gli interni e i contatti aziendali, poi la rubrica personale dell’interno. Il nome usa `displayName`, poi nome e cognome, poi `cn`. Ogni numero diventa una voce. Cellulare e casa ricevono il suffisso ` cell` e ` casa` (in inglese ` mobile` e ` home`). I numeri duplicati vengono scartati. La rubrica di sistema accetta fino a **100 voci** e nomi fino a 31 byte.
3. L’aggiornamento avviene all’avvio, dopo ogni provisioning o **Reprovision** e poi ogni ora. Il telefono ricarica la rubrica solo se è cambiata. Se in quel momento è in chiamata, applica il cambio quando torna a riposo.
4. In **Yeastar → Log provisioning** compare **Rubrica Yeastar caricata nella rubrica di sistema** con il numero di contatti. Un errore compare una volta sola, finché non cambia, e il telefono conserva la rubrica precedente: `ldap-connect` (server o porta non raggiungibili), `ldap-bind` (credenziali rifiutate), `ldap-tls` (LDAP su TLS non supportato, lascialo disattivato) e `http-personal` (rubrica personale non scaricabile).
5. Togliendo la spunta **Attiva autoprovisioning** il telefono non scarica più contatti. Svuota la rubrica di sistema ricevuta da Yeastar e registra **Configurazione manuale: rubrica Yeastar rimossa dal telefono**. La rubrica personale del telefono resta separata e non viene toccata.

La password LDAP dell’interno resta in un file privato del telefono e non compare nello storico. Sul 5210S del banco il P31 ha caricato gli interni e il contatto aziendale creato su Yeastar.

## Che cosa succede nel firmware

1. Il client legge il MAC reale dall’interfaccia attiva e si annuncia sulla LAN come `Snom snomD785` nella richiesta PnP SIP. Yeastar abbina la richiesta alla scheda del MAC.
2. Yeastar fornisce l’URL del profilo e il Samsung scarica l’XML direttamente dalla centrale. Il convertitore traduce SIP1 e le assegnazioni dei tasti in `line_0.conf`, `cm.conf`, `sl.conf`, `aom_0.conf` e `keys.xml`. Un BLF diventa un `DSSBLF` Samsung. Per il primo test usa linea, BLF e chiamata rapida. Una posizione assente conserva l’assegnazione locale. Ogni tipo Snom privo di equivalente Samsung viene segnalato nello storico e le altre posizioni vengono elaborate.
3. Il firmware conserva i file precedenti, applica il profilo e controlla la registrazione SIP. Se la verifica fallisce, ripristina i file precedenti. Per riprovare, correggi il profilo o l’assegnazione e premi **Salva e applica**.
4. Da P26 il servizio nativo tiene aperta la porta UDP 17778 annunciata nel PnP. Gestisce i messaggi SIP di riavvio e riprovisioning della centrale associata. Le ritrasmissioni dello stesso comando non ripetono l’operazione.
5. Il componente DND e inoltro usa i codici Yeastar quando il registrar attivo corrisponde alla centrale acquisita o all’IP Yeastar impostato. Il telefono conserva i menu e la gestione locale della rotella.
6. Da P31 il servizio Yeastar legge la directory LDAP e la rubrica personale Snom indicate nel profilo e scrive `/var/tmp/sys_pbook.conf`, il file della rubrica di sistema Samsung. Poi chiede al gestore chiamate di ricaricarlo con un messaggio sulla porta interna UDP 8700. Una copia resta nelle impostazioni e viene ricaricata all’avvio solo in modalità automatica.

## Pannello web e configurazione manuale

### Account e server SIP

In **Yeastar**, togli la spunta **Attiva autoprovisioning** e premi **Salva e applica**. In **Account SIP** inserisci numero dell’interno, nome visualizzato e credenziali SIP. Su Yeastar trovi **Registration Name** e **Registration Password** in **Extension and Trunk → Extension → User → Extension Information**. Copiali in **Utente SIP** e **Nuova password SIP**. Se lasci vuota la password SIP, il telefono conserva quella già impostata. [Guida Yeastar alla registrazione manuale](https://help.yeastar.com/en/p-series-software-edition/administrator-guide/set-up-a-sip-phone.html)

Salva la sezione **Account SIP**. In **Registrar e proxy**, inserisci indirizzi, domini e porte del tuo PBX, per esempio `192.0.2.10` e `5060` per SIP UDP. Salva la sezione e riavvia. Il trasporto è mostrato in sola lettura dal pannello. La registrazione manuale può essere usata anche con FreePBX, usando le credenziali e il server di quell’impianto.

![Modalità manuale e moduli per account SIP, registrar e proxy](immagini/10-samsung-manuale.png)

### Tasti, BLF e profili XML

In modalità manuale apri **Tasti**. Per un BLF scegli **Interno / BLF**, immetti etichetta e interno monitorato. Il codice di presa è facoltativo e dipende dal centralino. Per un telefono, un gruppo, un citofono o una sala conferenza usa il numero assegnato dal PBX. Per DND, inoltro, parcheggio, presa, annuncio e altri servizi programmati verifica i codici del tuo centralino. Le scelte predefinite DND e inoltro del pannello usano i codici FreePBX. Su Yeastar usa **Codice funzione** con il codice previsto dal PBX quando programmi manualmente una scorciatoia.

Premi **Salva profilo tasti**. Puoi esportare con **Scarica keys.xml** o importare un file **Samsung KeyProfile**. Il salvataggio manuale aggiorna l’XML. Per applicare i tasti fisici in modalità manuale carica il profilo con il percorso di provisioning Samsung supportato dal modello. Con Yeastar PnP, il convertitore scrive direttamente anche il file tasti nativo.

![Editor Samsung dei tasti con BLF e chiamata rapida](immagini/11-samsung-tasti.png)

### Rete, codec, data, ora e lingua

- **Rete, gateway e DNS.** Controlla l’indirizzo o imposta IP, maschera, gateway e DNS quando appropriato per l’impianto. La modalità DHCP o statica è mostrata in sola lettura. Dopo il riavvio accedi all’indirizzo effettivo del telefono.
- **Codec audio.** Verifica codec abilitati e priorità. Usa codec comuni al telefono e al centralino.

![Pannello rete, gateway, DNS e codec](immagini/12-samsung-rete-codec.png)

- **Data e ora.** Imposta NTP primario e secondario, intervallo, fuso e regole dell’ora legale. **Salva data e ora** conserva i valori. **Sincronizza ora** salva e avvia subito una richiesta al server NTP.
- **Lingua.** Scegli Italiano o English e salva. Il pannello cambia subito, il display del telefono al riavvio.

![Impostazioni NTP, fuso orario e lingua](immagini/13-samsung-orario-lingua.png)

### Credenziali iniziali e PIN del telefono

- **Pannello P21 e telecomando Windows.** Su un’installazione nuova, apri **Accedi per modificare le impostazioni** con utente `admin` e password `admin`. Il firmware conserva le credenziali già impostate durante un aggiornamento. Al primo accesso imposta la tua password in **Password del pannello** e usa poi le stesse credenziali nel telecomando.
- **PIN sul tastierino.** Samsung indica `1234` come PIN iniziale dei menu utente **Sicurezza** e **Informazioni rete** nel manuale del **SMT-i5220 OfficeServ**. Se il valore è stato cambiato, usa il PIN configurato sul tuo apparecchio. [Manuale utente Samsung SMT-i5220, sezioni Security e Network Info](https://manualzz.com/doc/1911751/samsung-officeserv-smt-i5220-user-manual)
- **Account SIP.** Usa il nome e la password di registrazione assegnati all’interno dal centralino. Il provisioning Yeastar applica questi valori dal profilo. In modalità manuale li inserisci in **Account SIP**.

### Backup, password e manutenzione

- **Backup e ripristino.** Usa l’XML `SamsungBackup` per rete, SIP, codec, data, ora, lingua e tasti. Dopo aver ripristinato rete o SIP, riavvia e verifica l’IP e la registrazione.
- **Password del pannello.** Inserisci quella attuale e la nuova due volte. La nuova password vale anche per il telecomando dalla connessione successiva.
- **Riavvio.** Da P32 la sezione **Riavvio** chiede la password del pannello e offre due tasti. **Riavvia il telefono** riavvia dopo circa 3 secondi. **Riavvia nel menu di installazione** riavvia e apre il menu che compare tenendo premuto `*` all’accensione, con **S/W Aggiorna** e le impostazioni di rete. Vale solo per quell’avvio: per uscire usa la voce di riavvio del menu o spegni e riaccendi. Durante un aggiornamento del firmware il riavvio viene rifiutato.
- **Manutenzione → Attiva Telnet.** Compare sulle build che lo espongono. Conferma la password web nel pannello per avviare il servizio diagnostico. L’accesso Telnet usa le sue credenziali distinte.
- **Rubrica.** Dal tasto **Rubrica** accedi alle voci personali e, se configurata tramite provisioning Samsung, alla rubrica di sistema. Quest’ultima usa il file `sec_phonebook.xml` in formato Samsung. Con Yeastar, da P31 la rubrica di sistema contiene gli interni e i contatti della centrale ([dettagli](#rubrica-yeastar-sul-telefono)).

![Cambio password e manutenzione nel pannello web](immagini/14-samsung-password-manutenzione.png)

## Telecomando per Windows

### 1. Trova il modello e connettiti

Apri `Samsung-SMT-Telecomando.exe` dall’archivio del progetto. Il menu in alto a destra cambia la lingua tra italiano e inglese; il telecomando si riavvia per applicarla. Premi **Cerca telefoni** e seleziona quello trovato. Puoi anche inserire l’IP a mano, per esempio `192.0.2.21`. Il firmware comunica il modello e l’app seleziona la disposizione dei tasti. Se serve, puoi scegliere il profilo manualmente. Per il primo accesso al P21 l’app precompila **Utente** con `admin` e **Password web** con `admin`. Se hai cambiato la password sul Samsung, inserisci quella attuale. Premi **Connetti**. Il servizio nativo usa TCP `8077` sulla LAN.

![Telecomando Windows con il Samsung di esempio selezionato](immagini/15-telecomando-connessione.png)

### 2. Usa display, tasti e LED

La finestra mostra il display del telefono ed espone i pulsanti cliccabili. **Solleva** e **Aggancia** controllano la cornetta. Usa il tastierino, le frecce e **OK** per immettere cifre e navigare. I tasti `F1`–`F3` o `F1`–`F4`, secondo il modello, eseguono le funzioni indicate nella riga inferiore del display. La finestra si adatta al ridimensionamento.

Sui modelli con lettura disponibile, il telecomando riproduce lo stato inviato al driver LED. Dal firmware riceve anche le etichette dei tasti configurati. Un clic su un tasto programmato invia lo stesso comando del tasto fisico. Per leggere un’etichetta lunga, tieni il puntatore sul tasto. Sul 5230 il secondo LCD mostra la pagina attiva dei tasti nel profilo sperimentale.

![Display e LED del telecomando in una conversazione dimostrativa](immagini/16-telecomando-display-e-led.png)

### 3. Naviga nei menu e fai diagnosi

Usa **Menu → Impostazioni → Informazioni rete** per leggere IP e dati di rete. Usa **Log** e le frecce per consultare le voci disponibili. Quando il telefono chiede un PIN o una password sul suo display, usa il tastierino reale o remoto. La maschera del campo dipende dal menu del Samsung.

#### Leggi i log completi dal PC

1. Nel pannello web Samsung apri **Manutenzione → Attiva Telnet** se il servizio è chiuso. L’accesso di manutenzione usa TCP `7223` e credenziali distinte da quelle web.
2. Nel telecomando apri **Log telefono**. Controlla l’IPv4. L’utente di manutenzione proposto è `root`. Inserisci la password Telnet del telefono, scegli il tipo di log e premi **Leggi log**. La password viene richiesta per ogni lettura.
3. **Aggiornamento RFU** filtra gli eventi nei log di sistema corrente e ruotato. Cerca la riga **Connecting to** per vedere IP e porta, poi **UPGRADE OK** per l’esito. Sono disponibili anche **Sistema**, **Yeastar** e **Action URL**. Gli orari sono quelli del telefono.
4. **Salva log** esporta il testo visualizzato su richiesta. Il file può contenere dati della rete o degli interni. Conservalo tra i materiali privati del banco.

![Finestra Log telefono con gli eventi RFU di esempio](immagini/20-telecomando-log-telefono.png)

![Navigazione nelle informazioni di rete dal telecomando](immagini/17-telecomando-menu.png)

### 4. Prova DND, inoltro e chiamate

- **DND.** Sul 5220S sposta il selettore a destra, verifica **Non Disturbare** sul display e prova una chiamata entrante. Riporta il selettore al centro e controlla che il telefono torni a squillare.
- **Inoltro.** Sposta il selettore a sinistra, apri **Devia tutto**, inserisci `202` e conferma. Chiama il `201` e verifica che squilli il `202`. Annulla l’inoltro dal menu o riportando il selettore al centro dove previsto.
- **Rotella remota.** Se la funzione è disponibile, usa i tre pulsanti del selettore nell’app. **Fisica** restituisce il controllo al telefono. Un movimento fisico può revocare il comando remoto.
- **Telefonia.** Prova squillo, risposta, attesa, ripresa, trasferimento e aggancio tra `201` e `202`. Usa i pulsanti del telefono o le rispettive azioni nell’app.

![DND attivo sul display e selettore a destra](immagini/18-telecomando-dnd.png)

## Action URL da P21

Il telefono può richiamare un URL HTTP GET quando cambia lo stato di una chiamata o si verifica uno degli altri eventi disponibili. Il servizio è integrato nel firmware e osserva il SIP UDP sulla porta locale `5060`. Gli invii HTTP avvengono separatamente dalla telefonia. Il pannello accetta un IPv4, una porta facoltativa e un percorso, fino a 200 caratteri per URL. I campi vuoti lasciano inattivi i rispettivi invii.

### Collega un Shelly allo squillo

1. Accedi al pannello Samsung e apri **Action URL**. Usa un indirizzo LAN del tuo Shelly. Nell’esempio il relais è `192.0.2.45` e il canale è `0`.
2. Nel campo **Inizio squillo** inserisci `http://192.0.2.45/rpc/Switch.Set?id=0&on=true`.
3. Nel campo **Fine squillo** inserisci `http://192.0.2.45/rpc/Switch.Set?id=0&on=false`. L’evento scatta quando cessa l’ultimo squillo, per esempio quando rispondi oppure il chiamante annulla la chiamata.
4. Premi **Salva Action URL**. Chiama il Samsung, verifica accensione e spegnimento, poi ripeti lasciando che il chiamante riagganci durante lo squillo. Per Shelly Gen1 usa i percorsi equivalenti `/relay/0?turn=on` e `/relay/0?turn=off`. [API Shelly Gen2 Switch](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/Switch/) · [API Shelly Gen1](https://shelly-api-docs.shelly.cloud/gen1/)

![Action URL sul pannello Samsung con URL Shelly fittizi per inizio e fine squillo](immagini/19-samsung-action-url.png)

### Scegli l’evento

- **Chiamata in ingresso** segnala la richiesta in entrata. **Inizio squillo** segue la risposta SIP `180` del Samsung. Per il relais usa gli eventi di squillo.
- **Chiamata risposta** segnala la connessione. **Chiamata terminata / agganciata** segnala la fine della chiamata o del tentativo. **Chiamata persa** segnala l’annullamento o il timeout durante lo squillo.
- **Occupato SIP** corrisponde a `486` o `600`. **Da inattivo a occupato in chiamata** e **Da occupato a inattivo** indicano l’inizio della prima chiamata e la conclusione dell’ultima, anche con più chiamate attive.
- Il pannello espone anche avvio, esito di registrazione, chiamata in uscita, attesa, ripresa, trasferimento SIP, notifica segreteria e comandi di DND o inoltro confermati dal centralino. Gli eventi sono associati alla segnalazione SIP e ai comandi gestiti dal componente firmware. Per eventi fisici come cornetta fuori chiamata e mute serve la corrispondente integrazione dell’interfaccia Samsung.

Un URL può includere `$event`, `$ip`, `$model`, `$call_id`, `$local_number`, `$remote_number` e `$duration`. Il telefono sostituisce le variabili e codifica i valori per l’URL. Per esempio, un ricevitore dimostrativo può usare `http://192.0.2.40/riepilogo?evento=$event&secondi=$duration` per le chiamate terminate. I numeri e l’identificativo si popolano per gli eventi associati a una chiamata.

Sul 5220S fisico è stata verificata la consegna HTTP per una chiamata risposta e agganciata e per una chiamata annullata durante lo squillo. **Occupato SIP**, attesa e ripresa sono stati verificati con un flusso SIP isolato. Le prove HTTP usano un ricevitore di collaudo. Per mettere in servizio un Shelly, verifica sul tuo impianto che il relais si spenga in entrambi i casi e, se serve, imposta anche il timer **Auto Off** del dispositivo.

## Diagnosi rapida

- **Il pannello è irraggiungibile.** Controlla che il telefono sia acceso, che la porta LAN abbia il link e che l’IP corrisponda a quello mostrato in **Informazioni rete**. Cerca il MAC nella tabella DHCP del tuo impianto.
- **Profilo Yeastar in attesa di assegnazione.** Verifica stessa LAN, MAC, modello D785, `YSDP_SnomD`, metodo PnP e interno su SIP1. Premi di nuovo **Salva e applica** sul Samsung.
- **Profilo non compatibile.** Verifica il template e ripeti con SIP1 e un solo tipo di tasto semplice. Sul 5210S configura le prime 14 posizioni.
- **Registrazione fallita.** Verifica lo stato dell’interno sul PBX, porta e trasporto. In manuale controlla separatamente numero dell’interno, nome di registrazione e password SIP. In automatico verifica che il firmware sia tornato alla configurazione precedente prima di riprovare.
- **Il telecomando si collega e il display mostra «Collegamento al Server».** La connessione Windows al telefono è attiva. Controlla dal pannello lo stato della registrazione SIP e, in modalità automatica, lo stato Yeastar.
- **Il BLF è etichettato e il LED non cambia.** Verifica `202` online, il tipo `BLF`, il numero monitorato e la sottoscrizione sul PBX. Confronta il LED del telefono fisico con quello mostrato dall’app sul modello in uso.
