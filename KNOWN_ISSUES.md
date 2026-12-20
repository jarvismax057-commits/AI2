# Known issues and limitations

1. **Voice hardware is unverified.** WinMM and ALSA capture/playback, whisper.cpp transcription, Piper synthesis, audible output, and natural interruption have not been tested with real devices and models in this environment.
2. **FLTK is not compiled locally.** The host lacks X11 development headers (`X11/Xlocale.h`). Windows CI compiles the desktop target, but local desktop behavior is not platform-tested.
3. **Windows 11 runtime is unverified.** CI on the `windows-2022` runner compiled and linked the application and passed both CTest targets for `99d53d7`; no Windows 11 desktop or audio-hardware runtime claim is made without a separate runtime result.
4. **Conversation quality is model-dependent.** The verified official SmolLM Q8 model produced relevant text, but small quantized models can produce repetitive or irrelevant answers. Earlier third-party IQ3/Q4 assets were not accepted as quality evidence because the reference client also produced unrelated output.
5. **Decoder context is rebuilt per request.** This avoids duplicate history but is less efficient than persistent KV-cache reuse. Long conversations may require context compaction.
6. **Voice tools are external.** `arecord`, `aplay`, `whisper-cli`, and `piper` options vary by version. Capability reporting does not prove command compatibility or audio quality.
7. **Language detection is heuristic.** Model language capabilities come from GGUF metadata; automatic detection is not a guarantee of correct language identification.
8. **Background operation is unfinished.** Start-on-login and full background lifecycle controls remain roadmap items. No hidden microphone monitoring or silent data transmission is implemented.
9. **Desktop UI is not fully polished.** It currently has Chat, Console, and Models tabs rather than dedicated pages for every setting and history view.
10. **Production self-development requires owner action.** Proposals and rollbacks are implemented, but no AI-driven protected production update has been approved or deployed.
11. **Target resource suitability is unproven.** The verified small-model integrated run peaked at approximately 223 MiB RSS on an approximately 5.9 GiB Linux host. Combined model/UI/audio memory has not been measured on an 8 GB Windows laptop.
12. **Memory retrieval is lexical.** It handles approved records and UTF-8 terms but does not understand synonyms or semantic similarity; queries without matching terms receive no memory context.
13. **Final PR CI is tracked separately.** The implementation commit `99d53d7` is green on push and PR runs, but the final documentation-only commit still needs its PR checks; see the current PR checks and `TEST_REPORT.md`.
