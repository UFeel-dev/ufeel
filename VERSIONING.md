# Versioning

UFeel follows [Semantic Versioning 2.0.0](https://semver.org/).

Versions use the format `MAJOR.MINOR.PATCH`.

Until `1.0.0`, UFeel is considered unstable:

* `MINOR` versions may contain breaking changes and new functionality.
* `PATCH` versions contain backward-compatible fixes.
* Pre-release versions use standard SemVer identifiers, such as `0.2.0-alpha.1`.

From `1.0.0` onward:

* `MAJOR` versions contain breaking changes.
* `MINOR` versions contain backward-compatible functionality.
* `PATCH` versions contain backward-compatible fixes.

The version applies to the public UFeel API and its compatibility. Internal implementation changes do not require a version change unless they affect the public API, ABI, or documented behavior.

Git tags use the `v` prefix, for example `v0.2.0` or `v0.2.0-alpha.1`.

Published version tags are annotated and must not be moved or reused.

## Publishing a release

The current version is stored in the [`VERSION`](VERSION) file, without the `v` prefix.

1. Set `VERSION` to the new version on `main`, for example `0.2.0` or `0.2.0-alpha.1`, and add its `## [<VERSION>]` section to the [changelog](CHANGELOG.md).
2. Push that commit to the `release` branch.

The [release workflow](.github/workflows/release.yml) then builds the Linux and Windows packages and the adapters, moves each package and tests it with the C# adapter tests, creates the annotated tag `v<VERSION>` on the pushed commit and publishes a GitHub release with:

| Archive | Content of `ufeel-v<VERSION>/` |
| --- | --- |
| `ufeel-v<VERSION>-linux-windows-x86_64.zip` | `linux/` and `windows/` packages |
| `ufeel-v<VERSION>-linux-x86_64.zip` | `linux/` package |
| `ufeel-v<VERSION>-windows-x86_64.zip` | `windows/` package |
| `ufeel-v<VERSION>-adapter-csharp-x86_64.zip` | `adapters/csharp/`: the sources in `UFeel.Core/`, the assembly in `lib/UFeel.Core.dll`, and the `linux/` and `windows/` packages |
| `ufeel-v<VERSION>-adapter-cpp-x86_64.zip` | `adapters/cpp/`: the sources in `UFeel/`, and the `linux/` and `windows/` packages with the prebuilt adapter in their `lib/` |

and `SHA256SUMS`. Each package holds its debug info in `.debug/`. Every archive holds the same `ufeel-v<VERSION>/` folder, like `package/release`. An adapter archive is enough on its own: the adapter finds the package of its platform in its folder.

Each platform job builds the adapters with its package, so an adapter that does not build on one platform fails the release. The adapter sources and the C# assembly come from the Linux job, the packages and the prebuilt C++ adapter from the job of their platform. The [Unity package](https://github.com/UFeel-dev/ufeel-unity) and the [Godot addon](https://github.com/UFeel-dev/ufeel-godot) download the C# adapter archive of the version they are pinned to.

A version with a pre-release identifier (`-alpha.1`, `-rc.1`, ...) is published as a pre-release. Nothing is published if `VERSION` is invalid, has no changelog section or already has a tag, or if a package fails.

To check a release without publishing it, run the workflow manually from the Actions tab on any branch: it builds and tests both packages and keeps the archives as artifacts.
