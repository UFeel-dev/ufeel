# AGENTS.md

UFeel is a native C++ library with a C ABI. It covers emotion recognition, eye tracking, hand and body tracking, face recognition, speech to text and heart rate. See the [README](README.md).

## Setup and build

- Environment and requirements: [README](README.md#requirements), [Docker](docker/linux/README.md) (recommended), [Windows build](README.md#windows)
- Third-party libraries (submodules, `build-deps.sh`): [README](README.md#clone), [notices](THIRD_PARTY_NOTICES.md)
- Commands: `./build.sh --help`, [README](README.md#build-and-test)
- Feature flags (`UFEEL_ENABLE_*`): [README](README.md#selecting-features), [Architecture](docs/architecture.md#feature-flags)
- Clang tooling setup: [README](README.md#linux-with-docker)

## Codebase

- Layers, layout, adding a feature: [Architecture](docs/architecture.md)
- Public C API: [Wrapper/include/ufeel.h](Wrapper/include/ufeel.h)
- Language adapters (C#, C++): [Adapters/](Adapters), [architecture](docs/architecture.md#add-an-adapter)
- Features: [emotions](docs/emotions.md), [eye tracking](docs/eye-tracking.md), [hand tracking](docs/hand-tracking.md), [body tracking](docs/body-tracking.md), [face recognition](docs/face-recognition.md), [speech to text](docs/speech-to-text.md), [heart rate](docs/heart-rate.md)
- Dev tools: [Tools/TOOLS.md](Tools/TOOLS.md)

## Quality

- Tests: [Testing](docs/testing.md)
- Format: `./build.sh format` ([.clang-format](.clang-format)), lint: `./build.sh lint` ([.clang-tidy](.clang-tidy))
- CI: [lint](.github/workflows/lint.yml), [build and unit tests](.github/workflows/build.yml), [nightly](.github/workflows/feature-matrix.yml), [release](.github/workflows/release.yml), [Docker images](.github/workflows/docker-images.yml) (shared steps in [.github/actions](.github/actions))

## Contributing

- Process, coding standards, commit format: [CONTRIBUTING.md](CONTRIBUTING.md)
- PR template: [.github/PULL_REQUEST_TEMPLATE.md](.github/PULL_REQUEST_TEMPLATE.md)
- Reviewers: [.github/CODEOWNERS](.github/CODEOWNERS)
- Releases and tags: [VERSIONING.md](VERSIONING.md)

## Policies

- [Security](SECURITY.md) | [Disclaimer](DISCLAIMER.md) | [Code of conduct](CODE_OF_CONDUCT.md)
- Licenses: [LICENSE](LICENSE), [third-party notices](THIRD_PARTY_NOTICES.md)
