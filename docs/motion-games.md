# Giochi con il sensore di movimento

Dodici giochi, uno alla volta, ognuno con prototipo, simulatore, grafica e suoni, test, misure in `docs/size.md` e commit.
**Soste per la prova sul dispositivo:** dopo i moduli condivisi e dopo i giochi 1, 4, 8, 9 e 12. A ogni prova si chiede un
giudizio su sensibilità, ritardo, leggibilità e divertimento, e si corregge prima di proseguire.
Fermarsi anche se il firmware supera l'85% della partizione o un gioco resta sotto i 30 fps.

| # | Gioco | Stato |
|---|---|---|
| - | Moduli condivisi e Motion Test | provato sul dispositivo: "funziona benissimo" riferito dall'utente, senza misure |
| 1 | Safe Cracker | provato sul dispositivo: "funziona bene" riferito dall'utente, senza fps né dettagli |
| 2 | Gyro Pong | provato sul dispositivo: "Tutto ok. Perfetto", senza dettagli né fps |
| 3 | Lighthouse | provato sul dispositivo: "Tutto ok. Perfetto", senza dettagli né fps |
| 4 | Tea Time | provato sul dispositivo: "Tutto ok. Perfetto", senza dettagli né fps |
| 5 | Sand Art | compilato e visto nel simulatore |
| 6 | Tiny Planet | compilato e visto nel simulatore |
| 7 | Gone Fishing | compilato e visto nel simulatore |
| 8 | Moon Lander | compilato e visto nel simulatore |
| 9 | Final Approach | da fare |
| 10 | Paper Pilot | da fare |
| 11 | Sky Glider | da fare |
| 12 | Mail Plane | da fare |

## Regole dei dodici giochi

- Flusso: titolo con record, istruzione animata di una riga, calibrazione, partita, risultato, "Again".
- OK azione, PREV/NEXT secondari, tasto rosso Home. OK tenuto 1 s mette in pausa; in Moon Lander e Gone Fishing la pausa
  è PREV+NEXT. Partite da 1 a 3 minuti, record in NVS solo a fine partita.
- Logica a passo fisso di 60 Hz, separata dal disegno, senza LVGL, M5GFX o HAL, con test in `tests/`. Nessuna
  allocazione durante la partita. Obiettivo 30 fps misurati sul dispositivo.
- Il motore di Snake e degli altri giochi (`common/game`) ha passi di 10 ms e la pausa con OK: per i dodici giochi il
  nuovo flusso è in `common/motion_game`, scritto con Safe Cracker, senza cambiare quello esistente.
- Nei giochi di volo: opzione per invertire il beccheggio (`motion::loadInvertedPitch`).

## Come si aggiunge un gioco

Una classe `motion_game::MotionGame` (`start`, `step` a 60 Hz, `draw`, `drawHint`) e un'app `motion_game::MotionGameApp`,
come in `app_safe_cracker`. Titolo, istruzione, calibrazione, pausa, risultato, record e fps sono comuni. Le regole stanno
in un file senza LVGL, M5GFX o HAL, provato in `tests/`.

- La memoria si prende nel costruttore del gioco. Le parti ferme si disegnano una volta in uno sprite e si copiano.
- `Controls::ok` arriva alla pressione, `okTapped` al rilascio: usare il secondo se la pausa con OK tenuto non deve
  contare come azione. Con `GameInfo::pauseWithArrows` la pausa è
  PREV+NEXT e OK si può tenere premuto.
- Un gioco senza punti lascia vuoto `recordKey` e mette in `caption` la riga sotto il titolo. Con `resting()` lascia
  spegnere lo schermo quando non succede nulla.
- `titlePages()` e `drawTitlePage()` aggiungono pagine accanto al titolo, con PREV/NEXT. `save()` arriva a fine partita e
  alla chiusura: è il posto per altri dati in NVS.
- Dopo un'interruzione, come una sveglia, il gioco va in pausa da solo.
- `motion_game/random.h`: numeri casuali ripetibili per le regole e i loro test.
- `motion_game/drawing`: scritte, sprite, punti su un cerchio e il dispositivo che gira, per le istruzioni.
- Per ruotare uno sprite usare `common/rotated_picture`: `pushRotateZoomWithAA` di M5GFX sbaglia nel simulatore.

## 1. Safe Cracker

