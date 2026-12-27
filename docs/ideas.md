# Proposte

Niente è deciso: si fa solo ciò che l'utente sceglie. (E) evolutiva, (N) app nuova.

## Seconda serie, dopo la 0.23.0

Le sigle servono a scegliere: D Daily, L Lab, T Tools, G Games, S sistema.

- D1 (N) Morning: fermata la sveglia, una pagina con meteo, impegni e promemoria.
- **Fatta, 0.24.0.** D2 (E) Alarm: risveglio graduale, con luce e volume che crescono.
- **Fatta, 0.24.0.** D3 (E) Alarm: per spegnerla bisogna scuoterlo o tenerlo in piano.
- D4 (N) Sleep Sounds: pioggia, onde e vento generati, con spegnimento a tempo.
- D5 (N) Medicine: promemoria con conferma e storico.
- D6 (N) Flashcards: carte caricate dal telefono, ripetute quando si stanno dimenticando.
- D7 (N) Air: qualità dell'aria e pollini, da Open-Meteo.
- D8 (N) Mood: umore del giorno con un tasto e grafico del mese.
- D9 (N) Water: bicchieri d'acqua e promemoria.
- D10 (E) Pomodoro: storico della settimana e obiettivo del giorno.
- L1 (N) Wi-Fi Log: segnale e cadute della propria rete per ore, in un grafico.
- L2 (N) Speed Test: velocità di Internet e tempi di risposta.
- L3 (E) Remotes: gli stessi pulsanti su una pagina del telefono, e Capitano invia l'infrarosso.
- L4 (E) BLE Remote: Presenter, slide con timer e avviso negli ultimi minuti.
- L5 (E) BLE Remote: scatto della fotocamera con conto alla rovescia.
- **Fatta, 0.24.0.** L6 (N) Beacon Reader: spiega che cosa trasmettono i beacon BLE vicini.
- L7 (N) Who's Home: avvisa quando il proprio telefono entra o esce dalla rete.
- L8 (N) Web Buttons: pulsanti che chiamano un indirizzo della rete locale.
- L9 (N) IR Link: due Capitano si scambiano record e testi brevi con l'infrarosso.
- L10 (E) Wi-Fi Guard: storico degli avvisi con data e ora.
- T1 (N) Battery: consumo nel tempo e autonomia stimata.
- T2 (N) Turntable: velocità del giradischi col giroscopio, 33 e 45 giri.
- T3 (N) Steps: contapassi con obiettivo.
- **Fatta, 0.24.0.** T4 (N) Motion Guard: suona se qualcuno sposta il dispositivo.
- T5 (N) Sound Alert: avvisa quando un rumore supera una soglia.
- T6 (N) Tone: generatore di suoni e prova degli altoparlanti.
- T7 (N) Morse: testo in suono e luce, ed esercizi coi tasti.
- T8 (N) Intervals: timer per allenamenti, lavoro e riposo.
- T9 (N) Converter: misure, temperature e valute.
- T10 (N) Jump: altezza del salto dal tempo in volo.
- G1 (N) Space Patrol: astronave inclinata contro ondate di invasori.
- **Fatta, 0.24.0.** G2 (N) Ski Slalom: discesa fra le porte, inclinando.
- G3 (N) Tower: blocchi da impilare al momento giusto; la torre oscilla col dispositivo.
- G4 (N) Bee Garden: un'ape raccoglie polline e fa fiorire il giardino.
- G5 (N) Minefield: campo minato coi tasti.
- G6 (N) Picture Cross: disegni nascosti da scoprire coi numeri.
- G7 (N) Sea Battle: battaglia navale fra due Capitano con l'infrarosso.
- G8 (E) Marble Maze: labirinti sempre nuovi e livelli difficili.
- G9 (E) Giochi di volo: il fantasma del proprio volo migliore.
- G10 (E) Pet: cresce coi passi, ha oggetti e piccoli giochi.
- **Fatta, 0.24.0.** S1 (E) Risparmio: processore a riposo a schermo spento, per durare di più.
- S2 (E) LED per gli avvisi, con luminosità e silenzio di notte (vedi sotto).
- **Fatta, 0.24.0.** S3 (E) Dashboard: più riquadri, da scegliere e scorrere.
- **Fatta, 0.24.0.** S4 (E) Favorites: le app preferite in una cartella propria.
- S5 (E) Gesti: a faccia in giù tace o rimanda la sveglia.
- **Fatta, 0.24.0.** S6 (E) Night mode: colori scuri e luce più bassa di sera.
- **Fatta, 0.24.0.** S7 (E) Aquarium: giorno, tramonto e notte con l'ora vera.
- S8 (E) Aquarium: decorazioni da sbloccare coi trofei.
- **Fatta, 0.24.0.** S9 (N) Salvaschermo Snow Globe: palla di neve da scuotere.
- **Fatta, 0.24.0.** S10 (E) Quick Notes: promemoria a un orario su una nota vocale.

