# Known issues and limitations

1. **Voice hardware is unverified.** ALSA capture/playback, whisper.cpp transcription, Piper synthesis, audible output, and natural interruption have not been tested with real devices and models in this environment.
2. **FLTK is not compiled locally.** The host lacks X11 development headers (`X11/Xlocale.h`). The optional target and Windows CI coverage are present, but desktop behavior is not platform-tested.
3. **Windows 11 is unverified.** No Windows runtime or runner was available during development. CI is configured but has not supplied a result in this session.
4. **Conversation quality is model-dependent.** Real inference works, but small quantized models can produce repetitive or irrelevant text. Model selection and evaluation remain owner tasks.
5. **Decoder context is rebuilt per request.** This avoids duplicate history but is less efficient than persistent KV-cache reuse. Long conversations may require context compaction.
6. **Voice tools are external.** `arecord`, `aplay`, `whisper-cli`, and `piper` options vary by version. Capability reporting does not prove command compatibility or audio quality.
7. **Language detection is heuristic.** Model language capabilities come from GGUF metadata; automatic detection is not a guarantee of correct language identification.
8. **Background operation is unfinished.** Start-on-login and full background lifecycle controls remain roadmap items. No hidden microphone monitoring or silent data transmission is implemented.
9. **Desktop UI is functional but not polished.** It currently has Chat and Console tabs rather than dedicated pages for every setting and history view.
10. **Production self-development requires owner action.** Proposals and rollbacks are implemented, but no AI-driven protected production update has been approved or deployed.
11. **Target resource suitability is unproven.** The development host is not an 8 GB Windows laptop, and combined model/UI/audio memory has not been measured there.
12. **External CI is pending.** The presence of a workflow file is not evidence of a passing Windows build.
