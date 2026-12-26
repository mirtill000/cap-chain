# Reti Wi-Fi dal dispositivo

Settings, sezione Wi-Fi. "Configure Wi-Fi" (telefono) resta com'era; le due voci nuove non lo richiedono.

## Add network

1. Elenco delle reti a 2,4 GHz vicine. "Saved" indica quelle già salvate: sceglierle cambia la password.
2. Password: PREV/NEXT girano la ruota, OK prende il carattere, **OK tenuto** cambia caratteri (abc, ABC, 123, #+=).
   Da "a", PREV porta a Del e poi a Done. In alto a destra il numero di caratteri; ne servono almeno 8.
   La password è visibile mentre si scrive.
3. Prova del collegamento, fino a circa 25 secondi. La rete si salva solo se la password è giusta; altrimenti si torna
   alla password scritta, da correggere. Il tasto rosso torna indietro di un passo.

La prova conferma la password, non che la rete abbia accesso a Internet.

- "Not supported": reti aziendali, WEP e WPA prima versione. Le ultime due sono rifiutate dalla stazione originale, che
  usa la soglia predefinita WPA2 di ESP-IDF. Le reti nascoste non compaiono.
- Si salvano al massimo 10 reti. A elenco pieno la pagina chiede di toglierne una ("Remove one first"), perché
  l'originale eliminerebbe la più vecchia senza avvisare.

## Saved networks

Elenco delle reti salvate; OK e poi ancora OK per toglierne una. PREV/NEXT annullano.

Le password restano nella memoria NVS non cifrata, come nell'originale; non si possono rileggere dal dispositivo e non
vengono scritte nel log.

## Verifiche

| Prova | Simulatore | Dispositivo |
|---|---|---|
| Rete con password, salvata e usata da Weather | visto con dati finti | da fare |
| Password sbagliata: "Wrong password", testo conservato | visto con dati finti | da fare |
| Rete aperta | visto con dati finti | da fare |
| Togliere una rete e riaccendere: non torna | visto senza riaccensione | da fare |
| Tasto rosso durante la prova, poi nuova prova | visto con dati finti | da fare |

Simulatore: `CHAIN_CAPTAIN_SIMU_JOIN=wrong`, `missing` o `failed`; `CHAIN_CAPTAIN_SIMU_NO_WIFI` parte senza reti.
Screenshot in `docs/ui/networks/`. Codice: `main/hal/hal_wifi_join.cpp` e `main/apps/app_settings/pages/`.