Limiti: L9 e G7 richiedono due dispositivi. L2, T9 (valute) e D7 richiedono Internet. S1 e T10 dipendono da prove sul
dispositivo. T5 e D3 tengono occupati microfono o sensore. L'hardware non ha GPS né bussola.

## Prima serie, dopo la 0.18.0

Fatte nella 0.20.0: Night Clock, Stopwatch, Tuner, Spectrum, Light, il goniometro e in Games 1, 2, 3, 4, 9 e 10
(`docs/phase-10.md`).

### Daily

1. (N) Agenda: i prossimi impegni da un calendario ICS, anche sulla dashboard.
2. (N) Lists: spesa e cose da fare, scritte dal telefono e spuntate coi tasti.  **Fatta, 0.25.0.**
3. (N) Habits: abitudini del giorno, con la serie di giorni riusciti.
4. (N) Countdown: giorni che mancano a compleanni, viaggi e scadenze.
5. (N) Sun & Moon: alba, tramonto e fase lunare, senza rete.
6. (N) Breathe: respirazione guidata, con un cerchio che si allarga.
7. (N) World Clock: l'ora in altre città.
8. (N) Night Clock: orologio a luce minima, da comodino.
9. (E) Weather: pioggia ora per ora e avviso "ombrello" sulla dashboard.
10. (E) Alarm & Timer: sveglie diverse per giorno e snooze capovolgendo il dispositivo.

### Lab

1. (N) Sensors: temperatura e umidità dai termometri BLE BTHome vicini, solo in ascolto.
2. (E) Universal: climatizzatori con temperatura, modo e ventola.
3. (E) Remotes: gesti, per esempio colpo a destra per il canale successivo.
4. (E) Remote BLE: puntatore ad aria col giroscopio.
5. (E) Remotes: macro a un orario.
6. (N) Signal Walk: grafico del segnale Wi-Fi mentre si cammina per casa, stanza per stanza.
7. (N) Net Check: gateway, DNS, Internet e tempi di risposta, con la causa probabile del guasto.
8. (E) LAN Devices: nomi scelti dall'utente e ultima volta visti.
9. (E) BLE Finder: suono sempre più rapido avvicinandosi.
10. (E) IR Analyzer: confronto fra due segnali.

### Tools

1. (N) Backup: segnali, note, record e impostazioni su telefono, e ritorno.
2. (N) Stopwatch: cronometro con giri.
3. (N) Tuner: accordatore per strumenti.
4. (N) Metronome: suono, luce e battito dato coi tasti.
5. (N) Spectrum: frequenze del suono in tempo reale.
6. (N) Light: torcia con schermo e LED, colori e SOS.
7. (N) Vibration: ampiezza e frequenza delle vibrazioni, per esempio della lavatrice.
8. (N) Grove Sensors: lettura delle unità M5Stack trovate da I2C Scan.
9. (N) Counter: contatore a più voci.
10. (E) Bubble Level: goniometro, con angolo relativo a uno zero scelto.

### Games

1. (E) Gone Fishing e Aquarium: i pesci pescati vivono nel salvaschermo.
2. (E) Tiny Planet: lune, anelli e pianeti da sbloccare.
3. (N) Trophies: medaglie e record di tutti i giochi in un posto.
4. (N) Daily Challenge: un gioco al giorno, uguale per tutti, con serie di giorni.
5. (N) Captain's Voyage: barca a vela fra isole, vento da sfruttare.
6. (N) Deep Dive: sottomarino al buio, col sonar.
7. (N) Mini Golf: si inclina per mirare, colpo di polso per tirare.
8. (N) Pinball: PREV/NEXT per le palette, scossa per spingere.
9. (N) Beat Tap: ritmo coi tre tasti.
10. (E) Flight School: i quattro giochi di volo in una carriera con brevetti.

## LED

Oggi si accende solo nella prova di Settings e in Light. È un solo LED a colori, comandato via I2C: va bene per colori fissi e
lampi, non per effetti molto rapidi. Proposte, da scegliere:

1. Avvisi: batteria scarica, carica completa, sveglia o timer che suona, promemoria perso.
2. Pomodoro: un colore per il lavoro e uno per la pausa, per vederlo da lontano.
3. Telecomandi e macro: lampo verde a segnale inviato, rosso se fallisce.
4. Registrazione: rosso fisso finché il microfono registra.
5. Wi-Fi Guard: rosso quando trova qualcosa. BLE Finder: lampeggia più in fretta avvicinandosi.
6. Tuner: rosso, giallo e verde mentre ci si avvicina alla nota.
7. Giochi: a tempo in Beat Tap, lampo a medaglie e record.
8. Meteo: azzurro al mattino se serve l'ombrello.
9. Night Clock: luce di cortesia rossa e fioca al posto dello schermo.
10. Settings: acceso o spento, luminosità e silenzio di notte. Serve prima di tutte le altre.
