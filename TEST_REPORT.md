# Test report

## Automated tests

The following commands completed successfully in the development environment:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=OFF
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Result: **1/1 CTest target passed**, containing 11 internal test groups:

- settings round-trip and validation
- SQLite memory CRUD, approved search, backup/restore, export, integrity
- conversation streaming, approved-memory isolation, cancellation
- GGUF discovery and validation
- permissions, path boundaries, verified actions, audit persistence
- development proposal isolation, approval gate, rollback
- actual isolated CMake/CTest build and test
- direct process input/output and cancellation
- voice VAD and conservative capability reporting
- language detection and capability reporting
- native resource snapshot

The Release build with llama.cpp also passed the same CTest target:

```sh
cmake -S . -B build-llama -DCMAKE_BUILD_TYPE=Release -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=ON
cmake --build build-llama --parallel 2
ctest --test-dir build-llama --output-on-failure
```

## Real model verification

A real GGUF was downloaded once for verification:

- File: `SmolLM-135M-Instruct.IQ3_XS.gguf`
- Size: approximately 85 MiB
- SHA-256: `09e26c3ba135e0966554bf2b89b2a8a101f87f0b4752ab11ff7290c3c0d677ed`

Commands completed successfully:

```sh
./build-llama/personal_ai_model_smoke /tmp/SmolLM-135M-Instruct.IQ3_XS.gguf
./build-llama/personal_ai_model_cancel /tmp/SmolLM-135M-Instruct.IQ3_XS.gguf
```

Results:

- Real model load: **passed**.
- Real token generation and streaming: **passed**; nonempty output was produced.
- Real decoder cancellation: **passed**; generation stopped with a cancellation result.
- Integrated CLI chat with identity, memory, chat template, and sampling: **passed** with genuine model output. Output quality is model-dependent and is not a claim of production conversational quality.

## Sanitizer verification

An AddressSanitizer build was run with a real model and integrated chat:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DPERSONAL_AI_ENABLE_UI=OFF -DPERSONAL_AI_ENABLE_LLAMACPP=ON -DCMAKE_C_FLAGS='-fsanitize=address -fno-omit-frame-pointer' -DCMAKE_CXX_FLAGS='-fsanitize=address -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address'
cmake --build build-asan --target personal_ai --parallel 2
```

The final real-model chat run exited with status 0 and no ASAN error report. Earlier findings for a context-lifetime bug and missing cleanup were fixed and rerun successfully.

## Desktop and platform verification

An FLTK configure/build was attempted with `PERSONAL_AI_ENABLE_UI=ON`. Configuration found the pinned FLTK source, but compilation stopped because the host lacks `X11/Xlocale.h` and other native X11 development files. Therefore:

- FLTK desktop compilation: **not verified on this host**.
- Windows 11 compilation/runtime: **not verified locally**.
- Windows CI: configured in `.github/workflows/ci.yml`; result pending external CI.

## Resource measurements

The development host reported approximately 5.9 GiB total RAM during verification. The real model and tests ran on CPU. No claim is made that the complete application fits an 8 GB Windows device without further combined workload measurements.

## Outstanding owner approvals and assets

- Review and explicitly approve any proposal to promote supervised-development changes into protected production source. No such production promotion has been performed by the AI.
- Supply and license-review compatible local GGUF, speech-recognition, and speech-synthesis assets before using those features.
- Validate the application and audio devices on Windows 11 and on the intended 8 GB target hardware before claiming production readiness.
- Review external voice-tool and model licenses and command-line compatibility before deployment.

## Latest implementation commit

The implementation checkpoint before this documentation update is `a0a89d2` (`Harden platform edges and add verification tools`). Use `git log -1` for the final delivery commit.
