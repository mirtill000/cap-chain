# Universal

Telecomando universale, in Daily. Riprende il funzionamento di quello del firmware Unleashed per Flipper Zero con la
grafica di Capitano: invia uno dopo l'altro tutti i codici noti di un pulsante finché l'apparecchio risponde.

## Uso

1. La prima volta **OK** scarica i codici (906 kB, serve il Wi-Fi). Poi funziona senza rete.
2. Scegliere il tipo di apparecchio, il pulsante e puntare il dispositivo. PREV/NEXT scorrono, OK invia.
3. **OK appena l'apparecchio risponde.** La risposta può riferirsi a uno dei codici appena passati: PREV/NEXT ne inviano
   uno alla volta per trovare quello giusto.
4. Ancora OK: **Save** lo salva in un telecomando di Remotes, nuovo o esistente; **Send again** lo ripete;
   **Continue** riprende dal codice seguente.

Il tasto rosso torna indietro di un passo e ferma l'invio.

| Tipo | Codici | Sequenza più lunga |
|---|---|---|
| TVs | 613 | Power, 295 codici, circa 1 minuto |
| Audio | 851 | Power, 151, circa 30 s |
| Projectors | 302 | Power, 138, circa 30 s |
| Fans | 419 | Power, 115, circa 35 s |
| Air con | 182 | Cool min, 33, circa 10 s |
| LED lights | 488 | Light +, 81, circa 20 s |

Le durate sono calcolate dai codici, non misurate. Gli apparecchi comandati via radio o Bluetooth non rispondono.

## Database e licenza

- I codici sono del firmware Unleashed, con licenza GPL-3.0. Non stanno in questo repository né nel firmware: il
  dispositivo li scarica da `github.com/DarkFlippers/unleashed-firmware`, alla revisione fissa `151f938`, e li tiene in
  `irdb/`. Dimensione e somma di controllo sono in `catalog.h`: un file rovinato viene eliminato e riscaricato.
- Il codice di Capitano è scritto da zero; quello di Unleashed è servito solo da confronto.
- Tre codici (Power e Timer di Fans, On di LED lights) sono registrazioni sfasate nel database: esclusi.

Per aggiornare il database: nuova revisione in `SourceUrl`, poi dimensione e FNV-1a a 32 bit di ogni file.

## Verifiche

- I 1739 codici "parsed" del database sono stati confrontati con il codificatore di Unleashed: durate, portante e
  ripetizioni uguali entro 1 µs. Tutti i 2855 codici rispettano i limiti del trasmettitore (1024 impulsi).
- Il confronto ha corretto anche Remotes: RC6 non è più ripetuto come un segnale Sony, RC5X usa il secondo bit di avvio
  giusto, Samsung32 ha gli stessi tempi del Flipper. Aggiunti Kaseikyo, Pioneer e RCA; test in
  `tests/ir_protocol_test.cpp`. I segnali RC5X importati prima vanno importati di nuovo.
- I sei file sono stati scaricati dagli indirizzi veri, dal computer di sviluppo, e coincidono con le somme.

| Prova sul dispositivo | Stato |
|---|---|
| Scaricare i codici | da fare |
| TV: trovare Power, salvarlo e usarlo da Remotes | da fare |
| Volume o Mute su un secondo apparecchio | da fare |
| Condizionatore: Off (codici lunghi) | da fare |
| Tasto rosso durante l'invio, poi riaprire | da fare |

Simulatore: `CHAIN_CAPTAIN_SIMU_IRDB` è la cartella con i file originali. Screenshot in `docs/ui/universal/`.
