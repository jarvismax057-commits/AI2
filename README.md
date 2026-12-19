# Personal AI

A private, offline-first, voice-native personal AI and digital employee for Windows 11, with portable C++17 core components.

The complete product requirements from the owner's master directive are preserved in [docs/PROJECT_REQUIREMENTS.md](docs/PROJECT_REQUIREMENTS.md). The repository is currently being initialized; implementation status, verification evidence, and remaining limitations will be maintained in the project documentation as work proceeds.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Identity

The assistant has no developer-assigned personal name. Its owner chooses and persists the name, personality, voice, language, memory, and model independently.
