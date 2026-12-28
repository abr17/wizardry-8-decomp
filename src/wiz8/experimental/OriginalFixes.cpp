/* Experimental (2026-10-22, the patch author's request): fixes of the original game's own bugs,
   one switch for all of them ([Experimental] OriginalFixes=1, off by default; see
   include/wiz8/experimental.h for the rules of the experimental features). With the switch off
   the patched spots behave exactly as the original, but for fixes 7 (a crash) and 10 (a wrong
   colour), which are always on. Design: docs/experimental.md.

   Fixes 1-3, 8 and 9 are small patches of the original machine code, installed by the hybrid
   (HybridInstall) whatever the switch, and each one checks the switch every time it runs, so
   the setting applies at once:

   1. W8Octree::ReadRegionLinkFile (0x00432e90) leaves the level's region link file (.RLK) open
      when it cannot read the 4-byte count at its start (0x00432f6c jumps past the FileClose).
      Five .RLK files in Levels\Levels.slf are empty (Arnika Road from the starter dungeon,
      Arnika - Trynton, Trynton, Savant's tower, Ascension), so every load of these levels
      leaks one open file of that archive.
   2. OpenFileFromLibrary (0x004133d0) grows an archive's open file array with
      realloc(array, count + 20) - bytes, while each entry is 16 bytes (0x00413570). At the
      20th file open at once (e.g. 19 leaked by 1.) the array shrinks to 40 bytes, entries past
      it are garbage, and a later file name check reads through one of them: the silent crash
      on Arnika Road. Fixed: (count + 20) * 16 bytes, the new entries zeroed (a free entry is
      one with file id 0).
   3. Closing the window (Alt+F4, the X in window mode) crashes on exit. WM_DESTROY runs
      ShutdownStandardGamingPlatform first (fonts, video, memory freed); then the atexit handler
      SGPExit (0x004017f0) still calls GameloopExit (0x004e34b0, at 0x0040181b), whose first
      SetFontObjectPalette16BPP touches a freed font (0xC0000005 at 0x00406dcf). A quit from
      the menu runs SGPExit first, so GameloopExit comes before the shutdown there. Fixed:
      SGPExit skips GameloopExit when the shutdown has already run (its flag 0x00650db4).
   4. The radar and the formation board never delete the surfaces their sprites were copied
      from (a leak on every level load and radar show). Not a patch here: RefreshRadarMap and
      RefreshFormationBoard are transplanted, and their C++ (MGSRadarMap.cpp, MGSFormation.cpp)
      deletes the surfaces when the switch is on.
   5. The level's region-link lists (.RLK) can miss a wall piece seen only from near the edge
      of a region-grid cell (the piece is named only by the next cell's list), so it is not
      drawn until the camera crosses into that cell (seen in Monastery1). Not a patch here
      either: W8Octree::CollectVisibleCells is transplanted, and its C++ (Octree.cpp) adds the
      lists of the next cells toward the nearer face on each axis when the switch is on.
   6. Fixes in the C++ of transplanted functions, each marked "OriginalFixes" at its place: bonus
      sums that wrap past 127 and Magic Screen on monsters (Gameplay Mods.cpp), the Dark Savant's
      scene in the swamp after a load (Swamp.cpp), Al-Sedexus and recruited men (NPC
      Scripting.cpp), Charm on a friendly NPC (NPC Manager.cpp), Toxic Cloud on the party (Magic
      Effects.cpp), the count of an item in the backpack (PC Item.cpp).
   7. Always on, whatever the switch: a monster script that names a place the level does not have
      closed the game (W8Monster's script reader, 0x004c80e0: "MonScript %s Line %d: Unknown
      location %s", then ShutdownWithErrorBox). Sergeant Rubble does it when the party makes him
      go to his training course while he stands on another level (MoveRubble.msf, "WALKTO
      NP_RUBBLE"). WALKTO, FACE, TELEPORT and GUARD share the call at 0x004c847c, and the code
      behind it goes on with the script's next line, so without the shutdown the command is
      skipped. This is what the players' own cure does: they blank the line in Monsters.slf.
      The two patrol orders have a call each (0x004c9848, 0x004c9a3c) and go on with the next
      place on the same line.
   8. A monster's spell that backfires comes from its own target (RedirectBackfiredSpellTarget
      marks it in the target source, +0x1d). FireMissileSourceToTarget (0x00544630) then reads
      the low byte of the missile's number (0x00544917) as "the start is known" and lets the
      missile fly from a start that was never set, mostly near the map's origin: on a large map
      it is on its way for a minute, and the fight waits for it. Fixed: the start is not known,
      so the function takes the monster's own place, as it does for a monster without a spell
      point.
   9. A caught shoplifter's standing with the shopkeeper's people never falls: at 0x005ae346
      AttemptNpcItemTrade (0x005ae2a0) passes the operation (1 = add) and the faction to
      ApplyFactionChange (0x00535cf0) in the wrong order. Fixed: the right order, as for the
      caught pickpocket (NPCInteractionSubscreen.cpp), who loses the same 5 points.
  10. Always on, whatever the switch: the labels of all items that Ctrl shows in the inventory had
      a green frame instead of the gold one of the other tooltips. VideoToolTip (0x00429290)
      draws (237,153,84), 0x5499ed as a COLORREF; DrawCampItemLabel (0x005bbf40) hands LineDraw,
      which takes a 16-bit colour, that number cut to its low half, 0x99ed = (49,123,107), four
      times. Fixed: the same gold as ARGB1555, 0xf66a, the format of the 2D surfaces (the
      label's own background is the constant 0x8000, black in it). The green outline of the
      letters, in these labels and in every tooltip, comes from the font: BlackenShadowMark in
      Font.cpp. */
