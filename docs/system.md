# Avvio e salvaschermo

Versione 0.19.0, richiesti dall'utente. Stato: compilato e visto nel simulatore; da provare sul dispositivo.

## Schermata di avvio

- `common/splash`: un capitano che galleggia, il nome "Capitano" e la versione vera (`PROJECT_VER`). Sostituisce il logo
  originale. Le onde si muovono mentre lo schermo si accende.
- Usa gli stessi colori del launcher. Durante lo spostamento dei dati dalla vecchia partizione la barra è nella parte bassa.
- Nel simulatore si vede con `CHAIN_CAPTAIN_SIMU_SPLASH=4` (secondi).

## Aquarium

- `common/screensaver/effects/aquarium.*` (vita, senza display né sensore, provata da `tests/aquarium_test.cpp`) e
  `aquarium_screensaver.*` (disegno e sensore).
- L'acqua resta in piano comunque si giri il dispositivo, anche sottosopra. Sul tavolo il giroscopio la tiene ferma mentre il
  dispositivo ruota, poi torna dritta piano.
- Girando in fretta si formano le onde; scuotendolo i cinque pesci scappano. Un granchio cammina sul fondo.
- Il movimento non chiude il salvaschermo: lo fa un tasto, come prima.
- È il salvaschermo iniziale. La scelta ora è nella chiave NVS `saver`: chi aggiorna passa una volta all'acquario, tranne chi
  aveva scelto "Off". Gli altri salvaschermo restano in Settings, Display.

## Prove sul dispositivo

| Cosa fare | Esito atteso |
|---|---|
| Accendere | capitano, onde fluide, versione 0.19.0, poi la dashboard |
| Aspettare 30 secondi sulla dashboard | parte l'acquario |
| Inclinare e capovolgere | l'acqua resta in piano, dalla parte giusta |
| Girarlo sul tavolo, poi scuoterlo | l'acqua resta indietro; onde e pesci che scappano |
| Ripetere con lo schermo ruotato in Settings | come sopra |
| Premere un tasto | torna la dashboard, senza aprire nulla |
