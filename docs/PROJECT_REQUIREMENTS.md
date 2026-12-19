# Complete project requirements

These are the owner's complete master directive requirements, preserved for implementation and verification.

## Role and mission

Act as Principal AI Systems Architect, Senior C++ Engineer, Local AI Integration Engineer, Voice AI Engineer, Desktop Application Engineer, Security Engineer, and Autonomous Software Developer. Transform the repository into a complete, integrated, genuinely functional personal AI application. Work autonomously, make reasonable engineering decisions, implement functionality, integrate components, compile, test, debug, optimize, and continue developing without waiting for the owner after each completed task. Do not produce only a plan, prototype, roadmap, demonstrations, or disconnected modules. Build the actual product and continue on the highest-value unfinished functionality until the complete product is genuinely functional or a real environmental limitation makes further progress impossible.

## Project understanding

The project is a private, offline-first, voice-native personal AI and digital employee. It should combine intelligent local conversations, natural human-like voice communication, persistent personal memory, user-configurable identity and personality, multilingual communication, context awareness, authorized computer interaction, useful everyday assistance, software-development assistance, supervised self-development, and privacy and owner-controlled operation. It should feel like an actual personal assistant, not merely a chatbot with speech synthesis.

Historical reports described a C++17 and CMake foundation, modular portable core, FLTK desktop executable, pinned MIT-licensed llama.cpp CPU integration, GGUF model discovery, persistent separate model configuration, model loading and unloading controls, streaming generation infrastructure, generation cancellation, context management, persistent identity settings, neutral unnamed identity by default, runtime owner-selected identity changes, SQLite memory CRUD, search, export, and backup, approved-memory and identity prompt context, startup and shutdown coordination, per-user data directories, seven passing CTest targets, release and sanitizer builds, Linux executable startup under Xvfb, and Git checkpoints `fb37d6a` and `8cae154`. Previously reported limitations included no genuine GGUF model for inference verification, approximately 2.9 GiB RAM, DNS preventing model metadata access, unverified Windows 11 behavior, unfinished voice functionality, unfinished computer interaction, and unfinished supervised self-development. These are historical reports, not guaranteed current facts. Inspect the actual repository, Git history, source code, build configuration, tests, and documentation. Do not recreate working functionality, discard existing architectural decisions without a compelling reason, or discard useful existing code.

## Identity

The AI must not have a developer-assigned personal name. Its owner chooses its name. Provide neutral unnamed identity by default, owner-selected name during initial setup, runtime name changes, persistent identity settings, independent identity configuration, and consistent use of the owner's chosen identity. Never hardcode the assistant to identify itself as MAX, ChatGPT, Claude, Gemini, or another predetermined assistant identity. The technical name of the application or repository is separate from the personal identity of the AI. The AI's personal name, personality, voice, memory, and underlying model must remain independent. Changing the name must not require rebuilding the application or replacing the model.

## Primary technical environment

The first deployment target is Windows 11, 8 GB RAM, CPU-based inference, no guaranteed dedicated GPU, zero starting budget, and offline-first operation. Development requirements are C++17 or a justified newer standard, CMake, modular architecture, lightweight desktop components, resource-efficient model execution, free and open-source dependencies wherever practical, and reliable Windows compatibility. Retain FLTK and the existing llama.cpp integration where they remain technically appropriate. Support future Android and macOS portability through clean interfaces, but do not waste current development effort creating unfinished platform applications. Design for the actual 8 GB target rather than an imaginary high-end workstation.

## Complete desktop application

Finish the desktop application into a polished, practical, fully usable product with: main conversation interface; message input; streaming responses; conversation history; cancellation controls; AI activity indicators; model management; model configuration; identity settings; personality settings; voice settings; language settings; persistent memory management; permissions management; computer-action history; system resource information; development and update interface; and application configuration. Provide reliable startup and shutdown lifecycle, persistent settings, understandable errors, no false display of capabilities that have not been integrated, and a responsive lightweight interface.

## Genuine local AI intelligence

