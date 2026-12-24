# Tools

> [<- Back to README](../README.md)

## Simulate a heart-rate sensor

- `simulate_heartbeat_server.py`: Stands in for a heart-rate sensor. It answers every `GET` on `localhost:8000` with a random `{"bpm": N}`, around 75 and always between 40 and 180.

  ```bash
  python3 Tools/simulate_heartbeat_server.py
  ```

  On Windows, run it with `python` instead of `python3`.

## Gaze evaluation

- `ufeel_gaze_recorder`: Records the camera while a player follows a dot for about 3 minutes, with the head straight, turned, tilted, closer and further. Built with `-DUFEEL_BUILD_GAZE_RECORDER=ON`, which downloads raylib when it is not installed.

  ```bash
  build/release/ufeel_gaze_recorder --output ~/gaze-recordings/player1 --distance-mm 600
  ```

  - `--session gestures`: records blinks, winks, closed eyes, looks held on buttons, reading, speaking and smiling instead, in about 5 minutes. Each part waits for Space, and S skips it.
  - `--camera` and `--size`: the camera index and the picture size, 1280x720 by default.
  - `--screen-mm`: the screen size, for example `520x320`, when the system reports a wrong one.
  - A recording holds the video of the player and takes about 1.2 GB, or 2 GB for the gestures. Ask for their consent, keep it on the computer and never commit it. Quitting early deletes it.

- `ufeel_gaze_eval`: Replays recordings through the eye tracking, without a calibration, with one, and with one that includes the head movement. Prints for each phase the error in degrees, the jitter, the share of frames in the right ninth of the screen, with the right direction flags and lost, and the time to reach a new target, which includes the reaction of the player.

  ```bash
  build/release/ufeel_gaze_eval --models models ~/gaze-recordings/*
  ```

  - `--scale`: shrinks the pictures first, to compare camera resolutions.

## Speech evaluation

- `ufeel_speech_eval`: Replays 16 kHz mono 16-bit WAV clips through the speech recognizer and prints one JSON line per final utterance (`--partials` adds the partials), with each word's confidence and timing relative to the clip. `time` is when the event came, so `time` minus the last word's `end` is the latency. Each clip is followed by 1 s of silence. Built with the library when speech-to-text is enabled.

  ```bash
  build/release/ufeel_speech_eval --model package/release/linux/models/SpeechToText/vosk-model-small-fr-0.22 \
      --phrases phrases.txt --mode 1 --end-silence 0.25 clips/*.wav > results.jsonl
  ```

  - `--phrases`: one phrase per line, the vocabulary given to `ufeel_set_speech_vocabulary()`. Lines starting with `#` are skipped.
  - `--mode` and `--end-silence`: the `ufeel_set_speech_endpointer()` mode and end silence.
  - Record the clips locally, they are not committed.

## Test CI

- `test-ci-with-act.sh`: Runs CI jobs locally with [act](https://nektosact.com) on a copy of the working tree in `ufeel-act/` (git-ignored). Requires `act` and Docker.

  ```bash
  Tools/test-ci-with-act.sh [lint|build|release]...
  ```

  - Runs the given jobs in order, `lint build` by default.
  - `lint` and `build` run as a pull request to `main`. act has no Windows runner, so `build` runs the Linux job only.
  - `release` runs the Linux package job as a push to `release`. It checks `VERSION` and the changelog, builds, tests the moved package and leaves it as `linux.tar`, with the adapters as `adapters.tar`, in `ufeel-act/`. It never creates a tag or a release.
  - Afterwards it runs `./build.sh clean` and gives the copy back to your user.
