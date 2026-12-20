# Architecture

## Overview

The application has a portable C++17 core, a thin interactive CLI, and an optional FLTK desktop frontend. The technical name `personal_ai` is independent of the owner-selected assistant identity.

```text
CLI / FLTK
    |
    v
Application
    |-- SettingsStore
    |-- MemoryStore (SQLite)
    |-- PermissionManager / ActionEngine
    |-- DevelopmentWorkspace
    |-- VoiceService / VoiceBackend
    `-- ConversationService
           `-- TextModel
                  `-- LlamaCppModel -> llama.cpp -> local GGUF
```

## Modules

| Module | Responsibility |
| --- | --- |
| `settings` | Versioned, validated, atomic per-user settings persistence. |
| `memory` | SQLite schema, migrations, CRUD, search, approved context, export, backup, restore, integrity checks. |
| `conversation` | Chat history, context truncation, personality/identity prompts, approved-memory selection, model interface. |
| `model_catalog` | GGUF header and file validation, local model discovery. |
| `llama_cpp_model` | Real model/context lifecycle, tokenization, decoder batches, streaming, sampling, chat templates, cancellation, language metadata. |
| `actions` | Scoped permissions, canonical path checks, verified file operations, persistent audit records. |
| `development` | Isolated source copies, proposals, diffs, owner-approved promotion, rollback, fixed CMake/CTest checks. |
| `process` | Direct executable invocation without shell interpolation, I/O capture, timeout, cancellation. |
| `voice` / `windows_audio` | WinMM and ALSA audio discovery/capture/playback, local external speech adapters, VAD, voice state and cancellation. |
| `language` | Heuristic detection and capability reporting based on model/voice metadata. |
| `resource` | Native total/available and process-resident memory snapshots. |
| `application` | Integrated command and service lifecycle. |
| `desktop_main` | Optional FLTK UI, worker-thread generation, UI-thread callbacks. |

## Identity and personality

`AppSettings` contains independent identity, personality, model, voice, and privacy sections. An empty identity name means unnamed. The prompt builder never assigns a developer-chosen personal name. Personality values are persisted independently of the model and are included as instructions, while memories are explicitly treated as reference data.

## Conversation and inference

`ConversationService` retains user/assistant turns in a bounded `ContextManager`. It selects relevant approved memories and calls `TextModel::generate_chat`. Memory context uses tokenized lexical matching, preserves UTF-8 terms, excludes unapproved records, and returns no context for stop-word-only queries rather than injecting every stored fact. The default model method uses the portable prompt builder. `LlamaCppModel` applies the GGUF `tokenizer.chat_template` when present and falls back to the portable prompt otherwise.

The current decoder implementation rebuilds context state for each request to avoid duplicating conversation history. It truncates oversized prompts, reserves generation space, processes bounded batches, samples with temperature/top-p/top-k, suppresses non-EOG control/markup tokens, and stops on EOG or cancellation. This favors correctness over maximum KV-cache reuse; further optimization is a roadmap item.

## Persistence and privacy

The default data directory is platform-specific:

- Windows: `%APPDATA%/PersonalAI`
- macOS: `~/Library/Application Support/PersonalAI`
- Linux: `$XDG_DATA_HOME/PersonalAI` or `~/.local/share/PersonalAI`

Files include `settings.ini`, `memory.db`, `permissions.ini`, and `actions.log`. SQLite uses prepared statements, a busy timeout, WAL journaling, schema versioning, and integrity checks. Settings and exports use temporary files and replacement; Windows uses `MoveFileExW` with replace-existing semantics so a failed replacement does not remove the original. No network transmission is implemented for conversations or memories.

## Security boundaries

`ActionEngine` is fail-closed. Permissions name a specific operation and root directory. Targets are canonically resolved and checked component-by-component to prevent sibling-prefix traversal. Reads are size-limited. Writes default to no-overwrite and are read back for verification. Deletes require both permission and explicit confirmation. Every attempt is audited.

`DevelopmentWorkspace` never edits production source during proposal creation. Promotion requires an explicit owner-approved flag, creates backups, verifies each promoted file, and restores backups on failure. `run_checks` requires approval and invokes only fixed CMake/CTest commands in the isolated workspace through `ProcessRunner`.

`ProcessRunner` uses `exec`/`CreateProcess`, argument arrays, and temporary I/O files rather than shell command strings. Voice adapters use fixed local executables and explicit model paths. They do not provide unrestricted shell execution.

## Threading and lifecycle

The CLI is synchronous. The FLTK frontend runs chat generation in a joinable worker and uses `Fl::awake` for UI updates. It provides Chat, Console, and Models tabs, including model load/unload and New Chat controls. Cancellation is propagated through the model abort callback and process runner. Desktop destruction requests cancellation and waits for the worker. Model and context cleanup is deterministic; the llama.cpp backend is released at process exit.

## Platform adapters

Portable core code uses C++17 and SQLite. Resource reporting uses `/proc/meminfo` and `/proc/self/statm` on Linux and `GlobalMemoryStatusEx` plus `GetProcessMemoryInfo` on Windows. Process and temp-file implementations have POSIX and Windows branches. FLTK is optional and pinned. Voice capture/playback uses native WinMM on Windows and ALSA-compatible external commands elsewhere; hardware validation remains pending.

## Known architectural limits

The FLTK frontend provides Chat, Console, and Models tabs rather than a fully polished set of dedicated settings pages. Voice command-line compatibility depends on installed tool versions. Language detection is heuristic and capability claims are limited to available metadata. These limitations are recorded rather than hidden.