Il dispositivo è la manopola: il quadrante gira con lui, mentre il segno, il numero e le spie restano dritti.

- Tre numeri in sensi alternati, indicati dalla freccia e dai puntini. Il clic è più acuto vicino al numero, e solo nel
  senso giusto. Le barre e l'anello dorato dicono la stessa cosa, per giocare senza audio.
- OK conferma il numero. Uno sbaglio o girare troppo in fretta alza l'allarme sul bordo; pieno, la partita finisce.
- Partita di 150 secondi. Ogni cassaforte vale 100 punti per il suo numero d'ordine, più fino a 100 se l'allarme è basso.
- Ogni cassaforte è più difficile: meno tolleranza (da 9 a 4,5 gradi), allarme più sensibile (da 100 a 50 gradi al
  secondo), indizio più vicino. I numeri stanno entro 108 gradi dalla posizione dritta; fra due casseforti si torna lì.

## 2. Gyro Pong

La racchetta è ferma in basso sullo schermo e si muove girando il dispositivo. Il campo gira al contrario, quindi chi
gioca lo vede fermo.

- La parete chiude i 148 gradi in alto. La pallina parte dal centro e alterna racchetta e parete, così arriva sempre entro
  100 gradi dal basso e mai più lontano di quanto si possa girare in tempo.
- Il lato della racchetta che colpisce cambia la direzione: serve a mirare alla stella. Colpo 10 punti, stella 30.
- Tre palline, al massimo 180 secondi. A ogni colpo la pallina accelera del 3,5% (da 125 a 380 pixel al secondo) e la
  racchetta si stringe (da 50 a 28 gradi); una pallina persa la rallenta.
- Per i primi sei colpi un punto chiaro sul bordo mostra dove arriverà.

## 3. Lighthouse

Il faro è al centro e la sua luce punta sempre verso l'alto dello schermo. Mare, costa e barche restano fermi per chi
gioca, che gira il dispositivo per puntare la luce.

- Fascio stretto (18 gradi): arriva in fondo al mare e accende una barca in 0,45 s. Fascio largo (60 gradi): arriva a due
  terzi, impiega 0,8 s, ma prende i convogli di tre barche vicine. OK li alterna, al rilascio.
- Le barche arrivano entro 100 gradi dall'alto. L'anello dorato mostra quanta luce hanno visto; senza luce si svuota in 6
  secondi. Il battello va più piano ma vuole il doppio della luce, e si annuncia con la sirena.
- Barca 10 punti, battello 20, più fino a 10 se è ancora lontana dagli scogli. Tre naufragi o 120 secondi.
- In 95 secondi le barche passano da 8 a 19 pixel al secondo e da una ogni 4 secondi a una ogni 1,7.

## 4. Tea Time

La tazza scivola su un sentiero inclinando il dispositivo. Il tè è una molla smorzata mossa dai cambi di velocità della
tazza: a velocità costante sta fermo, agli scatti si piega e oltre il bordo si versa.

- Con la tazza piena basta poco; più tè si perde, più il bordo è alto. Anche gli urti contro il bordo del sentiero
  muovono il tè.
- All'arrivo si guadagna la percentuale di tè rimasta, da 1 a 100, e parte una nuova tazza. La tazza vuota non vale nulla.
- 120 secondi in tutto; durante la consegna il tempo si ferma. Il sentiero diventa più lungo, più stretto e più curvo
  fino all'ottava tazza.
- Chi gioca piano arriva a circa 700 punti, chi corre senza cura a quasi zero: misurato con i giocatori simulati di
  `tests/tea_rules_test.cpp`.

## 5. Sand Art

Un riquadro di 120 x 120 celle in cui cade sabbia di otto colori. Non ci sono punti né fine.

- La sabbia segue la gravità vera, non l'inclinazione calibrata: girando il dispositivo cade verso il basso della stanza,
  e il getto parte dal lato più alto. In piano la sabbia resta ferma e la scritta "Stand it up" lo spiega.
- OK apre e chiude il getto, al rilascio. PREV e NEXT cambiano colore e mostrano la tavolozza per 1,4 secondi. OK tenuto
  un secondo mette in pausa.
- Un colpo di polso cancella tutto. Serve più forza che negli altri giochi (420 gradi al secondo), perché per guidare la
  sabbia si gira spesso il dispositivo.
