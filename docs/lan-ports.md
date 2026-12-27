# LAN Ports: porte e fingerprint, versione 0.26.0

Richiesta dall'utente: port scan e fingerprint in Lab per il Wi-Fi. Estende LAN Ports, che c'era già dalla Fase 8.
Stato: compilato e visto nel simulatore con dispositivi inventati; da provare sul dispositivo. Schermate in
`docs/ui/lan-ports/`.

## Uso

Lab, LAN Ports: si sceglie un dispositivo trovato, poi "Common ports" (48 porte) o "Ports 1 to 1024" (le 48 più tutte le
altre fino a 1024; il caso peggiore, un dispositivo che ignora tutto, dura circa due minuti e mezzo). Alla fine la prima riga
dice che cosa sembra il dispositivo; OK su ogni riga mostra i dettagli.

## Che cosa chiede

| Domanda | Porte | Che cosa invia |
|---|---|---|
| Ascolto | SSH, FTP, posta, Telnet, MySQL, VNC e porte sconosciute | niente, legge il saluto |
| Web | pagine web, AirPlay, Cast, stampanti sulla 631 | una richiesta della prima pagina |
| Web sicuro | 443, 5001, 8006, 8443 | lo stesso, e legge il certificato senza verificarlo |
| RTSP | 554 | `OPTIONS` |
| UPnP | 1900 UDP | la ricerca normale, poi la descrizione, solo se sta sullo stesso dispositivo |

- Mai password, comandi o ricerca di vulnerabilità. Niente alle porte 515 e 9100: alcune stampanti stampano ciò che ricevono.
- Solo indirizzi della sottorete collegata (`main/hal/neighbour.cpp`). Il consenso per rete è chiesto di nuovo anche a chi
  l'aveva già dato, perché prima l'app non inviava dati: la chiave NVS è `service_nets`, `port_networks` non si usa più.
- Niente viene salvato; il log riporta solo quantità e memoria.
- Il tipo è un'ipotesi e l'app dice da che cosa viene. Un dispositivo può dichiarare quello che vuole. Il sistema operativo
  non si deduce dai pacchetti (servirebbero socket raw), solo da ciò che i servizi scrivono.

## Codice e prove

`main/hal/service_talk.cpp` usa socket e Mbed TLS normali: compilato sul computer con la Mbed TLS di ESP-IDF, è stato provato
su 127.0.0.1 con un server web, uno HTTPS (`openssl s_server`), un saluto SSH, RTSP e UPnP finti, e con servizi muti, lenti e
che inviano senza fine: al massimo 8 secondi per servizio. Quella prova non è nel repository. Il riconoscimento è in
`app_lan_ports/service_clues.cpp`, con `tests/service_clues_test.cpp`.

| Prova sul dispositivo | Riuscita se |
|---|---|
| Router, Common ports | trova la pagina web e scrive "Router" |
| Stampante o TV, se c'è | tipo giusto; la stampante non stampa nulla |
| Ports 1 to 1024 sul router | finisce entro tre minuti, tasti sempre pronti |
| Riga `HAL-SERVICES` nel log | stack rimasto sopra 1000, heap minimo stabile dopo cinque controlli |
