# Assistente AI con Gemini: valutazione

Richiesta dall'utente: chiedere a voce, avere la risposta, prendere appunti, aggiungere alla lista della spesa.
Stato: solo valutazione, niente codice. Dati letti il 27/12/2026 nella documentazione ufficiale, ora in
<https://aistudio.google.com/docs> (`ai.google.dev` rimanda lì): pagine pricing, audio, function-calling, live-api,
speech-generation, interactions-overview, terms. Da ricontrollare prima di scrivere codice.

## Come funzionerebbe

1. In Assistant si tiene premuto OK e si parla (al massimo 30 secondi), poi si lascia.
2. Capitano invia l'audio e l'elenco dei comandi che sa eseguire. Gemini capisce l'audio senza una trascrizione a parte.
3. Gemini risponde con un testo, oppure con un comando: `add_to_list`, `take_note`, `set_alarm`, `start_timer`...
4. Il comando lo esegue Capitano, con le proprie app. Mostra che cosa ha fatto e per qualche secondo PREV annulla.
   Le macro IR chiedono sempre OK prima dell'invio.

Gemini non vede mai file, reti o segnali: riceve l'audio e, per le liste, solo i nomi delle liste.

## Funzioni ed effort

| Passo | Contenuto | Riusa | Da creare | Effort |
|---|---|---|---|---|
| 1 | **Lists** in Daily: spesa e cose da fare, spunta coi tasti, scrittura dal telefono. Utile anche senza AI | `list_view`, `startWebForm` | archivio e app | basso |
| 2 | **Assistant**: domanda a voce, risposta scritta | microfono, `Worker`, certificati, `connection` | invio HTTPS a pezzi, chiave dal telefono, consenso | medio |
| 3 | **Comandi**: lista della spesa, appunti, sveglia, timer, promemoria, meteo | `alarm_service`, Lists, Quick Notes | elenco comandi, controllo dei valori, annulla | medio |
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

## Da misurare al passo 2

Attesa dalla fine della domanda alla risposta, comprensione dell'italiano col microfono di Capitano, memoria interna libera
durante l'invio. Se l'attesa supera i 5 secondi o le frasi capite sono meno di 9 su 10, fermarsi e parlarne.
