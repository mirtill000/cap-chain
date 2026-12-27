# Avvio e salvaschermo

Versione 0.19.0, richiesti dall'utente. Stato: compilato e visto nel simulatore; da provare sul dispositivo.

## Schermata di avvio

- `common/splash`: una pagina del menu, con la stessa tessera, la barra col nome "Capitano" e la versione vera
  (`PROJECT_VER`) al posto dell'ora. Nella tessera un timone gira e si ferma. Dalla 0.24.1, al posto del capitano della
  0.19.0. Segue Night Mode. Durante lo spostamento dei dati dalla vecchia partizione la barra è nella parte bassa.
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

Dalla 0.24.0 segue l'ora vera, e c'è anche Snow Globe: `docs/phase-11.md`.

### Pesci e luce, versione 0.23.0

Richiesti dall'utente. Compilato e visto nel simulatore, da provare sul dispositivo. Schermate in `docs/ui/aquarium/`.

- `effects/fish_picture.*`: cinque sagome (pagliaccio, velo, angelo, tetra, palla) con pinne, ventre chiaro, disegni e occhi. I
  pesci di Gone Fishing le riusano con i propri colori, baffi, luna e corona.
- `common/gfx/polygon.*` riempie poligoni con i bordi sfumati e posizioni non intere: M5GFX le arrotonda al pixel e i pesci
  piccoli tremavano. Provato da `tests/polygon_test.cpp`. Al massimo 32 punti, perché sta nello stack.
- Con qualunque salvaschermo del launcher la luce scende poco per volta, dai 30 secondi ai 5 minuti senza tasti, fino al 10%;
  poi lo schermo si spegne come scelto in "Screen Off". Con "Never" resta al 10%. Un tasto o una sveglia ridanno subito la luce
  normale. Tutta la luce passa da `common/screen_off`: `fade()` ed `endFade()`.

### Acqua, versione 0.27.0

Richiesta dall'utente. Compilato e visto nel simulatore, da provare sul dispositivo. Schermate `waves`, `splash` e `corner` in
`docs/ui/aquarium/`.

- `effects/water.*`: la superficie è la somma di 20 onde stazionarie della vasca, ognuna con la frequenza vera per la sua
  lunghezza e la profondità dell'acqua. Rimbalzano sui vetri, si smorzano (le corte prima) e non cambiano mai la quantità
  d'acqua. Il passo è la soluzione esatta: resta stabile anche con fotogrammi lenti.
- La superficie si dispone di traverso a tutto ciò che tira, gravità e mano: spostando il dispositivo l'acqua sale dalla
  parte opposta e poi dondola circa ogni 1,1 secondi. Il livello cambia con l'inclinazione, per avere sempre la stessa acqua.
- La corrente sotto la superficie trascina pesci, bolle e alghe, meno verso il fondo. Le onde forti lanciano gocce, che
  ricadendo fanno cerchi; li fanno anche le bolle che arrivano su e i pesci che scappano vicino alla superficie.
- `effects/water_picture.*` disegna l'acqua pixel per pixel, con il bordo sfumato: prima le onde piccole andavano a scatti.
- `tests/aquarium_test.cpp`: quantità d'acqua costante, livello contato sui pixel a ogni angolo, periodo, smorzamento,
  stesso risultato con passi corti o lunghi, vetri e fondo che non lasciano passare, scosse estreme.

Prove sul dispositivo: inclinare piano, spostare di lato e fermarsi, scuotere, girare in piano sul tavolo; guardare se
l'acqua parte dalla parte giusta, se è fluida e se si calma in pochi secondi.

### Scosse, versione 0.28.0

L'utente ha riferito che scuotendo molto i pesci scomparivano. Misurato nel modello: non uscivano dallo schermo, ma tutto
ruotava di scatto e ogni pesce saltava in media di 22-28 pixel a fotogramma, fino a 93, troppo per seguirlo con gli occhi.
Causa probabile, da confermare sul dispositivo. Compilato e visto nel simulatore; schermate `shaken` e `rays`.

- L'acqua resta ferma mentre il dispositivo gira piano, ma se lo si scuote il vetro la trascina: il salto scende a circa 2
  pixel, mai oltre 16. Le rotazioni continue si seguono come prima.
- I pesci sono portati dalla corrente con un po' d'inerzia, si inclinano e si raddrizzano, nuotano a spinte e planate. Se
  spaventati si raccolgono al centro senza coprirsi; un'onda che scende li spinge giù invece di spostarli di colpo.
- Le onde forti lasciano schiuma sotto la superficie, le scosse sollevano la sabbia, che poi si riposa, e il granchio si ferma.
- Di giorno tre raggi di luce scendono dalla parte del sole.

## Menu

Versione 0.21.0, richiesto dall'utente. Schermate in `docs/ui/menu/`. Il menu principale e il contenuto delle cartelle restano
quelli scelti dall'utente.

- Ordine: Games comincia da Daily Challenge e Trophies, poi giochi di movimento, di volo, di ritmo e coi tasti, passatempi. In
  Tools prima l'uso di ogni giorno, in fondo I2C Scan, Motion Test e Update. In Daily Pomodoro viene prima di Night Clock e in
  Lab Wi-Fi Signal prima di Wi-Fi Channels.
- Nomi: Bubble Level (era IMU Bubble Level), Pomodoro (Pomodoro Timer), BLE Remote (Remote), Universal Remote (Universal), QR
  Codes (QR). `app_launcher/shortcut.cpp` riconosce i vecchi nomi nella scelta salvata della dashboard: chi rinomina un'app
  aggiunga una riga. I nomi dei giochi non vanno cambiati: li usano medaglie, sfide e lezioni.
- Ogni cartella si riapre dove era stata lasciata, fino allo spegnimento.
- I pallini sono al massimo 13 e scorrono: con 24 giochi uscivano dallo schermo. Uno più piccolo dice che c'è altro.

## Prove sul dispositivo

| Cosa fare | Esito atteso |
|---|---|
| Accendere | capitano, onde fluide, versione 0.19.0, poi la dashboard |
| Aspettare 30 secondi sulla dashboard | parte l'acquario; pesci nitidi, movimento fluido |
| Aspettare 5 minuti | la luce scende senza scatti visibili; un tasto la ridà subito |
| Inclinare e capovolgere | l'acqua resta in piano, dalla parte giusta |
| Girarlo sul tavolo, poi scuoterlo | l'acqua resta indietro; onde e pesci che scappano |
| Ripetere con lo schermo ruotato in Settings | come sopra |
| Games: uscire a metà e rientrare | si riapre sullo stesso gioco; i pallini restano nello schermo |
| Premere un tasto | torna la dashboard, senza aprire nulla |
