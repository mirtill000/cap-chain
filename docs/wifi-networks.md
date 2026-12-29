# Wi-Fi networks from the device

Settings, Wi-Fi. "Set up by phone" (Configure Wi-Fi until 0.36.1) is as it was; the two new items do not need one.

## Add network

1. List of the 2.4 GHz networks nearby. "Saved" marks those already saved: choosing them changes the password.
2. Password: PREV/NEXT turn the wheel, OK takes the character, **OK held** changes characters (abc, ABC, 123, #+=).
   From "a", PREV leads to Del and then to Done. At the top right the number of characters; at least 8 are needed.
   The password is visible while it is written.
3. Test of the connection, up to about 25 seconds. The network is saved only if the password is right; otherwise it returns to
   the written password, to correct it. The red button goes back one step.

The test confirms the password, not that the network has access to the Internet.

- "Not supported": enterprise networks, WEP and first version WPA. The last two are refused by the original station, which uses
  the default WPA2 threshold of ESP-IDF. Hidden networks do not appear.
- 10 networks are saved at most. When the list is full the page asks to remove one ("Remove one first"), because the original
  would delete the oldest one without warning.

## From Wi-Fi Scan (0.30.1)

Requested by the user. In Lab, Wi-Fi Scan, OK on a network opens its details, and OK again connects: password, test and saving are
those of Add network, with the same code (`main/apps/common/network_join`). Open networks are tried at once.

- "Saved" next to the networks already known; for those OK asks for a new password.
- When it cannot be done, the bottom line tells why: "Hidden network", "Not supported" or "Remove one first".
- After the test Wi-Fi turns off again and the scan goes on: Weather, Update and the other apps connect by themselves when needed.

## Saved networks

List of the saved networks; OK and then OK again removes one. PREV/NEXT cancel.

The passwords stay in the NVS memory, not encrypted, as in the original; they cannot be read back from the device and are not
written in the log.

## Checks

| Test | Simulator | Device |
|---|---|---|
| Network with a password, saved and used by Weather | seen with fake data | to do |
| Wrong password: "Wrong password", text kept | seen with fake data | to do |
| Open network | seen with fake data | to do |
| Remove a network and restart: it does not return | seen without a restart | to do |
| Red button during the test, then a new test | seen with fake data | to do |
| Wi-Fi Scan, OK twice, password, then open Weather | seen with fake data, up to "Network saved!" | to do |

Simulator: `CHAIN_CAPTAIN_SIMU_JOIN=wrong`, `missing` or `failed`; `CHAIN_CAPTAIN_SIMU_NO_WIFI` starts without networks.
Screenshots in `docs/ui/networks/`. Code: `main/hal/hal_wifi_join.cpp` and `main/apps/app_settings/pages/`.
