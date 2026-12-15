# Base di conoscenza Samsung SMT

## Stato da cui ripartire

- **SMT-i5220S Linux MIPS LE.** Riferimento fisico. P18 ha scaricato e convertito un profilo PnP reale su Yeastar P-Series Software Edition. P21 è stato installato tramite RFU e ha inviato Action URL durante chiamate vere al telefono. Il modello gestisce 24 posizioni D785. Sono stati osservati LCD, LED BLF, tasti e rotella dal telecomando.
- **SMT-i5210S Linux MIPS LE.** Usa le prime 14 posizioni D785. Installato fisicamente sul P21 via TFTP partendo dal P16. Verificati il riavvio e l’accesso al pannello, al telecomando e ai log. I log RFU hanno identificato il tentativo originario in HTTP sulla porta `80`, mentre il server usava `8880`. Dopo il flash TFTP del P23 il Samsung ha applicato il profilo Yeastar e si è registrato. Il pannello autenticato ha mostrato lo storico e l’editor. Restano da provare Action URL, telemetria LED e rotella sul 5210S.
- **SMT-i5230 Linux MIPS LE.** Importa 24 posizioni, con cinque tasti fisici per pagina. Il telecomando gestisce due LCD. Il flusso autenticato è stato provato con una console simulata. P23 è sperimentale e richiede un apparecchio per verifica di avvio, fonia e periferiche.
- **Altre famiglie.** SMT-i5243 e SMT-i5343 sono ARM con layout di partizione differenti. SMT-i3100 e SMT-i5210 senza S usano VxWorks. Il 5264 è un modulo tasti del telefono ospite. Applica la procedura RFU solo al modello e alla revisione previsti dal pacchetto.

## Yeastar e FreePBX

L’architettura scelta integra il pannello e il provisioning nel MAIN. Il Samsung annuncia il suo MAC reale con l’identità di provisioning Snom D785, riceve via SIP PnP l’URL del profilo Yeastar e scarica l’XML direttamente dalla centrale. Il convertitore traduce SIP1 e i tasti in `line_0.conf`, `cm.conf`, `sl.conf`, `aom_0.conf` e `keys.xml`. Il client salva una copia precedente, verifica la registrazione e ripristina la configurazione se questa fallisce.