Complete and verify the llama.cpp integration. The assistant must use an actual local language model. Implement model discovery, GGUF validation, model configuration, model loading, model unloading, CPU inference, token generation, streaming output, cancellation, context management, conversation continuity, inference status, resource management, error recovery, model switching, and memory-aware operation. Allow the owner to supply compatible local GGUF models. Evaluate appropriate quantized models for an 8 GB Windows laptop; do not assume the largest model is best. Make clear when no compatible model is installed and explain how to add and select a local model. Create a repeatable real-model test procedure. Do not fabricate inference results, model metadata, successful loads, or generated answers. If network access or model hosting fails, do not repeatedly retry the same download; continue independent development. The owner must eventually be able to open the application, load a real local model, type a message, and receive a genuine response.

## Natural human-like voice

Voice is a fundamental product requirement. The assistant must eventually communicate naturally through real audio input and output, not merely text-to-speech. Develop a complete local voice pipeline.

Microphone input requires audio-device discovery, device selection, audio capture, push-to-talk, microphone status, voice activity detection, listening indicators, and audio error handling.

Speech recognition requires genuine local speech recognition, speech-to-text transcription, audio preprocessing, supported language identification, transcription handling, and recognition error recovery. Evaluate whisper.cpp, sherpa-onnx, and suitable alternatives.

Speech synthesis requires genuine locally generated speech, configurable voice, speech-speed settings, voice configuration, audio playback, playback cancellation, speech-state synchronization, and pronunciation handling where supported. Evaluate Piper and suitable alternatives.

Voice activity detection requires evaluation of Silero VAD and alternative lightweight implementations.

Natural conversation must eventually support natural speaking rhythm, appropriate pauses, conversational turn-taking, natural response timing, listening cues, interruption detection, immediate cancellation of speaking when appropriately interrupted, smooth transitions between listening and speaking, and text/audio response synchronization. The objective is natural dialogue, not reading blocks of text aloud. Voice functionality must be genuinely implemented and connected to the actual language model. Do not substitute prerecorded audio, simulated transcription, or fake microphone input.

## Multilingual capability

Design the system for multilingual interaction. Support languages actually available through its selected models and voice components. Implement appropriate language detection, speech recognition selection, text generation, speech synthesis selection, language switching, and capability reporting. Respond in the language appropriate to the conversation. Never claim support for a language or accent unless the installed components genuinely support it.

## Personality and conversational intelligence

The owner must be able to configure the assistant's personality independently of its language model. Provide adjustable communication characteristics: formality, friendliness, directness, humor, conversational energy, preferred response length, preferred language, communication style, and voice preferences. Maintain consistent personality settings between conversations and application restarts. Handle follow-up questions, conversation history, context retention, topic transitions, clarification, natural responses, and relevant personalization. Do not confuse a personality prompt with actual conversational intelligence. Test behavior using real model interactions.

## Persistent memory

Preserve and improve the SQLite memory system. Support memory creation, retrieval, editing, deletion, categorization, search, relevant context retrieval, conversation history, user-approved storage, export, backup, restore, database migrations, recovery from interrupted writes, and storage validation. Retain useful information across separate sessions. Retrieve relevant approved memories rather than injecting every stored fact into every conversation. Let the owner inspect, modify, and delete memories. Memory must remain local by default.

## Authorized computer interaction

Implement a controlled, modular action engine. Potential authorized operations include opening approved applications, searching permitted directories, reading permitted files, creating documents, editing approved files, organizing authorized folders, performing defined workflows, assisting with software development, executing permitted repetitive tasks, and reporting action results. Every action must have a well-defined tool interface, input validation, permission boundaries, an appropriate authorization method, execution logging, result verification, error handling, allowlisted operations, and narrowly scoped tools. Do not implement unrestricted arbitrary shell execution. Do not silently delete or overwrite important user data. Do not perform sensitive external operations without authorization. Never claim that an action succeeded unless the result has been verified.

## Supervised self-development

