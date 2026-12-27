# Capitano

Estensione del firmware originale del M5Stack Chain Captain (C160), con la stessa grafica.
Questo file contiene regole, funzioni, fasi e avanzamento: **se una sessione si interrompe, si riparte da qui**.
Con l'utente si parla in italiano; testi dell'interfaccia, codice e commenti sono in inglese come nell'originale.

## Base

- Upstream: <https://github.com/m5stack/M5Chain-Captain-UserDemo> (MIT, V0.2, commit `50260e6`), remote `upstream`.
- Branch di lavoro locale: `capitano`.
- Stack: ESP-IDF v5.5.5, C++, LVGL 9.5.0, M5GFX 0.2.28, Mooncake 2.3.3, smooth_ui_toolkit 2.14.0 (versioni in `repos.json`).
- Hardware: ESP32-S3, 16 MB flash, 8 MB PSRAM, LCD 240x240 senza touch, 3 tasti più tasto rosso, IMU, RTC,
  IR TX/RX, microfono, speaker, 800 mAh.
- Da leggere prima di scrivere codice: `README.md`, `simu/README.md`, `main/assets/README.md`, `main/main.cpp`,
  `main/hal/hal.h` e le app esistenti.

## Avanzamento

Stati: `da fare`, `in corso`, `compilato`, `visto nel simulatore`, `provato sul dispositivo`. Non confonderli mai.

