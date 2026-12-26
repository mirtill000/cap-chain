# Fasi 4, 5 e 6

Stato: compilato e visto nel simulatore; **da provare sul dispositivo**.

## Lab: Wi-Fi Scan e BLE Scan

- Ascoltano soltanto, senza trasmettere né collegarsi. OK apre il dettaglio con la potenza in tempo reale.
- Con l'ascolto passivo molti dispositivi BLE non dicono il nome: compaiono come "No name" con la fine dell'indirizzo.
- Il Bluetooth si accende solo aprendo BLE Scan, dopo aver liberato il driver Wi-Fi, e solo se restano almeno 60 KB di RAM
  interna libera con un blocco da 16 KB. Altrimenti appare "Not enough memory". Le due soglie sono stime prudenti, da
  correggere con i valori del log (`HAL-BLE-SCAN: before / started / stopped`).
- Il codice radio gira dalla flash: la RAM interna libera prima del framebuffer passa da 179849 a 193617 byte (misura del
  linker con BLE Scan, prima dei giochi), nonostante il Bluetooth. Il Wi-Fi può essere un po' più lento.

## Games: Snake, Marble Maze, Reflex

- Motore comune in `main/apps/common/game/`: passi fissi di 10 ms, pausa con OK, risultato e record in NVS.
- Snake: PREV gira a sinistra, NEXT a destra. Marble Maze: l'inclinazione all'inizio della partita vale come orizzontale;
  ogni labirinto risolto aggiunge 12 s. Reflex: media di cinque prove, vince il tempo più basso.
- Alla chiusura il log riporta fotogrammi al secondo e fotogramma più lento, per la prova dei 30 fps.

## Daily: Weather

- Il luogo si scrive con i tre tasti e si sceglie dall'elenco. OK apre Refresh e Change city.
- Usa Open-Meteo in HTTPS, senza chiavi: riceve il nome cercato e poi le coordinate della città, con due decimali.
- Il Wi-Fi si accende solo per l'aggiornamento. Senza rete mostra l'ultima previsione con la sua ora, o "No connection".

## Daily: QR

- Wi-Fi ospiti, contatto e link. OK mostra un QR con l'indirizzo di una pagina da aprire col telefono sulla stessa rete.
- La pagina esiste solo mentre "Scan to edit" è sullo schermo, a un indirizzo casuale ogni volta. Viaggia in HTTP sulla
  rete locale: usarla su una rete fidata. La password salvata non vi compare mai.
- I testi restano in NVS, non cifrati, come le reti Wi-Fi salvate dal firmware originale.
