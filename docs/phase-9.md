# Evolutive della 0.12.0

Scelte dall'utente fra le proposte di `docs/review-0.11.1.md`. I criteri sono scritti prima del codice.

| Funzione | Criterio nel simulatore | Da provare sul dispositivo |
|---|---|---|
| Versione di Capitano in Settings, System | la voce "Capitano x.y.z" sotto la versione originale | versione uguale a quella installata |
| 2048 riprende la partita | uscire a metà e riaprire: stessa griglia e punti; dopo "Game over" si ricomincia da zero; testo salvato rovinato = partita nuova | spegnere e riaccendere fra le due aperture |
| LAN Devices segnala i nuovi | prima ricerca: nessun "New"; un apparecchio in più alla ricerca dopo: "New"; alla terza non lo è più | un telefono mai collegato prima |
| Schermo che si spegne nelle app | si attenua a metà del tempo scelto, si spegne alla fine; il primo tasto riaccende soltanto; giochi in corso, registrazioni e misure lo tengono acceso | luminosità vera, consumo |
| Meteo dalla dashboard | fermandosi un secondo su Weather la previsione vecchia si aggiorna; senza rete un messaggio breve; uscendo il Wi-Fi si spegne | rete vera |
| Riquadro a scelta | Settings, Dashboard: Pet, una macro o un'app; OK sulla macro la invia restando lì; macro rinominata o cancellata = riquadro coerente | invio IR vero |
| Sveglia e timer | suona sopra qualunque app, che poi riprende dov'era; "5 min more"; con i giorni scelti; un cambio d'ora non la fa suonare | volume, ora vera |
| Release firmata | `tools/release.py` con comandi finti: si ferma se qualcosa manca e chiede prima di pubblicare | l'utente lo esegue, poi Update |

Tutte le funzioni sono compilate e viste nel simulatore (`docs/ui/phase9/`); nessuna è provata sul dispositivo.

## Come si usano

- **Schermo:** Settings, Display, "Screen Off": da 1 a 10 minuti o Never, all'inizio 2 minuti. In Remote il tasto
  che riaccende lo schermo viene anche inviato.
- **Dashboard:** il riquadro di destra si sceglie in Settings, Dashboard. Fermarsi un secondo su Weather aggiorna la
  previsione, se ha più di 30 minuti.
- **Alarm & Timer** (Daily): fino a 5 sveglie, una volta, ogni giorno, nei feriali o nel fine settimana, e un timer fino a
  99 minuti. Quando suona, OK o il tasto rosso la fermano, le frecce la rimandano di 5 minuti. Senza risposta smette dopo
  2 minuti; la sveglia riprova dopo 5 minuti, tre volte in tutto.
- **2048:** la partita lasciata col tasto rosso si ritrova alla riapertura.
- **LAN Devices:** ricorda fino a 48 apparecchi per rete, su 4 reti. Un telefono con indirizzo privato variabile può
  comparire di nuovo come "New".

## Limiti

- Dalla 0.22.0 la sveglia prova ad accendere il dispositivo: vedi `docs/alarm.md`, anche per volume e schermo. Il timer e i 5 minuti in più si perdono con
  lo spegnimento, le sveglie no.
- Durante una registrazione o l'installazione di un aggiornamento la sveglia aspetta la fine; Noise invece si chiude.
- Se il ritardo supera 10 minuti, o se l'ora
  viene spostata, quella volta la sveglia non suona.
- Il volume del timer è quello di Settings: a zero si vede soltanto. Con il solo muto suona lo stesso, come Pomodoro.

## Controlli

- Firmware compilato con ESP-IDF e con PlatformIO, `dependencies.lock` invariato, 11 test su 11.
- Tasti a caso per circa 70 secondi in 18 prove, con controlli su memoria e valori (`address,undefined`), sveglie che
  scattano e schermo che si spegne: nessun errore, tolti gli accessi non allineati di M5GFX. Il controllo sulla concorrenza
  (`thread`) non è stato ripetuto.
- `tools/release.py` provato con compilazione, `gh` e repository finti: rifiuti, conferme e pubblicazione. Il percorso
  senza `gh`, dalla pagina di GitHub, e una pubblicazione vera non sono provati.
