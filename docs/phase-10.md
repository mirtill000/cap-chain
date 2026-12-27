# Dodici evolutive, versione 0.20.0

Scelte dall'utente fra le proposte di `docs/ideas.md`. Stato di tutte: compilate e viste nel simulatore; da provare sul
dispositivo. Schermate in `docs/ui/phase10/`. L'uso del LED, a parte Light, è solo proposto: sezione LED di `docs/ideas.md`.

## Tools

- **Stopwatch**: OK avvia e ferma, NEXT segna un giro, PREV azzera da fermo. Fino a 50 giri, il più veloce in verde e il più
  lento in rosso. Continua a contare mentre si usano altre app, non dopo lo spegnimento.
- **Light**: PREV/NEXT scelgono fra sette colori, OK passa a SOS e ritorno. Schermo alla massima luminosità, che all'uscita
  torna quella di prima, e LED dello stesso colore, spento all'uscita.
- **Tuner**: nota più vicina, scarto e frequenza; verde entro 5 centesimi di semitono. PREV/NEXT scelgono lo strumento
  (ogni nota, chitarra, basso, ukulele, violino), OK il La fra 440, 441, 442 e 432 Hz.
- **Spectrum**: 22 bande da 60 Hz a 10 kHz e la frequenza più forte. PREV/NEXT mostrano l'onda, OK ferma l'immagine.
- **IMU Bubble Level**: NEXT apre il goniometro, PREV torna alla livella, OK sceglie lo zero. Misura l'angolo fra due
  posizioni qualunque, ma non una rotazione sul piano di un tavolo, che la gravità non fa vedere. La livella originale e il
  suo gioco nascosto restano.

Tuner e Spectrum usano `Hal::recentSound()`, accanto a `startSoundMeter()`: gli ultimi 2048 campioni, mai salvati. Lo
speaker è spento finché sono aperte, e una sveglia le chiude per suonare.

## Daily

- **Night Clock**: cifre rosse su nero e prossima sveglia. PREV/NEXT scelgono fra cinque luminosità, da 1 a 30%; OK accende
  una luce calda per 30 secondi. Le cifre si spostano ogni minuto. Una sveglia suona con la luminosità normale, poi torna la
  notte. Lo schermo resta acceso: va tenuto in carica.

## Games

- **Trophies**: una medaglia per ogni gioco con record, anche con i record già salvati. OK apre il gioco e poi si torna qui.
- **Daily Challenge**: dipende solo dalla data, quindi è uguale su tutti i dispositivi. Diciotto giochi in ordine mescolato
  prima di ripeterne uno, tre giorni facili, tre medi e uno difficile. Vale qualunque partita di quel gioco, anche aperta dalla
  cartella. Saltare un giorno azzera la serie.
- **Flight School**: dodici lezioni con Paper Pilot, Sky Glider, Mail Plane e Final Approach, da passare in ordine; ogni
  quattro un brevetto (Student pilot, Pilot, Captain). Contano le partite nuove, non i vecchi record.
- **Beat Tap**: 32 battute create ogni volta, da 96 a 120 al minuto. "Perfect" entro 50 ms, "Good" entro 120. La barra scende a
  ogni errore. Massimo 10000 punti. Non ha pausa: OK è uno dei tre tasti.
- **Tiny Planet**: il gioco è identico (`planet_rules` non è cambiato). Accanto al titolo, con NEXT, ci sono sei aspetti del
  pianeta, sbloccati dal record: 0, 500, 1000, 1500, 2200 e 3000 km. Lune e anelli non si toccano con niente.
- **Gone Fishing e Aquarium**: le specie pescate vivono nel salvaschermo, più grandi quanto più lo era la preda. Con meno di
  cinque specie il resto sono i pesci di prima.

Soglie di medaglie, sfide e lezioni sono in `common/scores/scores.h`. Vengono dai giocatori simulati dei test, tranne quelle
di Snake, Marble Maze, Reflex, Bricks, Sequence, 2048 e Safe Cracker, stimate: da correggere giocando. `scores::gameEnded()` è
chiamata alla fine di ogni partita; `launcher::openNext()` permette a un'app di aprirne un'altra.

## Test

- `sound_test`: 912 suoni da 41 Hz a 1 kHz, con rumore e fondamentale debole: errore massimo 2,3 centesimi. Nessuna nota nel
  silenzio o nel rumore. Frequenza di Spectrum entro 6 Hz.
- `scores_test`: 3000 giri di sfide senza ripetizioni e la serie di giorni. `tools_test`: cronometro anche quando il contatore
  del dispositivo riparte, SOS, angoli.
- `beat_rules_test`: chi non gioca perde dopo 12 s; errori fino a 100 ms danno 6200 punti, fino a 70 ms 8100, fino a 30 ms 10000.

## Prove sul dispositivo

| Cosa fare | Esito atteso |
|---|---|
| Stopwatch: avviare, tre giri, uscire e rientrare | continua a contare |
| Light: ogni colore, SOS, uscire | LED e schermo dello stesso colore; all'uscita LED spento e luminosità di prima |
| Tuner: una corda già accordata con un altro accordatore | verde, scarto entro 5 centesimi; nel log `slowest search`, meglio sotto 40 ms |
| Spectrum: fischiare salendo | la banda più alta si sposta a destra |
| Bubble Level, NEXT, OK, poi girare di 90° | 90 gradi circa |
| Night Clock al buio | si legge senza abbagliare; una sveglia suona e si vede bene |
| Pescare qualcosa, poi aspettare il salvaschermo | il pesce è nell'acquario |
| Tiny Planet, NEXT | gli aspetti sbloccati dal record; il gioco è quello di prima |
| Beat Tap | le note arrivano a tempo con la musica: dire se il suono è in ritardo |
| Trophies, Daily Challenge, Flight School | OK apre il gioco, il tasto rosso riporta qui, l'obiettivo raggiunto viene segnato |
