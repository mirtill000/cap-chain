# Fase 8

Funzioni C, più due richieste dell'utente: Chain IoT nascosta dal menu e una dashboard come prima schermata.
Criteri scritti prima del codice. "Simulatore" indica schermate e test sul computer; "Dispositivo" ciò che solo la prova
fisica può confermare.

| Funzione | Simulatore | Dispositivo |
|---|---|---|
| Pet | Il tempo passa anche ad app chiusa; orologio spostato indietro o di anni: nessun valore fuori scala; stato salvato e riletto uguale | Lo ritrova il giorno dopo, più affamato |
| LAN Ports | Conferma propria al primo uso di ogni rete; solo indirizzi della sottorete collegata; nessun dato inviato | Trova la porta 80 del router |
| IR Analyzer | Ogni protocollo di `ir_protocol` riconosciuto con lo stesso indirizzo e comando, anche con tempi spostati del 10% (3% fra NEC e Pioneer, che differiscono solo nella velocità); segnali a caso mai scambiati per noti | Un telecomando vero dà lo stesso risultato a ogni pressione |
| Noise | Raddoppiare l'ampiezza vale 6 dB; la componente continua non conta | Il valore sale parlando e torna circa a 0 in silenzio |
| I2C Scan | Trovato, vuoto e linea bloccata hanno messaggi diversi | Un'unità Grove compare col suo indirizzo |
| Dashboard | È la prima schermata; meteo vecchio mai mostrato come attuale; ogni voce del menu ancora raggiungibile | Leggibile, tasti chiari |

## Esito

Tutto compilato e visto nel simulatore, versione 0.11.0; schermate in `docs/ui/phase8/` e `docs/ui/dashboard/`. Nulla è
stato provato sul dispositivo: la colonna "Dispositivo" qui sopra è l'elenco delle prove da fare. Il simulatore non prova
microfono, IR, porta Grove e rete: lì i dati sono inventati.

Verifiche sul computer, in `tests/`:

- Pet: ore, giorni, orologio indietro e avanti di anni, testi salvati danneggiati.
- IR Analyzer: 13 protocolli, 1000 messaggi a caso ciascuno, con i tempi alterati come fa un ricevitore; 200 mila segnali a
  caso, nessuno scambiato per un messaggio.
- Noise: confronto con valori calcolati a mano.

## Pet e il movimento, versione 0.27.0

Richiesto dall'utente. Compilato e visto nel simulatore, da provare sul dispositivo. Schermate in `docs/ui/pet/`. Le regole
sono in `app_pet/pet_body.*`, senza display né sensore, provate da `tests/pet_test.cpp`. La posizione tenuta all'apertura vale
come piano. Senza sensore si gioca come prima, coi tasti.

| Movimento | Effetto |
|---|---|
| Inclinare a destra o a sinistra | si sporge e guarda in basso, oltre un certo punto scivola fino al bordo; in piano torna al suo posto |
| Inclinare durante Play | rotola la palla: il cucciolo la insegue e la calcia lontano per 12 secondi. Ogni presa dà 2 punti di Fun, fino a 20. OK finisce prima |
| Cullare, da un lato all'altro circa ogni secondo | dopo cinque oscillazioni si addormenta, se Rest è sotto 85; altrimenti "Not sleepy". L'uovo si scalda a ogni oscillazione |
| Scuotere o girare in fretta in piano | gli gira la testa per tre secondi, senza danni; se dorme si sveglia |

Prove sul dispositivo: verso dell'inclinazione, scivolata non troppo facile, cullarlo senza sbagliare, scuoterlo; che non gli
giri la testa giocando normalmente.

## Dashboard

- È la prima schermata, dentro il launcher. PREV/NEXT scelgono fra Menu, Weather e Pet, OK apre, e la barra in basso dice
  che cosa. Nel menu il tasto rosso torna alla dashboard (prima tornava alla prima voce); un'app chiusa torna da dove è
  stata aperta.
- Non usa mai la rete: mostra l'ultima previsione salvata da Weather. La temperatura attuale compare solo per due ore; poi
  massima e minima del giorno, finché la previsione lo copre (tre giorni); poi "Update".
- Al posto dell'ora piccola, nella barra di stato, c'è la data.

## Chain IoT

Nascosta con la 0.11.0 e tolta con la 0.16.0 per fare spazio, insieme ai moduli Chain, all'invio a EzData e a MQTT, che si
comandavano solo da lì. Il codice è nella storia: l'ultimo commit che lo contiene è `e322145`. Vedi `docs/optimization.md`.

## Scelte e limiti

- **Pet** vive con l'orologio, anche ad app chiusa. Non si ammala e non muore; dopo sette giorni di assenza non peggiora.
- Dalla 0.26.0 LAN Ports riconosce anche i servizi: `docs/lan-ports.md`. Quanto segue descrive la 0.11.0.
- **LAN Ports** apre e chiude una connessione TCP verso 28 porte comuni di un solo dispositivo, scelto fra quelli trovati, e
  non invia dati. L'HAL rifiuta gli indirizzi fuori dalla sottorete. Il consenso è separato da quello di LAN Devices. Il nome
  accanto alla porta è il servizio abituale, non quello riconosciuto.
- **IR Analyzer** dà un nome solo se il messaggio, codificato di nuovo, ridà lo stesso segnale. NEC e Pioneer differiscono
  solo nella velocità, di circa un decimo. La portante non si può misurare e non è mostrata.
- **Noise** mostra dB rispetto a un momento scelto con OK: il microfono non è calibrato, quindi niente valori assoluti. Il
  suono non viene conservato.
- **I2C Scan** usa la porta Grove: filo giallo G6, bianco G7, 5 V da PMG0 di M5PM1, secondo
  <https://docs.m5stack.com/en/chain/Chain_Captain> e `hal_chain.cpp` dell'originale. SDA è sul giallo per convenzione; se non risponde
  nessuno prova anche al contrario. Non dà i 5 V quando il dispositivo è alimentato dalle porte. Il nome del componente è
  un'ipotesi: molti usano lo stesso indirizzo.
