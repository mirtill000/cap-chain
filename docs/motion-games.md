# Giochi con il sensore di movimento

Dodici giochi, uno alla volta, ognuno con prototipo, simulatore, grafica e suoni, test, misure in `docs/size.md` e commit.
**Soste per la prova sul dispositivo:** dopo i moduli condivisi e dopo i giochi 1, 4, 8, 9 e 12. A ogni prova si chiede un
giudizio su sensibilità, ritardo, leggibilità e divertimento, e si corregge prima di proseguire.
Fermarsi anche se il firmware supera l'85% della partizione o un gioco resta sotto i 30 fps.

| # | Gioco | Stato |
|---|---|---|
| - | Moduli condivisi e Motion Test | compilato e visto nel simulatore |
| 1 | Safe Cracker | da fare |
| 2 | Gyro Pong | da fare |
| 3 | Lighthouse | da fare |
| 4 | Tea Time | da fare |
| 5 | Sand Art | da fare |
| 6 | Tiny Planet | da fare |
| 7 | Gone Fishing | da fare |
| 8 | Moon Lander | da fare |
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
  nuovo flusso si scrive con Safe Cracker, senza cambiare quello esistente.
- Nei giochi di volo: opzione per invertire il beccheggio (`motion::loadInvertedPitch`).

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
