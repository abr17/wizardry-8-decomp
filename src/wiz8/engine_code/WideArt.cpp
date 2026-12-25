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

/* Widths the prepared files come in, narrow to wide. A file wider than the canvas gives its
   middle columns. */
const int kWidestArt = 1708;
const int kArtWidths[] = {720, 768, 856, 1144, kWidestArt};

/* Which files may serve a canvas (WideArtFileWidth). */
enum WideArtKind {
    ART_PICTURE, /* a full-screen picture: the widest one, the main art, serves every canvas;
                    without it the canvas's own or the next wider one */
    ART_WINGS,   /* the wings' marble: the canvas's own file. The 21:9 and 32:9 ones have a stone
                    relief in the middle of each wing, and a cut could go through it: other
                    canvases wider than 16:9 use the widest file, which is plain marble */
    ART_PIECES,  /* pieces at fixed places: only the canvas's own file */
    ART_FRAME    /* the HUD's frame over the 3D view (FindWideHudFrame): one file for all */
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
    WideArtKind kind;
    int state;                /* 0 - not searched yet, 1 - pair exists, -1 - none/unsuitable */
    unsigned short* pixels;   /* width x 480 or 0 (unloaded to save memory - will be read again) */
    unsigned int last_use;    /* for evicting the least recently used */
};

WideArtEntry s_entries[WIDE_ART_ENTRIES];
unsigned int s_use_clock;
bool s_on_canvas;           /* a wide background is currently in the canvas side bars */
unsigned short* s_overlay;  /* BuildWideFullscreenOverlay buffer (W x 480, permanent) */

/* Stone wings: the "original" path from which the pair name is built
   (Data\Wide\WideFrame_768.sti). WideFrame.sti itself does not exist in the game. */
const char WINGS_PATH[] = "Data\\Wide\\WideFrame.sti";
/* The same beside an interface window that stops at 16:9 on a wider canvas (CanvasLayoutLeft):
   the groove and the bevel are at the edges of the 856 window. */
const char WINDOW_WINGS_PATH[] = "Data\\Wide\\WideFrame856.sti";
/* Carved stone between the edge parts of the main screen's HUD and its middle, which stops at
   16:9 (DrawWideHudGap). Every piece lies at its own place on the canvas. */
const char HUD_GAPS_PATH[] = "Data\\Wide\\HudGaps.sti";
/* The frame round the world beside a HUD narrower than the canvas (FindWideHudFrame). */
const char HUD_FRAME_PATH[] = "Data\\Wide\\HudFrame.sti";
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
unsigned short* LoadWideArtFile(const char* wide_path, int file_w, int width)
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
    if (image->ubBitDepth == 16 && image->usWidth == file_w && image->usHeight == W8_GAME_H &&
        (image->fFlags & IMAGE_BITMAPDATA) != 0 && (image->fFlags & IMAGE_COMPRESSED) == 0 &&
        image->p16BPPData != 0) {
        const size_t row_bytes = static_cast<size_t>(width) * sizeof(unsigned short);
        const unsigned short* source = image->p16BPPData + (file_w - width) / 2;
        pixels = new unsigned short[static_cast<size_t>(width) * W8_GAME_H];
        for (int y = 0; y < W8_GAME_H; ++y) {
            memcpy(pixels + static_cast<size_t>(y) * width,
                   source + static_cast<size_t>(y) * file_w, row_bytes);
        }
        _snprintf(text, sizeof(text), "[WideArt] %s: loaded, %d of %d columns", name, width,
                  file_w);
    } else {
        _snprintf(text, sizeof(text),
                  "[WideArt] %s: ignored, need 16-bit %dx%d, file is %d-bit %dx%d", name,
                  file_w, W8_GAME_H, image->ubBitDepth, image->usWidth, image->usHeight);
    }
    text[sizeof(text) - 1] = '\0';
    CanvasLogLine(text);
    DestroyImage(image);
    return pixels;
}

