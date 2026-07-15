#include "save.h"
#include <stdio.h>
#include <sys/stat.h>
namespace save {
static const char* kDir = "/sdcard/MAKARENA";
static const char* kCfg = "/sdcard/MAKARENA/CFG.DAT";   // 8.3 : les noms longs sont
                                                        // DESACTIVES sur la AKA
constexpr uint32_t MAGIC = 0x4D414B52u;

struct File { uint32_t magic; Config cfg; };

static bool ensure_dir() {
    struct stat st;
    if (stat(kDir, &st) == 0) return true;
    if (mkdir(kDir, 0777) == 0) return true;
    return stat(kDir, &st) == 0;
}

bool save(const Config& c) {
    if (!ensure_dir()) return false;
    FILE* f = fopen(kCfg, "wb");
    if (!f) return false;
    File d { MAGIC, c };
    const bool ok = fwrite(&d, sizeof d, 1, f) == 1;
    fclose(f);
    return ok;
}

bool load(Config& c) {
    FILE* f = fopen(kCfg, "rb");
    if (!f) return false;
    File d {};
    const bool ok = fread(&d, sizeof d, 1, f) == 1;
    fclose(f);
    if (!ok || d.magic != MAGIC) return false;
    c = d.cfg;
    return true;
}
}
