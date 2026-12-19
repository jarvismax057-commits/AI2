# Dependencies and licensing

## Vendored dependencies

### SQLite amalgamation 3.50.4

- Files: `third_party/sqlite/sqlite3.c`, `sqlite3.h`, `sqlite3ext.h`.
- Source: `https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip`.
- ZIP SHA-256: `1d3049dd0f830a025a53105fc79fd2ab9431aea99e137809d064d8ee8356b032`.
- License: public domain; see the upstream SQLite license information.
- Use: local persistent memory, backup, restore, and integrity checks. Loadable extensions are omitted from the build.

### llama.cpp

- Repository: `ggml-org/llama.cpp`.
- Pinned commit: `1579b02545274244eb159d204218d8dfab37baf0` (tag `v1.1.1`).
- License: MIT, as declared by the upstream repository.
- Use: optional genuine local GGUF inference. Fetched by CMake only when `PERSONAL_AI_ENABLE_LLAMACPP=ON`.

### FLTK 1.3.11

- Repository: `fltk/fltk`.
- Pinned commit: `702172a951a2bb4f25afe31008ef3fcbb5bfb92f` (tag `release-1.3.11`).
- License: LGPL-2.0-or-later with the upstream FLTK license exception; review `COPYING` and linking obligations before redistribution.
- Use: optional desktop frontend when `PERSONAL_AI_ENABLE_UI=ON`.

## External runtime options (not bundled)

The voice adapters can invoke locally installed `arecord`, `aplay`, `whisper-cli`, and `piper` executables and owner-supplied models. These tools are not downloaded, bundled, or licensed by this repository. Their licenses and command-line compatibility must be reviewed by the owner before use. No paid service or subscription is required by the core application.

## Build tools

CMake, a C++17 compiler, and a C compiler are required. The CI workflow uses GitHub-hosted Ubuntu and Windows Server images with Visual Studio 2022. Initial fetching of llama.cpp or FLTK requires network access; the portable core with both options disabled uses only the vendored SQLite source and system build tools.

## Model assets

Models are owner-supplied local GGUF files and are not included in Git. The verification model used during development was `mradermacher/SmolLM-135M-Instruct-GGUF`, file `SmolLM-135M-Instruct.IQ3_XS.gguf`, SHA-256 `09e26c3ba135e0966554bf2b89b2a8a101f87f0b4752ab11ff7290c3c0d677ed`. Its upstream metadata declares Apache-2.0; the owner must verify the license of any model used.
