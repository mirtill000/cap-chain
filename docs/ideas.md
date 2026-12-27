# Proposte

Presentate all'utente dopo la 0.18.0. Niente è deciso: si fa solo ciò che sceglie. (E) evolutiva, (N) app nuova.
Fatte nella 0.20.0: Night Clock, Stopwatch, Tuner, Spectrum, Light, il goniometro e in Games 1, 2, 3, 4, 9 e 10
(`docs/phase-10.md`).

## Daily

1. (N) Agenda: i prossimi impegni da un calendario ICS, anche sulla dashboard.
2. (N) Lists: spesa e cose da fare, scritte dal telefono e spuntate coi tasti.
3. (N) Habits: abitudini del giorno, con la serie di giorni riusciti.
4. (N) Countdown: giorni che mancano a compleanni, viaggi e scadenze.
5. (N) Sun & Moon: alba, tramonto e fase lunare, senza rete.
6. (N) Breathe: respirazione guidata, con un cerchio che si allarga.
7. (N) World Clock: l'ora in altre città.
8. (N) Night Clock: orologio a luce minima, da comodino.
9. (E) Weather: pioggia ora per ora e avviso "ombrello" sulla dashboard.
10. (E) Alarm & Timer: sveglie diverse per giorno e snooze capovolgendo il dispositivo.

## Lab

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

## Tools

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

## Games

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