- Il disegno non si salva. Quando la sabbia è ferma lo schermo può spegnersi.

## 6. Tiny Planet

Il pianeta resta al centro e attira ciò che è più piccolo di lui; crescendo, tutto il resto sembra rimpicciolire.

- I mondi piccoli sorridono, quelli grandi hanno il bordo scuro e la faccia arrabbiata: la differenza non è solo nel
  colore. Un urto con uno grande toglie il 10% del raggio, poi il pianeta lampeggia e per poco non può essere colpito.
- OK attira con forza per un secondo ciò che è vicino. Il cerchio in alto a sinistra è pieno quando si può rifare.
- 120 secondi; finisce prima se il pianeta diventa troppo piccolo. Il punteggio è il diametro in chilometri.
- Giocatori simulati (`tests/planet_rules_test.cpp`): fermo 100 km, attento 2350, attento e con OK 3820.

## 7. Gone Fishing

- Un colpo di polso lancia: più è forte, più la lenza va lontano (da 7 a 24 metri) e più i pesci sono grandi e forti.
- Il galleggiante si muove piano per finta; quando abbocca affonda, con un suono e un punto esclamativo. Un altro colpo di
  polso, entro 0,8-1,4 secondi, aggancia il pesce. Muoversi prima lo fa scappare.
- OK tenuto recupera la lenza. Quando il pesce tira bisogna lasciare: la barra della tensione e il suono salgono, e in
  cima la lenza si rompe.
- Otto pesci inventati, da 10 a 150 punti più fino alla metà per la misura. L'album, con la misura più grande di ognuno, è
  accanto al titolo (NEXT) e sta in NVS (`fish_album`), scritto solo se cambia.
- 140 secondi, fermi mentre si guarda la cattura. PREV+NEXT insieme mettono in pausa.
- Giocatori simulati: lanci corti 250 punti, lunghi 770; chi non lascia mai OK, quasi zero.

## 8. Moon Lander

- L'inclinazione gira il modulo, OK tenuto accende il motore. Il terreno è nuovo a ogni discesa, largo due schermi, e la
  vista segue il modulo; le frecce ai lati indicano le piazzole fuori dallo schermo.
- Tre piazzole: più sono strette, più valgono (x1, x2, x3). Le spie "Speed" e "Angle", con segno di spunta o croce, dicono
  se in quel momento l'atterraggio riuscirebbe (30 pixel al secondo, 14 gradi).
- Punti per dolcezza, assetto, centro della piazzola e carburante rimasto. Dopo uno schianto si legge il motivo.
- Tre moduli, 130 secondi, fermi mentre si legge il risultato. In sei atterraggi crescono gravità e velocità iniziale e
  cala il carburante. PREV+NEXT insieme mettono in pausa.

## Moduli condivisi

| Modulo | Contenuto |
|---|---|
| `common/motion/motion_input` | inclinazione, angolo e velocità di rotazione, colpo di polso, calibrazione |
| `common/motion/motion_sensor` | legge il sensore, applica la rotazione dello schermo e la sensibilità salvata |
| `common/motion/axis_check` | controllo guidato di assi, segni e unità |
| `common/flight/flight_model` | velocità, quota, rollio, beccheggio, vento, stallo e flap facoltativi |
| `common/flight/camera`, `flight_view` | vista pseudo-3D a colori pieni |
| `common/particles` | particelle in numero fisso |
| `audio::play_effect` | suoni sintetizzati con glissando e rumore, al massimo 6 insieme |

- Assi, visti sullo schermo: x a destra, y in basso, z verso chi guarda. L'accelerazione è in g e punta verso il lato più
  alto; la rotazione è in gradi al secondo con la regola della mano destra, quindi in senso orario z è negativa.
- La sensibilità cambia inclinazione e colpo di polso, mai l'angolo di rotazione, che resta quello reale.
- L'angolo si azzera con `resetAngle()` a ogni round. In piano può derivare; oltre circa 30 gradi dal piano la gravità
  corregge gli errori.
- Con il dispositivo in verticale, girarlo attorno all'asse verticale non cambia la gravità: destra e sinistra si comandano
  ruotandolo come un volante.
- Il debugger web del simulatore invia il giroscopio con segni opposti a quelli del firmware. Da correggere quando il
  controllo sul dispositivo avrà confermato i segni.
