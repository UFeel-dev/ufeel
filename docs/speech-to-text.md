# Speech to text

> [<- Back to README](../README.md)

UFeel turns what the player says into text, on the computer, with [Vosk](https://alphacephei.com/vosk/). The package ships small models for three languages, in `models/SpeechToText/`:

| Language | Model |
| --- | --- |
| French | `vosk-model-small-fr-0.22` |
| English | `vosk-model-small-en-us-0.15` |
| German | `vosk-model-small-de-0.15` |

`ufeel_create()` takes the path of one of them. `ufeel_set_speech_model()` changes it later, and clears the vocabulary. Without a model, speech to text reports `UFEEL_STATUS_UNSUPPORTED_FEATURE`.

Speech is off until `ufeel_set_speech_to_text_enabled()` turns it on.

## Read the speech

| Function | Use it for |
| --- | --- |
| `ufeel_get_speech_to_text_result()` | The latest text, to display. It is cleared after 3 s, or the delay set with `ufeel_set_speech_clear_delay()` |
| `ufeel_poll_speech_utterance()` | Commands. Each utterance comes once, so a game acts once |

An utterance starts with partial events, which change while the player speaks, and ends with a final one. Every event has the words with their confidence from 0 to 1 and their timing, and the level of the microphone. The queue keeps the 32 latest events, so read it every frame.

## Recognize commands

Give the phrases of your game with `ufeel_set_speech_vocabulary()`. The recognizer then only looks for these words, which makes it much more reliable than free dictation.

- Write the phrases in lowercase.
- A word the model does not know is ignored. `ufeel_is_speech_word_known()` tells which ones it knows.
- Other speech gives no text, or the word `[unk]` in an utterance.
- Check the confidence of each word before a command that cannot be undone.
- A headset keeps the sounds of the game out of the microphone.

## React faster

An utterance ends after 0.5 s of silence. `ufeel_set_speech_endpointer()` changes this delay. The model needs at least 0.2 s, or up to 0.7 s when it is unsure of the last words. A short delay suits commands, a long one suits sentences.

[`ufeel_speech_eval`](../Tools/TOOLS.md#speech-evaluation) replays recorded clips to compare settings.

## Microphones

`ufeel_get_microphones_result()` lists them with an id that stays the same across runs, and `ufeel_set_microphone()` selects one. Without a choice, UFeel uses the default microphone of the system. It starts again by itself when the microphone comes back or the sound server restarts. On Linux, it also switches at once when the default microphone changes or the selected one is plugged in again. On Windows, this happens the next time the capture starts.

## Status

| `UFEEL_SPEECH_STATUS_*` | Meaning |
| --- | --- |
| `VALID` | A text is available |
| `NO_SPEECH` | Nothing recognized yet, or the text was cleared |
| `DISABLED` | Speech is turned off |
| `UNSUPPORTED_FEATURE` | Speech is not built in, or no model was given |
| `INTERNAL_ERROR` | Unexpected failure |
