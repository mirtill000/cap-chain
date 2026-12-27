# Assistente AI con Gemini: valutazione

Richiesta dall'utente: chiedere a voce, avere la risposta, prendere appunti, aggiungere alla lista della spesa.
Stato: passi 1, 2 e 3 fatti nella 0.25.0, compilati e visti nel simulatore con risposte inventate. **Mai provati con una
chiave vera**: con una finta l'indirizzo risponde con l'errore atteso. Passi 4, 5 e 6 da fare, su richiesta. Dati letti il 27/12/2026 nella documentazione ufficiale, ora in
<https://aistudio.google.com/docs> (`ai.google.dev` rimanda lì): pagine pricing, audio, function-calling, live-api,
speech-generation, interactions-overview, terms.

## Come funzionerebbe

1. In Assistant si tiene premuto OK e si parla (al massimo 30 secondi), poi si lascia.
2. Capitano invia l'audio e l'elenco dei comandi che sa eseguire. Gemini capisce l'audio senza una trascrizione a parte.
3. Gemini risponde con un testo, oppure con un comando: `add_to_list`, `take_note`, `set_alarm`, `start_timer`...
4. Il comando lo esegue Capitano, con le proprie app. Mostra che cosa ha fatto e per qualche secondo PREV annulla.
   Le macro IR non ci sono ancora: chiederebbero sempre OK prima dell'invio.

