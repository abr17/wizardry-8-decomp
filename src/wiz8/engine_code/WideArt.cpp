/* Wide full-screen backgrounds (mod, 2026-10-12). Not part of the original game.
   What and why - in include/wiz8/wide_art.h and wiz8-widescreen docs/wide-canvas.md. */
#include "wiz8/wide_art.h"
#include "wiz8/canvas.h"
#include "wiz8/layouts/screen_state.h"
#include "wiz8/local_code/Gameloop.h"
#include "wiz8/local_screens/CharacterScreen.h"

#include "wiz8/wiz8_windows.h"
#include "Types.h"
#include "himage.h"
#include "FileMan.h"
#include "shading.h"

#include <stdio.h>
#include <string.h>

/* Video2.cpp: the whole canvas surface and marking of the side bars. */
extern void* LockPrimarySurfaceFull(unsigned int* pitch);
extern void UnlockPrimarySurface(void);
extern void InvalidateCanvasSideBars(unsigned int flags);

namespace {

/* Widths the prepared files come in, narrow to wide. */
const int kWidestArt = W8_CANVAS_MAX_W;
const int kArtWidths[] = {720, 768, W8_WINDOW_MAX_W, 1144, kWidestArt};

/* How the picture for a canvas of any width is made (LoadWideArt). */
enum WideArtKind {
    ART_PICTURE,  /* a full-screen picture: the middle columns of the widest file, the main art;
                     without it of the canvas's own or the next wider one */
    ART_STRIP,    /* a panel that grows with the canvas (DrawWideStretchStrip): LoadStrip */
    ART_HUD_GAPS, /* what lies between the parts of the HUD (DrawWideHudGap), cut to its gaps */
    ART_WINGS,    /* the marble beside a window (WideWings.cpp), composed */
    ART_HUD_FRAME /* the frame beside a HUD narrower than the canvas (WideWings.cpp), composed */
};

enum {
    WIDE_ART_PATH = 96,     /* an original path from the catalog is shorter than 0x30 */
    WIDE_ART_ENTRIES = 64,  /* how many different paths we remember */
    WIDE_ART_DECODED = 16   /* how many images we keep in memory (0.7 to 1.6 MB each);
                               with stretched panels (2026-10-16) there are ~10 on screen */
};

/* Cache entry. A JS analogy: Map<path, {state, pixels}>, where "no pair"
   is also a value, so the file is not searched for again. */
struct WideArtEntry {
    char path[WIDE_ART_PATH]; /* original path; empty - the entry is free */
    int width;                /* what the pixels were asked for with; other values - read again */
    int bar;                  /* the wings only: the width of the bar on each side */
    WideArtKind kind;
    int state;                /* 0 - not searched yet, 1 - pair exists, -1 - none/unsuitable */
    unsigned short* pixels;   /* width x 480 or 0 (unloaded to save memory - will be read again) */
    unsigned int last_use;    /* for evicting the least recently used */
};

WideArtEntry s_entries[WIDE_ART_ENTRIES];
unsigned int s_use_clock;
bool s_on_canvas;           /* a wide background is currently in the canvas side bars */
unsigned short* s_overlay;  /* BuildWideFullscreenOverlay buffer, s_overlay_w x 480 */
int s_overlay_w;            /* the canvas it was made for: W may change while the game runs */

/* Names of the composed pictures in the cache: the marble beside the 640 window, and beside an
   interface window that stops at 16:9 on a wider canvas (CanvasLayoutLeft); the frame round the
   world beside a HUD narrower than the canvas (FindWideHudFrame). */
const char WINGS_NAME[] = "wings";
const char WINDOW_WINGS_NAME[] = "wings beside a 16:9 window";
const char HUD_FRAME_NAME[] = "HUD frame";
/* Carved stone between the edge parts of the main screen's HUD and its middle, which stops at
   16:9 (DrawWideHudGap): with the dragon in the niche beside the log, and with the niche alone. */
const char HUD_GAPS_PATH[] = "Data\\Wide\\HudGaps.sti";
const char HUD_NICHE_PATH[] = "Data\\Wide\\HudNiche.sti";
bool s_wings_on;                 /* the wings are currently in the side bars */
int s_wings_bar;                 /* how wide each painted bar is */
unsigned int s_wings_clear_count; /* CanvasSideBarsClearCount() at the time of drawing */
bool s_wings_shaded; /* the wings in the bars are darkened (UpdateWideSideWingsShade) */

/* UI window screens made of marble panels, whose margins are covered by
   wings. Main screen (layout A), menu, loading, credits - no. */
bool ScreenWantsWings(int screen)
{
    switch (screen) {
    case W8_SCREEN_CAMP: /* inventory and stats (RCS), both from the game and at camp */
    case W8_SCREEN_CHARACTER:
    case W8_SCREEN_PARTY_SELECTION:
    case W8_SCREEN_AUTOMAP:
    case W8_SCREEN_OPTIONS:
    case W8_SCREEN_JOURNAL:
        return true;
    default:
        return false;
    }
}

/* "Data\\Level Load\\Arnika.sti" -> "Data\\Level Load\\Arnika_768.sti". */
bool MakeWidePath(const char* path, int width, char* out, size_t size)
{
    const char* dot = strrchr(path, '.');
    const char* slash = strrchr(path, '\\');
    if (dot == 0 || (slash != 0 && dot < slash)) {
        return false;
    }
    int written = _snprintf(out, size, "%.*s_%d%s", static_cast<int>(dot - path), path,
                            width, dot);
    return written > 0 && static_cast<size_t>(written) < size;
}

/* Read the pair with the game's own STI loader: it converts the file's 16-bit pixels
   (RGB 5:6:5) to the screen format exactly as for the original
   surfaces (black stays 0, the rest 5:5:5 + alpha bit). The file is file_w wide;
   the middle `width` columns of it are kept. */
unsigned short* LoadWideArtFile(const char* wide_path, int file_w, int width, int rows = W8_GAME_H)
{
    char text[200];
    SGPFILENAME name;
    _snprintf(name, sizeof(name), "%s", wide_path);
    name[sizeof(name) - 1] = '\0';
    HIMAGE image = CreateImage(name, IMAGE_ALLIMAGEDATA);
    if (image == 0) {
        _snprintf(text, sizeof(text), "[WideArt] %s: cannot read the STI", name);
        text[sizeof(text) - 1] = '\0';
        CanvasLogLine(text);
        return 0;
    }
    unsigned short* pixels = 0;
    if (image->ubBitDepth == 16 && image->usWidth == file_w && image->usHeight == rows &&
        (image->fFlags & IMAGE_BITMAPDATA) != 0 && (image->fFlags & IMAGE_COMPRESSED) == 0 &&
        image->p16BPPData != 0) {
        const size_t row_bytes = static_cast<size_t>(width) * sizeof(unsigned short);
        const unsigned short* source = image->p16BPPData + (file_w - width) / 2;
        pixels = new unsigned short[static_cast<size_t>(width) * rows];
        for (int y = 0; y < rows; ++y) {
            memcpy(pixels + static_cast<size_t>(y) * width,
                   source + static_cast<size_t>(y) * file_w, row_bytes);
        }
        _snprintf(text, sizeof(text), "[WideArt] %s: loaded, %d of %d columns", name, width,
                  file_w);
    } else {
        _snprintf(text, sizeof(text),
                  "[WideArt] %s: ignored, need 16-bit %dx%d, file is %d-bit %dx%d", name, file_w,
                  rows, image->ubBitDepth, image->usWidth, image->usHeight);
    }
    text[sizeof(text) - 1] = '\0';
    CanvasLogLine(text);
    DestroyImage(image);
    return pixels;
}

/* The width of the file to try at this step (0, 1, 2...) for a canvas; 0 - no more. A strip has only
   the one that LoadStrip reads. */
int WideArtFileWidth(WideArtKind kind, int width, int step)
{
    if (kind == ART_PICTURE && width < kWidestArt && step-- == 0) {
        return kWidestArt;
    }
    if (kind == ART_STRIP) {
        return 0;
    }
    if (step-- == 0) {
        return width;
    }
    const int count = static_cast<int>(sizeof(kArtWidths) / sizeof(kArtWidths[0]));
    for (int index = 0; index < count; ++index) {
        if (kArtWidths[index] > width && step-- == 0) {
            return kArtWidths[index];
        }
    }
    return 0;
}

/* How visible it is when one pixel stands where the other was: squared difference of the colors,
   see-through against opaque more than any two colors. */
int PixelDifference(unsigned short a, unsigned short b)
{
    if (a == b) {
        return 0;
    }
    if (a == 0 || b == 0) {
        return 3 * 32 * 32;
    }
    const int red = ((a >> 10) & 0x1f) - ((b >> 10) & 0x1f);
    const int green = ((a >> 5) & 0x1f) - ((b >> 5) & 0x1f);
    const int blue = (a & 0x1f) - (b & 0x1f);
    return red * red + green * green + blue * blue;
}

/* The line at which the right piece of a picture starts when the picture loses some of its columns:
   the left piece ends as many columns before the line as are lost. It is the minimum error boundary
   cut of Efros and Freeman ("Image Quilting for Texture Synthesis and Transfer", SIGGRAPH 2001),
   found by dynamic programming from the first row to the last, but one line for every number of
   columns up to `most`, the one with the least difference between the two pieces over all of them.
   So a picture for a wider canvas is that of a narrower one with new columns at the line, and
   nothing else in it moves against its own end; a line of its own for each width would leap from
   one place to another. start: the line's column in each row, one of [first, last]; first must be
   greater than most. */
enum { CUT_STEP = 8 /* of the numbers of lost columns every eighth is looked at */ };

void FindCut(const unsigned short* source, int source_w, int rows, int first, int last, int most,
             int* start)
{
    const int lines = last - first + 1;
    int* cost = new int[static_cast<size_t>(rows) * lines];
    for (int y = 0; y < rows; ++y) {
        const unsigned short* row = source + static_cast<size_t>(y) * source_w;
        int* here = cost + static_cast<size_t>(y) * lines;
        for (int line = 0; line < lines; ++line) {
            const int x = first + line;
            here[line] = 0;
            for (int lost = CUT_STEP; lost <= most; lost += CUT_STEP) {
                here[line] += PixelDifference(row[x - 1 - lost], row[x - 1]);
                here[line] += x < source_w ? PixelDifference(row[x - lost], row[x]) : 0;
            }
            if (y > 0) {
                const int* above = here - lines;
                int least = above[line];
                least = line > 0 && above[line - 1] < least ? above[line - 1] : least;
                least = line + 1 < lines && above[line + 1] < least ? above[line + 1] : least;
                here[line] += least;
            }
        }
    }
    /* back up from the cheapest end; of equal ways the straight one */
    const int* bottom = cost + static_cast<size_t>(rows - 1) * lines;
    int line = 0;
    for (int index = 1; index < lines; ++index) {
        line = bottom[index] < bottom[line] ? index : line;
    }
    for (int y = rows - 1; y >= 0; --y) {
        start[y] = first + line;
        if (y > 0) {
            const int* above = cost + static_cast<size_t>(y - 1) * lines;
            int best = line;
            best = line > 0 && above[line - 1] < above[best] ? line - 1 : best;
            best = line + 1 < lines && above[line + 1] < above[best] ? line + 1 : best;
            line = best;
        }
    }
    delete[] cost;
}

/* The picture without `remove` columns before the line. */
void CopyCut(const unsigned short* source, int source_w, int width, int rows, int remove,
             const int* start, unsigned short* target, int target_w)
{
    for (int y = 0; y < rows; ++y) {
        const unsigned short* row = source + static_cast<size_t>(y) * source_w;
        unsigned short* out = target + static_cast<size_t>(y) * target_w;
        const int left = start[y] - remove;
        memcpy(out, row, static_cast<size_t>(left) * sizeof(*out));
        memcpy(out + left, row + start[y], static_cast<size_t>(width - start[y]) * sizeof(*out));
    }
}

/* The stone of the HUD's gaps for a layout of this width, out of the widest file: rows and places
   as in MainGameLayout.cpp, kHudGaps. A narrower gap ends earlier. The niche begins at its left
   end, where its shadow is; the stone of the bottom line and the roof goes on from the part at the
   canvas's edge and ends where the recess in the middle begins. The dragon keeps its size in the
   middle of its niche, so the stone before it gets narrower as well; where that is not enough,
   the niche is empty. */
struct HudGapBand {
    int top, rows;
    int left, right;        /* distance of the gaps from the picture's left and right edge */
    int right_more;         /* columns the right gap is wider than the left one */
};
const HudGapBand kHudGapBands[] = {{358, 92, 128, 128, 0}, /* beside the log */
                                   {450, 30, 343, 112, 1}, /* the bottom line */
                                   {0, 18, 176, 176, 0}};  /* the roof */
enum {
    HUD_NICHE_SHADOW = 13, /* the shadow at a niche's left end, its columns stay */
    HUD_DRAGON_W = 272,    /* the dragon's picture in the middle of the widest niche */
    HUD_DRAGON_GAP = HUD_DRAGON_W + 2 * 16 /* the narrowest gap with room for it: on each side
                                              more than the shadow */
};

unsigned short* LoadHudGaps(int width)
{
    const int gap = (width - W8_WINDOW_MAX_W) / 2;
    const int widest = (kWidestArt - W8_WINDOW_MAX_W) / 2;
    const bool with_dragon = gap >= HUD_DRAGON_GAP;
    SGPFILENAME name;
    if (gap <= 0 || !MakeWidePath(with_dragon ? HUD_GAPS_PATH : HUD_NICHE_PATH, kWidestArt, name,
                                  sizeof(name)) || !FileExists(name)) {
        return 0;
    }
    unsigned short* art = LoadWideArtFile(name, kWidestArt, kWidestArt);
    if (art == 0) {
        return 0;
    }
    const size_t count = static_cast<size_t>(width) * W8_GAME_H;
    unsigned short* pixels = new unsigned short[count];
    memset(pixels, 0, count * sizeof(*pixels));
    for (int index = 0; index < 3; ++index) {
        const HudGapBand& band = kHudGapBands[index];
        for (int side = 0; side < 2; ++side) {
            const int columns = gap + side * band.right_more;
            const int remove = widest - gap;
            const unsigned short* source =
                art + static_cast<size_t>(band.top) * kWidestArt +
                (side == 0 ? band.left : kWidestArt - band.right - columns - remove);
            unsigned short* target = pixels + static_cast<size_t>(band.top) * width +
                                     (side == 0 ? band.left : width - band.right - columns);
            if (index == 0 && with_dragon) {
                const int dragon = (widest - HUD_DRAGON_W) / 2;
                const int before = remove / 2;
                int start[W8_GAME_H];
                const int most = (widest - HUD_DRAGON_GAP) / 2;
                FindCut(source, kWidestArt, band.rows, HUD_NICHE_SHADOW + most, dragon, most,
                        start);
                CopyCut(source, kWidestArt, gap + before, band.rows, before, start, target, width);
                continue;
            }
            const int skipped = index != 0 && side == 1 ? remove : 0;
            for (int y = 0; y < band.rows; ++y) {
                memcpy(target + static_cast<size_t>(y) * width,
                       source + static_cast<size_t>(y) * kWidestArt + skipped,
                       static_cast<size_t>(columns) * sizeof(*target));
            }
        }
    }
    delete[] art;
    return pixels;
}

/* The see-through pixels beside opaque ones get their color, the alpha bit stays clear (alpha
   bleeding): the bilinear filter mixes the two at a picture's edge, and with see-through black
   the outermost pixels of the picture would be darker (Video2.cpp BleedHudEdges). */
void BleedEdges(unsigned short* pixels, int width)
{
    /* the straight neighbors first: at a corner their color is the nearer one */
    static const int kAround[8][2] = {{0, -1},  {0, 1},  {-1, 0}, {1, 0},
                                      {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (int y = 0; y < W8_GAME_H; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned short* pixel = pixels + static_cast<size_t>(y) * width + x;
            for (int index = 0; *pixel == 0 && index < 8; ++index) {
                const int near_x = x + kAround[index][0];
                const int near_y = y + kAround[index][1];
                if (near_x < 0 || near_x >= width || near_y < 0 || near_y >= W8_GAME_H) {
                    continue;
                }
                const unsigned short color = pixels[static_cast<size_t>(near_y) * width + near_x];
                if ((color & 0x8000) != 0) {
                    *pixel = static_cast<unsigned short>(color & 0x7fff);
                }
            }
        }
    }
}

/* The marble or the frame for the bars of this width on each side, the middle see-through. */
unsigned short* ComposeWideArt(int width, int bar, WideArtKind kind)
{
    const size_t count = static_cast<size_t>(width) * W8_GAME_H;
    unsigned short* pixels = new unsigned short[count];
    memset(pixels, 0, count * sizeof(*pixels));
    if (!(kind == ART_WINGS ? ComposeWideWings(pixels, width, bar)
                            : ComposeWideHudFrame(pixels, width, bar))) {
        delete[] pixels;
        return 0;
    }
    if (kind == ART_HUD_FRAME) {
        BleedEdges(pixels, width);
    }
    return pixels;
}

/* A panel that grows with the canvas, for one `width` wide. Its file has two layers of 480 rows:
   first the panel as wide as it gets, without its right end, then that right end at its place there.
   On a narrower canvas the end lies as many columns further left; it covers what the first layer
   has there. So a panel that gets wider shows more of the same stone, and nothing in it moves but
   its end (wiz8-widescreen scripts/art/stretch_panels.py). */
unsigned short* LoadStrip(const char* path, int width)
{
    SGPFILENAME name;
    if (width > W8_WINDOW_MAX_W || !MakeWidePath(path, W8_WINDOW_MAX_W, name, sizeof(name)) ||
        !FileExists(name)) {
        return 0;
    }
    unsigned short* panel = LoadWideArtFile(name, W8_WINDOW_MAX_W, W8_WINDOW_MAX_W, 2 * W8_GAME_H);
    if (panel == 0) {
        return 0;
    }
    const int moved = W8_WINDOW_MAX_W - width;
    const unsigned short* end = panel + static_cast<size_t>(W8_WINDOW_MAX_W) * W8_GAME_H + moved;
    unsigned short* pixels = new unsigned short[static_cast<size_t>(width) * W8_GAME_H];
    for (int y = 0; y < W8_GAME_H; ++y) {
        const size_t row = static_cast<size_t>(y) * W8_WINDOW_MAX_W;
        unsigned short* target = pixels + static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            target[x] = end[row + x] != 0 ? end[row + x] : panel[row + x];
        }
    }
    delete[] panel;
    return pixels;
}

/* Find and read the pair `width` columns wide, or make it (bar: see FindWideArt). */
unsigned short* LoadWideArt(const char* path, int width, WideArtKind kind, int bar)
{
    char text[200];
    SGPFILENAME name;
    int file_w;
    if (kind == ART_WINGS || kind == ART_HUD_FRAME) {
        return ComposeWideArt(width, bar, kind);
    }
    if (kind == ART_HUD_GAPS) {
        return LoadHudGaps(width);
    }
    if (kind == ART_STRIP) {
        unsigned short* pixels = LoadStrip(path, width);
        if (pixels != 0) {
            return pixels;
        }
    }
    for (int step = 0; (file_w = WideArtFileWidth(kind, width, step)) != 0; ++step) {
        if (!MakeWidePath(path, file_w, name, sizeof(name)) || !FileExists(name)) {
            continue;
        }
        unsigned short* pixels = LoadWideArtFile(name, file_w, width);
        if (pixels != 0) {
            return pixels;
        }
    }
    _snprintf(text, sizeof(text), "[WideArt] %s: no file for width %d, the original is used", path,
              width);
    text[sizeof(text) - 1] = '\0';
    CanvasLogLine(text);
    return 0;
}

/* Free the pixels of the least recently used image if there are already too many
   in memory (keep - the current one, left alone). The entry stays "pair exists". */
void TrimDecoded(const WideArtEntry* keep)
{
    int decoded = 0;
    WideArtEntry* oldest = 0;
    for (int index = 0; index < WIDE_ART_ENTRIES; ++index) {
        WideArtEntry* entry = &s_entries[index];
        if (entry->pixels == 0) {
            continue;
        }
        ++decoded;
        if (entry != keep && (oldest == 0 || entry->last_use < oldest->last_use)) {
            oldest = entry;
        }
    }
    if (decoded > WIDE_ART_DECODED && oldest != 0) {
        delete[] oldest->pixels;
        oldest->pixels = 0;
    }
}

WideArtEntry* FindEntry(const char* path)
{
    WideArtEntry* free_entry = 0;
    WideArtEntry* oldest = 0;
    for (int index = 0; index < WIDE_ART_ENTRIES; ++index) {
        WideArtEntry* entry = &s_entries[index];
        if (entry->path[0] == '\0') {
            if (free_entry == 0) {
                free_entry = entry;
            }
            continue;
        }
        if (SameTextAscii(entry->path, path)) {
            return entry;
        }
        if (oldest == 0 || entry->last_use < oldest->last_use) {
            oldest = entry;
        }
    }
    /* New path: a free entry or the least recently used one (its image is dropped). */
    WideArtEntry* entry = free_entry != 0 ? free_entry : oldest;
    delete[] entry->pixels;
    memset(entry, 0, sizeof(*entry));
    _snprintf(entry->path, sizeof(entry->path), "%s", path);
    entry->path[sizeof(entry->path) - 1] = '\0';
    return entry;
}

/* The pair of `path`, `width` x 480. bar: how wide the wings or the frame are on each side. */
const unsigned short* FindWideArt(const char* path, int width, WideArtKind kind, int bar = 0)
{
    if (g_canvas_ox <= 0 || path == 0 || strlen(path) >= WIDE_ART_PATH) {
        return 0;
    }
    WideArtEntry* entry = FindEntry(path);
    entry->last_use = ++s_use_clock;
    if (entry->width != width || entry->kind != kind || entry->bar != bar) {
        delete[] entry->pixels;
        entry->pixels = 0;
        entry->state = 0;
        entry->width = width;
        entry->bar = bar;
        entry->kind = kind;
    }
    if (entry->state < 0) {
        return 0;
    }
    if (entry->pixels == 0) {
        entry->pixels = LoadWideArt(path, width, kind, bar);
        entry->state = entry->pixels != 0 ? 1 : -1;
        TrimDecoded(entry);
    }
    return entry->pixels;
}

} // namespace

