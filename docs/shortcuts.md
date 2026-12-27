# Scorciatoie

Dalla 0.29.0 tenere premuto un tasto per circa 0,75 secondi apre un'app senza passare dal menu.

| Tasto tenuto | All'inizio | Cosa succede |
|---|---|---|
| PREV | Voice Memos | registra subito; OK ferma e salva |
| OK | Assistant | ascolta subito e invia al rilascio; senza chiave o consenso mostra la schermata che li chiede |
| NEXT | Light | si accende |

Si cambiano in Settings, Shortcuts: per ogni tasto un'app qualsiasi o "Nothing". Il tasto rosso resta sempre Home.

## Dove valgono

- **Dashboard**: la barra in basso si riempie con il nome dell'app. Lasciare il tasto prima della fine annulla.
- **In standby** (schermo spento, attenuato o con il salvaschermo): ovunque ci si trovi, anche dentro un'app, che si
  chiude come con il tasto rosso. Una pressione breve accende soltanto lo schermo, come prima.
- **Con il menu o un'app attivi** non valgono: lì i tasti tenuti servono già a scorrere, scrivere e parlare.

"In standby", in fondo alla pagina, le disattiva a schermo spento: serve se i tasti si premono da soli in tasca, perché
quella di Assistant invia ciò che sente a Gemini.

## Limiti

- Da dispositivo **spento** non funzionano: lo accende solo il tasto rosso (o la sveglia).
- Un testo che si stava scrivendo quando lo schermo si è spento va perso, come uscendo con il tasto rosso.
- BLE Remote usa anche la pressione che accende lo schermo: lì le scorciatoie non valgono.
- Sulla dashboard OK agisce al rilascio, non più alla pressione, perché può diventare lunga. Con "Nothing" su OK torna
  come prima.

## Codice

- `app_launcher/held_key.h`: i tempi (prova: `tests/held_key_test.cpp`). `held_apps`: scelte salvate in `hold_apps`.
- `AppLauncher::_update_hold()` con il launcher aperto, `onLauncherSleeping()` con un'altra app aperta.
- Un'app che vuole cominciare subito chiama `launcher::takeOpenedByHold(getAppInfo().name)` in `onOpen()`. Il tasto ancora
  premuto non le dà eventi: `Button::isDown()` o `Hal::anyButtonDown()` dicono se è stato lasciato.

## Prove sul dispositivo

Tutto è compilato e visto nel simulatore, non ancora provato sul dispositivo.

1. Dalla dashboard: i tre tasti, poi un tasto lasciato a metà barra.
2. Con lo schermo spento da un minuto, a batteria e con Power Save attivo: gli stessi tre.
3. Con lo schermo spento dentro Weather: tenere NEXT.
4. Assistant: tenere OK, parlare, lasciare. L'inizio della frase si sente? Aspettare "Listening...".
5. La durata è giusta? È `FireMs` in `held_key.h`.
