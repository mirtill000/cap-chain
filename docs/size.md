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
| 7, funzioni B senza Home e Tools | 3564560 | 5242880 (ota_0 / ota_1) | 68,0% | da misurare | da misurare |
| M, moduli di movimento e Motion Test | 3605792 | 5242880 (ota_0 / ota_1) | 68,8% | da misurare | da misurare |
| 0.9.0, Add network e Saved networks | 3614624 | 5242880 (ota_0 / ota_1) | 68,9% | da misurare | da misurare |
| 0.10.0, Universal (database non incluso) | 3655136 | 5242880 (ota_0 / ota_1) | 69,7% | da misurare | da misurare |
| 0.11.0, Fase 8 e dashboard, senza Chain IoT | 3663728 | 5242880 (ota_0 / ota_1) | 69,9% | da misurare | da misurare |
| 0.11.1, revisione | 3663872 | 5242880 (ota_0 / ota_1) | 69,9% | da misurare | da misurare |
| 0.12.0, evolutive | 3713760 | 5242880 (ota_0 / ota_1) | 70,8% | da misurare | da misurare |
| 0.13.0, Safe Cracker e flusso dei giochi di movimento | 3745952 | 5242880 (ota_0 / ota_1) | 71,4% | da misurare | da misurare |
| 0.14.0, Gyro Pong | 3773376 | 5242880 (ota_0 / ota_1) | 72,0% | da misurare | da misurare |
| 0.15.0, Lighthouse, Tea Time, menu riordinato | 3828960 | 5242880 (ota_0 / ota_1) | 73,0% | da misurare | da misurare |
| 0.16.0, ottimizzazione (`docs/optimization.md`) | 2340784 | 5242880 (ota_0 / ota_1) | 44,6% | da misurare | da misurare |
| 0.17.0, Sand Art, Tiny Planet, Gone Fishing, Moon Lander | 2395808 | 5242880 (ota_0 / ota_1) | 45,7% | da misurare | da misurare |
| 0.18.0, Final Approach, Paper Pilot, Sky Glider, Mail Plane | 2437344 | 5242880 (ota_0 / ota_1) | 46,5% | da misurare | da misurare |
| 0.19.0, avvio Capitano, Aquarium | 2447168 | 5242880 (ota_0 / ota_1) | 46,7% | da misurare | da misurare |
| 0.20.0, dodici evolutive (`docs/phase-10.md`) | 2510192 | 5242880 (ota_0 / ota_1) | 47,9% | da misurare | da misurare |
| 0.21.0, voci dei menu | 2510448 | 5242880 (ota_0 / ota_1) | 47,9% | da misurare | da misurare |
| 0.22.0, sveglia affidabile | 2514416 | 5242880 (ota_0 / ota_1) | 48,0% | da misurare | da misurare |
| 0.23.0, pesci e luce del salvaschermo | 2526320 | 5242880 (ota_0 / ota_1) | 48,2% | da misurare | da misurare |
| 0.24.0, dodici evolutive (`docs/phase-11.md`) | 2594080 | 5242880 (ota_0 / ota_1) | 49,5% | da misurare | da misurare |
| 0.24.1, nuovo avvio | 2590208 | 5242880 (ota_0 / ota_1) | 49,4% | da misurare | da misurare |
| 0.25.0, Lists e Assistant (`docs/ai-assistant.md`) | 2666608 | 5242880 (ota_0 / ota_1) | 50,9% | da misurare | da misurare |
| 0.26.0, fingerprint in LAN Ports (`docs/lan-ports.md`) | 2685472 | 5242880 (ota_0 / ota_1) | 51,2% | da misurare | da misurare |
| 0.27.0, acqua dell'acquario e movimenti in Pet | 2694272 | 5242880 (ota_0 / ota_1) | 51,4% | da misurare | da misurare |
| 0.28.0, correzioni, consumi e acquario (`docs/review-0.28.0.md`) | 2700576 | 5242880 (ota_0 / ota_1) | 51,5% | da misurare | da misurare |
| 0.29.0, scorciatoie (`docs/shortcuts.md`) | 2705920 | 5242880 (ota_0 / ota_1) | 51,6% | da misurare | da misurare |

Dalla Fase 2 il firmware scrive l'heap minimo nel log seriale 15 s dopo l'avvio (`HAL-OTA: running ...`).
Alla chiusura di Wi-Fi Scan scrive heap interno libero, blocco più grande e minimo (`HAL-WIFI-SCAN: stopped ...`): sono i
valori da conoscere prima di attivare NimBLE.

Voice Memos scrive nel log la PSRAM libera prima di registrare (`HAL-MEMO: PSRAM free ...`) e, alla fine, durata del
suono e tempo trascorso: se differiscono, si sono persi campioni. Le app Bluetooth scrivono l'heap con `HAL-BLE`.

La riga `HAL-MEMORY` nel log, alla chiusura di Motion Test, riporta memoria libera e minima, interna e PSRAM.
