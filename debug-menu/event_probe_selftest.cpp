#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include "event_probe.h"

struct ControlledValues {
    unsigned eventOnly;
    unsigned decreasing;
    void* temporaryPointer;
};

static void WriteConfig(ControlledValues* values) {
    char executable[MAX_PATH]{};
    GetModuleFileNameA(nullptr, executable, MAX_PATH);
    char* slash = std::strrchr(executable, '\\');
    if (slash) std::strcpy(slash + 1, "FoFDev-event-probe.ini");
    FILE* file = std::fopen(executable, "w");
    std::fprintf(file, "range=selftest,0x%08lX,12\n", (unsigned long)values);
    std::fprintf(file, "candidate=event-only,0x%08lX,4\n", (unsigned long)&values->eventOnly);
    std::fprintf(file, "watch=event-only-writer,0x%08lX,4\n", (unsigned long)&values->eventOnly);
    std::fclose(file);
}

int main() {
    unsigned pointerA = 0xAAAAAAAA;
    unsigned pointerB = 0xBBBBBBBB;
    auto values = static_cast<ControlledValues*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!values) return 1;
    *values = {10, 100, &pointerA};
    WriteConfig(values);
    if (!fofprobe::Initialize(true)) return 2;
    Sleep(250);
    fofprobe::RecordMarkerForTesting(0);
    if (!fofprobe::ToggleWriterTracingForTesting()) return 3;
    values->eventOnly = 20; values->decreasing = 80; values->temporaryPointer = &pointerB;
    fofprobe::ToggleWriterTracingForTesting();
    Sleep(150);
    fofprobe::RecordMarkerForTesting(1);
    values->eventOnly = 30; values->decreasing = 50;
    Sleep(150);
    fofprobe::RecordMarkerForTesting(2);
    values->eventOnly = 10; values->decreasing = 20; values->temporaryPointer = &pointerA;
    Sleep(150);
    fofprobe::RecordMarkerForTesting(3);
    // The Mysterio workflow is retrospective: one manual export gets its own
    // recent-history session, then the observer labels that same session.
    fofprobe::RecordMarkerForTesting(4);
    if (!fofprobe::SaveObserverNote("selftest-move", "What happened?", "controlled observer note")) return 4;
    fofprobe::Shutdown();
    VirtualFree(values, 0, MEM_RELEASE);
    std::puts("FoFDev Event Probe self-test completed.");
    return 0;
}