#include <windows.h>
#include <string.h>
#include "wiz8/experimental.h"
#include "patch_util.h"

#include <stdio.h>

namespace {

/* Read by the patched code on every pass: 0 = the original's behaviour. */
volatile int s_enabled = -1;
/* Once an open file array has been sized in entries, it is never shrunk again by the
   original's byte count (the switch turned off later in the session). */
volatile int s_open_files_resized;

const unsigned kReadRegionLinkFile = 0x00432e90;
const unsigned kOpenFileFromLibrary = 0x004133d0;
const unsigned kRlkCountFailJump = 0x00432f6c; /* je rel32 -> 0x004331c7 (no FileClose) */
const unsigned kRlkExit = 0x004331c7;          /* epilogue, returns al */
const unsigned kFileClose = 0x00404e10;        /* cdecl void FileClose(HWFILE) */
const unsigned kLibraryRealloc = 0x00413570;   /* call dword ptr [0x005eb1f8] (realloc) */
const unsigned kReallocImport = 0x005eb1f8;
const int kOpenFileEntrySize = 16;              /* FileOpenStruct */
const int kOpenFilesStep = 20;                  /* NUM_FILES_TO_ADD_AT_A_TIME */
const unsigned kSgpExit = 0x004017f0;
const unsigned kSgpExitLoopCall = 0x0040181b;  /* call rel32 -> GameloopExit, then add esp, 4 */
const unsigned kGameloopExit = 0x004e34b0;     /* cdecl void GameloopExit(BOOLEAN) */
const unsigned kSgpShutdownDone = 0x00650db4;  /* ShutdownStandardGamingPlatform's Reenter */
const unsigned kMonsterScript = 0x004c80e0;    /* W8Monster's script reader */
/* each: call rel32 -> ShutdownWithErrorBox, then add esp, 0x14 */
const unsigned kUnknownPlaceCalls[3] = {0x004c847c, 0x004c9848, 0x004c9a3c};
const unsigned kShutdownWithErrorBox = 0x00401920; /* cdecl void ShutdownWithErrorBox(const char*) */
const unsigned kFireMissileSource = 0x00544630; /* FireMissileSourceToTarget */
const unsigned kBackfiredTest = 0x005448f2;    /* mov al, [ebx+0x1d]; test al, al; jne 0x00544917 */
const unsigned kStartKnownTest = 0x0054491b;   /* test al, al: 0 = take the monster's own place */
const unsigned kNpcItemTrade = 0x005ae2a0;     /* AttemptNpcItemTrade */
const unsigned kShoplifterCall = 0x005ae346;   /* call rel32 -> ApplyFactionChange, then add esp, 0x28 */
const unsigned kApplyFactionChange = 0x00535cf0; /* cdecl void ApplyFactionChange(mode, op, faction, value) */
const unsigned kItemLabel = 0x005bbf40;        /* DrawCampItemLabel */
/* each: push imm32, the colour of one side of the frame, for LineDraw */
const unsigned kItemLabelFrameColours[4] = {0x005bc09a, 0x005bc0b6, 0x005bc0d4, 0x005bc0f4};

char s_status[320];

/* Fix 1: reached instead of the original's direct jump to the epilogue; edi holds the file. */
__declspec(naked) void RegionLinkCountFail(void)
{
    __asm {
        cmp s_enabled, 0
        jle done
        push edi
        mov eax, kFileClose
        call eax
        add esp, 4
    done:
        xor eax, eax /* al = 0: the original returns the failed read's result */
        mov ecx, kRlkExit
        jmp ecx
    }
}

/* Fix 2: called instead of realloc (cdecl, the caller pops both arguments). */
void* __cdecl LibraryOpenFilesRealloc(void* array, unsigned count)
{
    typedef void*(__cdecl * Realloc)(void*, size_t);
    Realloc original = *reinterpret_cast<Realloc*>(kReallocImport);
    if ((s_enabled <= 0 && !s_open_files_resized) || count < static_cast<unsigned>(kOpenFilesStep)) {
        return original(array, count);
    }
    void* grown = original(array, count * kOpenFileEntrySize);
    if (grown != 0) {
        memset(static_cast<char*>(grown) + (count - kOpenFilesStep) * kOpenFileEntrySize, 0,
               kOpenFilesStep * kOpenFileEntrySize);
        s_open_files_resized = 1;
    }
    return grown;
}

/* Fix 3: called instead of GameloopExit from SGPExit (cdecl, the caller pops the argument). */
void __cdecl SgpExitGameloopExit(unsigned char release_screens)
{
    typedef void(__cdecl * GameloopExitFn)(unsigned char);
    if (s_enabled > 0 && *reinterpret_cast<volatile unsigned char*>(kSgpShutdownDone) != 0) {
        return;
    }
    reinterpret_cast<GameloopExitFn>(kGameloopExit)(release_screens);
}

/* Fix 7: called instead of ShutdownWithErrorBox (cdecl, the caller pops the argument). The message
   goes to a debugger, for whoever writes levels. */
void __cdecl SkipUnknownScriptPlace(const char* message)
{
    OutputDebugStringA(message);
}

/* Fix 8: called instead of "mov al, [ebx+0x1d]; test al, al"; the jne behind the call reads the
   flags. ecx is free there: each of the paths behind it loads it first. */
__declspec(naked) void BackfiredSpellStart(void)
{
    __asm {
        mov al, [ebx + 0x1d]
        test al, al
        jz done
        cmp s_enabled, 0
        jle original
        add esp, 4 /* not back to the jne */
        xor al, al
        mov ecx, kStartKnownTest
        jmp ecx
    original:
        test al, al
    done:
        ret
    }
}

/* Fix 9: called instead of ApplyFactionChange (cdecl, the caller pops the arguments), with the
   original's swapped second and third argument. */
void __cdecl ShoplifterFactionChange(int mode, int op, int faction, int value)
{
    typedef void(__cdecl * ApplyFactionChangeFn)(int, int, int, int);
    ApplyFactionChangeFn original = reinterpret_cast<ApplyFactionChangeFn>(kApplyFactionChange);
    if (s_enabled > 0) {
        original(mode, faction, op, value);
    } else {
        original(mode, op, faction, value);
    }
}

} // namespace

