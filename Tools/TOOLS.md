# Tools

## Simulate HeartBeat

- `simulate_heartbeat_server.py`: Runs a web server to simulate the heartbeat when you cannot use a working sensor. It answers every `GET` on `localhost:8000` with a random `{"bpm": N}` between 50 and 200.

  ```bash
  python3 Tools/simulate_heartbeat_server.py   # Linux
  python Tools/simulate_heartbeat_server.py    # Windows
  ```

## Test CI

- `test-ci-with-act.sh`: Runs CI jobs locally with [act](https://nektosact.com) on a copy of the working tree in `ufeel-act/` (git-ignored). Requires `act` and Docker.

  ```bash
  Tools/test-ci-with-act.sh [lint|build|release]...
  ```

  - Runs the given jobs in order, `lint build` by default.
  - `lint` and `build` run as a pull request to `main`. `build` runs the Linux entry of the build job: build, package, C++ tests and C# adapter tests in the Linux CI image. The Windows entry needs a Windows runner, so act skips it.
  - `release` runs the `linux` job of the release workflow as a push to `release`: it reads `VERSION` (and fails if its tag already exists on GitHub or if the changelog has no section for it), builds, tests the archive, and leaves the Linux archives in `ufeel-act/`. The `windows` job needs a Windows runner and the `release` job, which creates the tag and the release, needs both packages, so act runs neither.
  - Afterwards it runs `./build.sh clean` and gives the copy back to your user.