const unsigned short* FindWideFullscreenArt(const char* path)
{
    return FindWideArt(path, g_canvas_w, ART_PICTURE);
}

const unsigned short* FindWideWingsArt(void)
{
    return FindWideArt(WINGS_NAME, g_canvas_w, ART_WINGS, g_canvas_ox);
}

bool DrawWideFullscreenArt(const char* path)
{
    const unsigned short* pixels = FindWideFullscreenArt(path);
    if (pixels == 0) {
        return false;
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return false;
    }
    /* Like SGP's 16->16 blit: a copy without transparency, only over the whole canvas. */
    size_t row_bytes = static_cast<size_t>(g_canvas_w) * sizeof(unsigned short);
    for (int y = 0; y < W8_GAME_H; ++y) {
        memcpy(surface + static_cast<size_t>(y) * pitch,
               pixels + static_cast<size_t>(y) * g_canvas_w, row_bytes);
    }
    UnlockPrimarySurface();
    s_on_canvas = true;
    s_wings_on = false;
    CanvasNoteSideBarsCleared(); /* bars overwritten: the wings are no longer there */
    InvalidateCanvasSideBars(0);
    return true;
}

bool RestoreWideFullscreenArtRect(const char* path, int left, int top, int right, int bottom)
{
    const unsigned short* pixels = FindWideFullscreenArt(path);
    if (pixels == 0) {
        return false;
    }
    int x0 = left + g_canvas_ox;
    int x1 = right + g_canvas_ox;
    if (x0 < 0) {
        x0 = 0;
    }
    if (x1 > g_canvas_w) {
        x1 = g_canvas_w;
    }
    if (top < 0) {
        top = 0;
    }
    if (bottom > W8_GAME_H) {
        bottom = W8_GAME_H;
    }
    if (x0 >= x1 || top >= bottom) {
        return true;
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return false;
    }
    size_t bytes = static_cast<size_t>(x1 - x0) * sizeof(unsigned short);
    for (int y = top; y < bottom; ++y) {
        memcpy(surface + static_cast<size_t>(y) * pitch + static_cast<size_t>(x0) * 2,
               pixels + static_cast<size_t>(y) * g_canvas_w + x0, bytes);
    }
    UnlockPrimarySurface();
    return true;
}

