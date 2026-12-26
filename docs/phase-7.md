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
