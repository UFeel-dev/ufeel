# Contributing

> [<- Back to README](README.md)

Bug fixes, tests, performance work, documentation, new input devices and new adapters are welcome. For a new feature or a large change, open an issue first so we can agree on it.

Issues labeled [good first issue](https://github.com/UFeel-dev/ufeel/labels/good%20first%20issue) suit newcomers, [help wanted](https://github.com/UFeel-dev/ufeel/labels/help%20wanted) marks tasks we want help with, and the [roadmap](ROADMAP.md) lists the larger ones.

## Areas kept by the maintainers

You can propose changes to everything, but these areas need an issue first, and a maintainer makes the change:

- The C API (`Wrapper/include/ufeel.h`) and the public API of the adapters, since games depend on them (see [Versioning](VERSIONING.md)).
- The emotion model in `models/Emotions/`, which is trained outside this repository.
- The CI workflows and the release process (`.github/`, `VERSION`).
- The licenses, `THIRD_PARTY_NOTICES.md` and `.clang-tidy`.

## Make your change

- Follow the structure and style of the code around it.
- Keep the public APIs compatible, and update the documentation when they grow.
- Avoid new dependencies, and code that works on one platform only.
- Add a test for every bug you fix and every feature you add. Where it goes is in [Testing](docs/testing.md#rules).
- A new top-level folder must be added to the `sparse-checkout` list of `lint.yml`.

Run `pre-commit install` once. It formats the C++ files you commit with clang-format 22, and the C# ones.

## Check it

```bash
./build.sh test          # every test that needs no device
./build.sh test-csharp   # after a change to the C# adapter or the C API
./build.sh lint          # --fix applies the fixes
```

CI refuses any lint warning or unformatted file. [`Tools/test-ci-with-act.sh`](Tools/TOOLS.md#test-ci) runs the CI on your computer.

## Send it

1. Fork the repository and create a branch from `main`.
2. Keep each commit to one change, and follow [Conventional Commits](https://www.conventionalcommits.org/) with a lowercase summary, such as `fix(deps): report a missing windows sdk before building`. The types are `feat`, `fix`, `docs`, `test`, `build`, `ci` and `refactor`.
3. Update `Unreleased` in the [changelog](CHANGELOG.md) when users will notice the change.
4. Open a pull request that says what changed, why, and what its limits are.

Commits such as these are sent back:

- `value`, which explains nothing
- `feat: add bpm music + link the sensor server + update the python server`, which holds several changes

## Response times

We aim to answer new issues and pull requests within 7 days, and to review a pull request that passes CI within 14 days. If we refuse one, we give the reason in writing. The decision rules are in [Governance](GOVERNANCE.md).

## License

Your contribution is licensed under [Apache 2.0](LICENSE), patent grant included, like the rest of the project. There is no agreement to sign. Only send code you have the right to share, without patent claims you cannot license, and keep the existing copyright notices. Code from proprietary generators is refused when its license forbids redistribution.
