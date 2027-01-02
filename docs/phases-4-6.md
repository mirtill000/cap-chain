# Phases 4, 5 and 6

Status: compiled and seen in the simulator; **to be tried on the device**.

## Lab: Wi-Fi Scan and BLE Scan

- They only listen, without transmitting. OK opens the detail with the power in real time; since 0.30.1, in Wi-Fi Scan, OK again
  connects to that network (`docs/wifi-networks.md`).
- With passive listening many BLE devices do not tell their name: they appear as "No name" with the end of the address.
- Bluetooth turns on only when BLE Scan opens, after freeing the Wi-Fi driver, and only if at least 60 KB of free internal RAM
  are left with a 16 KB block. Otherwise "Not enough memory" appears. Both thresholds are cautious estimates, to correct with
  the values of the log (`HAL-BLE-SCAN: before / started / stopped`).
- The radio code runs from flash: the free internal RAM before the framebuffer goes from 179849 to 193617 bytes (measured by the
  linker with BLE Scan, before the games), despite Bluetooth. Wi-Fi may be a little slower.

## Games: Snake, Marble Maze, Reflex

- Shared engine in `main/apps/common/game/`: fixed 10 ms steps, pause with OK, result and record in NVS.
- Snake: PREV turns left, NEXT right. Marble Maze: the tilt at the start of the game counts as level; each maze solved adds 12
  s. Reflex: average of five tries, the lowest time wins.
- Marble Maze since 0.44.0: each maze is made in one of three ways (winding, branching, with rings), and start and goal change corner.
  From the third one there can be holes, a key to take first, or darkness with a lamp around the marble. PREV/NEXT on the title, or at the end, choose
  Normal or Hard: all of it from the first maze, and the points count twice. Rules in `marble_rules.*`, the same file as on the StopWatch;
  `tests/marble_rules_test.cpp` checks that every maze can be solved without falling. Pictures: `docs/ui/new-games/marble-*.png`.
- On closing, the log reports frames per second and the slowest frame, for the 30 fps test.

## Daily: Weather

- The place is written with the three buttons and chosen from the list. OK opens Refresh and Change city.
- It uses Open-Meteo over HTTPS, without keys: it receives the name that is searched and then the coordinates of the city, with
  two decimals.
- Wi-Fi turns on only for the update. Without a network it shows the last forecast with its time, or "No connection".

## Daily: QR

- Guest Wi-Fi, contact and link. OK shows a QR with the address of a page to open with the phone on the same network.
- The page exists only while "Scan to edit" is on the screen, at a different random address each time. It travels in HTTP over
  the local network: use it on a trusted network. The saved password never appears on it.
- The texts stay in NVS, not encrypted, like the Wi-Fi networks saved by the original firmware.
