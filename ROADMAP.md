# Roadmap

## Next engineering priorities

1. Run the Windows Desktop CI job and fix any MSVC, FLTK, process-runner, or llama.cpp issues it finds.
2. Compile the FLTK frontend on a Linux host with X11 development packages and perform an Xvfb startup/shutdown smoke test.
3. Test real microphone capture, whisper.cpp transcription, Piper synthesis, playback, VAD, and interruption on supported hardware. Record exact devices, models, command versions, and results.
4. Replace or supplement external voice commands with native Windows audio adapters and evaluate sherpa-onnx/Silero VAD for the 8 GB target.
5. Expand the FLTK interface from Chat/Console into dedicated model, memory, personality, voice, permissions, action-history, resource, and development pages.
6. Evaluate quantized models appropriate for an 8 GB Windows laptop and measure combined model/UI/audio memory use. Do not assume the largest model is best.
7. Add controlled, transparent model download support only with explicit owner permission; retain user-supplied offline models as the default.
8. Finish background operation and start-on-login controls with transparent status and owner opt-in.
9. Improve decoder KV-cache reuse and context compaction while preserving conversation correctness and cancellation.
10. Add Windows packaging, reproducible installer instructions, and additional failure/recovery tests.

## Future portability

Keep Android and macOS support behind clean interfaces. Do not create unfinished platform applications at the expense of the Windows 11 target.

## Owner-controlled development

The supervised development workflow is available for owner-driven proposals. Automatic AI modification of protected production code, silent deployment, privilege escalation, and rollback removal are intentionally not implemented.
