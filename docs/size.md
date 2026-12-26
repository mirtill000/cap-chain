# Dimensioni e memoria

Heap minimo misurato sul dispositivo; il simulatore non lo prova.

| Fase | Firmware (byte) | Partizione app | Uso | Heap interno minimo | PSRAM minima |
|---|---|---|---|---|---|
| 0, V0.2 originale | 2476912 | 5767168 (factory) | 42,9% | da misurare | da misurare |
| 1, cartelle e Dice | 2586256 | 5767168 (factory) | 44,8% | da misurare | da misurare |
| 2, partizioni 16 MB e Update | 2631120 | 5242880 (ota_0 / ota_1) | 50,2% | da misurare | da misurare |
| 3, Remotes | 2695296 | 5242880 (ota_0 / ota_1) | 51,4% | da misurare | da misurare |
| 4, Wi-Fi Scan (senza BLE) | 2727600 | 5242880 (ota_0 / ota_1) | 52,0% | da misurare | da misurare |
| 4-6, BLE Scan, giochi, Weather e QR | 3168160 | 5242880 (ota_0 / ota_1) | 60,4% | da misurare | da misurare |

Dalla Fase 2 il firmware scrive l'heap minimo nel log seriale 15 s dopo l'avvio (`HAL-OTA: running ...`).
Alla chiusura di Wi-Fi Scan scrive heap interno libero, blocco più grande e minimo (`HAL-WIFI-SCAN: stopped ...`): sono i
valori da conoscere prima di attivare NimBLE.