bool WideFullscreenArtOnCanvas(void)
{
    return s_on_canvas;
}

void ReleaseWideFullscreenArt(void)
{
    if (!s_on_canvas && !s_wings_on) {
        return;
    }
    s_on_canvas = false;
    s_wings_on = false;
    CanvasClearSideBars();
    InvalidateCanvasSideBars(0);
}

namespace {

/* How wide the bar on each side of the current interface window is. */
int WideSideBar()
{
    return CanvasWideLayoutActive() ? CanvasLayoutLeft() : g_canvas_ox;
}

/* Copy the wings image into both side bars, as it is composed (not darkened). */
void PaintWideSideWings()
{
    const int bar = WideSideBar();
    const unsigned short* pixels =
        CanvasWideLayoutActive() ? FindWideArt(WINDOW_WINGS_NAME, g_canvas_w, ART_WINGS, bar)
                                 : FindWideWingsArt();
    if (pixels == 0) {
        return; /* no marble - black margins */
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return;
    }
    /* Only the bars: x < bar and x >= W - bar. The screen itself draws its window. */
    size_t bar_bytes = static_cast<size_t>(bar) * sizeof(unsigned short);
    size_t right = static_cast<size_t>(g_canvas_w - bar);
    for (int y = 0; y < W8_GAME_H; ++y) {
        unsigned char* line = surface + static_cast<size_t>(y) * pitch;
        const unsigned short* source = pixels + static_cast<size_t>(y) * g_canvas_w;
        memcpy(line, source, bar_bytes);
        memcpy(line + right * sizeof(unsigned short), source + right, bar_bytes);
    }
    UnlockPrimarySurface();
    s_wings_on = true;
    s_wings_bar = bar;
    s_wings_shaded = false;
    s_wings_clear_count = CanvasSideBarsClearCount();
    InvalidateCanvasSideBars(0);
}

} // namespace

