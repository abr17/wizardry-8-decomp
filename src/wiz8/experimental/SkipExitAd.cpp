/* Experimental: the game ends without the advertisement of its exit screen ([Experimental]
   SkipExitAd=1, off by default; see include/wiz8/experimental.h for the rules of the
   experimental features). Only the switch is here: ExitScreenEnter (screen12.cpp) asks it. */
#include "wiz8/experimental.h"

/* -1: not read yet; 0 / 1: the switch. */
static int s_enabled = -1;

bool ExperimentalSkipExitAdEnabled(void)
{
    if (s_enabled < 0) {
        s_enabled = ExperimentalReadSwitch("SkipExitAd") ? 1 : 0;
    }
    return s_enabled == 1;
}

void ExperimentalSetSkipExitAd(bool enabled)
{
    s_enabled = enabled ? 1 : 0;
    ExperimentalWriteSwitch("SkipExitAd", enabled);
}