bool ExperimentalOriginalFixesEnabled(void)
{
    if (s_enabled < 0) {
        s_enabled = ExperimentalReadSwitch("OriginalFixes") ? 1 : 0;
    }
    return s_enabled == 1;
}

void ExperimentalSetOriginalFixes(bool enabled)
{
    s_enabled = enabled ? 1 : 0;
    ExperimentalWriteSwitch("OriginalFixes", enabled);
}

const char* ExperimentalInstallOriginalFixes(void)
{
    ExperimentalOriginalFixesEnabled();
    const unsigned char* jump = reinterpret_cast<const unsigned char*>(kRlkCountFailJump);
    int jump_target = 0;
    memcpy(&jump_target, jump + 2, 4);
    const unsigned char realloc_call[6] = {0xff, 0x15, 0xf8, 0xb1, 0x5e, 0x00}; /* call [kReallocImport] */
    const unsigned char pop_argument[3] = {0x83, 0xc4, 0x04};                   /* add esp, 4 */
    /* only over the exact original bytes (GOG/Steam 1.2.4), and only while both functions are
       the original's (a hook list that replaced one would leave its retail body dead); the
       same for SGPExit */
    const bool jump_ok = jump[0] == 0x0f && jump[1] == 0x84 &&
                         kRlkCountFailJump + 6 + jump_target == kRlkExit && PatchOriginal(kReadRegionLinkFile);
    const bool call_ok = PatchBytes(kLibraryRealloc, realloc_call, sizeof(realloc_call)) &&
                         PatchOriginal(kOpenFileFromLibrary);
    const bool exit_ok = PatchCallsTo(kSgpExitLoopCall, kGameloopExit) &&
                         PatchBytes(kSgpExitLoopCall + 5, pop_argument, sizeof(pop_argument)) &&
                         PatchOriginal(kSgpExit);
    const unsigned char pop_arguments[3] = {0x83, 0xc4, 0x14}; /* add esp, 0x14 */
    bool place_ok = PatchOriginal(kMonsterScript);
    for (int i = 0; i < 3; ++i) {
        place_ok = place_ok && PatchCallsTo(kUnknownPlaceCalls[i], kShutdownWithErrorBox) &&
                   PatchBytes(kUnknownPlaceCalls[i] + 5, pop_arguments, sizeof(pop_arguments));
    }
    const unsigned char backfired_test[7] = {0x8a, 0x43, 0x1d, 0x84, 0xc0, 0x75, 0x1e};
    const unsigned char start_known_test[4] = {0x84, 0xc0, 0x75, 0x7f};
    const bool spell_ok = PatchBytes(kBackfiredTest, backfired_test, sizeof(backfired_test)) &&
                          PatchBytes(kStartKnownTest, start_known_test, sizeof(start_known_test)) &&
                          PatchOriginal(kFireMissileSource);
    const unsigned char pop_trade_arguments[3] = {0x83, 0xc4, 0x28}; /* add esp, 0x28 */
    const bool theft_ok = PatchCallsTo(kShoplifterCall, kApplyFactionChange) &&
                          PatchBytes(kShoplifterCall + 5, pop_trade_arguments, sizeof(pop_trade_arguments)) &&
                          PatchOriginal(kNpcItemTrade);
    const unsigned char green_frame[5] = {0x68, 0xed, 0x99, 0xff, 0xff}; /* push 0xffff99ed */
    const unsigned char gold_frame[5] = {0x68, 0x6a, 0xf6, 0xff, 0xff};  /* push 0xfffff66a */
    bool frame_ok = PatchOriginal(kItemLabel);
    for (int i = 0; i < 4; ++i) {
        frame_ok = frame_ok && PatchBytes(kItemLabelFrameColours[i], green_frame, sizeof(green_frame));
    }
    bool jump_done = false;
    if (jump_ok) {
        int rel = static_cast<int>(reinterpret_cast<unsigned>(&RegionLinkCountFail) - (kRlkCountFailJump + 6));
        unsigned char code[6] = {0x0f, 0x84};
        memcpy(code + 2, &rel, 4);
        jump_done = PatchWrite(kRlkCountFailJump, code, 6);
    }
    const bool call_done =
        call_ok && PatchBranch(kLibraryRealloc, 0xe8, reinterpret_cast<const void*>(&LibraryOpenFilesRealloc), 6);
    const bool exit_done =
        exit_ok && PatchBranch(kSgpExitLoopCall, 0xe8, reinterpret_cast<const void*>(&SgpExitGameloopExit), 5);
    bool place_done = place_ok;
    for (int i = 0; i < 3; ++i) {
        place_done = place_done && PatchBranch(kUnknownPlaceCalls[i], 0xe8,
                                               reinterpret_cast<const void*>(&SkipUnknownScriptPlace), 5);
    }
    const bool spell_done =
        spell_ok && PatchBranch(kBackfiredTest, 0xe8, reinterpret_cast<const void*>(&BackfiredSpellStart), 5);
    const bool theft_done =
        theft_ok && PatchBranch(kShoplifterCall, 0xe8, reinterpret_cast<const void*>(&ShoplifterFactionChange), 5);
    bool frame_done = frame_ok;
    for (int i = 0; i < 4; ++i) {
        frame_done = frame_done && PatchWrite(kItemLabelFrameColours[i], gold_frame, sizeof(gold_frame));
    }
    _snprintf(s_status, sizeof(s_status),
              "%s; region link close %s, open file array %s, exit after window close %s, backfired "
              "spell %s, caught shoplifter %s; always: unknown place in a monster script %s, frame "
              "of the item labels %s",
              s_enabled == 1 ? "on" : "off (the original's behaviour)", PatchResult(jump_ok, jump_done),
              PatchResult(call_ok, call_done), PatchResult(exit_ok, exit_done),
              PatchResult(spell_ok, spell_done), PatchResult(theft_ok, theft_done),
              PatchResult(place_ok, place_done), PatchResult(frame_ok, frame_done));
    s_status[sizeof(s_status) - 1] = '\0';
    return s_status;
}