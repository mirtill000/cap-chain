# Backup and restore

Status: backup done on the device (reported by the user); **restore not tried yet**.

The backup contains the saved Wi-Fi passwords: keep it private and outside the repository.

## Backup (read only)

Connect the Chain Captain to the computer via USB-C, then from the root of the repository:

```bash
python3 -m pip install esptool==4.14.0
python3 tools/backup_flash.py --port PORT
```

`PORT` is for example `/dev/ttyACM0` (Linux), `/dev/cu.usbmodem1101` (macOS) or `COM5` (Windows). The file goes to
`capitano-backup` in the home folder; `--output` chooses another one.

The script stops if `esptool` fails, then checks that the file is 16777216 bytes long and that it contains the bootloader and
the partition table, and saves the SHA-256 next to the file. It must end with `Backup OK`. If a `WARNING` about the partitions
appears, do not go on with the flash: the saved data would be lost.

| Date | Bytes | SHA-256 |
|---|---|---|
| to do | | |

Keep a second copy on another disk.

## Saved data and Phase 2

Phase 2 moves `storage` from 0x590000 to 0xA20000. The first flash via USB does not touch the old area: at the first startup IR
signals and recordings are copied to the new one ("Moving your data, keep it on"), without changing the original files. If the
copy is interrupted it resumes at the next startup, for three attempts in all. The old area is overwritten by the first update
installed from the Update app, which stays blocked until the copy is complete.

## Full restore

It rewrites all 16 MB: it brings firmware, settings, IR signals and recordings back to the moment of the backup and erases
everything saved afterwards.

```bash
python3 tools/backup_flash.py --check BACKUP.bin
python3 -m esptool --chip esp32s3 --port PORT write_flash --flash_size keep 0x0 BACKUP.bin
```

The SHA-256 shown by the first command must be equal to that in the table. `--flash_size keep` leaves the header of the
bootloader unchanged, so the result is identical to the backup.

Never use `espefuse`, nor encryption options: changes to the eFuses are irreversible.
