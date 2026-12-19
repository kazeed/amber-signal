# Amber Signal — Agent Instructions

## Project

Amber Signal is an open-source, MIT-licensed C++ audio DSP project.

Its first target is a circuit-derived emulation of the Neve 31102 microphone preamplifier, ultimately delivered as a Windows VST3 plugin compatible with Cubase 15 Pro.

Our objective is engineering fidelity to documented electrical behaviour, not merely a subjectively similar sound.

## Repository conventions

- `src/`: production C++ code, including DSP and plugin integration.
- `doc/`: all technical documentation, architecture decisions, research and validation reports.
- `doc/diagrams/`: historical circuit diagrams and reference material.
- `tests/`: automated tests.
- `tools/`: development utilities when required.
- Do not create `docs/` or `references/` directories.
- Never assume third-party reference documents are covered by the project's MIT license.
- Keep generated build artifacts outside source directories.

## C++ engineering standards

- Use modern, idiomatic C++20.
- Apply SOLID principles pragmatically, avoiding speculative abstraction or unnecessary inheritance.
- Prefer RAII, value semantics, const correctness, explicit ownership and standard-library facilities.
- Prefer `std::unique_ptr` for dynamic exclusive ownership; use shared ownership only when justified.
- Avoid raw owning pointers, manual memory management, global mutable state and hidden dependencies.
- Use strong types, `enum class`, `std::span` and `std::array` where appropriate.
- Use clear namespaces, descriptive names and small cohesive components.
- Keep public interfaces minimal.
- Handle errors explicitly; do not silently suppress failures.
- Compile with strict warnings and treat warnings as errors in project-owned code.
- Use clang-format and clang-tidy with version-controlled configurations.
- Document engineering trade-offs rather than adding abstractions without justification.

## DSP and real-time audio

- The DSP engine must be independent of VST3, CLAP, GUI frameworks and operating-system APIs.
- The audio processing callback must not perform heap allocations, blocking I/O, logging, filesystem access or potentially blocking synchronization.
- Do not allow exceptions to escape audio callbacks.
- Ensure predictable bounded processing time.
- Make parameter changes safe across UI and audio threads.
- Avoid undefined behaviour, data races and uncontrolled denormal processing.
- Explicitly handle sample-rate changes, buffer sizes, silence and reset conditions.
- Assess aliasing, oversampling, numerical precision and stability for nonlinear processing.
- Never introduce arbitrary nonlinear saturation when a circuit-derived model is required without documenting and approving the approximation.

## Circuit modelling and scientific integrity

- Use `doc/diagrams/` as the primary historical reference source.
- Consult [`doc/CIRCUIT-MODEL.md`](doc/CIRCUIT-MODEL.md) before circuit research, simulation or implementation. Keep it current when work changes documented topology, electrical boundaries, model status or evidence gaps. Link to numbered reports for detailed evidence and keep assumptions and source conflicts explicit.
- Cite the source document, page and circuit designation for significant circuit claims.
- Distinguish verified facts, engineering assumptions, approximations and unknowns.
- Do not assume Neve BA283 or BA284 circuits are present in the 31102 without schematic evidence.
- Never invent component values or transformer specifications.
- Establish a reference model using circuit simulation where technically feasible.
- Validate individual stages before integrating the complete signal path.
- Compare mathematical/DSP models against simulations using reproducible numerical measurements.
- Preserve measurements, test configurations and failure cases.
- State uncertainty and limitations explicitly.

## Build and dependencies

- Use CMake as the primary build system.
- Prefer the official Steinberg VST3 SDK for plugin integration.
- Keep the standalone DSP and test build offline. Stage optional plugin SDKs explicitly before configuring their adapters.
- Pin future third-party dependencies to immutable commits or verifiable release artifacts. Record transitive pins and redistribution obligations, and update them through reviewed pull requests. See [the dependency policy](doc/07-dependencies.md).
- Use standard package management or CMake dependency mechanisms where appropriate.
- Keep the build reproducible on WSL Ubuntu and Windows.
- Do not commit generated binaries or vendored dependencies unless justified.
- Preserve third-party license notices.
- The target distribution platform is Windows; WSL is the primary development and testing environment.

## Testing and verification

- Add automated tests for DSP algorithms and numerical behaviour.
- Use deterministic fixtures and tolerances appropriate to floating-point calculations.
- Test boundary conditions, invalid inputs, parameter extremes and silence.
- Use sanitizers where supported.
- Maintain measurable acceptance criteria for circuit fidelity.
- Distinguish unit tests, circuit comparison tests and host integration tests.
- Never claim tests pass unless they have been executed.
- Report commands, environment, outcomes and remaining failures.

## Development workflow — Kanban

Amber Signal is a personal, asynchronous Kanban project with no fixed iterations or deadlines.

- Work on one clearly scoped task at a time.
- Each task should have a GitHub Issue describing its objective and acceptance criteria.
- Work on a dedicated branch and reference the corresponding issue.
- Keep changes small, focused and independently reviewable.
- Update relevant documentation and tests with each change.
- Commit and push when a task is ready for review.
- Create a pull request summarizing changes, design decisions, tests and unresolved risks.
- Do not merge to `main` without explicit approval.
- Never claim validation succeeded unless it was executed.

## Task handoff

For each completed task, report:

1. GitHub Issue and pull request links.
2. Summary of implementation and architectural decisions.
3. Actual build, test and analysis results.
4. Evidence satisfying acceptance criteria.
5. Outstanding risks, limitations and follow-up tasks.

## Working principles

- No artificial deadlines or sprint commitments.
- Prioritize technical dependencies and scientific uncertainty.
- Research tasks may produce documentation without code.
- Prefer small, incremental, verifiable progress.
- Stop at explicit approval gates before major architectural decisions.

### GitHub Issue lifecycle

- When starting a task, post a comment on its GitHub Issue stating that work has begun, the working branch and the planned approach.
- Post a progress comment when significant findings, blockers or changes of direction arise. Avoid unnecessary updates.
- When implementation is ready for review, post a completion summary on the Issue including the PR link, deliverables, verification results and remaining risks.
- Include `Closes #<issue-number>` in the PR description so GitHub automatically closes the Issue when the PR merges into the default branch.
- Never close an Issue merely because implementation or research is finished.
- Never merge a PR without explicit approval from the repository owner.
- If an Issue cannot be completed, document the blocker and leave it open.
- Only report GitHub actions as completed after verifying they succeeded.

### GitHub operations

- Use the authenticated GitHub CLI (`gh`) for issue comments, pull requests and other GitHub operations.
- Use Git for local branches, commits and pushes.
- Do not use the GitHub MCP connector for write operations.
- Never bypass repository branch protections or merge without explicit owner approval.
- If a Git or GitHub operation fails, report the exact error rather than creating temporary clones or workarounds.

## Priority

Correctness, traceability, maintainability and reproducibility take precedence over rapid implementation.

Do not proceed beyond an explicitly defined research or approval gate without authorization.
