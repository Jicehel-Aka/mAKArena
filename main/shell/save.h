#pragma once
#include <cstdint>
namespace save {
// Reglages. Noms 8.3 obligatoires sur la carte SD (CONFIG_FATFS_LFN_NONE=y).
struct Config {
    uint8_t game        {0};
    uint8_t level       {1};   // 0 Simple, 1 Normal, 2 Difficile
    uint8_t language    {0};
    uint8_t human_first {1};
    uint8_t music_vol   {35};
    uint8_t sfx_vol     {85};
};
bool load(Config& c);
bool save(const Config& c);
}