void UpdateWideSideWings(int screen)
{
    if (WideSideBar() <= 0 || s_on_canvas || !ScreenWantsWings(screen)) {
        return;
    }
    if (s_wings_on && s_wings_bar == WideSideBar() &&
        s_wings_clear_count == CanvasSideBarsClearCount()) {
        return; /* they are there and nobody wiped them */
    }
    PaintWideSideWings();
}

void UpdateWideSideWingsShade(void)
{
    if (!s_wings_on || s_wings_clear_count != CanvasSideBarsClearCount()) {
        s_wings_shaded = false; /* no wings in the bars, or they were wiped */
        return;
    }
    /* The voice sample is the character screen's only dialog with response 1, and the page
       darkens its window right before it opens that dialog. Once dark, the window stays dark
       until the screen has no dialog at all: only then does the screen repaint it. */
    const W8CharacterScreen* screen =
        g_current_screen_state.id == W8_SCREEN_CHARACTER ? g_character_screen : 0;
    bool wanted =
        screen != 0 && screen->m_dialog != 0 && (s_wings_shaded || screen->m_dialog_response == 1);
    if (wanted == s_wings_shaded) {
        return;
    }
    if (!wanted) {
        PaintWideSideWings(); /* bright again: the image's own pixels */
        return;
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return;
    }
    /* The game's own table: Blt16BPPBufferShadowRect darkens the window by looking every
       pixel up in it, so a wing pixel gets the value the same pixel would get there. */
    const int right = g_canvas_ox + W8_GAME_W;
    for (int y = 0; y < W8_GAME_H; ++y) {
        // reinterpret-ok: a row of the locked 16-bit surface
        unsigned short* line =
            reinterpret_cast<unsigned short*>(surface + static_cast<size_t>(y) * pitch);
        for (int x = 0; x < g_canvas_ox; ++x) {
            line[x] = ShadeTable[line[x]];
            line[right + x] = ShadeTable[line[right + x]];
        }
    }
    UnlockPrimarySurface();
    s_wings_shaded = true;
    InvalidateCanvasSideBars(0);
}

