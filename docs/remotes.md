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