/* The width of the file to try at this step (0, 1, 2...) for a canvas; 0 - no more. */
int WideArtFileWidth(WideArtKind kind, int width, int step)
{
    if (kind == ART_PICTURE && width < kWidestArt && step-- == 0) {
        return kWidestArt;
    }
    if (step-- == 0) {
        return width;
    }
    const int count = static_cast<int>(sizeof(kArtWidths) / sizeof(kArtWidths[0]));
    const bool one_file = kind == ART_PIECES || kind == ART_FRAME;
    for (int index = 0; !one_file && index < count; ++index) {
        const bool fits = kind != ART_WINGS || width <= W8_WINDOW_MAX_W ||
                          kArtWidths[index] == kWidestArt;
        if (kArtWidths[index] > width && fits && step-- == 0) {
            return kArtWidths[index];
        }
    }
    return 0;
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

/* Find and read the pair `width` columns wide. */
unsigned short* LoadWideArt(const char* path, int width, WideArtKind kind)
{
    char text[200];
    SGPFILENAME name;
    int file_w;
    for (int step = 0; (file_w = WideArtFileWidth(kind, width, step)) != 0; ++step) {
        if (!MakeWidePath(path, file_w, name, sizeof(name)) || !FileExists(name)) {
            continue;
        }
        unsigned short* pixels = LoadWideArtFile(name, file_w, width);
        if (pixels != 0) {
            if (kind == ART_FRAME) {
                BleedEdges(pixels, width);
            }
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
        if (_stricmp(entry->path, path) == 0) {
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

/* The pair of `path`, `width` x 480. */
const unsigned short* FindWideArt(const char* path, int width, WideArtKind kind)
{
    if (g_canvas_ox <= 0 || path == 0 || strlen(path) >= WIDE_ART_PATH) {
        return 0;
    }
    WideArtEntry* entry = FindEntry(path);
    entry->last_use = ++s_use_clock;
    if (entry->width != width || entry->kind != kind) {
        delete[] entry->pixels;
        entry->pixels = 0;
        entry->state = 0;
        entry->width = width;
        entry->kind = kind;
    }
    if (entry->state < 0) {
        return 0;
    }
    if (entry->pixels == 0) {
        entry->pixels = LoadWideArt(path, width, kind);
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
    return FindWideArt(WINGS_PATH, g_canvas_w, ART_WINGS);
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

/* Copy the wings image into both side bars, as it is in the file (not darkened). */
void PaintWideSideWings()
{
    const int bar = WideSideBar();
    const unsigned short* pixels =
        CanvasWideLayoutActive() ? FindWideArt(WINDOW_WINGS_PATH, g_canvas_w, ART_WINGS)
                                 : FindWideWingsArt();
    if (pixels == 0) {
        return; /* no wings file for this width - black margins, as before */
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
    /* Its pieces lie at fixed places of the image: only a file made for this width. */
    return BlitArtPiece(FindWideArt(path, art_width, ART_PIECES), art_width, src_left, src_top,
                        width, height, dst_left, dst_top);
}

bool DrawWideHudGap(int src_left, int top, int width, int height, int dst_left)
{
    /* Like the wings: the file of this very width, else the middle of the plain widest one. */
    const int layout_w = W8_GAME_W + 2 * CanvasLayoutOx();
    return BlitArtPiece(FindWideArt(HUD_GAPS_PATH, layout_w, ART_WINGS), layout_w, src_left, top,
                        width, height, dst_left, top);
}

const unsigned short* FindWideHudFrame(void)
{
    return FindWideArt(HUD_FRAME_PATH, W8_CANVAS_MAX_W, ART_FRAME);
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
    const unsigned short* pixels = FindWideArt(path, layout_w, ART_PIECES);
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
    if (s_overlay == 0) {
        s_overlay = new unsigned short[count];
    }
    memcpy(s_overlay, wide, count * sizeof(unsigned short));
    return s_overlay;
}
