# AI assistant with Gemini: evaluation

Requested by the user: ask by voice, get the answer, take notes, add to the shopping list.
Status: steps 1, 2 and 3 done in 0.25.0, compiled and seen in the simulator with invented answers. **Never tried with a real
key**: with a fake one the address answers with the expected error. Steps 4, 5 and 6 to do, on request. Data read on
2026-12-27 in the official documentation, now at <https://aistudio.google.com/docs> (`ai.google.dev` redirects there): pages
pricing, audio, function-calling, live-api, speech-generation, interactions-overview, terms.

## How it would work

1. In Assistant, hold OK and speak (30 seconds at most), then release.
2. Capitano sends the audio and the list of the commands it can carry out. Gemini understands the audio without a separate
   transcription.
3. Gemini answers with a text, or with a command: `add_to_list`, `take_note`, `set_alarm`, `start_timer`...
4. Capitano carries out the command with its own apps. It shows what it did, and for a few seconds PREV undoes it.
   IR macros are not there yet: they would always ask for OK before sending.

Gemini never sees files, networks, signals or the content of the lists: it receives the audio, the date and time, and the
last three questions with their answers (forgotten when the app closes or after five minutes).

## How it is made (0.25.0)

- **Lists** (`app_lists`), in Daily: Shopping, To do and Notes. OK checks an item off, "Remove done" cleans up, "Write" opens
  a page with everything on the phone. 40 items per list, 20 notes. File `lists/lists.txt`, with a backup copy
  (`common/text_file`).
- **Assistant** (`app_assistant`), in Daily. The first time it explains what is sent and asks for OK, then for the key from the
  phone (the page travels over the home network in http, like that of QR Codes). Arrows for key, model and "Forget the key".
- OK is held down, for 30 seconds at most. Each question is a single request: no separate transcription.
- `spoken_request` makes the 16 kHz WAV in base 64 while sending it, in 4 kB pieces. `Hal::httpPost()` sends it and logs only
  times, size, status and heap, never the contents.
- Gemini always answers with a function (`tool_choice: any`): `answer`, `add_to_list`, `check_off`, `show_list`, `take_note`,
  `set_alarm`, `set_reminder`, `start_timer`, `show_weather`. Several commands in one sentence are allowed. Values out of
  range are discarded in `assistant_data`, tested by `tests/assistant_test.cpp`.
- PREV undoes everything the sentence did. After a temporary error NEXT sends the same recording again.
- Reminders with a text are alarms with `Alarm::text`: five at most, within 24 hours or repeated, visible in Alarm & Timer.
- Wi-Fi turns on when the app opens and off after a minute without buttons.
- Simulator: `CHAIN_CAPTAIN_SIMU_POST` (file with the answer, or a status such as 503) and `_POST_BODY` (where to write what is
  sent).

## Tests on the device

| Test | Passed if |
|---|---|
| Key from the phone, then a question | readable answer; `POST: status 200` in the log |
| Ten questions, time from release to answer | under 5 seconds |
| Ten ordinary sentences in Italian | at least 9 understood |
| "Add milk and eggs to the shopping list", then PREV | they appear in Lists, then disappear |
| "Remind me in five minutes to..." | it rings at the right time and shows the text |
| "One minute timer for the pasta" | it rings and shows Pasta |
| Minimum heap in the `POST` line | stable after ten questions |

## Features and effort

| Step | Content | Reuses | To create | Effort |
|---|---|---|---|---|
| 1 (done) | **Lists** in Daily: shopping and things to do, checked off with the buttons, written from the phone. Useful without AI too | `list_view`, `startWebForm` | storage and app | low |
| 2 (done) | **Assistant**: spoken question, written answer | microphone, `Worker`, certificates, `connection` | HTTPS upload in pieces, key from the phone, consent | medium |
| 3 (done) | **Commands**: shopping list, notes, alarm, timer, reminders, weather | `alarm_service`, Lists, Quick Notes | list of commands, checks on the values, undo | medium |
| 4 | **Note taker**: from Voice Memos transcription, summary and things to do, to read on the phone too | ADPCM memos, `startWebSite` | conversion to WAV while sending | medium |
| 5 | **Voice**: reads the answers aloud | speaker, `audioWrite` | playback while it arrives | medium |
| 6 | Web search, interpreter | everything else | little | low |

## Two ways to the voice

| | In pieces: question, then voice | Live API |
|---|---|---|
| Models | `gemini-3.5-flash-lite` and `gemini-3.8-flash-lite-tts` | `gemini-live-1` |
| Connection | plain HTTPS | WebSocket always open |
| Wait | two requests in a row | only one, the audio leaves while speaking |
| Push to talk | yes | yes, manual turns |
| Risk | low | memory, and a connection to keep alive |

The first comes first. Live only if the wait measured on the device is too long. The microphone and the speaker do not work
together, so no interrupting by voice. No continuous listening: battery and privacy.

## Estimated costs, paid prices from 2027-01-01

| Use | Estimate |
|---|---|
| 10 s question, written answer | 0.2 US cents |
| The same, read aloud for 15 s | 0.6 cents |
| 5 minute memo, transcribed and summarized | 1-2 cents |
| 20 spoken questions a day | about 4 dollars a month |

Assumptions: 32 tokens per second of audio, about 1000 tokens of instructions, 500 of answer including the reasoning.
Google search has 5000 free requests a month, then 14 dollars per 1000.

## Verified constraints

- Accepted audio: WAV and L16 among others, up to 20 MB per request; reduced to 16 kbps, one channel. A 5 minute memo at
  16 kHz is about 13 MB in base64: it fits. ADPCM is not mentioned, so it must be converted.
- Voice output: PCM at 24 kHz, 16 bit, also while it is being generated; Italian included.
- With the Interactions API the requests stay stored for 55 days on the paid plan, unless `store=false`: always
  `store=false`.
- On the paid plan Google does not use the contents to improve its products and keeps logs for a limited time against abuse.
  In Europe the same treatment applies to the free quota too, but an app given to others must use the paid plan.
- The terms say "for professional or business purposes, not for consumer use" and require an age of 18: the user decides.
- The key would stay in the NVS, not encrypted (no flash encryption): a dedicated key, limited to Gemini, with a spending
  limit. It is entered from the phone, never in the repository or in the logs.

## Limits to respect

Wait from the end of the question to the answer, understanding of Italian with the microphone of Capitano, free internal
memory while sending. If the wait is over 5 seconds or fewer than 9 sentences out of 10 are understood, stop and discuss it.
