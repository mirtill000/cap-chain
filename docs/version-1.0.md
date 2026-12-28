# Towards version 1.0

Proposals written after 0.30.0; nothing is decided. The features are already many: 1.0 should mean that Capitano can be trusted,
set up by anyone and recovered after a problem. So the order is first what is missing for that, then a few new things.
R2 and most of R1 (Check-up, without radio and QR code) were done in 0.33.0: `docs/reliability.md`.
Codes D, L, T, G, S are in `docs/ideas.md`. The effort is relative, not a measured time.

## Needed for 1.0

| | Proposal | Why | Effort |
|---|---|---|---|
| R1 | **Tests on the device**: a guided "Check-up" page that measures frames per second, minimum heap, battery drain and radio, and shows the results as a QR code | almost everything since 0.4.0 was only seen in the simulator, and no heap or fps value is known | medium |
| R2 | **Daylight saving time**: choose a city, and the time changes by itself | the time zones are fixed offsets: at every change the clock and the alarms are one hour wrong | low |
| R3 | **Backup and restore** from a page of the phone: remotes, macros, lists, alarms, records, settings; without passwords and keys | today only the copy of the whole flash via USB saves the data | medium |
| R4 | **First start**: buttons, Wi-Fi, time zone and favorites in one minute | a new user finds 58 apps and no explanation | low |
| R5 | **Reset**: erase the data by choice, or everything, before giving the device away | the only way today is via USB | low |
| R6 | **Update notice**: once a day, if Wi-Fi is already on, a mark on Settings when there is a new version, with what changes | today one must remember to look | low |

## Recommended additions

| | Proposal | Why | Effort |
|---|---|---|---|
| N1 | **One page on the phone** for everything: lists, QR codes, remotes, keys, backup | today each app has its own page and its own QR code | medium |
| N2 | **Assistant that commands**: "turn on the TV" sends a macro of Remotes, after OK | it joins the two most useful parts | medium |
| N3 | **Morning** (D1): when the alarm stops, weather, reminders and things to do | it uses what is already there every day | low |
| N4 | **LED for notifications** (S2), with silence at night | the LED is almost never used | low |
| N5 | **Home Check**: looks at the devices of the own network and tells which doors are open, and which are new since the last time | it completes LAN Ports; no passwords tried, no attacks | medium |
| N6 | **Face down** (S5): silences or snoozes the alarm | natural and small | low |
| N7 | **PIN** for Assistant, networks and lists | it stops a curious person, not an expert: the memory is not encrypted | medium |

## After 1.0

Note taker and voice of the Assistant, agenda from a calendar, BTHome sensors, Home Assistant, new games.

## Suggested order

1. **0.31, solid:** R1, R2, R5. Then a round of tests on the device, and corrections.
2. **0.32, data:** R3, N1, R4.
3. **0.33, every day:** N3, N4, N6, R6.
4. **0.34, home:** N2, N5.
5. **1.0:** no new features. Two weeks of real use without restarts, all the tests of `docs/` with an outcome, manual for the user.

## When it is 1.0

- Every app tried on the device at least once, with the outcome written in its document.
- Games at 30 frames per second or more; minimum heap written in `docs/size.md`.
- An update from a real release and "Go back" tried, and a backup restored.
- No known defect that loses data or an alarm.
- Firmware under 70% of the partition, to leave room for corrections.