Implement a secure system through which the AI can help improve its own software. Its long-term capabilities should include inspecting its source repository, understanding its architecture, identifying potential problems, suggesting improvements, creating isolated development workspaces, proposing code changes, modifying code in those workspaces, building modified versions, running automated tests, comparing changes, producing reviewable diffs, reporting results, staging approved changes, and rolling back unsuccessful changes. Distinguish development work from protected production operation. The owner must retain ultimate authority. The AI must never remove the owner's administrator authority, disable shutdown controls, secretly deploy its own changes, bypass permissions, grant itself unrestricted privileges, hide modifications, remove rollback capabilities, or modify protected production code without owner approval. Implement a genuine supervised development workflow, not a mock interface. When owner approval is required for a particular consequential action, preserve the proposed changes and continue all unrelated development rather than stopping the entire task.

## Privacy and background operation

Operate locally by default. Optional internet access must be transparent and controlled. Never silently transmit private conversations or personal memories. Provide owner controls for background operation, startup behavior, microphone activation, voice activation, data access, model downloads, external services, and permissions. Do not implement hidden microphone monitoring, stealth recording, or deceptive background activity. Provide transparent application status and activity information.

## Performance engineering

The 8 GB RAM target is a critical design constraint. Prioritize quantized models, lazy loading, model unloading, controlled memory allocation, efficient audio processing, minimal background activity, resource monitoring, CPU efficiency, responsive UI behavior, and graceful low-memory handling. Evaluate combined resource requirements of the language model, speech recognition, speech synthesis, desktop application, and other running services. Avoid loading several large models simultaneously without a compelling reason. Measure actual resource usage wherever hardware permits. Do not claim suitability for the target device without appropriate evidence.

## Windows 11 compatibility

Implement and verify correct Windows user-data paths, file access, application lifecycle, audio-device integration, SQLite operation, model loading, GUI operation, resource management, packaging, runtime dependencies, startup and shutdown, and permission enforcement. Use platform-specific adapters where necessary while maintaining portable core functionality. Linux builds and tests are useful but are not proof of Windows compatibility. If a real Windows environment or suitable runner is unavailable, complete portable development and prepare reproducible Windows build instructions and automated CI validation. Clearly distinguish verified functionality from untested platform behavior.

## Engineering quality

Maintain a clean and modular source architecture. Avoid monolithic files, duplicated logic, dead code, unnecessary dependencies, placeholder functionality, fake implementations, hardcoded personal identity, silent error suppression, unverified success claims, hardcoded personal identity, and unnecessary abstractions. Maintain the existing CMake architecture unless a technically justified change is required. Evaluate every dependency for license, maintenance, compatibility, resource usage, offline capability, and long-term viability. Avoid paid services and unexpected subscriptions. Document model and software licenses accurately, including restrictions.

## Automated testing

Testing must accompany implementation continuously. Maintain the CTest suite and expand it. Test clean builds, unit behavior, integration, persistence, database migrations, model loading, actual inference, streaming, cancellation, context handling, audio input, speech recognition, speech synthesis, interruption, memory retrieval, permissions, file-operation boundaries, startup and shutdown, failure recovery, resource consumption, and Windows compatibility where available. Mocks are acceptable for isolated unit tests, but mocks cannot prove end-to-end functionality. Use real model and audio hardware tests whenever the environment permits. Never fabricate results or hide failures.

## Autonomous execution

Authorized normal engineering decisions include internal file names, module organization, routine implementation details, ordinary technical dependencies, test organization, minor interface decisions, routine bug fixes, and documentation wording. Choose the best practical solution based on the existing architecture and product requirements. Do not stop to present plans or wait for milestone approval. After completing any individual piece of functionality, immediately continue developing the remaining product. Use a continuous engineering cycle: inspect relevant source code, implement actual functionality, integrate it with existing modules, compile, run appropriate tests, investigate failures, fix problems, verify behavior, preserve working changes, and continue development. Do not narrate every trivial action. Spend the session on actual implementation and verification rather than lengthy explanations. If a consequential operation requires owner authorization, leave it safely staged, record exactly what requires approval, and continue with all other work. Never exceed the permissions granted by the actual Vibe environment.