- Marble Maze e 2048 ora seguono la rotazione dello schermo scelta in Settings.

## Test sul computer

```bash
cmake -S tests -B tests/build && cmake --build tests/build -j && ctest --test-dir tests/build --output-on-failure
```

## Prova 1: Motion Test (Tools)

PREV/NEXT cambiano pagina. In alto a destra ci sono i fotogrammi al secondo.

| Pagina | Cosa fare | Esito atteso |
|---|---|---|
| Tilt | tenere fermo, OK, inclinare | la pallina va verso il lato basso; torna al centro |
| Turn | OK, girare di 90 gradi in piano e tornare; lasciare fermo un minuto; ripetere in verticale | 90 e poi 0, con pochi gradi di errore |
| Flick | dieci colpi di polso avanti e indietro | dieci conteggi, direzione giusta, nessuno in più |
| Flight | pilotare per un minuto | almeno 30 fps, comandi nel verso giusto |
| Check | seguire le quattro istruzioni | "All good" |
| Values | lasciare fermo sul tavolo | z vicino a 1.00, il resto vicino a 0 |
| Sensitivity | provare i tre livelli | scegliere quello preferito |

Ripetere Tilt e Check con la rotazione dello schermo a 90 gradi. Dal log: righe `Motion Test` e `HAL-MEMORY`.

## Prova 2: Safe Cracker (Games)

| Cosa fare | Esito atteso |
|---|---|
| Aprire tre casseforti, in piano e poi in verticale | il segno resta in alto nella stanza, il numero sotto è quello scelto |
| Girare piano e poi in fretta | clic distinti; l'allarme sale solo in fretta |
| Giocare con il volume a zero | barre e anello dorato bastano |
| Tenere OK un secondo | pausa, senza tentativo sbagliato; accanto ci sono gli fps, almeno 30 |
| Finire una partita e riaprire | record salvato |

Giudizio richiesto su sensibilità, ritardo, leggibilità e divertimento. In particolare: 100 gradi al secondo sono pochi o
troppi per l'allarme? I numeri si leggono mentre si gira?

## Prova 3: dopo Tea Time

Annotare gli fps di ogni gioco: OK tenuto un secondo li mostra nella pausa.

| Gioco | Cosa fare | Esito atteso |
|---|---|---|
| Gyro Pong | girare durante la partita | parete e stella restano ferme rispetto alla stanza |
| Gyro Pong | seguire la pallina e colpire coi due lati | si arriva in tempo, la direzione cambia |
| Lighthouse | puntare una barca lontana, poi un convoglio col fascio largo | la luce va dove ci si aspetta, OK cambia subito |
| Lighthouse | girare molto a sinistra e a destra | le barche ai lati si raggiungono senza fatica |
| Tea Time | inclinare piano in ogni direzione | la tazza va verso il lato più basso |
| Tea Time | inclinare di scatto | il tè si versa dal lato opposto allo scatto |

## Prova 4: dopo Moon Lander

Annotare gli fps di ogni gioco: OK tenuto un secondo in Sand Art e Tiny Planet, PREV+NEXT insieme in Gone Fishing e Moon
Lander.

| Gioco | Cosa fare | Esito atteso |
|---|---|---|
| Sand Art | versare tenendo il dispositivo in verticale, poi girarlo su ogni lato | la sabbia cade sempre verso il basso vero |
| Sand Art | riempire metà schermo e girare in fretta | fluido, almeno 30 fps, il disegno non si cancella da solo |
| Sand Art | colpo di polso deciso | si cancella al primo tentativo |
| Tiny Planet | inclinare in ogni direzione, usare OK | il pianeta va dove si inclina; piccoli e grandi si distinguono subito |
| Gone Fishing | lanciare piano e forte | la distanza cambia |
| Gone Fishing | aspettare, agganciare, recuperare | il gesto non parte da solo durante l'attesa; il suono dell'abbocco si sente |
| Gone Fishing | uscire e riaprire, NEXT sul titolo | l'album ricorda i pesci |
| Moon Lander | atterrare su x1 e poi su x3 | l'inclinazione è precisa, le frecce aiutano, le spie si leggono |
| Tutti | mettere in pausa coi tasti indicati | nessuna azione involontaria |

Giudizio richiesto per ognuno su sensibilità, ritardo, leggibilità e divertimento.
