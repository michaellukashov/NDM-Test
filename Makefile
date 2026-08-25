# ---
# type: build-automation
# status: active
# tags: [c++, cmake, modem-server]
# ---

SHELL := bash
.ONESHELL:
.SHELLFLAGS := -eu -o pipefail -c
.DELETE_ON_ERROR:
MAKEFLAGS += --no-builtin-rules

# --- Project ---
PROJECT  ?= modem_server
BUILD    ?= build
CONFIG   ?= Release
JOBS     ?= $(shell nproc 2>/dev/null || echo 4)

VERSION  ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo "dev")
COMMIT   ?= $(shell git rev-parse --short HEAD 2>/dev/null || echo "unknown")

.DEFAULT_GOAL := help

##@ General
help: ## Show this help
	@awk 'BEGIN {FS = ":.*##"; printf "Usage:\n  make \033[36m<target>\033[0m\n"} \
		/^[a-zA-Z_-]+:.*?## / {printf "  \033[36m%-20s\033[0m %s\n", $$1, $$2} \
		/^##@/ {printf "\n\033[1m%s\033[0m\n", substr($$0, 5)}' $(MAKEFILE_LIST)

.PHONY: help

##@ Build
build: ## Configure and build (CONFIG=Release|Debug)
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=$(CONFIG)
	cmake --build $(BUILD) -j $(JOBS)

release: ## Build in Release mode (default)
	$(MAKE) build CONFIG=Release

debug: ## Build in Debug mode
	$(MAKE) build CONFIG=Debug

.PHONY: build release debug

##@ Test
test: ## Build and run all tests
	$(MAKE) build
	ctest --test-dir $(BUILD) --output-on-failure

test-matcher: ## Run matcher unit tests only
	$(MAKE) build
	ctest --test-dir $(BUILD) --output-on-failure -R test_matcher

test-loader: ## Run config loader unit tests only
	$(MAKE) build
	ctest --test-dir $(BUILD) --output-on-failure -R test_loader

test-session: ## Run session unit tests only
	$(MAKE) build
	ctest --test-dir $(BUILD) --output-on-failure -R test_session

test-pty: ## Run PTY smoke test only
	$(MAKE) build
	ctest --test-dir $(BUILD) --output-on-failure -R modem_server_pty_smoke

.PHONY: test test-matcher test-loader test-session test-pty

##@ Code Quality
lint: ## Build with pedantic warnings (compiler diagnostics)
	$(MAKE) build CONFIG=Debug

check: ## Run clean configure + full build + tests
	$(MAKE) clean
	$(MAKE) build
	$(MAKE) test

.PHONY: lint check

##@ CI
ci: ## CI gate: clean build + full test suite
	$(MAKE) clean
	$(MAKE) build CONFIG=Release
	ctest --test-dir $(BUILD) --output-on-failure

.PHONY: ci

##@ Maintenance
clean: ## Remove build directory
	rm -rf $(BUILD)

distclean: ## Remove build directory and all generated artifacts
	rm -rf $(BUILD) cmake-build-* .cache

info: ## Show project and build configuration
	@echo "Project:  $(PROJECT)"
	@echo "Version:  $(VERSION)"
	@echo "Commit:   $(COMMIT)"
	@echo "Build:    $(BUILD)"
	@echo "Config:   $(CONFIG)"
	@echo "Jobs:     $(JOBS)"

.PHONY: clean distclean info