bool DrawWideMarbleGap(int left, int top, int right, int bottom, int brightness, bool bevels)
{
    const int width = right - left;
    if (width <= 0 || width > 2 * g_canvas_ox) {
        return false;
    }
    const unsigned short* marble = FindWideWingsArt();
    if (marble == 0) {
        return false;
    }
    int x0 = left < 0 ? 0 : left;
    int x1 = right > g_canvas_w ? g_canvas_w : right;
    int y0 = top < 0 ? 0 : top;
    int y1 = bottom > W8_GAME_H ? W8_GAME_H : bottom;
    if (x0 >= x1 || y0 >= y1) {
        return true;
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return false;
    }
    for (int y = y0; y < y1; ++y) {
        // reinterpret-ok: a row of the locked 16-bit surface
        unsigned short* line = reinterpret_cast<unsigned short*>(surface + static_cast<size_t>(y) * pitch);
        const unsigned short* source = marble + static_cast<size_t>(y) * g_canvas_w;
        for (int x = x0; x < x1; ++x) {
            int column = x - left;
            int art_x;
            if (bevels) {
                /* Like FillZoneGaps (Video2.cpp): a wing bevel next to each neighbor. */
                art_x = column < width / 2 ? g_canvas_ox + W8_GAME_W + column
                                           : g_canvas_ox - (width - column);
            } else {
                /* Middle of the left wing [8, ox - 8), mirrored repeats: no bevels
                   and no seams. */
                const int span = g_canvas_ox - 16 > 1 ? g_canvas_ox - 16 : 1;
                int phase = column % (2 * span);
                art_x = 8 + (phase < span ? phase : 2 * span - 1 - phase);
            }
            unsigned short pixel = source[art_x];
            if (brightness < 256 && pixel != 0) {
                /* Surface is 5:5:5 + alpha bit (0x8000), channels darken equally. */
                unsigned int r = (((pixel >> 10) & 31u) * brightness + 128) >> 8;
                unsigned int g = (((pixel >> 5) & 31u) * brightness + 128) >> 8;
                unsigned int b = ((pixel & 31u) * brightness + 128) >> 8;
                pixel = static_cast<unsigned short>((pixel & 0x8000u) | (r << 10) | (g << 5) | b);
            }
            line[x] = pixel;
        }
    }
    UnlockPrimarySurface();
    return true;
}

