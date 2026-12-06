#pragma once

#include "IZepicaHardwareProbe.h"

namespace zethropol::zepica {

struct LibraryProbeStats {
    bool libraryFound = false;
    bool helperToolFound = false;
    bool dynamicLoaderChecked = false;
    int discoveredSearchPaths = 0;
    int verifiedSearchPaths = 0;
    int unreadableSearchPaths = 0;
};

class LinuxHardwareProbe : public IZepicaHardwareProbe {
public:
    HardwareProfile detect() const override;

    // Parses Linux /proc/meminfo text without inventing values on malformed input.
    static MemoryInfo parseMeminfo(const QString &contents);

    // Pure, testable presence classifier for compute runtime libraries (Vulkan, OpenCL).
    // Note: Available indicates only runtime library presence, never actual device/inference support.
    static CapabilityState classifyLibraryPresence(const LibraryProbeStats &stats);
};

} // namespace zethropol::zepica
