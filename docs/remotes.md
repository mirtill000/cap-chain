# Remotes

Estende IR Copy: telecomandi con nome, pulsanti con nome e macro. Si trova nella cartella Daily. IR Copy resta identica:
i suoi segnali compaiono in Remotes come telecomando "IR Copy" e si possono usare nelle macro.

Stato: provato sul dispositivo; "funzionante" riferito dall'utente, senza dettagli su apparecchi e macro.

## Uso

- **New remote**, nome, **Add button**, nome, poi premere il tasto del telecomando originale verso il Chain Captain.
- OK invia subito; tenendolo premuto il segnale si ripete, utile per il volume.
- **Edit** rinomina, copia di nuovo o elimina. Eliminare un pulsante lo toglie anche dalle macro.
- **New macro**, **Add step**: ogni passo invia un segnale e poi attende da 0 a 20 s. Il tasto rosso la interrompe.

Limiti: 12 telecomandi da 32 pulsanti, 128 segnali in tutto, 12 macro da 16 passi, nomi di 16 caratteri.

## File `.ir` di Flipper Zero

**Files, Send and receive** mostra un codice QR: il telefono, sulla stessa rete, apre una pagina servita dal dispositivo
da cui scaricare ogni telecomando o aggiungerne uno. L'indirizzo contiene un codice casuale e la pagina esiste solo
finché la schermata è aperta; la connessione è in chiaro nella rete locale.

- Importa `raw` e, fra i `parsed`, NEC, NECext, NEC42, Samsung32, SIRC, SIRC15, SIRC20, RC5, RC5X, RC6,
  Kaseikyo, Pioneer, RCA. Gli altri
  protocolli e le portanti fuori da 20-60 kHz sono contati come "Not supported".
- I primi 32 pulsanti di un file, finché ci sono posti liberi. Un segnale `raw` più lungo di 1024 impulsi si ferma
  all'ultima pausa di almeno 5 ms; se non ce n'è, è scartato.
- Esporta come `parsed` i singoli blocchi NEC, NECext e Samsung32, il resto come `raw` con tutte le durate.
- I tempi dei protocolli sono confrontati con il codificatore di `ir-ctl` (v4l-utils) e con quello del firmware Unleashed
  (`docs/universal.md`).

## Limiti noti

- Si copia un solo blocco: la cattura finisce dopo 12 ms di silenzio o 512 impulsi, come in IR Copy. I climatizzatori che
  usano più blocchi distanziati possono non funzionare.
- Ai segnali Sony (SIRC) si aggiungono le ripetizioni richieste: tre invii ogni 45 ms.
- RC5 e RC6 (Philips e altri) alternano un bit a ogni pressione: due invii uguali di seguito possono contare come uno.
- La portante è sempre 38 kHz.

## File

Segnali in `ir/slotN.bin`, stesso formato di IR Copy: 0-4 di IR Copy, 16-143 di Remotes. Nomi e macro in
`ir/remotes.dat` (testo con somma di controllo), copia precedente in `remotes.bak`; un file rovinato diventa
`remotes.bad`. Il codice è in `main/apps/app_remotes/`; letture e scritture passano da `common::Worker`.
