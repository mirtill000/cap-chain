# Sveglia affidabile, versione 0.22.0

L'utente ha riferito che la sveglia non aveva suonato. La causa non è accertata: nel simulatore suonava, a dispositivo acceso.
Queste correzioni coprono i casi possibili trovati nel codice. Stato: "Ok la sveglia funziona" riferito dall'utente
dopo la 0.22.0, senza dettagli: accensione da spento, volume a zero e "Missed alarm" non confermati uno per uno. Schermate in `docs/ui/alarm/`.

- **Accensione da spento:** `Hal::setWakeTimer()` programma il timer del chip di alimentazione (M5PM1, azione "power on") 20
  secondi dopo la prossima sveglia, riprogrammato ogni minuto. Da acceso non scade mai: a quell'ora punta già alla seguente.
- **Sveglie passate da spento:** la prossima è salvata in NVS (`alarm_next`). All'accensione, entro 15 minuti suona; dopo è
  persa. Una sveglia "Once" persa si spegne.
- **"Missed alarm":** sulla dashboard al posto della data, anche dopo tre volte senza risposta. Lo toglie il tasto rosso, con
  Menu selezionato, o l'apertura di Alarm & Timer.
- **Salvataggio:** uscire dall'editor col tasto rosso salva le modifiche, ma non una cancellazione non confermata. In alto si
  legge per qualche secondo quando suonerà.
- **Volume:** la sveglia suona almeno al 40%, poi torna quello scelto. Il timer usa il volume normale.
- **Schermo:** dopo 5 minuti senza tasti anche dashboard e menu si attenuano e si spengono, col tempo di Settings, Display,
  "Screen Off". Con "Never" resta il comportamento originale. Il primo tasto riaccende soltanto. Night Clock resta accesa.

Risveglio dolce, scosse, livello e promemoria sulle note, dalla 0.24.0: `docs/phase-11.md`.

Rinvii di più sveglie, timer e registrazioni, dalla 0.28.0: `docs/review-0.28.0.md`.

## Limiti

- Il manuale dell'M5PM1 dice che il timer può accendere da spento, ma anche che lo spegnimento ne cancella la configurazione.
  Solo la prova chiarisce se vale per il doppio clic sul tasto rosso.
- Con la batteria scarica il dispositivo non si accende. A schermo spento il processore resta acceso: la durata non è misurata.
- Lo spegnimento durante i 5 minuti in più, o mentre suona, li perde senza avviso. Il timer non riaccende il dispositivo.

## Prove sul dispositivo

| Cosa fare | Esito atteso |
|---|---|
| Sveglia fra 3 minuti, dispositivo acceso | suona all'ora giusta |
| Sveglia fra 3 minuti, staccare l'USB, spegnere col doppio clic | si accende entro mezzo minuto dall'ora e suona |
| Come sopra, con l'USB collegato | come sopra |
| Volume a zero, sveglia | suona; dopo, il volume è di nuovo zero |
| Sveglia fra 2 minuti, spegnere; se non si accende da solo, accendere dopo 20 minuti | "Missed alarm" |
| Dashboard ferma per 8 minuti | schermo spento; il primo tasto lo riaccende e basta |

Se non si accende da solo, il log all'avvio (`HAL-PWR: turned on by`) dice che cosa ha acceso il dispositivo.
