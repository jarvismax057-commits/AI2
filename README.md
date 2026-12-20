# Personal AI

A private, offline-first, voice-native personal AI and digital employee. The technical application name is separate from the owner-selected identity of the assistant. The assistant is unnamed by default; the owner can set and persist a name, personality, language, voice, memory, and local model independently.

The complete owner requirements are preserved in [docs/PROJECT_REQUIREMENTS.md](docs/PROJECT_REQUIREMENTS.md). See [PROJECT_STATUS.md](PROJECT_STATUS.md) for the current verification boundary: this is a substantial working application, not a claim of finished Windows production readiness.

## Implemented capabilities

- C++17/CMake portable core and interactive CLI.
- Versioned persistent identity, personality, model, voice, and privacy settings.
- SQLite memory CRUD, categories, search, approved-only lexical context retrieval (including UTF-8 terms), JSON export, backup, restore, and integrity checks.
- GGUF discovery and header validation.
- Genuine llama.cpp CPU inference with model loading/unloading, streaming, cancellation, chat templates, sampling, context truncation, and model metadata language reporting.
- Conversation history, owner identity, personality prompts, and relevant approved memories.
- Fail-closed file permissions, verified file actions, explicit overwrite/delete confirmation, and persistent audit history.
- Isolated supervised-development workspaces with diffs, explicit owner-approved promotion, rollback, and fixed CMake/CTest execution.
- Local voice adapter interfaces for WinMM and ALSA capture/playback, whisper.cpp transcription, Piper synthesis, energy VAD, and cancellation. Voice hardware and speech models are not verified in this environment.
- Optional FLTK desktop frontend with streaming chat, cancellation, model load/unload controls, New Chat, and a command console.
- Linux and Windows process-memory reporting plus conservative multilingual capability reporting.
- Executable-level CLI integration coverage for identity, approved/unapproved memory, permissions, file actions, and persistence.

## Build: portable core without inference

SQLite is vendored, so this configuration does not require dependency downloads:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=OFF
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

The resulting `build/personal_ai` CLI reports inference as unavailable until built with llama.cpp support.

## Build: genuine local inference

The initial configure may download the pinned llama.cpp source. Subsequent builds use the fetched source.

```sh
cmake -S . -B build-llama -DCMAKE_BUILD_TYPE=Release -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=ON
cmake --build build-llama --parallel 2
ctest --test-dir build-llama --output-on-failure
```

For an existing local llama.cpp checkout, pass `-DFETCHCONTENT_SOURCE_DIR_LLAMACPP=/absolute/path/to/llama.cpp`.

## Build: FLTK desktop

```sh
cmake -S . -B build-desktop -DCMAKE_BUILD_TYPE=Release -DPERSONAL_AI_ENABLE_UI=ON -DPERSONAL_AI_ENABLE_LLAMACPP=ON
cmake --build build-desktop --target personal_ai_desktop --parallel 2
```

Linux requires the native X11 development headers and libraries. The FLTK target was not compiled on the current headless host because those headers are absent. Windows CI uses the `windows-2022` runner with Visual Studio 2022 and builds the desktop, llama.cpp, CLI, and test targets; consult the current CI result before claiming Windows runtime verification.

Windows 11 configuration example:

```bat
cmake -S . -B build-windows -G "Visual Studio 17 2022" -A x64 -DPERSONAL_AI_ENABLE_UI=ON -DPERSONAL_AI_ENABLE_LLAMACPP=ON
cmake --build build-windows --config Release --parallel 2
ctest --test-dir build-windows -C Release --output-on-failure
```

## Run

Interactive CLI:

```sh
./build-llama/personal_ai
```

Use an isolated data directory:

```sh
./build-llama/personal_ai --data-dir /absolute/path/to/personal-ai-data
```

Run one command:

```sh
./build-llama/personal_ai --data-dir /absolute/path/to/personal-ai-data --command "status"
```

Desktop:

```sh
./build-desktop/personal_ai_desktop
```

On Windows, run `build-windows/Release/personal_ai.exe` or `build-windows/Release/personal_ai_desktop.exe` as produced by the selected generator.

## Select a model and converse

```text
model list /absolute/path/to/models
model use /absolute/path/to/models/model.gguf
identity set OwnerChosenName
memory add preferences true "Owner likes tea"
chat Say hello
```

The application does not download models or transmit conversations. A compatible local GGUF file is required. `model unload` releases the current model; `model status` reports backend, path, sampling settings, and declared languages when available.

## Repeatable real-model verification

```sh
./build-llama/personal_ai_model_smoke /absolute/path/to/model.gguf
./build-llama/personal_ai_model_cancel /absolute/path/to/model.gguf
```

These tests load a real GGUF and require genuine inference. They do not use a mock model. A successful load alone is not treated as proof of useful response quality.

## Voice setup

The optional external adapters expect compatible local tools on `PATH`:

- `arecord` and `aplay` for capture and playback.
- `whisper-cli` and a local recognition model for transcription.
- `piper` and a local synthesis model for speech generation.

Configure them explicitly:

```text
voice set recognition-model /absolute/path/to/recognition-model
voice set synthesis-model /absolute/path/to/synthesis-model
voice enable
voice devices
voice listen 5
voice speak Hello
voice status
```

On Windows, device discovery and PCM capture/playback use the native WinMM adapter (`winmm:in:-1` and `winmm:out:-1` select the defaults). Recognition and synthesis still require compatible local `whisper-cli` and Piper executables plus model files. Capability output is based on installed executables, model files, and platform audio support. No microphone, transcription, synthesis, or audible playback result is claimed without hardware verification. External command-line options vary by tool version; consult the installed tool documentation.

## Security and privacy

- No arbitrary shell execution is provided for computer actions.
- File actions require narrowly scoped grants and canonical path containment.
- Overwrite and deletion require explicit confirmation; production development changes require explicit owner approval.
- Memory is local by default and only owner-approved memories are eligible for prompt context.
- Audit records are stored in the per-user data directory.
- No credentials, model files, or private conversations are committed to the repository.

See [SECURITY.md](SECURITY.md), [ARCHITECTURE.md](ARCHITECTURE.md), [DEPENDENCIES.md](DEPENDENCIES.md), [TEST_REPORT.md](TEST_REPORT.md), and [KNOWN_ISSUES.md](KNOWN_ISSUES.md).
