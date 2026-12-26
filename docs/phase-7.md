# Fase 7

Funzioni B, senza Home (MQTT / Home Assistant) e senza il gruppo Tools, come chiesto dall'utente.
Criteri scritti prima del codice. "Simulatore" indica schermate e test sul computer; "Dispositivo" ciò che solo
la prova fisica può confermare.

| Funzione | Simulatore | Dispositivo |
|---|---|---|
| Bricks | La pallina non esce né attraversa i mattoni in 1 milione di passi; ogni livello si può finire | 30 fps dal log |
| Sequence | Sequenza ripetuta giusta: si allunga di uno; tasto sbagliato: fine | Tre note distinte, tasti corrispondenti |
| 2048 | Somma delle tessere conservata, una sola fusione per tessera, fine solo senza mosse | Una inclinazione, una mossa; verso giusto |
| Wi-Fi Channels | Il canale consigliato è il meno occupato fra 1, 6 e 11 | Confronto con Wi-Fi Scan |
| Wi-Fi Signal | Grafico dell'ultimo minuto; senza rete un messaggio chiaro | Il valore cala allontanandosi |
| Wi-Fi Guard | Access point nuovo segnalato e poi approvabile; nessun corpo di pacchetto letto per i deauth | 10 minuti senza riavvii; nessun allarme in condizioni normali |
| BLE Finder | Livello e suono seguono la potenza; dispositivo perso segnalato | Il livello sale avvicinandosi |
| BLE Trackers | Riconosce i formati documentati, ignora gli altri, regge pacchetti alterati | Un tracker reale lontano dal proprietario |
| LAN Devices | Conferma al primo uso di ogni rete; solo la sottorete collegata, al massimo 254 indirizzi | Trova router e telefono |
| Remotes, file `.ir` | Parsed uguali al codificatore di v4l-utils; raw esportato e reimportato identico; file alterati senza errori | Un file importato comanda un apparecchio; un file esportato si apre su Flipper Zero |
| Voice Memos | WAV IMA ADPCM letto da libsndfile; invio ricevuto intero da un server locale | 5 minuti senza buchi, dal log |
| Remote | Mappa dei report valida; una pressione, un comando | Abbinamento e comandi con un telefono e un computer |

## Esito

Tutto compilato e visto nel simulatore, in `docs/ui/phase7/`. Nulla è stato provato sul dispositivo: la colonna
"Dispositivo" qui sopra è l'elenco delle prove da fare. Il simulatore non prova radio, IR, microfono e memoria.

Verifiche sul computer, senza errori:

- Giochi: 1 milione di passi di Bricks, 20 partite di Sequence, 405 mila mosse di 2048.
- Nove protocolli `.ir` uguali al codificatore di `ir-ctl` (v4l-utils); Samsung32 manca in `ir-ctl` ed è stato provato
  solo con la propria decodifica. 3000 segnali raw esportati e reimportati identici; caricamento e scaricamento dalla
  pagina con Chromium, con un server di prova al posto di quello del dispositivo.
- Memo decodificato da libsndfile in campioni identici ai nostri; file ricevuto intero da un server locale, inviato dal
  codice del simulatore. Il codice di invio del firmware è diverso ed è solo compilato.
- Risposte mDNS costruite con `dnslib`; pacchetti e file alterati a caso con ASAN e UBSAN per mDNS e tracker.

## Scelte e limiti

- **Wi-Fi Guard** ascolta ogni canale per una piccola parte del tempo: conta un campione dei frame di disconnessione, e la
  soglia di 10 al minuto è una stima. Del pacchetto legge solo il primo byte dell'intestazione. Gli access point fidati
  si scelgono a mano; quelli nuovi con lo stesso nome fanno scattare l'avviso anche quando sono legittimi (mesh).
- **BLE Trackers** riconosce Find My, Find Hub, SmartTag, Tile e il formato comune DULT. Indica il proprietario vicino o
  lontano solo dove il formato lo dice; i tracker cambiano indirizzo e possono ricomparire come nuovi.
- **LAN Devices** chiede conferma una volta per ogni nome di rete e guarda al massimo 254 indirizzi della sottorete.
- **Remote** si abbina senza codice: accetta un dispositivo nuovo solo se non ce n'è nessuno o dopo "Pair new". Invia
  solo i tasti multimediali, le frecce e F5. Le chiavi restano in NVS, non cifrate; "Forget all" le cancella.
- **Voice Memos** registra in memoria e salva alla fine: togliere l'alimentazione durante la registrazione la perde.
  L'invio è in chiaro e solo verso indirizzi IPv4 privati. IR Copy e Recorder restano invariate.
- Le quattro app Bluetooth e quelle Wi-Fi non funzionano mai insieme. Se la memoria interna non basta compare
  "Not enough memory": le soglie in `main/hal/hal_ble.cpp` vanno corrette con i valori del log.
