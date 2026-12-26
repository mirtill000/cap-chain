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