Gemini non vede mai file, reti, segnali o il contenuto delle liste: riceve l'audio, data e ora, e le ultime tre domande con
le risposte (dimenticate alla chiusura dell'app o dopo cinque minuti).

## Com'è fatto (0.25.0)

- **Lists** (`app_lists`), in Daily: Shopping, To do e Notes. OK spunta, "Remove done" pulisce, "Write" apre dal telefono una
  pagina con tutto. 40 voci per elenco, 20 note. File `lists/lists.txt`, con copia di riserva (`common/text_file`).
- **Assistant** (`app_assistant`), in Daily. Prima volta: spiega che cosa viene inviato e chiede OK, poi la chiave dal telefono
  (la pagina viaggia sulla rete di casa in http, come quella di QR Codes). Frecce per chiave, modello e "Forget the key".
- Si tiene premuto OK, al massimo 30 secondi. Ogni richiesta è una sola: niente trascrizione a parte.
- `spoken_request` crea il WAV a 16 kHz in base 64 mentre lo invia, a pezzi di 4 kB. `Hal::httpPost()` lo spedisce e scrive nel
  log solo tempi, dimensione, stato e heap, mai i contenuti.
- Gemini risponde sempre con una funzione (`tool_choice: any`): `answer`, `add_to_list`, `check_off`, `show_list`, `take_note`,
  `set_alarm`, `set_reminder`, `start_timer`, `show_weather`. Più comandi in una frase sono ammessi. I valori fuori posto sono
  scartati in `assistant_data`, che ha le prove in `tests/assistant_test.cpp`.
- PREV annulla tutto quello che la frase ha fatto. Con un errore passeggero NEXT invia di nuovo la stessa registrazione.
- I promemoria con testo sono sveglie con `Alarm::text`: al massimo cinque, entro 24 ore o ripetuti, visibili in Alarm & Timer.
- Il Wi-Fi si accende all'apertura e si spegne dopo un minuto senza tasti.
- Simulatore: `CHAIN_CAPTAIN_SIMU_POST` (file con la risposta, o uno stato come 503) e `_POST_BODY` (dove scrivere l'invio).

## Prove sul dispositivo

| Prova | Riuscita se |
|---|---|
| Chiave dal telefono, poi una domanda | risposta leggibile; nel log `POST: status 200` |
| Dieci domande, tempo dal rilascio alla risposta | sotto 5 secondi |
| Dieci frasi in italiano normali | almeno 9 capite |
| "Aggiungi latte e uova alla spesa", poi PREV | compaiono in Lists, poi spariscono |
| "Ricordami fra cinque minuti di..." | suona all'ora giusta e mostra il testo |
| "Timer di un minuto" | suona |
| Heap minimo nella riga `POST` | stabile dopo dieci domande |

## Funzioni ed effort

| Passo | Contenuto | Riusa | Da creare | Effort |
|---|---|---|---|---|
| 1 (fatto) | **Lists** in Daily: spesa e cose da fare, spunta coi tasti, scrittura dal telefono. Utile anche senza AI | `list_view`, `startWebForm` | archivio e app | basso |
| 2 (fatto) | **Assistant**: domanda a voce, risposta scritta | microfono, `Worker`, certificati, `connection` | invio HTTPS a pezzi, chiave dal telefono, consenso | medio |
| 3 (fatto) | **Comandi**: lista della spesa, appunti, sveglia, timer, promemoria, meteo | `alarm_service`, Lists, Quick Notes | elenco comandi, controllo dei valori, annulla | medio |
| 4 | **Note taker**: da Voice Memos trascrizione, riassunto e cose da fare, da leggere anche sul telefono | memo ADPCM, `startWebSite` | conversione in WAV durante l'invio | medio |
| 5 | **Voce**: legge le risposte | speaker, `audioWrite` | riproduzione mentre arriva | medio |
| 6 | Ricerca sul web, interprete | tutto il resto | poco | basso |

## Due strade per la voce

| | A pezzi: domanda, poi voce | Live API |
|---|---|---|
| Modelli | `gemini-3.5-flash-lite` e `gemini-3.8-flash-lite-tts` | `gemini-live-1` |
| Collegamento | HTTPS normale | WebSocket sempre aperto |
| Attesa | due richieste in fila | una sola, l'audio parte mentre si parla |
| Premi e parla | sì | sì, turni manuali |
| Rischio | basso | memoria e collegamento da tenere vivo |

Si comincia dalla prima. Si passa a Live solo se l'attesa misurata sul dispositivo è troppa. Microfono e speaker non
lavorano insieme, quindi niente interruzioni a voce. Niente ascolto continuo: batteria e riservatezza.

## Costi stimati, prezzi a pagamento dal 1/1/2027

| Uso | Stima |
|---|---|
| Domanda di 10 s, risposta scritta | 0,2 centesimi di dollaro |
| La stessa, letta a voce per 15 s | 0,6 centesimi |
| Memo di 5 minuti, trascritto e riassunto | 1-2 centesimi |
| 20 domande a voce al giorno | circa 4 dollari al mese |

Ipotesi: 32 token per secondo di audio, circa 1000 token di istruzioni, 500 di risposta compreso il ragionamento.
La ricerca su Google ha 5000 richieste gratuite al mese, poi 14 dollari ogni 1000.

## Vincoli verificati

- Audio accettato: WAV e L16 fra gli altri, fino a 20 MB per richiesta; ridotto a 16 kbps, un canale. Un memo di 5 minuti a
  16 kHz è circa 13 MB in base64: ci sta. L'ADPCM non è nominato, quindi va convertito.
- Voce in uscita: PCM a 24 kHz, 16 bit, anche mentre viene generata; italiano compreso.
- Con Interactions API le richieste restano salvate 55 giorni sul piano a pagamento, salvo `store=false`: sempre
  `store=false`.
- A pagamento Google non usa i contenuti per migliorare i prodotti e tiene registri per un tempo limitato contro gli abusi.
  In Europa vale lo stesso trattamento anche per la quota gratuita, ma un'app data ad altri deve usare il piano a pagamento.
- I termini dicono "for professional or business purposes, not for consumer use" e richiedono 18 anni: decide l'utente.
- La chiave resterebbe nella NVS non cifrata (niente flash encryption): chiave dedicata, limitata a Gemini, con tetto di
  spesa. Si inserisce dal telefono, mai nel repository o nei log.

## Limiti da rispettare

Attesa dalla fine della domanda alla risposta, comprensione dell'italiano col microfono di Capitano, memoria interna libera
durante l'invio. Se l'attesa supera i 5 secondi o le frasi capite sono meno di 9 su 10, fermarsi e parlarne.