/* Copy a rectangle of an art_width x 480 image to a canvas point. */
static bool BlitArtPiece(const unsigned short* pixels, int art_width, int src_left, int src_top,
                         int width, int height, int dst_left, int dst_top)
{
    if (pixels == 0) {
        return false;
    }
    /* Clipping: the source within the W x 480 image, the destination within the canvas. */
    if (src_left < 0) {
        width += src_left;
        dst_left -= src_left;
        src_left = 0;
    }
    if (src_top < 0) {
        height += src_top;
        dst_top -= src_top;
        src_top = 0;
    }
    if (dst_left < 0) {
        width += dst_left;
        src_left -= dst_left;
        dst_left = 0;
    }
    if (dst_top < 0) {
        height += dst_top;
        src_top -= dst_top;
        dst_top = 0;
    }
    if (src_left + width > art_width) {
        width = art_width - src_left;
    }
    if (dst_left + width > g_canvas_w) {
        width = g_canvas_w - dst_left;
    }
    if (src_top + height > W8_GAME_H) {
        height = W8_GAME_H - src_top;
    }
    if (dst_top + height > W8_GAME_H) {
        height = W8_GAME_H - dst_top;
    }
    if (width <= 0 || height <= 0) {
        return true;
    }
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return false;
    }
    size_t bytes = static_cast<size_t>(width) * sizeof(unsigned short);
    for (int y = 0; y < height; ++y) {
        memcpy(surface + static_cast<size_t>(dst_top + y) * pitch + static_cast<size_t>(dst_left) * 2,
               pixels + static_cast<size_t>(src_top + y) * art_width + src_left, bytes);
    }
    UnlockPrimarySurface();
    return true;
}

