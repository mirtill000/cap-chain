# Aggiornamenti firmati

L'app Update (cartella Tools) scarica `capitano.ota` dall'ultima release GitHub di `mirtill000/cap-chain`. La cerca solo
quando si preme Check, usando la rete Wi-Fi già salvata.

Stato: installato sul dispositivo e provato in emulazione QEMU ESP32-S3 (vedi sotto). Un aggiornamento scaricato da una
release vera e "Go back" non sono ancora confermati sul dispositivo.

## Pubblicare una versione

Sul proprio computer, nella copia del repository con il branch `capitano` aggiornato:

```bash
~/.platformio/penv/bin/python tools/release.py     # Windows: %USERPROFILE%\.platformio\penv\Scripts\python tools\release.py
```

Il comando controlla che la copia sia uguale a quella su GitHub e che la versione non sia già pubblicata, compila, firma,
pubblica la release e verifica che si scarichi. Chiede conferma prima di creare la chiave, di pubblicare la chiave
pubblica e di pubblicare la release. Se `gh` non è installato apre la pagina di GitHub, dove trascinare il file. Per una
versione nuova si aumenta prima `PROJECT_VER` in `CMakeLists.txt` (sempre `MAJOR.MINOR.PATCH`).

**La prima volta** crea la chiave. Il firmware già sul dispositivo non la conosce: installare quella versione una volta
via USB con `pio run -t upload`. Update la troverà "up to date"; dalla versione successiva si aggiorna da solo.

- La chiave privata resta in `~/.capitano/ota_private.pem`. Non va mai nel repository, in chat o nei log; conservarne una
  copia: senza, gli aggiornamenti possono arrivare solo via USB.
- Senza chiave pubblica nel firmware l'app mostra "Updates are off".

Gli stessi passi a mano: `tools/ota.py keygen`, commit e push di `main/hal/ota_public_key.h`, `pio run`,
`tools/ota.py pack .pio/build/capitano/firmware.bin`, poi una release non pre-release con `capitano.ota` allegato.

## Sicurezza

- Firma ECDSA P-256 sull'intestazione (versione, dimensione, SHA-256), verificata prima di leggere il resto. Poi si
  controllano SHA-256, nome del progetto e versione dell'immagine; solo alla fine cambia la partizione di avvio.
- Nessun secure boot o eFuse: chi ha il dispositivo in mano può sempre scrivere via USB.
- Si installano solo versioni più nuove. Sotto il 30% di batteria, senza alimentazione, l'installazione non parte.

## Ritorno alla versione precedente

- **Automatico:** una versione nuova è confermata dopo 15 s di funzionamento. Se si blocca o si spegne prima, il
  bootloader riavvia la precedente.
- **Manuale:** Update, "Go back". Disponibile dopo il primo aggiornamento installato dall'app.
- Un flash via USB scrive sempre `ota_0` e la rende attiva.

## Prove in QEMU

Con i sorgenti reali `ota_receiver.cpp` e `storage_migration.cpp`, un'app di prova, chiavi temporanee e un server locale:

| Prova | Esito |
|---|---|
| Copia dei dati V0.2 (6 file, 65 KB) nel nuovo storage | file identici |
| Corrente tolta a metà copia | ripresa e file identici |
| Vecchia zona vuota o illeggibile | avvio regolare, nessuna nuova prova |
| Release assente, firma di un'altra chiave, intestazione alterata | rifiutati prima di scrivere |
| Immagine alterata, download interrotto, versione diversa da quella firmata | avvio invariato |
| Aggiornamento valido con redirect lungo | installato e confermato |
| Versione che va in crash all'avvio | ritorno automatico alla precedente |

Non coperti: HTTPS verso GitHub, Wi-Fi, memoria libera reale, schermata di copia.
