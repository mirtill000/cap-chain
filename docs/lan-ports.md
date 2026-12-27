# LAN Ports: ports and fingerprint, version 0.26.0

Requested by the user: port scan and fingerprint in Lab for Wi-Fi. It extends LAN Ports, already there since Phase 8.
Status: compiled and seen in the simulator with invented devices; to be tried on the device. Screenshots in
`docs/ui/lan-ports/`.

## Use

Lab, LAN Ports: choose one of the devices found, then "Common ports" (48 ports) or "Ports 1 to 1024" (the 48 plus all the
others up to 1024; the worst case, a device that ignores everything, takes about two and a half minutes). At the end the
first line tells what the device looks like; OK on any line shows the details.

## What it asks

| Question | Ports | What it sends |
|---|---|---|
| Listening | SSH, FTP, mail, Telnet, MySQL, VNC and unknown ports | nothing, it reads the greeting |
| Web | web pages, AirPlay, Cast, printers on 631 | a request for the first page |
| Secure web | 443, 5001, 8006, 8443 | the same, and it reads the certificate without verifying it |
| RTSP | 554 | `OPTIONS` |
| UPnP | 1900 UDP | the normal search, then the description, only if it is on the same device |

- Never passwords, commands or a search for vulnerabilities. Nothing to ports 515 and 9100: some printers print what they
  receive.
- Only addresses of the connected subnet (`main/hal/neighbour.cpp`). Consent for each network is asked again even to those who
  had already given it, because before the app sent no data: the NVS key is `service_nets`, `port_networks` is no longer used.
- Nothing is saved; the log reports only counts and memory.
- The kind is a guess, and the app says where it comes from. A device can declare whatever it wants. The operating system is
  not deduced from the packets (raw sockets would be needed), only from what the services write.

## Code and tests

`main/hal/service_talk.cpp` uses plain sockets and Mbed TLS: compiled on the computer with the Mbed TLS of ESP-IDF, it was
tried on 127.0.0.1 with a web server, an HTTPS one (`openssl s_server`), a fake SSH greeting, fake RTSP and UPnP, and with
services that are silent, slow or send without end: 8 seconds per service at most. That test is not in the repository. The
recognition is in `app_lan_ports/service_clues.cpp`, with `tests/service_clues_test.cpp`.

| Test on the device | Passed if |
|---|---|
| Router, Common ports | it finds the web page and says "Router" |
| Printer or TV, if there is one | right kind; the printer prints nothing |
| Ports 1 to 1024 on the router | it ends within three minutes, buttons always responsive |
| `HAL-SERVICES` line in the log | remaining stack above 1000, minimum heap stable after five checks |
