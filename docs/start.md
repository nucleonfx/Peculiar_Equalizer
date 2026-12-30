# The code of Peculiar Equalizer

| Where | What |
|---|---|
| `Source/dsp/Params.h` | The one table of parameters, and what each knob position means in dB or Hz |
| `Source/dsp/Circuit.h` | The parts list of the circuit, and the solver |
| `Source/dsp/Engine.h`, `HalfBand.h` | Levels, bypass and smooth knobs, and oversampling without latency |
| `Source/Relief.h` | The lit surfaces of the pedal and the knobs, calculated for each angle |
| `Source/PluginProcessor.h`, `PluginEditor.h` | The JUCE side: host and window |
| `tests/engine_test.cpp`, `reference.h` | The engine against a separate calculation by `tools/reference.py` |
| `tools/juce/render_editor.cpp` | Makes a picture of the window |
| `tools/make_docs.py`, `release_check.py` | Pictures and PDF manual; is everything ready for a release? |

[circuit.md](circuit.md) explains the model and lists what is estimated.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPLUG_BUILD_TOOLS=ON
    cmake --build build --config Release

Never change after the first release: the two codes and the bundle ID in `CMakeLists.txt`, and the ids and ranges in `Params.h`. DAW projects depend on them.
