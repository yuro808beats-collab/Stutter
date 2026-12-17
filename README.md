# STUTTER — Windows VST3 v0.8.1

Vocal stutter / creative clip-rendering effect by 29YURO. Development build based on the previous STUTTER V0.8.0 JUCE WebView2 plugin. The existing UI, all nine effects and twelve themes are retained.

## GitHub: Build starten

1. Quellcode-ZIP entpacken. In den bereits erstellten GitHub-Repo die **Inhalte** des entpackten Ordners hochladen (nicht die ZIP selbst). `CMakeLists.txt`, `Source`, `UI`, `tests` und `.github/workflows/build.yml` müssen im Repository auf oberster Ebene liegen.
2. Commit changes. Unter **Actions** erscheint **Build STUTTER VST3 (Windows)**. Bei Bedarf Actions aktivieren und **Run workflow** wählen.
3. Nach grünem Build: Workflow-Lauf öffnen, unten bei **Artifacts** `STUTTER-Windows-x64-VST3` herunterladen. Das ist der eigentliche Plugin-Build, nicht die Quellcode-ZIP.
4. Artifact entpacken und den gesamten `STUTTER.vst3`-Ordner installieren. Details in `INSTALL.txt`.

Falls die Workflow-Datei nicht beim Browser-Upload übernommen wurde: Im Repo Add file > Create new file wählen, `.github/workflows/build.yml` als Dateinamen eintragen und Inhalt aus der entpackten Datei kopieren. Commit auf main/master startet den Build.

## Neu in V0.8.1

- **FIT ON BEAT:** quantisiert die Gesamtlänge der Wiederholungen und den Wort-Anker einer zeitlich zugeordneten Mixer-Aufnahme. Berücksichtigt das gewählte Rate-Raster, DOT, TRIP und FULL, Reverse-Riser und Kontext. RUSH kann absichtlich ungleichmäßige Repeat-Abstände erzeugen. Vor Songstart liegender Sound wird abgeschnitten; das wird angezeigt.
- **AUTO BPM:** übernimmt gültiges Host-Tempo (10–999 BPM), ansonsten bleibt die gespeicherte/manuelle BPM. Bei Tempoänderungen nach der Aufnahme bleibt die ursprüngliche musikalische Aufnahmeposition erhalten.
- **POSITION MEMORY:** speichert die erste Host-Sampleposition und, wenn vorhanden, die musikalische PPQ-Koordinate und das Aufnahmetempo. Der Zielpunkt berechnet sich aus der markierten Silbe. Bei Seek/Loop/Stop endet eine zeitlich zugeordnete Aufnahme am letzten zusammenhängenden Block. Bei Tempoänderungen während der Aufnahme oder fehlender PPQ-Information gibt es bewusst keine angeblich exakte Beatposition.
- **ADD TO FL:** bereitet eine Stereo-WAV vor, speichert diese dauerhaft in Dokumente/STUTTER Exports und zeigt sie im Explorer. Zielposition steht im Plugin; QN im Dateinamen bezeichnet Viertelnoten ab Songstart (0-basiert). Kein automatisches Einfügen in die FL-Playlist und kein externer Helper.
- **DRAG WAV:** natives Feld am unteren Pluginrand zieht die vorbereitete WAV in FL. Derselbe Render nutzt dieselbe Exportdatei, auch wenn bereits ADD TO FL gedrückt wurde. In FL eine freie Playlist-Spur und die angezeigte Zielposition wählen, passendes Snap-Raster nutzen oder für freie Positionierung Snap ausschalten.
- **FX ONLY:** enthält nur die Wiederholungen und deren Effekte; keine trockene Originalpassage davor/danach. RAW ist bewusst Original.

## Weitere Features

- VST3 Windows x64, Mono/Stereo, pass-through in the mixer (capture and render, not live stutter processing).
- Signal-triggered recording until manual STOP; 60 seconds maximum. Untimed recording can continue during pauses; timed recording ends on transport discontinuities.
- 48 kHz stereo PCM16 render, local DSP and WebAudio preview (not mixer output).
- Plugin project settings serialized as JSON; captured/imported audio and its timeline origin are not serialized into the project. Native capture and origin retained until a new capture or host reinitialization. Imported audio can be lost when closing the editor.
- Position is as reported by the host; exact bar labels assume constant time signature; QN shows the absolute musical coordinate. A tempo map changing over the destination region can affect final alignment of a fixed WAV. FL snap and playlist placement still require the user.

## Build locally (Windows)

Requires VS 2022 C++ desktop workload, CMake, Git, NuGet, WebView2 runtime. CI pins JUCE 8.0.6 and WebView2 SDK 1.0.2903.40. On a developer shell:

```powershell
nuget install Microsoft.Web.WebView2 -Version 1.0.2903.40 -OutputDirectory deps -NonInteractive
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=$PWD/deps"
cmake --build build --config Release --target STUTTER_VST3
```

## Verification and limitations

Standalone C++ capture engine regression and Node.js tests of embedded DSP/timing logic passed locally. JavaScript syntax checked. The updated browser integration test (tests/test_ui.py) uses a mock JUCE bridge and requires Playwright Chromium; browser binary was unavailable in the authoring environment. Windows JUCE build and real FL Studio plugin scan, audio capture, native file drag, and preview have not been run locally. CI runs capture and timing tests before building. Test in an unsaved FL project first. Microsoft Edge WebView2 Runtime required. No host automation of effect controls yet.

This project fetches JUCE at build time. JUCE is licensed under AGPLv3 or a JUCE commercial license; review applicable terms before redistribution. No license for the original project code has been selected on the user's behalf. See https://juce.com/legal/juce-8-licence/.