| Fase | Contenuto | Stato | Note |
|---|---|---|---|
| 0 | Simulatore originale | visto nel simulatore | 8 schermate in `docs/ui/original/` |
| 0 | Firmware originale | compilato | 2476912 byte, `dependencies.lock` invariato |
| 0 | Backup 16 MB e `docs/restore.md` | provato sul dispositivo | `Backup OK` riferito dall'utente; SHA-256 non comunicato; ripristino non provato |
| 0 | Flash V0.2 e controllo guidato | provato sul dispositivo | "Funziona tutto" riferito dall'utente |
| 1 | Cartelle nel launcher + Dice | provato sul dispositivo | `docs/ui/phase1/`; "Funziona tutto" riferito dall'utente |
| 2 | Partizioni 16 MB + OTA firmato con rollback | provato sul dispositivo | "Funziona tutto" riferito dall'utente, senza dettagli: aggiornamento da release, "Go back" e heap minimo non confermati; prove QEMU in `docs/update.md` |
| 3 | IR Copy esteso e macro | provato sul dispositivo | app Remotes in Lab, `docs/remotes.md`; "0.4.0 installata e funzionante" riferito dall'utente, senza dettagli sui due apparecchi |
| 4 | Wi-Fi Scan, BLE Scan | compilato e visto nel simulatore | `docs/phases-4-6.md`, `docs/ui/phase4/`; da provare: 20 aperture alternate, heap dal log |
| 5 | Motore giochi, Snake, Marble Maze, Reflex | compilato e visto nel simulatore | `docs/ui/phase5/`; da provare: 30 fps dal log, verso dell'inclinazione |
| 6 | Weather, QR | compilato e visto nel simulatore | `docs/ui/phase6/`; da provare con la rete vera |
| 7 | Funzioni B, senza Home e Tools (richiesta dell'utente) | compilato e visto nel simulatore | `docs/phase-7.md`, `docs/ui/phase7/`; prove da fare nella colonna "Dispositivo" |
| 8 | Funzioni C: LAN Ports, IR Analyzer, Noise, I2C Scan, Pet | compilato e visto nel simulatore | `docs/phase-8.md`, `docs/ui/phase8/`; prove da fare nella colonna "Dispositivo" |
| D | Dashboard come prima schermata, Chain IoT nascosta, poi tolta (richieste dell'utente) | compilato e visto nel simulatore | `docs/phase-8.md`, `docs/ui/dashboard/` |
| M | Dodici giochi col sensore di movimento | moduli condivisi e Motion Test provati sul dispositivo ("funziona benissimo", senza misure); 1 Safe Cracker provato ("funziona bene", senza fps); 2 Gyro Pong, 3 Lighthouse, 4 Tea Time provati ("Tutto ok. Perfetto", senza fps); 5 Sand Art, 6 Tiny Planet, 7 Gone Fishing, 8 Moon Lander, 9 Final Approach, 10 Paper Pilot, 11 Sky Glider, 12 Mail Plane compilati e visti nel simulatore | regole, stato di ogni gioco e soste in `docs/motion-games.md`, `docs/ui/motion/` |
| W | Add network e Saved networks in Settings | compilato e visto nel simulatore | `docs/wifi-networks.md`, `docs/ui/networks/`; collegamento vero da provare |
| 9 | Evolutive 0.12.0: schermo che si spegne nelle app, dashboard a scelta, meteo dalla dashboard, Alarm & Timer, ripresa di 2048, nuovi in LAN Devices, `tools/release.py` | compilato e visto nel simulatore; 0.12.0 installata dall'utente, prove senza dettagli | `docs/phase-9.md`, `docs/ui/phase9/`; la release la pubblica l'utente |
| U | Universal (telecomando universale) in Lab | compilato e visto nel simulatore | `docs/universal.md`, `docs/ui/universal/`; il database GPL si scarica, mai nel repository |
| O | Ottimizzazione 0.16.0: firmware dal 73,0% al 44,6% della partizione | compilato e visto nel simulatore | `docs/optimization.md`; da provare sul dispositivo |
| S | Avvio "Capitano" (dalla 0.24.1 un timone nella tessera del menu, senza capitano), salvaschermo Aquarium, IR Copy in Tools (0.19.0) | compilato e visto nel simulatore | `docs/system.md`, `docs/ui/system/` |
| 10 | Dodici evolutive 0.20.0: Stopwatch, Light, Tuner, Spectrum, goniometro, Night Clock, Trophies, Daily Challenge, Flight School, Beat Tap, aspetti di Tiny Planet, pesci pescati in Aquarium | compilato e visto nel simulatore | `docs/phase-10.md`, `docs/ui/phase10/` |
| V | Voci dei menu (0.21.0): ordine nelle cartelle, nomi più chiari, posizione ricordata, pallini che scorrono | compilato e visto nel simulatore | `docs/system.md`, `docs/ui/menu/` |
| R | Sveglia affidabile (0.22.0): accensione da spento, "Missed alarm", salvataggio all'uscita, volume minimo, schermo spento anche nel launcher | provato sul dispositivo: "Ok la sveglia funziona" riferito dall'utente, senza dettagli | `docs/alarm.md`, `docs/ui/alarm/` |
| L | Pesci dell'acquario ridisegnati e luce che scende durante il salvaschermo (0.23.0) | compilato e visto nel simulatore | `docs/system.md`, `docs/ui/aquarium/` |
| E | Dodici evolutive 0.24.0: sveglia dolce e da scuotere, promemoria sulle note, Beacon Reader, Motion Guard, Ski Slalom, Power Save, dashboard a sei riquadri, Favorites, Night Mode, Aquarium con l'ora vera, Snow Globe | compilato e visto nel simulatore | `docs/phase-11.md`, `docs/ui/phase11/` |
| A | Lists e Assistant con Gemini (0.25.0): spesa, cose da fare, note, domande a voce, promemoria con testo | compilato e visto nel simulatore, mai con una chiave vera | `docs/ai-assistant.md`, `docs/ui/phase12/` |
| P | LAN Ports con fingerprint di servizi e dispositivo, nuova icona di Assistant (0.26.0) | compilato e visto nel simulatore | `docs/lan-ports.md`, `docs/ui/lan-ports/` |
| Q | Acqua dell'acquario con onde vere, spruzzi e corrente; Pet che sente i movimenti (0.27.0) | compilato e visto nel simulatore | `docs/system.md`, `docs/phase-8.md`, `docs/ui/aquarium/`, `docs/ui/pet/` |
| B | Correzioni 1-6, consumi (ciclo lento, sensore di movimento spento, etichette in flash) e acquario che si può scuotere (0.28.0) | compilato e visto nel simulatore | `docs/review-0.28.0.md`, `docs/system.md`, `docs/ui/aquarium/` |
| K | Scorciatoie (0.29.0): tenere PREV, OK o NEXT apre Voice Memos, Assistant, Light, anche in standby; Settings, Shortcuts | compilato e visto nel simulatore | `docs/shortcuts.md`, `docs/ui/shortcuts/` |

### Ripresa

Aggiornare questa sezione prima di ogni interruzione: cosa è a metà, cosa blocca, prossimo passo.

- **Assistente AI:** passi 1-3 fatti nella 0.25.0, prove in `docs/ai-assistant.md`. Prossimi, su richiesta: Note taker e voce.
  La chiave la mette l'utente dal telefono: mai in chat, nel repository o nei log.
- **Prossimo passo:** la 0.24.0 la stava installando l'utente, esito non riferito; chiesto l'ok al flash della 0.29.0 (0.26.0, 0.27.0 e 0.28.0 non riferite). Prove della 0.29.0 in `docs/shortcuts.md`. Prove della 0.28.0 in `docs/review-0.28.0.md`. Prove di Acqua e Pet nella riga Q. Prove di `docs/lan-ports.md` e di `docs/phase-11.md`, prima di tutto Power Save (il sonno del
  processore non si prova nel simulatore; se dà problemi si spegne in Settings, Display). Poi quelle di `docs/system.md` e
  `docs/phase-10.md` (nessun esito riferito per 0.19.0, 0.20.0 e 0.23.0).
  Se l'utente dice che la sveglia non accende il dispositivo da spento, vedi i limiti in `docs/alarm.md`: provare a spegnere
  dal firmware (doppio clic letto dal software, timer, poi `shutdown()`);
  l'utente sceglie fra le proposte di `docs/ideas.md` (seconda serie con sigle D, L, T, G, S; poi LED e prima serie). Dopo il flash della 0.18.0 ha detto "Tiny planet è
  un piccolo capolavoro": non cambiare `planet_rules`. Mancano giudizi sui singoli giochi e fps: restano da chiedere. Ogni
  gioco di movimento è un `motion_game::MotionGame` (`common/motion_game`); quelli di volo usano `common/flight`.
- Un gioco nuovo con record va aggiunto a `scores::AllGames`, prima di Daily Challenge: cambia l'ordine delle sfide.
  Un'app ne apre un'altra con `launcher::openNext()`. Il suono del microfono si legge con `Hal::recentSound()`.
- Codice riletto e provato con tasti a caso: esito e limiti accettati in `docs/review-0.11.1.md`; `tools/simu_monkey.py`
  ripete la prova.
- LVGL serve solo per i font: niente display, task o widget. Le icone 100x100 sono `GFX_INDEXED_RUNS` (al massimo 256
  colori) e si disegnano con `gfx::drawImage()`; forme piccole e in movimento con `gfx::Polygon`. Il codice nuovo che lavora pixel per pixel va aggiunto ai file con `-O2`
  in `main/CMakeLists.txt`: il resto è compilato per dimensione.
- `fetch_repos.py` applica a esp-wifi-connect due patch separate e comprime la sua pagina: la prima non va cambiata, chi
  l'ha già applicata riceverebbe un errore.
- Per parlare con un dispositivo della rete: `Hal::startServiceCheck()`; controllo della sottorete in `hal/neighbour.h`.
- Mancano ancora le prove delle Fasi 4-8: dal log le righe `HAL-OTA: running`, `HAL-WIFI-SCAN`, `HAL-BLE`, `HAL-MEMO` e
  gli fps dei giochi. Home, Wake-on-LAN, Ping e Password solo su richiesta.
- Chi aggiorna dalla 0.15.0 o precedente con PlatformIO deve cancellare `.pio` e `sdkconfig.capitano` (`build` e
  `sdkconfig` con idf.py): `sdkconfig.defaults` è cambiato. Un `#error` in `main/hal/hal_display.cpp` lo ricorda.
- BLE è stato attivato prima di conoscere l'heap del dispositivo: `hal::internal::bleStart()` lo misura e rinuncia se non
  basta. Con i valori reali correggere le soglie in `main/hal/hal_ble.cpp`. `wifiRelease()` libera il driver Wi-Fi prima.
- Da riusare: `common/list_view` (elenco e dettaglio), `common/game` (motore), `common/name_view` (scrittura coi tasti, anche password),
  `common/connection` (Wi-Fi a richiesta) e `network_consent` (conferma per rete, serve anche a Ping), `common/qr_view`,
  `common/web`, `common/ble`, `Hal::httpGet`/`httpPost`/`httpUpload`, `common/text_view` (testo lungo, con accenti), `common/text_file`, `Hal::startWebForm`/`startWebSite`,
  `Hal::loadAppText`/`saveAppText` (NVS).
- Simulatore: `CHAIN_CAPTAIN_SIMU_WIFI_SCAN`, `_BLE_SCAN`, `_HTTP`, `_POST`, `_POST_BODY`, `_FORM`, `_NO_WIFI`, `_WEATHER_CODE`, `_GUARD`,
  `_BLE_REMOTE`, `_UPLOAD`, `_MEMO`, `_JOIN`, `_IRDB`, `_IR`, `_NOISE`, `_I2C`, `_LAN_NEW`, `_WAKE_LOG`, `_REST` (=1: a batteria, il log dice quando riposa), `_SCREEN_OFF` e `_SPLASH` (secondi), `_CLOCK` (ora di avvio, secondi dal 1970); il passo `wifi:high` di
  `tools/simu_shot.py`, dopo l'apertura dell'app, simula la connessione. `SIMU_SHOT_STORAGE` dà una memoria di partenza.
  L'avvio è sulla dashboard: `ok` apre il menu, dove `prev` va a Settings, Games, Tools, Lab, Daily, Favorites.
- Il ciclo principale è `common/main_loop`: sveglie (`alarms::service()`), poi app, poi schermo. Un'app che non va interrotta
  chiama a ogni ciclo `screen_off::stayOn()` (schermo acceso) e `alarms::service().hold()` (microfono o installazione).
- Il ciclo rallenta a 8 ms quando nulla cambia: chi deve essere letto più spesso senza immagini, tasti, movimento, suono o
  infrarossi aggiunga la sua condizione a `Hal::feedTheDog()`. Il sensore di movimento si spegne da solo dopo 3 secondi.
- Un nuovo lavoro in un task proprio, o hardware che non sopporta il sonno, va aggiunto alle condizioni di `Hal::rest()`
  (`main/hal/hal_rest.cpp`); un pin nuovo da tenere pilotato, a `keepPins()`.
- Riquadri della dashboard: `app_launcher/shortcut.h`; le macro si inviano con `remotes::MacroPlayer`.
- La chiave pubblica OTA è su `origin/capitano`, creata dall'utente sul suo computer: non rigenerarla né cambiarla.
  `tools/release.py`, eseguito dall'utente, compila, firma e pubblica la release. Senza chiave Update è disattivato.
- Remotes riusa il menu di Settings e i file IR di IR Copy, che resta invariata. `common::Worker` esegue file e rete fuori
  dal ciclo principale: usarlo anche nelle prossime app. Il simulatore si compila in C++17.
- La migrazione da 0x590000 è in `main/hal/storage_migration.cpp`; FAT è senza nomi lunghi: solo nomi 8.3.
- OTA: `main/hal/ota_receiver.cpp` (pacchetto e download), `hal_ota.cpp` (task e stato), `tools/ota.py` (chiavi e firma).
  Nel simulatore `CHAIN_CAPTAIN_SIMU_OTA` sceglie l'esito. La chiave vera si genera solo sul computer dell'utente.
- About mostra ancora "V0.2" (schermata originale); la versione di Capitano è `PROJECT_VER`, visibile all'avvio, in Update e
  in Settings, dove cinque tocchi sulla riga aprono About.
- Cartelle: si registrano con `launcher::installInFolder()` in `main/main.cpp` e `simu/main.cpp`. Le cartelle vuote
  mostrano "No apps yet". Icone: SVG in `main/assets/images/` con contorno `#FFFDEA` e fondo `#F4F4F5`.
- PlatformIO non rileva i file sorgente nuovi in una build già configurata: dopo averne aggiunti, cancellare `.pio`.
- La build del firmware richiede `dl.espressif.com`, `components.espressif.com` e `components-file.espressif.com`,
  già abilitati nell'ambiente cloud Default.
- I container cloud sono temporanei: pubblicare sempre il lavoro su `origin/capitano` (autorizzato dall'utente).
- `pio run -t upload` scrive solo 0x0, 0x8000, 0x10000 (otadata) e 0x20000 e lascia NVS e storage. Con una nuova `partitions.csv` rivedere
  `platformio.ini` e, se cambia `sdkconfig.defaults`, cancellare `sdkconfig` e `sdkconfig.capitano`. Mai `-t erase`.
- Il dispositivo non è raggiungibile dal container cloud: backup, flash e prove si fanno dal computer dell'utente.

## Come lavorare

- In autonomia, una fase alla volta, con un commit per ogni app.
- Fermarsi e chiedere l'ok **solo**: prima di ogni flash, prima di cancellare dati sul dispositivo, per le prove
  fisiche, o se una scelta è irreversibile.
- Provare tutto prima nel simulatore, guardare gli screenshot e salvarli in `docs/ui/`. Il simulatore non prova
  radio, IR, memoria o consumi: distinguere sempre "compilato", "visto nel simulatore", "provato sul dispositivo".
- Non inventare API, pin o versioni: verificare nei sorgenti scaricati.
- Modifiche piccole e isolate, per poter integrare gli aggiornamenti upstream.
- Fine fase: firmware e simulatore compilano, app originali invariate; dimensione del firmware e heap minimo
  annotati in `docs/size.md`.

## Grafica

- Le schermate esistenti restano identiche, tranne avvio e salvaschermo, cambiati su richiesta. Le nuove devono sembrare dello stesso autore: sfondo pastello per ogni
  app, testo scuro della stessa tinta, forme grandi e arrotondate, Noto Sans, poche parole, animazioni a molla.
- Launcher: sfondo `#CBDEEE`, selettore `#899BB9`, barra nome `#6C7FA2`, tessere `#F4F4F5`, icone 100x100 piatte a
  contorno spesso e 2-4 colori pastello.
- Riusare `status_bar`, `toast`, `key_manager`, `screensaver`, suoni e menu di Settings (`main/apps/common/`,
  `main/apps/app_settings/view/menu/`).
- PREV/NEXT scorrono, OK conferma, pressione breve del tasto rosso = Home. Nient'altro sul tasto rosso.
- Prima schermata: la dashboard (`main/apps/app_launcher/view/dashboard.cpp`). Il tasto rosso nel menu torna lì.
- Menu, nell'ordine chiesto dall'utente: Quick Notes (il Recorder originale), Favorites, le cartelle Daily, Lab, Tools e
  Games, che aprono lo stesso carosello con le proprie app, e Settings per ultima. Pomodoro è in Daily, IR Copy e Bubble
  Level in Tools, Remotes, Universal Remote e BLE Remote in Lab. Chi rinomina un'app aggiorni `RenamedApps` in `shortcut.cpp`. Chain IoT è stata tolta (ultimo commit: `e322145`).

## Funzioni

A = prima versione, B = dopo, C = se resta spazio.

| Gruppo | Pr. | Funzione |
|---|---|---|
| Estensioni | A | IR Copy: più slot, nomi, raccolte per apparecchio, macro. I segnali già salvati restano leggibili |
| Estensioni | B | IR Copy: importa/esporta file `.ir` di Flipper Zero, parsed e raw |
| Estensioni | B | Recorder: registrazioni più lunghe in ADPCM, invio a endpoint locale |
| Daily | A | Weather (Open-Meteo), QR (Wi-Fi ospiti, contatto, link) |
| Daily | B | Home (MQTT / Home Assistant, pulsanti da JSON), Remote (BLE HID) |
| Lab | A | Wi-Fi Scan, BLE Scan |
| Lab | B | Wi-Fi Channels, Wi-Fi Signal, Wi-Fi Guard (conta deauth, segnala SSID noti con BSSID nuovi), BLE Finder, BLE Trackers, LAN Devices (ARP, mDNS) |
| Lab | C | LAN Ports, IR Analyzer |
| Tools | B | Wake-on-LAN, Ping, Password (`esp_random` con radio attiva, mai salvata) |
| Tools | C | Noise (livello relativo), I2C Scan (porta Grove) |
| Games | A | Snake, Marble Maze a inclinazione, Reflex, Dice |
| Games | B | Bricks, Sequence, 2048 a inclinazione |
| Games | C | Pet |

Games: motore comune, record in NVS, nomi e grafica originali.

### Non implementare

- Codici 2FA.
- Funzioni senza hardware: sub-GHz, NFC, RFID, iButton, Wi-Fi 5 GHz, Bluetooth Classic. Niente voci di menu finte.
- Deauth, access point falsi, portali per credenziali, spam BLE, cattura di handshake o traffico altrui, jamming,
  payload HID.

## Vincoli tecnici

- Ogni nuova funzione HAL va sia in `main/hal/` sia in `simu/hal/`. Ogni app va registrata sia in `main/main.cpp` sia
  in `simu/main.cpp`.
- In `onClose()` rilasciare radio, IR, audio e memoria. Nessuna attesa bloccante in `onRunning()`: rete e file in task
  separati, risultati via coda.
- I file in `main/assets/res_c/` sono generati: modificare `manifest.json` e rigenerare.
- Wi-Fi scan e BLE mai insieme. Attivare NimBLE solo dopo aver misurato l'heap interno, inizializzarlo all'apertura
  delle app BLE e liberarlo alla chiusura.
- Il ricevitore IR è demodulato a 38 kHz: la portante originale non si può misurare. Dopo un invio scartare l'eco.
  Microfono e speaker mai insieme.
- Partizioni (l'originale usa 8 MB su 16):

  | Nome | Offset | Dimensione |
  |---|---|---|
  | nvs | 0x9000 | 0x6000 |
  | phy_init | 0xF000 | 0x1000 |
  | otadata | 0x10000 | 0x2000 |
  | ota_0 | 0x20000 | 0x500000 |
  | ota_1 | 0x520000 | 0x500000 |
  | storage | 0xA20000 | 0x5E0000 |

  **Spostare ancora storage cancellerebbe segnali IR e registrazioni: avvisare prima l'utente.** `hal_fs.cpp` monta con
  `format_if_mount_failed = true`, quindi una nuova partizione viene formattata al primo avvio senza chiedere.

## Sicurezza

- Non scrivere mai eFuse; non attivare secure boot o flash encryption.
- Lab passivo. LAN Devices, LAN Ports e Ping solo sulla sottorete collegata e con conferma al primo uso su ogni rete.
- Wi-Fi Guard legge solo intestazioni di frame di gestione e non salva pacchetti.
- Nessun segreto nel repository o nei log.
- Verificare la firma degli OTA nell'applicazione; la chiave privata resta fuori dal repository.
- Mantenere le licenze. Non aggiungere al repository gli sprite del gatto, che hanno una licenza separata.

## Fasi

0. Simulatore e firmware originali compilati senza modifiche. Backup dei 16 MB: verificare 16777216 byte e SHA-256,
   scrivere `docs/restore.md`. Poi, con l'ok dell'utente, flash della V0.2 e controllo guidato di ogni app.
1. Cartelle nel launcher, con Dice come app di prova.
2. Partizioni da 16 MB e OTA firmato con ritorno alla versione precedente.
3. IR Copy esteso e macro: deve comandare due apparecchi reali.
4. Wi-Fi Scan e BLE Scan: 20 aperture alternate senza riavvii né perdita di heap.
5. Motore giochi, Snake, Marble Maze, Reflex: 30 fps stabili.
6. Weather e QR: senza rete, un messaggio chiaro.
7. Funzioni B, una alla volta, con criterio di verifica scritto prima.
8. Funzioni C, solo se il firmware resta sotto l'85% della partizione.

## Comandi

```bash
# Simulatore (libsdl2-dev, cmake, ninja)
(cd simu && python3 ./fetch_repos.py)
cmake -S simu -B simu/build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build simu/build

# Screenshot senza schermo
python3 -m venv .venv && .venv/bin/pip install -r main/assets/requirements.txt pyzmq mss python-xlib
xvfb-run -a -s "-screen 0 800x600x24" .venv/bin/python tools/simu_shot.py docs/ui/NOME shot:launcher ok wait:1.5 shot:app

# ESP-IDF, se manca
git clone -b v5.5.5 --depth 1 --recurse-submodules --shallow-submodules https://github.com/espressif/esp-idf.git ~/esp/esp-idf
~/esp/esp-idf/install.sh esp32s3 && . ~/esp/esp-idf/export.sh

# Firmware (ESP-IDF v5.5.5 attivo)
python3 ./fetch_repos.py && idf.py build

# Firmware con PlatformIO (pioarduino 55.03.312-1, stessa ESP-IDF 5.5.5): l'utente fa il flash così, via USB-C
python3 ./fetch_repos.py && pio run            # poi, dopo backup e ok: pio run -t upload

# Test della logica, senza hardware
cmake -S tests -B tests/build && cmake --build tests/build -j && ctest --test-dir tests/build --output-on-failure

# Asset (lv_font_conv 1.5.3 nel PATH o in LV_FONT_CONV)
.venv/bin/python main/assets/generate_assets.py [--check]
```

Il simulatore usa i tasti A/D per PREV/NEXT, E per OK, Q per il tasto rosso. I tasti di movimento sono in
`simu/README.md`; `tools/simu_shot.py` li preme con `key:NOME:SECONDI` (serve `pip install python-xlib`).
