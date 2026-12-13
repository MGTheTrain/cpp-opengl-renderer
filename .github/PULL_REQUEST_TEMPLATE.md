# Checklist

- [ ] Pre-commit hooks pass locally (`pre-commit run --all-files`)
- [ ] clang-tidy passes locally (`find modules apps -name '*.cpp' -not -path '*/test/*' | xargs -P"$(nproc)" clang-tidy -p build-tidy --config-file=.clang-tidy`)
- [ ] Tests added or updated for changed behaviour, and they pass locally
- [ ] CI is green (build, tests, ASAN, CodeQL, Sonar)
- [ ] PR title follows conventional commits (e.g. `feat:`, `fix:`, `chore:`, `docs:`); breaking changes are marked with `!`
- [ ] Code follows the project [coding guidelines](../blob/main/docs/coding-guidelines.md)
- [ ] Release only: `version`, `Doxyfile`, `sonar-project.properties` and `vcpkg.json` are updated

# Description

<!-- What changes and why. -->

# Breaking changes

<!-- What consumers need to change, or "None". -->

# How to test

<!-- Steps or commands a reviewer can run to see the change. -->

# Reference

<!-- Link the issue this PR resolves, if any, e.g. Closes #42 -->
