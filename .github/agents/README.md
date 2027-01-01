# SteamControllerVI custom agents

These profiles define specialist roles for GitHub Copilot custom agents and compatible agent clients. They are reusable instructions, not autonomous services. They do not start work until a user or an orchestrating agent invokes or delegates to them.

## Agent roster

| Agent | Profile | Primary responsibility |
|---|---|---|
| Project Architect | project-architect.agent.md | Architecture, sequencing, interfaces, stage gates |
| SDL3 Backend | sdl3-backend.agent.md | SDL lifecycle, device access, polling, capability discovery |
| Controller Mapping | controller-mapping.agent.md | Steam Triton semantics and controller-specific mapping |
| Input Normalization | input-normalization.agent.md | Stage 2 raw-to-normalized input model |
| Test Engineer | test-engineer.agent.md | Unit, contract, integration, and regression tests |
| Hardware Validation | hardware-validation.agent.md | Physical test matrix, evidence, and hardware log analysis |
| CI/CD | ci-cd.agent.md | CMake, GitHub Actions, build and test automation |

## Suggested task routing

- Architecture or cross-module design: Project Architect first.
- SDL device discovery, lifecycle, sensors, or polling: SDL3 Backend.
- Steam Triton button aliases, Grip Sense, stick touch, or paddle semantics: Controller Mapping.
- Deadzones, calibration, coordinate conversion, timestamps, and common state contracts: Input Normalization.
- Test coverage or regression investigation: Test Engineer.
- USB-C, Puck 2.4 GHz, Bluetooth, firmware, or physical log interpretation: Hardware Validation.
- Workflow, compiler, packaging, CMake, or Actions failures: CI/CD.

## Collaboration order

For cross-cutting changes, use this order:
1. Project Architect defines the contract, ownership, and acceptance criteria.
2. The implementation specialist changes its owned area.
3. Test Engineer adds or updates automated checks.
4. Hardware Validation defines or records physical evidence when real hardware is required.
5. CI/CD verifies supported build and test environments.
6. Project Architect checks roadmap and documentation consistency.

Do not ask multiple agents to edit the same files at the same time. Agree on file ownership first. A specialist may identify a required change outside its scope, but should coordinate it instead of silently expanding the task.

## Important status boundary

The SDL3 backend and Steam Triton decoder are implemented on the current feature branch. Stage 1 physical acceptance is not complete. Stage 2 normalization is planned, not implemented. See docs/ROADMAP.md for the authoritative status and exit criteria.