bool DrawWideArtPiece(const char* path, int art_width, int src_left, int src_top, int width,
                      int height, int dst_left, int dst_top)
{
    return BlitArtPiece(FindWideArt(path, art_width, ART_PICTURE), art_width, src_left, src_top,
                        width, height, dst_left, dst_top);
}

bool DrawWideHudGap(int src_left, int top, int width, int height, int dst_left)
{
    const int layout_w = W8_GAME_W + 2 * CanvasLayoutOx();
    return BlitArtPiece(FindWideArt(HUD_GAPS_PATH, layout_w, ART_HUD_GAPS), layout_w, src_left,
                        top, width, height, dst_left, top);
}

const unsigned short* FindWideHudFrame(void)
{
    return FindWideArt(HUD_FRAME_NAME, g_canvas_w, ART_HUD_FRAME, g_canvas_ox);
}

bool DrawWideStretchStrip(int object, int frame, int image, int left, int top, int width,
                          int cut_left, int cut_right, int clip_left, int clip_top,
                          int clip_right, int clip_bottom)
{
    if (g_canvas_ox <= 0 || cut_right <= cut_left) {
        return false;
    }
    char path[64];
    _snprintf(path, sizeof(path), "Data\\Wide\\Stretch\\S%03X_%d_%d.sti", object, frame, image);
    path[sizeof(path) - 1] = '\0';
    /* The strip is made for the width of the layout it is drawn in, and drawn from its left. */
    const int layout_w = W8_GAME_W + 2 * CanvasHudOx();
    const int layout_left = CanvasHudLeft();
    const unsigned short* pixels = FindWideArt(path, layout_w, ART_STRIP);
    if (pixels == 0) {
        return false;
    }
    const int ox2 = 2 * CanvasHudOx();
    const int slice = cut_right - cut_left;
    const int strip_w = width + ox2;
    unsigned int pitch = 0;
    unsigned char* surface = static_cast<unsigned char*>(LockPrimarySurfaceFull(&pitch));
    if (surface == 0) {
        return false;
    }
    for (int row = 0; row < W8_GAME_H; ++row) {
        const int y = top + row;
        if (y < 0 || y >= W8_GAME_H || y < clip_top || y >= clip_bottom) {
            continue;
        }
        const unsigned short* source = pixels + static_cast<size_t>(row) * layout_w;
        // reinterpret-ok: a row of the locked 16-bit surface
        unsigned short* line = reinterpret_cast<unsigned short*>(surface + static_cast<size_t>(y) * pitch);
        for (int column = 0; column < strip_w && column < layout_w; ++column) {
            const int x = layout_left + left + column;
            if (x < 0 || x >= g_canvas_w || source[column] == 0) {
                continue; /* 0 - transparent pixel, as in the image itself */
            }
            /* The same 640-window x as for the slice repeat in DrawCatalogImageWide: by
               it, clipping passes or rejects exactly the same columns. */
            int game_x;
            if (column < cut_right) {
                game_x = left + column;
            } else if (column >= cut_right + ox2) {
                game_x = left + column - ox2;
            } else {
                game_x = left + cut_left + (column - cut_right) % slice;
            }
            if (game_x < clip_left || game_x >= clip_right) {
                continue;
            }
            line[x] = source[column];
        }
    }
    UnlockPrimarySurface();
    return true;
}

const unsigned short* BuildWideFullscreenOverlay(const char* path)
{
    /* No pair (or W = 640) - 0: the caller keeps the original 640x480,
       as before the mod (on a wide screen it is stretched). */
    const unsigned short* wide = FindWideFullscreenArt(path);
    if (wide == 0) {
        return 0;
    }
    /* Own copy: the cache pixels may be unloaded by the next lookup,
       while the camp layer lives longer. */
    size_t count = static_cast<size_t>(g_canvas_w) * W8_GAME_H;
    if (s_overlay_w != g_canvas_w) {
        /* The layer made from the old one is gone: the camp builds a new one each time. */
        delete[] s_overlay;
        s_overlay = new unsigned short[count];
        s_overlay_w = s_overlay != 0 ? g_canvas_w : 0;
    }
    if (s_overlay == 0) {
        return 0; /* no memory: the original's 640x480 picture */
    }
    memcpy(s_overlay, wide, count * sizeof(unsigned short));
    return s_overlay;
}
