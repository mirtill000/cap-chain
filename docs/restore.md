# Backup e ripristino

Stato: backup riuscito sul dispositivo (riferito dall'utente); **ripristino non ancora provato**.

Il backup contiene le password Wi-Fi salvate: tenerlo privato e fuori dal repository.

## Backup (sola lettura)

Collegare il Chain Captain via USB-C al computer, poi dalla radice del repository:

```bash
python3 -m pip install esptool==4.14.0
python3 tools/backup_flash.py --port PORTA
```

`PORTA` è per esempio `/dev/ttyACM0` (Linux), `/dev/cu.usbmodem1101` (macOS) o `COM5` (Windows). Il file finisce in
`capitano-backup` nella cartella personale; `--output` ne sceglie un'altra.

Lo script si ferma se `esptool` fallisce, poi controlla che il file sia di 16777216 byte, che contenga bootloader e
tabella delle partizioni, e salva lo SHA-256 accanto al file. Deve finire con `Backup OK`. Se compare un `WARNING`
sulle partizioni, non procedere con il flash: i dati salvati andrebbero persi.

| Data | Byte | SHA-256 |
|---|---|---|
| da fare | | |

Conservare una seconda copia su un altro disco.

## Ripristino completo

Riscrive tutti i 16 MB: riporta firmware, impostazioni, segnali IR e registrazioni al momento del backup e cancella
tutto ciò che è stato salvato dopo.

```bash
python3 tools/backup_flash.py --check BACKUP.bin
python3 -m esptool --chip esp32s3 --port PORTA write_flash --flash_size keep 0x0 BACKUP.bin
```

Lo SHA-256 mostrato dal primo comando deve essere uguale a quello nella tabella. `--flash_size keep` lascia invariata
l'intestazione del bootloader, così il risultato è identico al backup.

Non usare mai `espefuse`, né opzioni di cifratura: le modifiche agli eFuse sono irreversibili.