## Environmental limitations and recovery

The development host was previously reported to have approximately 2.9 GiB of RAM and network/DNS limitations. Do not allow these limitations to prevent all progress. If a model download fails, stop repeated identical retries, implement model-independent functionality, support user-supplied local model files, create real-model test instructions, and keep model selection and validation usable. If microphone hardware is unavailable, complete portable audio architecture, implement supported adapters, add hardware-independent unit tests, and clearly identify untested hardware behavior. If Windows execution is unavailable, complete portable components, prepare Windows build configuration, add Windows CI checks where feasible, and document the exact remaining platform validation. If a dependency cannot be installed, evaluate an alternative, preserve modular interfaces, and continue independent implementation. If a task cannot be fully verified, record that honestly and continue developing everything else. Do not fabricate hardware, internet, model, or test access.

## Resource and session efficiency

Use the available Mistral Vibe session efficiently. Do not repeatedly scan the entire repository, inspect only relevant files, reuse existing documentation, avoid rewriting functioning code without a reason, avoid repeated identical failing commands, avoid repeating successful tests without a reason, avoid unnecessary subagents and dependency installation, avoid lengthy progress reports, and avoid redundant architecture documents. Prefer direct implementation, focused debugging, integrated working functionality, and focused reasoning for difficult architecture, security, and debugging problems. As context or session resources become limited, preserve useful progress immediately, keep the repository buildable, write the exact next action into project documentation, and save all functioning work in Git. Do not pretend to run after the session has ended.

## Project documentation

Maintain README.md, ARCHITECTURE.md, DEPENDENCIES.md, PROJECT_STATUS.md, ROADMAP.md, NEXT_TASK.md, TEST_REPORT.md, KNOWN_ISSUES.md, and SECURITY.md, reusing existing documents where possible and keeping them consistent with actual code. Never mark functionality complete merely because a class, header, interface, or button exists. Use accurate status distinctions: Implemented, Unit-tested, Integration-tested, Hardware-tested, Platform-tested, and Production-ready. Every completion claim must be supported by evidence.

## Git and project preservation

Use the existing Git repository. Preserve prior commits. Create meaningful commits after substantial verified changes. Never force-push over existing history, delete working branches without justification, reset or discard the owner's existing work, commit secrets, disable repository security checks, change unrelated repositories, or delete unrelated user files. Work in the project repository and its explicitly designated development workspace only. Keep the final result reproducible.

## Final acceptance requirements

The completed product must provide one integrated application in which the owner can launch the desktop application, select and load a genuine local language model, have a real text conversation, receive streaming AI responses, maintain contextual conversations, store and retrieve approved memories, change the AI's personal name, configure its personality, configure its voice, speak through a real microphone, have speech genuinely recognized, receive genuine synthesized speech, interrupt voice output naturally, communicate in verified supported languages, perform authorized computer tasks, inspect and control permissions, use supervised software improvement, review proposed code changes, approve protected production updates, roll back unsuccessful modifications, and use the application privately and primarily offline.

The actual application must be tested on Windows 11 before claiming full Windows production readiness. A model-dependent feature cannot be called verified without a real compatible model. A voice feature cannot be called verified without genuine speech processing. A computer action cannot be called verified without an actual authorized operation. A self-development feature cannot be called complete merely because it can generate code. The entire system must be integrated.

## Final engineering report

When the development session genuinely reaches its stopping point, leave a clear report inside the repository including actual completed functionality, actual integrated functionality, build results, test results, real-model inference verification status, voice verification status, Windows verification status, computer-action verification status, self-development verification status, dependency and licensing information, resource measurements, known bugs, environmental limitations, exact application build instructions, exact application launch instructions, required model and voice assets, latest Git commit, and outstanding owner approvals. Distinguish implemented, tested, integrated, and production-ready functionality. Never exaggerate completion.
