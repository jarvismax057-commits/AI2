# Test report

## Automated tests

The following commands completed successfully in the development environment:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=OFF
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Result: **2/2 CTest targets passed**, containing 14 internal test groups and the executable-level CLI workflow:

- settings round-trip, validation, and rollback of rejected runtime updates
- SQLite memory CRUD, approved search, UTF-8 context, backup/restore, export, reopen persistence, and integrity
- conversation streaming, history, approved-memory isolation, and cancellation
- GGUF discovery and validation
- permissions, path boundaries, verified actions, and audit persistence
- development proposal isolation, approval gate, promotion, rollback, and failed-promotion recovery
- actual isolated CMake/CTest build and test
- cross-platform process helper input, output, and cancellation
- voice VAD, missing assets, and conservative capability reporting
- language detection and capability reporting
- native resource snapshots
- CLI identity, approved/unapproved memory, permissions, file actions, and persistence across processes

The Release build with llama.cpp and the AddressSanitizer build also passed the CTest targets. The process tests use `tests/process_helper.cpp` rather than platform-specific `/bin` commands, so the same checks run on Windows.

## Real model verification

The verified GGUF asset was downloaded once from the official model repository:

- Repository: `HuggingFaceTB/smollm-135M-instruct-v0.2-Q8_0-GGUF`
- File: `smollm-135m-instruct-add-basics-q8_0.gguf`
- Size: approximately 139 MiB
- SHA-256: `a98d3857b95b96c156d954780d28f39dcb35b642e72892ee08ddff70719e6220`
- Upstream model-card license: Apache-2.0

Commands completed successfully:

```sh
./build-llama/personal_ai_model_smoke /tmp/smollm-135m-official-q8.gguf
./build-llama/personal_ai_model_cancel /tmp/smollm-135m-official-q8.gguf
```

Results:

- Real model load: **passed**.
- Real token generation and streaming: **passed**; genuine relevant text was produced.
- Real decoder cancellation: **passed**; generation stopped with a cancellation result. During forced cancellation, llama.cpp emitted its graph-abort diagnostic; the cancellation result was still verified.
- Integrated CLI chat with identity, approved memory, chat template, sampling, and a follow-up turn: **passed** with genuine model output. Output quality remains model-dependent and is not a production quality guarantee.
- Reference-client comparison: the official asset produced `Hello! How can I help you today?` with `llama-simple-chat`. Earlier third-party IQ3/Q4 assets produced unrelated output in both the reference client and this application and are not used as quality evidence.

## Sanitizer verification

An AddressSanitizer build was run with a real model and integrated chat:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=ON -DCMAKE_C_FLAGS='-fsanitize=address -fno-omit-frame-pointer' -DCMAKE_CXX_FLAGS='-fsanitize=address -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address'
cmake --build build-asan --target personal_ai --parallel 2
```

The final real-model chat run exited with status 0 and no ASAN error report. Earlier findings for a context-lifetime bug and missing cleanup were fixed and rerun successfully.

## Desktop and platform verification

The Windows CI job uses `runs-on: windows-2022` with the Visual Studio 17 2022 generator. It builds FLTK, llama.cpp, the CLI, desktop executable, and tests. Push run `50606702161` and PR run `50606705618` for commit `99d53d7` passed both jobs: `personal_ai_desktop.exe` linked, `windows_audio.cpp` compiled, and Windows CTest reported **2/2 targets passed**. The current PR run and documentation commits are tracked separately in PR #1.

An FLTK configure/build was also attempted locally. Compilation stopped because the host lacks `X11/Xlocale.h` and other native X11 development files. Therefore:

- FLTK desktop compilation: **not verified on this Linux host**.
- Windows 11 desktop runtime: **not verified locally**.
- Windows audio hardware: **not verified**.
- Windows CI: see the current PR checks and the final result recorded below.

## Resource measurements

The development host reported `MemTotal: 6210280 kB` (approximately 5.9 GiB RAM). Measurements used Python `resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss` around real child-process runs:

- Official Q8 model smoke test: **192292 KiB** maximum RSS (approximately 188 MiB).
- Integrated CLI model/load/identity/memory/two-chat run: **228000 KiB** maximum RSS (approximately 223 MiB).

These are small-model, host-specific measurements. They do not prove combined FLTK, voice, larger-model, or Windows suitability for an 8 GB target.

## Outstanding owner approvals and assets

- Review and explicitly approve any proposal to promote supervised-development changes into protected production source. No such production promotion has been performed by the AI.
- Supply and license-review compatible local GGUF, speech-recognition, and speech-synthesis assets before using those features.
- Validate the application and audio devices on Windows 11 and on the intended 8 GB target hardware before claiming production readiness.
- Review external voice-tool and model licenses and command-line compatibility before deployment.

## Latest implementation commit

The implementation checkpoint before this documentation update is `99d53d7` (`Preserve valid settings after rejected updates`). Use `git log -1` for the final delivery commit.
