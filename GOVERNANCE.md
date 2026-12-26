# Governance

> [<- Back to README](README.md)

## Maintainers

| Maintainer | Areas ([CODEOWNERS](.github/CODEOWNERS)) |
| --- | --- |
| [@augustin-grosnon](https://github.com/augustin-grosnon) | Lead maintainer, emotions, static analysis, CI, releases |
| [@NeonMagique](https://github.com/NeonMagique) | Library core, wrapper, third-party dependencies |
| [@Annita23](https://github.com/Annita23) | Documentation |
| [@milimarg](https://github.com/milimarg) | Documentation, README |

## Decision rules

- Every change reaches `main` through a pull request approved by a maintainer other than its author. A new push dismisses earlier approvals, and every review thread must be resolved.
- The Build and Lint workflows must pass.
- Changes to the [areas kept by the maintainers](CONTRIBUTING.md#areas-kept-by-the-maintainers) and breaking API changes need an issue first.
- A rejected contribution gets a written reason in its pull request or issue.

## Disagreements

1. The author and the reviewer discuss in the pull request or issue.
2. If they do not agree, the code owner of the area decides.
3. If the code owner is the author or the reviewer, the lead maintainer decides.

## Releases

A maintainer releases when `main` holds a change users need:

- `MAJOR` for a breaking change of the C ABI or an adapter's public API.
- `MINOR` for new features.
- `PATCH` for fixes. A security or crash fix is released as soon as it is merged.

The steps are in [Versioning](VERSIONING.md).

## Long-term maintenance

The project started as an Epitech Innovative Project (EIP), a student project. Once the EIP ends, [@augustin-grosnon](https://github.com/augustin-grosnon) maintains it alone on a best-effort basis:

- Security reports ([SECURITY.md](SECURITY.md)) are handled first.
- Issues and pull requests are answered, possibly later than the [response times](CONTRIBUTING.md#response-times).
- Dependabot proposes updates of the GitHub Actions and of the C# test harness. The native dependencies are updated by hand.
- New features depend on contributions. The [roadmap](ROADMAP.md) lists those that are welcome.

If maintenance stops, the README gets a final status (what works, known issues, open work) and the repository is archived. The Apache License 2.0 lets anyone fork it and continue.
