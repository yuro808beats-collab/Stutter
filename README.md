# STUTTER — Windows VST3 v0.8.0

Vocal stutter / creative clip-rendering effect by 29YURO. Development build, based on STUTTER Browser v0.7.1. The original HTML interface and local JavaScript rendering engine are embedded in a JUCE WebView2 editor; the native C++ processor captures the incoming mixer signal and reads host BPM. No web server or separate browser required.

## GitHub: Build starten

1. Quellcode-ZIP entpacken. In den bereits erstellten GitHub-Repo die **Inhalte** des entpackten Ordners hochladen (nicht die ZIP selbst). `CMakeLists.txt`, `Source`, `UI`, `tests` und `.github/workflows/build.yml` müssen im Repository auf oberster Ebene liegen.
2. Commit changes. Unter **Actions** erscheint **Build STUTTER VST3 (Windows)**. Bei Bedarf Actions aktivieren und **Run workflow** wählen.
3. Nach grünem Build: Workflow-Lauf öffnen, unten bei **Artifacts** `STUTTER-Windows-x64-VST3` herunterladen. Das ist der eigentliche Plugin-Build, nicht die Quellcode-ZIP.
4. Artifact entpacken und den gesamten `STUTTER.vst3`-Ordner installieren. Details in `INSTALL.txt`.

Falls die Workflow-Datei nicht beim Browser-Upload übernommen wurde: Im Repo Add file > Create new file wählen, `.github/workflows/build.yml` als Dateinamen eintragen und Inhalt aus der entpackten Datei kopieren. Commit auf main/master startet den Build.

## Features

- VST3 Windows x64, Mono/Stereo, pass-through in the mixer (capture and render, not live stutter processing).
- Signal-triggered recording until manual STOP; 60 seconds maximum, no stop on silence.
- Native host BPM (40–240), waveform selection, up to 32 repeats, 7 presets, editable FX curves, all 9 FX modules, all 12 themes, folding, rotary controls, Fit Beat, FX Only.
- Stereo 48 kHz PCM16 WAV rendering; native drag pad and permanent export files in Documents/STUTTER Exports. Drag starts from the native bottom pad, not the browser canvas.
- Plugin project settings serialized as JSON; captured/imported audio is not serialized. Native capture is retained until a new capture or host reinitialization. Imported audio can be lost when closing the editor.
- Preview is via embedded WebAudio, not the mixer output. No host automation of effect controls yet.

## Build locally (Windows)

Requires VS 2022 C++ desktop workload, CMake, Git, NuGet, WebView2 runtime. CI pins JUCE 8.0.6 and WebView2 SDK 1.0.2903.40. On a developer shell:

```powershell
nuget install Microsoft.Web.WebView2 -Version 1.0.2903.40 -OutputDirectory deps -NonInteractive
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=$PWD/deps"
cmake --build build --config Release --target STUTTER_VST3
```

## Verification and limitations

CaptureBuffer compiled and passed its standalone regression test with GCC. JavaScript syntax checked; Chromium mock-bridge tests passed for capture UI/import, host tempo, settings restore, Fit Beat, FX Only, theme, folding and WAV transfer. The Windows JUCE build and actual FL Studio plugin scan, audio capture, native file drag, and preview have not been run in the authoring environment. CI will run the first full Windows build. The WebView2 runtime is required on the user's PC. Test in an unsaved FL project first.

This project fetches JUCE at build time. JUCE is licensed under AGPLv3 or a JUCE commercial license; review applicable terms before redistribution. No license for the original project code has been selected on the user's behalf. See https://juce.com/legal/juce-8-licence/.
