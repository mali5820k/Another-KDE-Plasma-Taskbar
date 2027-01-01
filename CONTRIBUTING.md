# Contributing to Another KDE Plasma Taskbar

AKPT targets KDE Plasma on Wayland. You can check a source build or an
existing release archive from the repository root. Run as your regular user.

```sh
./packaging/check-distribution.sh --list
./packaging/check-distribution.sh fedora 45
./packaging/check-distribution.sh ubuntu 26.04 --source --cleanup
./packaging/check-distribution.sh debian 13 --cleanup
```

The first check downloads the selected distribution. Later checks reuse
its cache. Use `--cleanup` by itself after the distro and version to clear
just that cache. See [distribution checks](docs/ARCHITECTURE.md#repeatable-distribution-checks)
for prerequisites, binary testing and limitations.

## Reporting a problem

Please say whether the problem also happens with the default layout and
built-in components. Include the affected provider or widget version if
you use one. For third-party issues, share a minimal example with its
maintainer. Suggestions for new behavior belong in a feature request.

For a security issue, use GitHub’s private vulnerability reporting option
if available, or contact the maintainer privately through their profile.
Keep sensitive details out of public issues. Remove personal paths, tokens,
notification contents and network names from attachments.

## Making a change

Start with the [source build](README.md#build-and-run). Keep changes focused,
add a regression test for fixes and run `git diff --check`. Follow
`.clang-format` for C++ and include any new third-party notices in
[ExternalLicenses.md](ExternalLicenses.md). Keep Qt dynamically linked.

- Core only — `cmake --preset headless && cmake --build --preset headless && ctest --preset headless`.
  For sanitizers add `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` to configuration in a fresh build.
- Qt and runtime — `ctest --test-dir build --output-on-failure`. Check
  `ctest --test-dir build -N` for the tests your dependencies enabled.
- [Virtual KWin, package and recovery checks](docs/ARCHITECTURE.md#testing)
  run separately from the core build. Include the test environment and
  any checks you couldn't run in the pull request.

A standalone [widget](docs/WIDGETS.md) or [provider](sdk/provider-example/README.md)
can ship separately and follow its own release schedule. For a core change,
explain which existing extension point falls short.
