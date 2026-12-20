# Roadmap

## Next engineering priorities

1. Inspect the latest `windows-desktop` CI run for the current branch, retrieve complete logs for any failure, and fix the demonstrated MSVC, FLTK, process, or test issue without weakening CI.
2. Compile the FLTK frontend on a Linux host with X11 development packages and perform an Xvfb startup/shutdown smoke test.
3. Test real microphone capture, whisper.cpp transcription, Piper synthesis, playback, VAD, and interruption on supported hardware. Record exact devices, models, command versions, and results.
4. Evaluate sherpa-onnx/Silero VAD and other lightweight speech components for the 8 GB target while retaining the native WinMM audio adapter.
5. Expand the FLTK interface from Chat/Console/Models into dedicated memory, personality, voice, permissions, action-history, resource, and development pages.
6. Evaluate quantized models appropriate for an 8 GB Windows laptop and measure combined model/UI/audio memory use. Do not assume the largest model is best.
7. Add controlled, transparent model download support only with explicit owner permission; retain user-supplied offline models as the default.
8. Finish background operation and start-on-login controls with transparent status and owner opt-in.
9. Improve decoder KV-cache reuse and context compaction while preserving conversation correctness and cancellation.
10. Add Windows packaging, reproducible installer instructions, and additional failure/recovery tests.

## Future portability

Keep Android and macOS support behind clean interfaces. Do not create unfinished platform applications at the expense of the Windows 11 target.

## Owner-controlled development

The supervised development workflow is available for owner-driven proposals. Automatic AI modification of protected production code, silent deployment, privilege escalation, and rollback removal are intentionally not implemented.