- Su Yeastar assegna il MAC del Samsung a **Snom → snomD785 → YSDP_SnomD → PnP (In the Office)** e imposta **SIP1** anche in **Function Key Line**. Controlla prima un interno e un BLF semplice. La prova riguarda la P-Series Software Edition di banco. Verifica disponibilità del template e comportamento PnP nel modello di centrale che devi usare.
- Su Samsung una configurazione nuova parte in automatico. Il campo IPv4 Yeastar è opzionale e limita le risposte PnP accettate. Se disattivi la spunta, il pannello permette di impostare SIP, server e tasti in manuale. Un firmware aggiornato conserva la modalità già salvata. Le posizioni vuote nel profilo possono sostituire i tasti precedenti, quindi fai un backup prima di riprovisionare.
- Con FreePBX verifica `pjsip show contacts` e prova chiamate in entrambe le direzioni. DND e inoltro dalla rotella dipendono dal profilo attivo e possono essere controllati con `database get DND <interno>` e `database get CF <interno>`. Nei log SIP cerca il caso effettivo prima di cambiare i codici funzione.
- BLF richiede `DSSBLF`, posizione `Index`, destinazione `Blf_Id`, interno monitorato registrato e notifiche `dialog`. In passato sul 5220S sono stati osservati `early`, `confirmed` e `terminated` insieme a un cambio LED reale. Un’etichetta del tasto verifica l’assegnazione. Controlla anche il LED durante squillo, risposta e aggancio.
- Il vecchio studio dei template Yeastar e dei parametri DAL del firmware Samsung è utile per capire formati e limiti. Per la procedura corrente usa [il flusso PnP implementato](../../../docs/samsung-smt-p18/LEGGIMI.md#autoprovisioning-passo-per-passo).

## Reprovision e Reboot da P26

Yeastar invia SIP NOTIFY sulla porta ricevuta nella richiesta PnP. Il P25 la chiudeva dopo il download. Il P26 usa un servizio residente su UDP 17778 e conserva l’ultimo identificativo dei due comandi per riconoscerne le ritrasmissioni. Il servizio accetta il comando dalla centrale associata in modalità automatica. Il test sul 5210S ha verificato un cambio di interno da Yeastar e un Reboot distinto, con registrazione SIP al ritorno.

Il P28 scrive in blocco gli eventi di conversione del singolo profilo, con un controllo dello spazio per gruppo. La gestione dei casi di spazio ridotto e delle righe interrotte usa lo stesso limite configurato per lo storico.

Il P28 include la personalizzazione del logo durante l’avvio del MAIN. Il pannello offre **Avvio → Testo all’avvio** e il modulo nativo gestisce il frame del logo. Il P29 corregge l’orientamento del testo, che nel P28 era capovolto. Aggiunge in `cm.conf` le voci per tasti e BLF e riduce lo storico alle sole posizioni configurate.

Il P31 aggiunge la rubrica Yeastar. Il convertitore salva in un file privato le fonti della rubrica del profilo D785 (server, base e credenziali LDAP dell’interno, rubrica personale Snom). Il servizio residente legge LDAP e la rubrica personale e scrive il file della rubrica di sistema, che il gestore chiamate ricarica su un messaggio interno. Il P30 aveva la stessa funzione, ma la sua build MIPS32r2 si collegava a LDAP sulla porta 0. Il P31 è compilato per MIPS32r1 e sul 5210S ha caricato i contatti.

Il P32 aggiunge al pannello il riavvio normale e il riavvio nel menu di installazione. All’avvio `ggsvca_ipp` legge `keyinfo` dall’ambiente: `6` apre il menu di setup (S/W Aggiorna, rete), `5`, `517`, `518` e `-1234` portano a modalità di collaudo di fabbrica, da non usare. Il segno `/configs/smt-admin-web/boot-setup-once` viene cancellato prima di lanciare l’interfaccia, quindi un nuovo avvio torna normale.

## Diagnosi e profili locali da P23

Il 5210S P21 riceveva l’XML Yeastar ma la configurazione locale non aveva la sezione proxy che il convertitore pretendeva. P23 aggiorna i campi supportati e registra individualmente quelli mancanti. Una credenziale mai impostata rimane vuota. I tipi tasto non traducibili lasciano la configurazione della posizione.

Lo storico persistente mostra il tentativo PnP, il link ricevuto, la conversione, la password SIP del profilo e il risultato della registrazione. Il pannello autenticato permette di caricare l’XML ricevuto, salvare una copia locale e applicarla una volta. Controlla **Yeastar → Log provisioning** dopo l’applicazione. [Procedura per il pannello](../../../docs/samsung-smt-p18/LEGGIMI.md#leggere-lo-storico-e-modificare-il-profilo-xml)

Da P25 lo storico registra gli ultimi eventi entro 50 KiB e usa un tetto più basso quando lo spazio libero scende sotto la soglia richiesta dalla riserva di 32 KiB. La rotazione protegge lo storico durante il salvataggio, il pannello visualizza 30 eventi per pagina e l’accesso amministrativo permette il download.

## Pannello, telecomando e Action URL

- Il web mostra il MAC reale e separa la lettura pubblica dalle modifiche autenticate. Il backup XML può contenere credenziali SIP. Ora, lingua, rubrica di sistema e profili tasti sono gestiti con i file del pannello e i formati del telefono. Verifica i tasti nativi in `aom_0.conf` dopo una modifica.
- L’agente nativo del telecomando usa la porta TCP `8077` e le credenziali web. Il saluto identifica il modello. La GUI Windows sceglie il layout, dà priorità ai comandi e legge display, tasti e nomi associati. LED e rotella dipendono dal modello. Per prove ripetibili confronta l’LCD reale con **Menu**, **Log** e **Informazioni rete**, quindi restituisci il controllo al selettore fisico.
- P21 usa un servizio nativo che osserva SIP UDP locale sulla porta `5060`. Legge i 22 URL dal file persistente e usa il `wget` del BusyBox di fabbrica per consegnare gli HTTP GET IPv4. La cattura raw è necessaria sul kernel di banco per vedere anche la `180 Ringing` in uscita. Il pannello gestisce il primo accesso quando `actions.conf` è assente.
- Per un Shelly usa **Inizio squillo** e **Fine squillo**. Il 5220S ha consegnato i callback su risposta e su annullamento senza risposta. **Chiamata terminata / agganciata** arriva alla fine della chiamata o del tentativo. Occupato SIP `486/600`, attesa e ripresa sono stati provati con un flusso SIP isolato. Il relais fisico resta da collaudare.

## Ricostruzione, installazione e diagnosi

1. Identifica modello, revisione, MAC e versione avviata. Associa il pacchetto di base e salva la configurazione fuori dai file destinati al rilascio.
2. Usa `ricostruisci-p3.py` con l’ABI MIPS LE, gli ELF di aggancio del modello e la base Samsung corrispondente. Mantieni i controlli su hash, indirizzi, header e layout. Il MAIN integra i payload. Il manifest mantiene `BOOT Upgrade=N`.
3. Verifica riestrazione del filesystem, dimensioni, checksum RFU e versione. Installa prima su un apparecchio raggiungibile. Registra modello, versione dopo il riavvio e stato SIP effettivo. Il firmware P32 da usare e i relativi esiti sono nella [guida del rilascio](../../../docs/samsung-smt-p18/LEGGIMI.md#firmware-e-modelli).
4. Se l’apparecchio smette di rispondere, cerca il MAC in DHCP e ARP e confronta l’IP dal display. Verifica separatamente rete, pannello, servizio TCP del telecomando e registrazione SIP. Se necessario, ripristina un MAIN del modello esatto tramite il percorso di aggiornamento Samsung. Evita un reset prima di aver verificato il backup e il canale di aggiornamento disponibile.
5. Se arriva un profilo ma l’interno resta offline, verifica conversione, porta, trasporto e identità di registrazione. Se il display funziona dall’app e mostra «Collegamento al Server», controlla SIP e provisioning. Se la sirena non risponde, parti da un ricevitore HTTP di prova e controlla sia accensione sia spegnimento.

Registra sempre il tipo di evidenza. Un firmware ricostruito, una console simulata, un flusso SIP isolato e una prova fisica dimostrano aspetti diversi.
