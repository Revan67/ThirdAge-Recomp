#pragma once
#include <stdlib.h>

// Immutable after startup. Preserve absent vs present and exact string values.
typedef struct {
    int uncached, screenPasses, downsample, dxt5;
    const char *TA_FOREST_DIR, *TA_PAIR, *TA_D3D12;
    const char *RECOMP_NV2A_BC1_FILTER, *RECOMP_PB_DRAW_TRACE, *RECOMP_PB_EXEC_VERBOSE;
} ForestOptions;

#ifdef __cplusplus
#include <string>
namespace {
const char* snapshot(const char* name, std::string& storage) {
    const char* value = getenv(name);
    if (!value) return nullptr;
    storage = value;
    return storage.c_str();
}
std::string optionStorage[6];
}
extern "C" {
extern const ForestOptions forestOptions = {
    getenv("TA_UNCACHED_OPTIONS") != nullptr,
    getenv("TA_SCREEN_OFF") == nullptr,
    getenv("TA_DOWNSAMPLE_OFF") == nullptr,
    getenv("TA_DXT5_OFF") == nullptr,
    snapshot("TA_FOREST_DIR", optionStorage[0]),
#ifdef THIRDAGE_STANDARD_RENDERER
    // This snapshot runs before WinMain. No private pairing or frame dumps.
    nullptr,
    getenv("THIRDAGE_SOFTWARE_RENDERER") ? nullptr : "1",
    getenv("RECOMP_NV2A_BC1_FILTER") ? snapshot("RECOMP_NV2A_BC1_FILTER", optionStorage[3]) : "1",
#else
    snapshot("TA_PAIR", optionStorage[1]),
    snapshot("TA_D3D12", optionStorage[2]),
    snapshot("RECOMP_NV2A_BC1_FILTER", optionStorage[3]),
#endif
    snapshot("RECOMP_PB_DRAW_TRACE", optionStorage[4]),
    snapshot("RECOMP_PB_EXEC_VERBOSE", optionStorage[5])
};
}
#else
extern const ForestOptions forestOptions;
#define FOREST_OPTION(key) (forestOptions.uncached ? getenv(#key) : forestOptions.key)
#endif
