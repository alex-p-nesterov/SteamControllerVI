# Repository agent instructions

These instructions apply to every coding agent working in this repository. Specialist profiles live in .github/agents/.

## Project context

SteamControllerVI is a VISE plugin project for Steam Controller 2026 input in GTA VI. Native code owns hardware I/O and input processing. Luau is intended for user-editable settings and presentation.

The current feature branch contains an SDL 3.4.22 backend, a standalone input probe, input conversion tests, and a Steam Triton semantic decoder. Check docs/ROADMAP.md before describing status. Stage 1 has code implementation, but physical hardware acceptance is still pending. Stage 2 input normalization has not started.

## Non-negotiable boundaries

- Do not add or invoke GTA VI native functions.
- Do not add game-control injection, camera hooks, memory scanning, process manipulation, or undocumented game calls.
- Do not claim that a controller mode, sensor, paddle, touch signal, or haptic feature works until the relevant hardware test proves it.
- Do not describe CI success as physical hardware validation.
- Do not infer analog capacitance, pressure range, sensor orientation, or paddle order from SDL capability flags alone.
- Keep SDL-specific types and calls inside the backend layer. Keep shared controller-state and mapping contracts independent of SDL where practical.
- Preserve generic gamepad behavior. Steam Triton-specific decoding must not alter unrelated controllers.
- Do not send guessed HID reports or controller-specific effect payloads.

## Repository workflow

- Work on the task's feature branch. Never commit directly to main.
- Do not merge a pull request, change its target branch, or convert a Draft PR to ready unless the user explicitly asks.
- Inspect the current branch and working tree before changing files.
- Keep changes focused. Avoid unrelated formatting, dependency upgrades, or broad refactors.
- Do not overwrite another agent's changes. Coordinate ownership and inspect the latest file before editing.
- Add or update tests with behavior changes. Update docs when implementation status, public interfaces, build steps, or acceptance criteria change.
- Report exact files changed, tests actually run, test results, and remaining gaps. Never invent command output or test evidence.

## Engineering rules

- Use the repository's C++20 conventions and existing lightweight test framework.
- Prefer RAII, explicit ownership, bounded lifetimes, and clear error handling.
- Validate indices, counts, optional capabilities, and floating-point values before use.
- Handle disconnect and shutdown so stale input cannot remain active.
- Avoid busy loops and unsafe cross-thread access. Read the SDL and project thread-safety contracts before changing polling or device lifetime.
- Preserve device capabilities separately from current input values.
- Keep units, coordinate systems, timestamps, validity, and calibration state explicit.
- Do not silently clamp or reinterpret unknown hardware values. Document the policy and test it.

## Build and verification

Use the repository's CMake options and CI workflow. The documented Windows x64 build runs the plugin and standalone probe when the VISE SDK is available. The standalone probe/tests can be built without the plugin by disabling the plugin target. Linux Clang CI runs portable tests with AddressSanitizer and UndefinedBehaviorSanitizer.

Before changing build logic, inspect the current CMake files and .github/workflows. Run the narrowest relevant tests, then the broader available test suite. State clearly when a local build could not be run because the required SDK, compiler, OS, controller, or hardware connection is unavailable.

## Definition of done

A task is complete only when:
1. The requested behavior is implemented or the blocker is documented.
2. Relevant tests pass, or the missing test environment is stated.
3. Documentation and roadmap status match the code.
4. No unsupported hardware or game-integration claim was added.
5. The change remains on a feature branch and is ready for review, not silently merged.
