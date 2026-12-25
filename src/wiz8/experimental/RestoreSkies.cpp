/* Experimental: the game's common sky on the open levels the original leaves without one
   ([Experimental] RestoreMissingSkies=1, off by default; see include/wiz8/experimental.h for the
   rules of the experimental features). With the switch off the level table is the original's.
   Design: docs/experimental.md.

   The sky of a level is the signed byte sky_index of its record in the level table
   g_level_folders (retail 0x00604478, Levels.cpp). The original gives -1 (no sky world: the
   background is the fog colour of the hour, no Sun, Moon or clouds) to thirteen levels.
   LevelBuildInfoByID (0x0042a370) and LoadSkyWorld (0x0042b020), both retail code, read the
   byte when a level loads; with 0 they load the common sky "DefaultSky" (Levels\Test, the sky
   most outdoor levels use) through the original's own fallback, so no game file changes.
   The switch writes 0 (on) or -1 (off) into the records of the OPEN levels among the thirteen
   (kOpenLevels); the caves, the tower and the other closed levels keep -1. The table is read
   only at a level load, so a change applies the next time a level is entered or a game is
   loaded. Nothing else in the game reads the byte: the sky is only drawn (and gives the
   Sun and Moon of the sky world to the day cycle). */
#include <string.h>
#include "wiz8/experimental.h"
#include "wiz8/engine_code/Levels.h"

namespace {

/* The open levels of the original's no-sky list: the level number (record index) and the
   level name of that record, checked before every write. */
struct SkylessLevel {
    int level;
    const char* name;
};
const SkylessLevel kOpenLevels[] = {
    {2, "Bayjin1"}, {24, "Swamp"}, {25, "Trynnie1"}, {26, "Trynnie2"}, {37, "Ratkin"},
};
const int kOpenLevelCount = sizeof(kOpenLevels) / sizeof(kOpenLevels[0]);
const signed char kNoSky = -1;
const signed char kCommonSky = 0; /* g_sky_names[0], "DefaultSky" */

/* -1: not read yet; 0 / 1: the switch. */
volatile int s_enabled = -1;
/* Set by the install once every record matched (name and the original's -1). */
bool s_table_ok;

void WriteTable(bool enabled)
{
    if (!s_table_ok) {
        return;
    }
    for (int i = 0; i < kOpenLevelCount; ++i) {
        g_level_folders[kOpenLevels[i].level].sky_index = enabled ? kCommonSky : kNoSky;
    }
}

} // namespace

bool ExperimentalRestoreSkiesEnabled(void)
{
    if (s_enabled < 0) {
        s_enabled = ExperimentalReadSwitch("RestoreMissingSkies") ? 1 : 0;
    }
    return s_enabled == 1;
}

void ExperimentalSetRestoreSkies(bool enabled)
{
    s_enabled = enabled ? 1 : 0;
    ExperimentalWriteSwitch("RestoreMissingSkies", enabled);
    WriteTable(enabled);
}

const char* ExperimentalInstallRestoreSkies(void)
{
    const bool enabled = ExperimentalRestoreSkiesEnabled();
    /* only over the original table (GOG/Steam 1.2.4): each record has its level name and -1 */
    for (int i = 0; i < kOpenLevelCount; ++i) {
        const W8LevelFolderRecord& record = g_level_folders[kOpenLevels[i].level];
        if (strcmp(record.level_name, kOpenLevels[i].name) != 0 || record.sky_index != kNoSky) {
            return "SKIPPED (the level table is not the original's)";
        }
    }
    s_table_ok = true;
    WriteTable(enabled);
    return enabled ? "on (the open levels get the common sky at their next load)"
                   : "off (installed)";
}
