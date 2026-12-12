# Contributing

## Branch and release workflow

- Create feature, fix, documentation and CI branches from `devel`, and open
  pull requests against `devel`. Changes do not land directly on `main`.
- Keep `devel` green under the **Required tests** check, which runs
  `scripts/test.sh` on Linux, macOS and Windows.
- To release, update the version in `kinmokusei.toml` (the package version
  and the `ffi` module version) and add `release/vX.Y.Z.md`, then open a pull
  request from `devel` to `main`.
- After the pull request is merged, run the **Publish release** workflow from
  `main` with the version tag. It tags the exact `main` head as `vX.Y.Z` and
  `ffi/vX.Y.Z` and publishes the GitHub release.
- Use `hotfix/*` branches, based on `main`, only for urgent corrections.
  After the hotfix release, merge `main` back into `devel` with a pull
  request.
- Pull requests to `main` are accepted only from this repository's `devel`
  or `hotfix/*` branches.

Repository rulesets protect `main` and `devel`: they require pull requests and
the **Required tests** check, and reject deletion and force pushes. `main`
also requires the **Require approved main source** check and accepts merge
commits only. The **Documentation** workflow builds the site in `docs/` with
VitePress and publishes it to GitHub Pages when `docs/` changes on `main`.

## Changes to the bindings

`raylib.km`, the FFI layer and the documentation in `docs/api/` and
`docs/coverage.md` are generated; change the generator in `generator/` and
regenerate them as described in the README. `scripts/test.sh` fails when the
generated files differ from the generator's output.

raylib's sources in `ffi/raylib/` are included unmodified.
