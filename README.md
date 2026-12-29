# Torbjorn Randombass64

A separate Windows VST3 project with its own plugin identity. Your existing
TOR-BJORN plugins can remain installed.

## Play

- LENGTH selects 16, 32 or 64 sixteenth-note steps. The default is 64
  steps, or four bars in 4/4.
- Choose SCALE and ROOT, then click RANDOM to generate a pattern.
- Choices include the major modes, melodic and harmonic minor, Super Locrian,
  blues and pentatonic scales, chromatic, and 12-tone Hijaz and Bayati
  approximations. These are MIDI note selections, not microtonal tunings.
- Press Play in the host for synchronized playback. Drag RANDOM to the
  Piano Roll to export the selected length as MIDI. If the host rejects
  the drop, drag to a folder and import the file with Ctrl+M in FL Studio.
- MIDI export includes velocity and overlapping notes for slides. Set
  GLIDE to Legato with a nonzero time for imported slides.
- The pattern, length, scale and root are saved with the plugin state.

## GitHub Windows build

Create a new repository named Torbjorn-Randombass64. Upload CMakeLists.txt,
Source.cpp and README.md from the extracted project. Create
.github/workflows/build-vst3.yml with the included workflow contents if
the hidden folder is missed during upload. Commit, then open Actions.
Download Torbjorn-Randombass64-Windows-VST3 from the successful build's
Artifacts. Extract the ZIP and copy the VST3 bundle to
C:/Program Files/Common Files/VST3. Rescan in FL Studio.

This source has not yet been compiled or auditioned in FL Studio. Direct
MIDI file drops depend on the host. Follow JUCE's licensing terms when
distributing builds.

