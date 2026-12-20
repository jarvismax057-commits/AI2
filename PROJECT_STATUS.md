# Project status

Status labels are evidence-based: **Implemented**, **Unit-tested**, **Integration-tested**, **Hardware-tested**, **Platform-tested**, and **Production-ready**. A feature is not marked production-ready without the corresponding evidence.

| Capability | Current status and evidence |
| --- | --- |
| C++17/CMake modular core | Implemented; clean Linux Debug, Release, and sanitizer builds; both CTest targets pass. |
| Neutral owner-selected identity | Implemented and unit-tested; runtime name changes persist without model replacement, and rejected updates preserve valid runtime settings. |
| Personality and language settings | Implemented and unit-tested; independent persistent settings with rollback on rejected saves. |
| SQLite memory | Implemented and unit-tested on Linux: CRUD, categories, search, approved filtering, UTF-8 lexical context, export, backup, restore, reopen persistence, and integrity check. |
| GGUF discovery/validation | Implemented and unit-tested; real GGUF header accepted after correcting magic validation. |
| llama.cpp model lifecycle | Implemented; real model load/unload and model selection exercised on Linux. |
| Real local inference and streaming | Implemented and integration-tested with a real 85 MiB GGUF on Linux CPU. Response quality depends on the selected model. |
| Generation cancellation | Implemented and integration-tested with the real decoder; cancellation test passes. |
| Chat templates and sampling | Implemented; special-token parsing, chat template application, temperature/top-p/top-k, and control-token suppression exercised with the real model. |
| Conversation context and approved memories | Implemented and unit-tested; unapproved memories are excluded, relevant approved memories are selected, and stop-word-only queries do not inject unrelated records. Real-model chat was exercised with the verified official GGUF. |
| Multilingual reporting | Implemented and unit-tested for heuristic detection and metadata-based capabilities. Full multilingual dialogue is not verified. |
| Authorized computer actions | Implemented and unit-tested on Linux with temporary directories: denial, traversal prevention, verified read/write, overwrite refusal, confirmed deletion, audit reload. |
| Supervised self-development | Implemented and integration-tested with an isolated tiny CMake project: proposal isolation, diff, approval gate, promotion, rollback, and real CMake/CTest execution. No production changes were promoted by the AI. |
| Voice architecture and VAD | Implemented; VAD, missing-asset, and capability unit tests pass. WinMM and ALSA capture/playback plus whisper.cpp/Piper adapters are present. |
| Voice hardware and speech | **Not hardware-tested / not integration-tested.** No microphone, recognition model, synthesis model, or audible output was available for verification. |
| FLTK desktop source | Implemented with Chat, Console, and Models tabs, cancellation, and worker lifetime management. Local compilation remains blocked by missing X11 headers; Windows CI compilation is tracked separately. |
| Windows 11 | CI on `windows-2022` compiled and linked the desktop, llama.cpp, WinMM audio, CLI, and tests; push run `50606702161` and PR run `50606705618` passed 2/2 CTest targets for `99d53d7`. No Windows 11 runtime or audio-hardware verification is claimed yet. |
| Resource monitoring | Implemented and unit-tested on Linux and implemented for Windows. The verified official Q8 model integrated CLI run peaked at 228000 KiB RSS on an approximately 5.9 GiB Linux host; this does not prove suitability for the 8 GB target. |
| Privacy and background controls | Settings and local-only behavior are implemented. Hidden monitoring and silent network transmission are not implemented. Background startup/start-on-login behavior is not finished. |
| Packaging and production readiness | Not complete. Windows packaging, native audio validation, full desktop validation, and owner review remain. |

## Verification boundary

The repository contains a working, integrated application with real local text inference and extensive portable tests. It does not contain a verified complete voice product, a verified Windows desktop product, or owner-approved production self-modification. See `TEST_REPORT.md` and `KNOWN_ISSUES.md` for exact results and limitations.
