# Revisione del codice, 0.11.1

Riletto tutto il codice aggiunto all'originale (HAL, moduli comuni, app). Nessuna funzione nuova.

## Errori corretti

| Dove | Che cosa succedeva | Ora | Prova |
|---|---|---|---|
| Voice Memos | Se il microfono smetteva di rispondere durante una registrazione, si perdeva tutto e compariva "Too short" | Il suono registrato fino a quel momento viene salvato, con un avviso | Simulatore, `CHAIN_CAPTAIN_SIMU_MEMO=broken` |
| Weather | "Change city" durante il primo aggiornamento, poi tasto rosso: schermata senza previsione né messaggio per 15 minuti | La previsione viene chiesta di nuovo | Simulatore |
| Simulatore | Chiusura con errore di memoria quando Update riavvia | Si chiude senza distruggere oggetti ancora in uso | Prove casuali |

## Prove casuali

Il simulatore è stato compilato con i controlli del compilatore su memoria e valori (`address,undefined`) e sulla
concorrenza (`thread`). Un programma ha premuto tasti a caso in ogni app, con Wi-Fi che va e viene, movimento a caso,
risposte mancanti e memorie salvate vecchie o danneggiate.

- Memoria e valori: aperte tutte le app. Nessun errore, tolti quello della chiusura (sopra) e gli accessi non allineati di
  M5GFX, che non è codice nostro. I test in `tests/` passano con gli stessi controlli.
- Concorrenza: nessun conflitto nel nostro codice nelle app che usano task separati (Remotes, Universal, Weather, QR, Voice
  Memos, I2C Scan). Wi-Fi Channels, Signal, Guard e le app BLE di ricerca non sono state aperte con questo controllo.
- `clang-tidy` sulle app aggiunte: nessun errore vero.

Il simulatore ha un HAL proprio: `main/hal/` è stato solo riletto e compilato. Radio, IR, microfono e memoria restano da
provare sul dispositivo. Per ripetere: `tools/simu_monkey.py`.

## Limiti accettati

- Remote: se il telefono non riceve, l'invio di un tasto può fermare lo schermo fino a 0,2 s.
- Remotes: il tasto rosso premuto mentre salva un file va ripetuto.
- Una partita lasciata col tasto rosso non aggiorna il record: è voluto.
- NVS: circa 20 KB utili, divisi fra tutte le app. Se è piena le app dicono "Not saved"; Weather perde solo l'ultima
  previsione salvata.

## Proposte, da approvare

1. Prima release firmata su GitHub: finché non esiste, Update non trova nulla. Serve la chiave generata dall'utente.
2. Schermo attenuato e poi spento anche dentro le app: ora il salvaschermo c'è solo nel launcher e in Settings.
3. Un riquadro della dashboard a scelta, per esempio una macro di Remotes con un solo tasto.
4. Meteo aggiornato dalla dashboard, su richiesta o quando il Wi-Fi è già acceso.
5. Copia e ripristino di telecomandi, reti e record da una pagina web locale (le password restano sul dispositivo).
6. Sveglia e timer.
7. 2048 che riprende la partita lasciata a metà.
8. LAN Devices che segnala gli apparecchi mai visti prima su una rete.
9. Versione di Capitano in About, ora solo in Update.
