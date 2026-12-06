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

The [release workflow](.github/workflows/release.yml) then runs `./build.sh all` on Linux and on Windows, checks that each archive holds the expected files and passes the C# adapter tests, creates the annotated tag `v<VERSION>` on the pushed commit, and publishes a GitHub release with four archives and their `SHA256SUMS`. Each archive holds a `ufeel-v<VERSION>-<platform>-x86_64/` folder: the Linux package `ufeel-v<VERSION>-linux-x86_64.tar.gz`, the Windows package `ufeel-v<VERSION>-windows-x86_64.zip`, and their debug info `ufeel-v<VERSION>-linux-x86_64-debug.tar.gz` and `ufeel-v<VERSION>-windows-x86_64-debug.zip`. A version with a pre-release identifier (`-alpha.1`, `-rc.1`, ...) is published as a pre-release. The workflow fails before building if `VERSION` is not a valid version, has no changelog section or if its tag already exists, and publishes nothing if either package fails.

To check a release before publishing it, run the workflow manually from the Actions tab (`workflow_dispatch`) on any branch. It builds and tests both packages and keeps them as workflow artifacts, but creates no tag and no release. An existing tag only adds a notice.
