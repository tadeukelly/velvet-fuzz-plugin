# Velvet Fuzz — JUCE plugin prototype (v0.2)

![Velvet Fuzz plugin interface](Assets/velvet_fuzz_panel.png)

## Audio controls
- Input Gain: -12 dB to +24 dB. Keeps the existing `GAIN` parameter ID for session/automation compatibility.
- Fuzz: asymmetric, hard diode-style clipping for a rougher, more compressed texture.
- Distortion: smoother symmetrical amp/preamp saturation.
- Output Volume: independent post-tone output trim, -24 dB to +12 dB.
- Bass, Treble and Presence tone controls.
- Three filter-based cabinet profiles and host-automatable bypass.

The nonlinear stages run at 4x oversampling to reduce aliasing. Input gain, fuzz, distortion and output gain use parameter smoothing to reduce zipper noise. Cabinet profiles remain filter approximations rather than measured impulse responses.

## Build
The project uses JUCE 8.0.6 via CMake FetchContent. The GitHub Actions workflow builds Windows VST3 and Standalone targets.
