# Correzioni e consumi, versione 0.28.0

Analisi della 0.27.0 chiesta dall'utente, che ha poi scelto i punti 1-6 e B, C, D, e chiesto un acquario più realistico
(`docs/system.md`). Stato: compilato, provato con test della logica e nel simulatore. Niente è ancora provato sul dispositivo.

## Correzioni

| | Difetto | Ora |
|---|---|---|
| 1 | Con due sveglie rimandate, la seconda cancellava la prima | ognuna suona di nuovo dopo i suoi 5 minuti |
| 2 | Una sveglia rimandata, poi spenta, cambiata o eliminata, suonava lo stesso | il rinvio cade con lei. Una "Once", che si spegne da sola, resta in attesa |
| 3 | Un timer finito durante una registrazione spariva se poi arrivava una sveglia | suonano uno dopo l'altra; vale anche per promemoria e rinvii |
| 4 | Una lettura fallita della batteria mostrava 0% e poteva bloccare Update | resta l'ultimo valore letto |
| 5 | Percentuale proporzionale alla tensione, da 3,3 a 4,2 V | curva tipica di una cella al litio, media su 8 secondi (`main/hal/battery_gauge.h`) |
| 6 | Orologio, sensore di movimento, LED, infrarossi o audio guasti: riavvii senza fine | si accende lo stesso, senza quella funzione; il log dice quale. Alimentazione, tasti e schermo restano indispensabili |

La curva della batteria è quella usuale delle celle al litio, non una misura di questa batteria: a metà carica può indicare
un valore diverso da prima.

## Consumi e memoria

- **Ciclo principale:** dopo mezzo secondo senza immagini nuove, tasti, letture di movimento, suoni, microfono o infrarossi
  il ciclo gira ogni 8 ms invece di 1. `Hal::feedTheDog()`, costanti `IdleAfterMs` e `IdleCycleMs`.
- **Sensore di movimento:** si spegne dopo 3 secondi senza letture (`imuUpdate()` in `main/hal/hal_imu.cpp`). La prima lettura
  lo riaccende e aspetta una volta 70 ms, così nessuna app vede valori vecchi. Motion Guard e la sveglia da scuotere lo
  leggono di continuo e lo tengono acceso.
- **Data e ora in Settings:** le etichette sono scritte dal compilatore e restano nella flash, circa 6 KB di memoria interna in
  meno dopo aver aperto la pagina. Testi identici ai precedenti, confrontati uno per uno.

Non fatti, perché non richiesti: disegno e invio dell'immagine in parallelo, corsa rara alla chiusura del Wi-Fi.

## Test

- `tests/alarm_service_test.cpp`: il servizio vero con orologio, memoria e schermata finti (`tests/alarm_stub/`).
- `tests/battery_gauge_test.cpp`: curva, letture fallite, disturbi.
- `tests/aquarium_test.cpp`: scosse da 3 a 7 al secondo, fino a 90 gradi.

## Prove sul dispositivo

| Cosa fare | Esito atteso |
|---|---|
| Due sveglie a due minuti di distanza, rimandarle entrambe | suonano entrambe dopo 5 minuti |
| Rimandare una sveglia e poi eliminarla | non suona più |
| Dashboard ferma un minuto, poi premere in fretta i tasti | nessuna pressione persa |
| Aprire Bubble Level, Dice, Pomodoro e un gioco dopo un minuto di menu | il movimento risponde subito; nel log `BMI270 off` durante il menu |
| Motion Guard e sveglia "Shake" a schermo spento | funzionano come prima |
| Percentuale della batteria | scende senza salti, mai 0% per un attimo |
| Scuotere forte l'acquario | i pesci restano visibili |
