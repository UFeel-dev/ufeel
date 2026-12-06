# Tools

## Simulate HeartBeat

- `simulate_heartbeat_server.py`: Runs a web server to simulate the heartbeat when you cannot use a working sensor. It answers every `GET` on `localhost:8000` with a random `{"bpm": N}` between 50 and 200.

  ```bash
  python3 Tools/simulate_heartbeat_server.py
  ```

  On Windows, run it with `python` instead of `python3`.

## Test CI

- `test-ci-with-act.sh`: Runs CI jobs locally with [act](https://nektosact.com) on a copy of the working tree in `ufeel-act/` (git-ignored). Requires `act` and Docker.

  ```bash
  Tools/test-ci-with-act.sh [lint|build|release]...
  ```

  - Runs the given jobs in order, `lint build` by default.
  - `lint` and `build` run as a pull request to `main`. act has no Windows runner, so `build` runs the Linux job only.
  - `release` runs the Linux package job as a push to `release`: it checks `VERSION` and the changelog, builds, tests the archive and leaves it in `ufeel-act/`. It never creates a tag or a release.
  - Afterwards it runs `./build.sh clean` and gives the copy back to your user.
