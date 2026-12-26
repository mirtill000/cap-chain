# Ottimizzazione 0.16.0

Richiesta dell'utente: fare spazio per i prossimi giochi e le prossime funzioni, senza cambiare ciò che si vede.
Stato: compilato con idf.py e PlatformIO, visto nel simulatore, da provare sul dispositivo.

| | 0.15.0 | 0.16.0 |
|---|---|---|
| Firmware | 3828960 byte (73,0%) | 2340784 byte (44,6%) |
| Libero prima dell'85% | 627488 byte | 2115664 byte |
| RAM interna statica | 146575 byte | 128831 byte |

## Che cosa è cambiato

| Voce | Come |
|---|---|
| Icone e logo di avvio | tavolozza più sequenze (`GFX_INDEXED_RUNS`): da circa 860000 a 98452 byte, più le tavolozze, stessi pixel |
| Compilazione | `CONFIG_COMPILER_OPTIMIZATION_SIZE`; M5GFX, `rotated_picture` e il lettore di immagini con `-O2`. Prima era `-Og`, per il debugger |
| Chain IoT, moduli Chain, EzData, MQTT | tolti: dalla 0.11.0 non si raggiungevano. L'ultimo commit che li contiene è `e322145` |
| Motore LVGL | tolti task, display e timer, che giravano senza disegnare. LVGL resta solo per i font |
| Log | senza le lingue della libreria C++ (`FMT_STATIC_THOUSANDS_SEPARATOR`) |
| Pagina web del Wi-Fi | compressa: da 78 a 18 KB |
| Pagina di prova dei tasti in Settings | tolta: nessuna voce la apriva |
| Wi-Fi Enterprise | spento: serve solo alle reti con nome utente, che Capitano non ha mai gestito |
| Esempi e demo di LVGL | non si compilano più |

Restano: `PowerSource::Chain` e i pin di alimentazione delle porte; l'elenco completo dei certificati, che serve a HTTPS e
agli aggiornamenti; le funzioni HAL dell'originale che nessuno chiama, perché il linker le scarta già.

La scelta di EzData salvata in NVS dalle versioni precedenti non viene cancellata, solo ignorata.

## Difetti corretti

- Una sola lettura mancata del sensore interrompeva la partita con "No motion sensor". Ora serve mezzo secondo di silenzio.

## Per chi aggiorna

Le opzioni di compilazione sono cambiate: `python3 ./fetch_repos.py`, poi cancellare `.pio` e `sdkconfig.capitano`
(`build` e `sdkconfig` con idf.py). Un `#error` in `main/hal/hal_display.cpp` lo ricorda. Sul dispositivo non cambia
nulla: stesse partizioni, stessi dati.

## Verifiche

- 43 immagini su 43 uguali pixel per pixel a quelle della 0.15.0.
- 50 schermate della 0.15.0 e della 0.16.0 confrontate nel simulatore (dashboard, menu, cartelle, giochi): identiche.
- 17 test della logica, tasti a caso con i sanitizer.
- Avvio in QEMU fino alla prima richiesta all'hardware.

Da provare sul dispositivo: fluidità, fps dei giochi (OK tenuto un secondo), colori e rotazione dello schermo, pagina web
per il Wi-Fi, Universal e Remote.

## Se servisse altro spazio

Le voci più grandi rimaste: Bluetooth (circa 290 KB), Wi-Fi e rete (circa 350 KB), certificati (70 KB), font (80 KB).
