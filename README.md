# Velvet Fuzz — JUCE plugin prototype (v0.1)

A first C++/JUCE implementation of the vintage Stoner / Doom guitar effect concept.

## Included

- VST3 and Standalone targets via CMake.
- APVTS parameters: Fuzz, Distortion, Gain, Bass, Treble, Presence, Cabinet and Bypass.
- Initial real-time DSP chain: asymmetric fuzz stage, independent tanh distortion, broad tone shelves, presence peak and three cabinet filter profiles.
- Resizable editor using the supplied aged-wood / rusted-metal pedal artwork as its background.
- Interactive rotary controls, cabinet hit areas, bypass footswitch and a live level needle.
- Parameter state saved/restored with the DAW project.

## Build in GitHub Actions (recommended)

The repository includes `.github/workflows/build-windows.yml`. It runs on a GitHub-hosted Windows runner, downloads JUCE automatically through CMake FetchContent, builds the VST3 and Standalone targets, and uploads `VelvetFuzz-Windows.zip` as a workflow artifact.

To use it:
1. Create a GitHub repository and upload/push this project.
2. Open the repository's **Actions** tab and enable Actions if prompted.
3. Push a version tag such as `v0.1.0`, or run the workflow manually with **Run workflow**.
4. Open the completed workflow run and download the `VelvetFuzz-Windows-VST3` artifact.

No GitHub token or local compiler is required for this workflow. GitHub-hosted runners consume the account's Actions quota.

## Local build (optional)

- C++17 compiler.
- CMake 3.22 or newer.
- Internet access on first configure (JUCE is fetched automatically).

## Build on Windows (Visual Studio)

1. Install Visual Studio 2022 with the **Desktop development with C++** workload.
2. Install CMake.
3. Open a Developer PowerShell in this project folder.
4. Configure and build:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

If JUCE is installed in a non-standard location on another platform, pass the directory containing `JUCEConfig.cmake`:

```bash
cmake -S . -B build -DJUCE_DIR=/path/to/JUCE/lib/cmake/JUCE
cmake --build build --config Release
```

The build creates the VST3 and Standalone targets under `build` (exact output location depends on generator and platform).

## Notes for this prototype

- The cabinet choices are currently filter-based approximations, not measured impulse responses (IRs). The next audio-development step should be adding real cabinet IR convolution and refining the fuzz/distortion gain staging by ear.
- The artwork contains baked-in printed labels and panel details. The six knobs, cabinet LEDs, VU face/needle and bypass indicator are drawn/controlled by the plugin on top of it.
- The current VU is a peak-level indicator, not a calibrated analogue VU meter.
- Test at conservative input levels first. This is an early prototype, not a mastered production effect.
