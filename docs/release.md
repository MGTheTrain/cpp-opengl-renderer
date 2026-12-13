# Release Process

## Versioning

Packages follow [semantic versioning](https://semver.org/) with environment-specific suffixes:

| Environment | Trigger | Version format | Example |
|---|---|---|---|
| Dev | PR to `main` | `x.y.z-beta-<run>` | `0.17.0-beta-42` |
| QA | Push to `main` | `x.y.z-alpha-<run>` | `0.17.0-alpha-42` |
| Release | Git tag `v*.*.*` | `x.y.z` | `0.17.0` |

Which part to bump follows the conventional commits since the last release:

| Change | `0.x` (initial development) | `≥ 1.0.0` |
|---|---|---|
| Breaking (`!` / `BREAKING CHANGE`) | minor | **major** |
| New feature (`feat:`) | minor | minor |
| Fix or anything else | patch | patch |

`0.x` means the API may still change. `1.0.0` will mark the public API (the headers in
`modules/*/include`) as stable; from then on, breaking it requires a major release.

## Creating a Release

**1. Bump the version** in all of these files:

| File | Field |
|---|---|
| `version` | the whole file, e.g. `0.17.0` |
| `Doxyfile` | `PROJECT_NUMBER` |
| `sonar-project.properties` | `sonar.projectVersion` |
| `vcpkg.json` | `version` |

Optionally check the packages locally (output in `packages/`):
```bash
make package
```

**2. Commit, push to `main` and wait until CI on `main` is green:**
```bash
git commit -m "chore(release): prepare v0.17.0"
git push origin main
```

**3. Create and push an annotated tag:**
```bash
git tag -a v0.17.0 -m "Release v0.17.0

- Summary of changes"
git push origin v0.17.0
```

Pushing the tag triggers the release pipeline, which builds all platforms, runs the tests and
attaches these packages to the GitHub Release:

| Platform | Package |
|---|---|
| Linux | `cpp-opengl-renderer_<version>_amd64.deb`, `cpp-opengl-renderer-<version>-Linux.zip` |
| macOS | `cpp-opengl-renderer-<version>-Darwin.zip` |
| Windows | `cpp-opengl-renderer-<version>-win64.zip` |
| Web | `cpp-opengl-renderer-<version>-web.zip` |

The new version also resets SonarCloud's *new code* period, which the quality gate is measured against.

## Package Installation

**Linux (DEB):**
```bash
sudo apt install ./cpp-opengl-renderer_0.17.0_amd64.deb
```

**Linux / macOS (ZIP):**
```bash
unzip cpp-opengl-renderer-0.17.0-Linux.zip    # macOS: cpp-opengl-renderer-0.17.0-Darwin.zip
```

**Windows (ZIP):**
```powershell
Expand-Archive -Path "cpp-opengl-renderer-0.17.0-win64.zip" -DestinationPath "C:\path\to\destination"
```

**Web (ZIP):** extract it and serve the contents with any static web server, e.g. the nginx
dev container in `.devcontainer/nginx` (see the README's *Web build* section).
