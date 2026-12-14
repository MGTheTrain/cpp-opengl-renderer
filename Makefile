# Thin entry point over CMake presets and scripts/ (macOS / Linux).
# Windows: use scripts/build.ps1 or the presets directly.
#
#   make help                      list targets
#   make test PRESET=release       any preset: debug | release | tidy | coverage | asan
#   make package REVISION=alpha-1  versioned package suffix

PRESET   ?= debug
REVISION ?=
JOBS     ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)
PROJECT_VERSION := $(shell sed -n 's/.*"version-string": *"\([^"]*\)".*/\1/p' vcpkg.json)

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  GENERATORS ?= TGZ ZIP
else
  GENERATORS ?= TGZ ZIP DEB
endif

# Headless Linux (CI, devcontainer): run GL tests under Xvfb when available.
ifeq ($(UNAME),Linux)
  ifeq ($(DISPLAY),)
    XVFB := $(shell command -v xvfb-run >/dev/null 2>&1 && echo xvfb-run -a)
  endif
endif

REV_ARG := $(if $(REVISION),-DREVISION_NUMBER=$(REVISION))

.DEFAULT_GOAL := help
.PHONY: help bootstrap configure build test debug release package web web-package \
        lint tidy asan sonar docs clean distclean

help: ## Show this help
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) \
	  | awk 'BEGIN {FS = ":.*## "}; {printf "  \033[36m%-12s\033[0m %s\n", $$1, $$2}'

bootstrap: ## Init the vcpkg submodule and build the vcpkg tool (re-run after host/container switch)
	git submodule update --init third-party/vcpkg
	third-party/vcpkg/bootstrap-vcpkg.sh -disableMetrics

# --- Generic preset targets (PRESET=...) -------------------------------------

configure: ## Configure $(PRESET)
	cmake --preset $(PRESET) $(REV_ARG)

build: configure ## Configure and build $(PRESET)
	cmake --build --preset $(PRESET) --parallel $(JOBS)

test: build ## Build and run the tests of $(PRESET)
	$(XVFB) ctest --preset $(PRESET)

# --- Shortcuts -----------------------------------------------------------------

debug: ## Debug build + tests
	$(MAKE) test PRESET=debug

release: ## Release build (no tests)
	$(MAKE) build PRESET=release

package: release ## Release packages into packages/ (GENERATORS="TGZ ZIP ...")
	@for g in $(GENERATORS); do \
	  cpack --config build/release/CPackConfig.cmake -G $$g || exit 1; \
	done

web: ## Emscripten release build (needs emsdk_env.sh sourced)
	cd scripts && ./build.sh -WebBuild -Release $(if $(REVISION),-RevisionNumber $(REVISION))

web-package: ## Package an existing web build (run `make web` first) into packages/
	cpack --config build/web/CPackConfig.cmake -G ZIP

# --- Quality -----------------------------------------------------------------

lint: ## pre-commit hooks on all files
	pre-commit run --all-files --show-diff-on-failure

tidy: ## clang-tidy on all non-test sources
	$(MAKE) configure PRESET=tidy
	find modules apps -name '*.cpp' -not -path '*/test/*' -print0 \
	  | xargs -0 -P$(JOBS) clang-tidy -p build/tidy --config-file=.clang-tidy

asan: ## Tests under ASan + UBSan (Linux)
	$(MAKE) test PRESET=asan

sonar: ## Coverage + SonarCloud analysis + quality gate (needs SONAR_TOKEN)
	./scripts/sonar-scan.sh

coverage: ## Coverage report in coverage/index.html (Linux, no upload)
	./scripts/sonar-scan.sh --coverage-only

docs: ## Doxygen docs into docs/doxygen/html
	PROJECT_NUMBER=$(PROJECT_VERSION) doxygen Doxyfile

# --- Release -----------------------------------------------------------------

version: ## Print the project version (from vcpkg.json)
	@echo $(PROJECT_VERSION)

bump-version: ## Set the project version: make bump-version NEW_VERSION=0.18.0
	./scripts/bump-version.sh $(NEW_VERSION)

# --- Cleanup -----------------------------------------------------------------

clean: ## Remove preset build dirs, keep build/vcpkg_installed
	rm -rf build/debug build/release build/tidy build/coverage build/asan build/web

distclean: ## Remove build/, packages/ and coverage/
	rm -rf build packages coverage
