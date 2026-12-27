# Dodici evolutive, versione 0.24.0

Scelte dall'utente fra le proposte di `docs/ideas.md` (sigle fra parentesi). Stato di tutte: compilate e viste nel
simulatore; da provare sul dispositivo. Schermate in `docs/ui/phase11/`.

## Sistema

- **Power Save (S1)**: con lo schermo spento, a batteria, il processore dorme a fette di 90 ms (`Hal::rest()`,
  `main/hal/hal_rest.cpp`). Fra una fetta e l'altra girano sveglie e app. I tre tasti lo svegliano subito, il tasto rosso
  entro una fetta. Non dorme con l'USB collegata, un suono, il microfono, Wi-Fi o Bluetooth accesi, infrarossi attivi o un
  lavoro in corso. Si spegne in Settings, Display, Power Save. Il launcher e Motion Guard restituiscono il driver Wi-Fi, che
  altrimenti impedirebbe il riposo. Durante il sonno ESP-IDF scollega i pin: quelli di I2C, schermo, audio e infrarossi sono
  esclusi. Al risveglio il log riporta `HAL-REST: rested for ...`.
- **Night Mode (S6)**: in Settings, Display. Colori scuri per dashboard, menu e Settings e luce più bassa ovunque.
- **Dashboard (S3)**: fino a sei riquadri, da scegliere in Settings e scorrere con PREV/NEXT.
- **Favorites (S4)**: cartella del menu dopo Quick Notes, da riempire in Settings, Device, Favorites; vuota lo ricorda.
- **Aquarium (S7)**: alba, giorno, tramonto e notte con l'ora del dispositivo.
- **Snow Globe (S9)**: salvaschermo nuovo, si scuote e la neve ricade.

## Daily e Quick Notes

- **Alarm & Timer (D2, D3)**: pagina "Waking up". Dolce: luce e volume crescono in 60 secondi. Per spegnere: tasto, 16 scosse,
  oppure in piano per 8 secondi dopo averlo alzato. "Try it" la prova subito. Se il sensore non dà dati si spegne con un tasto.
- **Quick Notes (S10)**: OK durante l'ascolto apre il promemoria, a un'ora e nei giorni scelti; all'ora suona la nota.

## App nuove

- **Beacon Reader (L6)**, in Lab: iBeacon, AltBeacon ed Eddystone vicini, che cosa trasmettono e distanza indicativa. Ascolta
  soltanto.
- **Motion Guard (T4)**, in Tools: cinque secondi per posarlo, poi sirena per 30 secondi se qualcuno lo sposta. Per fermare si
  tiene OK due secondi. Il doppio clic del tasto rosso lo spegne comunque.
- **Ski Slalom (G2)**, in Games: 80 porte, tre errori, alberi da evitare. In avanti si accelera, indietro si frena. Bonus
  all'arrivo per errori rimasti e tempo.

## Prove sul dispositivo

| Cosa | Come | Riuscita se |
|---|---|---|
| Power Save, risveglio | USB staccato, schermo spento in un'app, poi ciascun tasto | si riaccende, immagine corretta, suoni normali |
| Power Save, sveglia | sveglia fra 5 minuti, schermo spento | suona all'ora giusta |
| Power Save, durata | una notte a batteria con Power Save, una senza, Screen Off allo stesso valore | con Power Save cala meno |
| Sveglia dolce e scosse | "Try it" con Gentle e Shake, poi Level | luce e volume crescono, si ferma solo col compito |
| Promemoria | nota, OK in ascolto, fra due minuti | suona la nota |
| Motion Guard | posarlo, attendere, spostarlo piano | suona; non suona da solo in 10 minuti |
| Beacon Reader | vicino a un beacon o a un telefono che lo simula | tipo e dati corretti |
| Ski Slalom | tre discese | almeno 30 fps, verso dell'inclinazione naturale |
| Night Mode, Aquarium | di sera | colori leggibili, luce adatta |
