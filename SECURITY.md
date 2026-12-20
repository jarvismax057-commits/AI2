# Security and privacy

## Local-first data handling

Conversations, approved memories, settings, permissions, and audit records remain in the owner's per-user data directory by default. The application implements no silent upload of private conversations or memories. Model and dependency downloads are separate build/owner actions, not hidden runtime transmissions.

## Identity and prompt safety

The assistant has no developer-assigned personal name. Owner-selected identity and personality are independent of the model. Only owner-approved memories are eligible for prompt context, and prompt instructions direct the model to treat memory blocks as data rather than overriding instructions.

## Computer actions

- Permissions are operation-specific and root-scoped; there are no default grants.
- Targets are canonically resolved and checked component-by-component to prevent path-prefix and `..` escapes.
- Reads have a size limit. Writes default to refusing existing files and verify content after writing. Deletion requires explicit confirmation and never targets directories.
- Every action attempt is recorded in `actions.log`.
- Temporary-file replacement uses atomic platform replacement; Windows uses `MoveFileExW` rather than deleting the destination first.
- There is no unrestricted arbitrary shell execution for computer actions.

## Supervised development

Proposals are confined to an isolated workspace. Production promotion requires an explicit owner-approved flag, creates backups, verifies writes, and restores backups on failure. Build/test execution requires approval and uses fixed CMake/CTest commands in the isolated workspace. The AI does not have authority to disable security controls, remove rollback, escalate privileges, or silently deploy changes.

## Process and voice adapters

`ProcessRunner` invokes executables directly with argument arrays and temporary I/O files rather than constructing shell command strings. Voice adapters require explicit local executable/model configuration and report unavailable capabilities honestly. External tools remain trusted owner-installed software; their licenses and versions must be reviewed.

## Repository and secrets

Do not commit credentials, private keys, `.env` values, private model files, or conversations. CI uses no secrets in the checked-in workflow. Dependency revisions are pinned and licenses are recorded in `DEPENDENCIES.md`.

## Remaining security work

Canonical path checks reduce but do not eliminate all filesystem race conditions. Native Windows audio, Windows permission behavior, and external voice-tool isolation still require platform testing. Production deployment and any owner-approved self-modification remain outside the verified boundary.
