#pragma once

#include <windows.h>

namespace fofprobe {

enum class Marker : unsigned {
    Baseline = 0,
    Start = 1,
    Active = 2,
    End = 3,
    ManualExport = 4,
};

// Starts the sampler only for the hash-gated supported build. It is safe to
// call more than once; the first successful call owns the worker thread.
bool Initialize(bool supportedBuild);
void Shutdown();

// Called from the render callbacks. The counter is a render-callback ordinal,
// not an engine simulation tick, and is labelled as such in every export.
void OnRenderCallback();

// Polls F6-F12 and records edge-triggered markers/actions.
void UpdateHotkeys();

bool IsRunning();
const char* StatusText();

// Runtime-menu integration. Notes are written into the same timestamped
// session directory as the marker snapshots and automatic diff.
void RecordMarker(Marker marker);
bool SaveObserverNote(const char* topic, const char* question, const char* note);

// Diagnostic entry points used by the standalone self-test. Runtime users use
// F6-F9/F11 instead.
void RecordMarkerForTesting(unsigned marker);
void RequestConfigReloadForTesting();
bool ToggleWriterTracingForTesting();

} // namespace fofprobe
