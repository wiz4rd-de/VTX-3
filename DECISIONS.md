# VCX3 decisions

Every choice the spec leaves open (§14), every gap filled under the KICKOFF rule, every conflict between spec parts, and
every retuned (D) constant. Each entry: **what**, **why**, **spec section**. Append to your own section only.

## Toolchain and pinned versions

- Branch: all work is committed on `develop/vcx3`; `main` is left for the owner to merge into (owner git rule: never
  commit on the default branch). Spec: KICKOFF "Setup".
- JUCE 9.0.5 (tag `9.0.5`, commit `d60b7a78030661574a615b586d9325ba7a7fa7dd`), latest 9.x release tag on 2026-11-11, as
  git submodule `third_party/JUCE`, unmodified. Spec: R-L2.
- Catch2 v3.9.1. Spec: §14.
- emsdk / emcc 6.0.13 (the WASM goldens of AC-E1.3 depend on this pin). Spec: §14, §15.2.

## Engine (core/organ)

## Engine output stages (decimator, overdrive, tone, rotary, output)

## Panel model, MIDI, text, files, state

## UI

## Plugin and standalone

## Web build

## CI, licences, benchmarks

## Spec conflicts

## Retuned (D) constants
