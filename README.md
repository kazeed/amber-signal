# Amber Signal

[![CI](https://github.com/kazeed/amber-signal/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/kazeed/amber-signal/actions/workflows/ci.yml)

Amber Signal is an open-source, MIT-licensed C++20 project for engineering-derived recreations of classic analogue preamplifiers. It uses schematics, component models, numerical simulation and measurements to reproduce documented electrical behaviour.

The project is in early development. Its focus is classic preamplifiers. Compressors, EQs, tape machines and other analogue equipment are outside the repository’s scope.

## First model — Neve 31102 microphone preamp

The approved V1 boundary runs from microphone inputs A/B through the TF10015 input transformer and EK20149 sensitivity switching to the BA283/AV NV preamplifier and pre-EQ output at terminal D. The upper sensitivity group routes through the BA284 microphone amplifier before NV. The lower group bypasses the BA284 microphone amplifier. [Module schematic EH10067, pp. 1, 3 and 5](doc/research/sources.md#neve-31102) · [Approved V1 boundary](doc/05-scope-and-acceptance.md#approved-v1-boundary)

The line input, EQ, filters, BA283/AV AM output amplifier, LO1166 output transformer and other channel circuitry are outside V1. A reproducible ngspice fixture covers the isolated BA283/AV NV stage using an exploratory transistor substitute. [Circuit model](doc/CIRCUIT-MODEL.md) · [ngspice reference](doc/09-ngspice-reference.md)

## Engineering philosophy

Derive processing from circuit topology and component behaviour. Tie modelling decisions to schematics and test any simplification against a reproducible reference. Record assumptions and unresolved parameters, including transformer characteristics, fitted parts, and source and load conditions.

Agreement with a simulation establishes parity with that reference under its stated conditions. Hardware accuracy requires calibrated measurements from an identified unit. Real-time processing must have bounded execution time and keep allocation, blocking and I/O out of the audio callback. [Fidelity criteria and procedures](doc/05-scope-and-acceptance.md#fidelity-criteria-and-procedures)

## Architecture

```text
Shared C++20 DSP engine
    ├── Standalone tests
    ├── Experimental offline VST3 adapter
    └── Future CLAP adapter
```

The DSP core builds and tests independently of plugin frameworks and SDKs. An opt-in VST3 adapter handles the experimental isolated-NV offline integration. The first plugin target is Windows VST3 for Cubase 15 Pro. CLAP is an approved future format. [Dependency and adapter policy](doc/07-dependencies.md#plugin-architecture)

## Current status

| Status | Work |
| --- | --- |
| Completed | Historical source inventory and signal-path analysis, approved preliminary V1 scope and acceptance framework, portable C++20 build, CTest, dependency and licensing policy, GitHub Actions CI, and the isolated NV ngspice reference, linear characterization and nonlinear circuit formulation. Transformer research verifies the TF10015 wiring and defines the measurement plan. |
| Architecture | Charge-based nodal solve for isolated NV. Production integration and sample-rate choices remain open. |
| Implemented fixtures | Portable mono/stereo processing, an isolated NV small-signal tangent and a full 18-node nonlinear research solver at 44.1, 48, 88.2 and 96 kHz. |
| Planned | Production numerical and performance validation, TF10015 bench characterization, real-time DSP implementation, Windows VST3 integration and Cubase verification, then CLAP integration. |

The standalone library processes electrical voltages at the isolated NV bench with timed gain events. The nonlinear fixture models conduction and stored charge using the exploratory AS-09 transistor substitute. The complete microphone path, hardware calibration and production adapters remain planned. An experimental isolated-NV VST3 is available only for explicit offline processing; ordinary live/prefetch calls return dry audio. [AS-19 scope and build instructions](doc/19-vst3-adapter.md)

## Build and test

On Ubuntu 22.04 or WSL2, install CMake 3.22 or later, Ninja, and a C++20 compiler. The development baseline has been tested with GCC 11 and Clang 14.

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Use the `release` preset for a Release build. The development guide covers tool installation, compiler selection and alternate build directories. [Development environment](doc/06-development-environment.md)

The optional offline VST3 build requires a separately staged pinned Steinberg SDK and CMake ≥3.25; the commands above remain SDK-free. See [AS-19 reproduction](doc/19-vst3-adapter.md#reproduction). The [Windows artifact workflow and manual installation guide](doc/20-windows-vst3.md) describe the experimental x64 Release package; Windows CI evidence and Cubase host acceptance require separate review.

## Documentation

- [Circuit model](doc/CIRCUIT-MODEL.md) — current electrical understanding and evidence gaps.
- [Scope and acceptance](doc/05-scope-and-acceptance.md) — approved V1 boundary and fidelity framework.
- [Development environment](doc/06-development-environment.md) — build and test setup.
- [Dependencies and licensing](doc/07-dependencies.md) — standalone build policy and planned SDK integration.
- [Continuous integration](doc/08-ci.md) — GitHub Actions jobs and local reproduction.
- [BA283/AV NV reference simulation](doc/09-ngspice-reference.md) — ngspice fixture, measured simulation results and limitations.
- [BA283/AV NV linear characterization](doc/10-linear-characterization.md) — simulated frequency, gain, phase and impedance with a future DSP comparison procedure.
- [BA283/AV NV nonlinear formulation](doc/11-nonlinear-model-and-solver.md) — transistor currents, stored charge, feedback equations and solver diagnostics.
- [Transformer modelling](doc/12-transformer-modelling.md) — TF10015 and LO1166 evidence, model limits and bench measurement plan.
- [DSP architecture](doc/13-dsp-architecture.md) — proposed nodal solver, fixed-step evidence and portable processing contracts.
- [Portable linear DSP](doc/14-linear-dsp.md) — processing API, fixed-step circuit fixture and measured gain and phase.
- [Nonlinear NV amplifier](doc/15-nonlinear-amplifier.md) — implicit solver, bias and gain comparisons, clipping and recovery evidence.
- [Experimental first-failure diagnostics](doc/22-first-failure-diagnostics.md) — opt-in reason codes, frozen snapshot and Windows/PDB inspection for the Cubase investigation.
- [Windows VST3 build and artifact](doc/20-windows-vst3.md) — toolchain, CI verification, packaging, manual installation and pending Cubase checks.
- [Experimental offline NV VST3](doc/19-vst3-adapter.md) — pinned SDK, voltage calibration, failure status, local tests and Windows/Cubase follow-up.
- [Isolated NV performance baseline](doc/18-performance-baseline.md) — reproducible CPU, convergence and deadline measurements before host integration.

[MIT license](LICENSE)
