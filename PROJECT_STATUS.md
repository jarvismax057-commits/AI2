# Project status

Status labels are evidence-based: **Implemented**, **Unit-tested**, **Integration-tested**, **Hardware-tested**, **Platform-tested**, and **Production-ready**. A feature is not marked production-ready without the corresponding evidence.

| Capability | Current status and evidence |
| --- | --- |
| C++17/CMake modular core | Implemented; clean Linux Debug and Release builds; CTest passes. |
| Neutral owner-selected identity | Implemented and unit-tested; runtime name changes persist without model replacement. |
| Personality and language settings | Implemented and unit-tested; independent persistent settings. |
| SQLite memory | Implemented and unit-tested on Linux: CRUD, categories, search, approved filtering, export, backup, restore, integrity check. |
| GGUF discovery/validation | Implemented and unit-tested; real GGUF header accepted after correcting magic validation. |
| llama.cpp model lifecycle | Implemented; real model load/unload and model selection exercised on Linux. |
| Real local inference and streaming | Implemented and integration-tested with a real 85 MiB GGUF on Linux CPU. Response quality depends on the selected model. |
| Generation cancellation | Implemented and integration-tested with the real decoder; cancellation test passes. |
| Chat templates and sampling | Implemented; special-token parsing, chat template application, temperature/top-p/top-k, and control-token suppression exercised with the real model. |
| Conversation context and approved memories | Implemented and unit-tested; unapproved memories are excluded from prompts. |
| Multilingual reporting | Implemented and unit-tested for heuristic detection and metadata-based capabilities. Full multilingual dialogue is not verified. |
| Authorized computer actions | Implemented and unit-tested on Linux with temporary directories: denial, traversal prevention, verified read/write, overwrite refusal, confirmed deletion, audit reload. |
| Supervised self-development | Implemented and integration-tested with an isolated tiny CMake project: proposal isolation, diff, approval gate, promotion, rollback, and real CMake/CTest execution. No production changes were promoted by the AI. |
| Voice architecture and VAD | Implemented; VAD and capability unit tests pass. External ALSA/whisper.cpp/Piper adapters are present. |
| Voice hardware and speech | **Not hardware-tested / not integration-tested.** No microphone, recognition model, synthesis model, or audible output was available for verification. |
| FLTK desktop source | Implemented as an optional target with chat, cancellation, console, and worker lifetime management. Local compilation is blocked by missing X11 headers. |
| Windows 11 | CI configuration is present; no Windows run was performed in this environment. Not platform-tested or production-ready. |
| Resource monitoring | Implemented and unit-tested on Linux. The development host has approximately 5.9 GiB RAM; this does not prove suitability for the 8 GB target. |
| Privacy and background controls | Settings and local-only behavior are implemented. Hidden monitoring and silent network transmission are not implemented. Background startup/start-on-login behavior is not finished. |
| Packaging and production readiness | Not complete. Windows packaging, native audio validation, full desktop validation, and owner review remain. |

## Verification boundary

The repository contains a working, integrated application with real local text inference and extensive portable tests. It does not contain a verified complete voice product, a verified Windows desktop product, or owner-approved production self-modification. See `TEST_REPORT.md` and `KNOWN_ISSUES.md` for exact results and limitations.
