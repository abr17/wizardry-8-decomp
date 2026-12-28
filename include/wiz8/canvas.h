/* Wide 2D canvas, 2026-10-11. Not part of the original game.

   The idea is "a window inside a wide surface":
   - the whole game still thinks in 640x480 coordinates ("game" coordinates);
   - the 2D surface (DirectDraw + the texture used for rendering) is W = 640 .. 1708 wide;
   - the 640x480 game window is drawn centered, offset by ox = (W - 640) / 2;
   - the side bars are black (or show the 3D world if the game does not cover it).

   Coordinate conversion:  canvas_x = game_x + ox,   game_x = canvas_x - ox.
   With W = 640, ox = 0 and everything works as in the original.

   Nothing is stretched: a canvas pixel is as wide as it is high on every screen. A screen shape
   from 4:3 to 32:9 gets the canvas of its own proportions, 480 * width / height, rounded up to
   an even number (853.33 -> 854 on 16:9); the rest, less than one canvas pixel on each side, lies
   beyond the edges of the screen. Any other shape gets the nearest canvas, 640 or 1708, and
   black bars (CanvasViewInOutput).

   Settings: wiz8wide.ini next to the exe, section [Canvas]:
     Width=auto|<pixels>      (auto: from the screen aspect ratio in 3DVideo.CFG:
                               3:2 720, 16:10 768, 16:9 854, 21:9 1138 to 1152, 32:9 1708)
     HorPlus=1                (wider 3D view across the full canvas width)
     MouseScale=1|0           (convert screen pixels to canvas pixels; default 1)
   The chosen value is written to wiz8wide.log. */
#ifndef WIZ8_CANVAS_H
#define WIZ8_CANVAS_H

#include <stddef.h>

enum {
    W8_GAME_W = 640,          /* width of game coordinates (never changes) */
    W8_GAME_H = 480,          /* height of both the game and the canvas */
    W8_CANVAS_MAX_W = 1708,   /* widest supported width: 32:9 */
    W8_WINDOW_MAX_W = 856,    /* interface windows (options, journal, map) stop at 16:9 */
    W8_DIRTY_CELL = 8,        /* grid of 8x8-pixel "dirty" cells */
    W8_CANVAS_MAX_COLS = (W8_CANVAS_MAX_W + W8_DIRTY_CELL - 1) / W8_DIRTY_CELL, /* 214 */
    W8_CANVAS_ROWS = W8_GAME_H / W8_DIRTY_CELL,           /* 60 */
    W8_CANVAS_MAX_CELLS = W8_CANVAS_MAX_COLS * W8_CANVAS_ROWS /* 12840 */
};

/* Current canvas. Before CanvasInitialize() - the original's values (640, 0). */
extern int g_canvas_w;     /* canvas width, an even number */
extern int g_canvas_ox;    /* game window offset: (W - 640) / 2 */
extern int g_canvas_cols;  /* cells per grid row: W / 8, rounded up */
extern int g_canvas_cells; /* total cells: columns * 60 */

/* Once at video startup (InitializeVideoManager): reads the ini, picks W,
   writes the log. A repeated call does nothing. */
void CanvasInitialize(void);
/* W and everything counted from it, for an output of this size: called by CanvasInitialize and
   by Video2.cpp, when the settings ask for a screen of another shape and when the first output
   came out other than asked for. It sets the numbers alone: whoever calls it after the start
   makes the surfaces anew (Video2.cpp). */
void CanvasSetForOutput(int output_w, int output_h);
void CanvasLogSize(void); /* the "[Canvas]" line of wiz8wide.log, after a change */

/* Equal but for the case of the letters A-Z, without the C runtime's locale (Canvas.cpp). */
bool SameTextAscii(const char* a, const char* b);

/* Append a line to wiz8wide.log (next to the exe) and to the debugger. For rare
   events (not every frame). */
void CanvasLogLine(const char* text);

/* The path of a file next to the exe (name - file name only); just the name if the exe
   path cannot be read, cut to `size`. */
void PathNextToExe(const char* name, char* out, size_t size);

/* Borderless (wiz8wide.ini [Display] Borderless=1, default 1): a WS_POPUP
   window the size of the monitor, but the monitor resolution is NEVER changed -
   neither at startup nor for Bink videos (they go through the 2D canvas, in every display
   mode since 1.0.1). /WINDOW and the "full screen" toggle do nothing. Borderless=0 - the
   original's behavior.
   Read on the first call (may come before CanvasInitialize: the /WINDOW
   command line parsing happens before video starts). */
bool DisplayBorderlessEnabled(void);

/* Display mode and resolution (2026-10-16, in-game settings instead of 3D Setup).
   wiz8wide.ini [Display] Mode = borderless | fullscreen | window (no key -
   from the old Borderless: 1 -> borderless, 0 -> fullscreen); ScreenWidth /
   ScreenHeight - resolution for full screen and window (absent - the desktop's).
   In borderless the resolution is always the desktop's. A change in the game takes effect
   at once (VideoApplyDisplaySettings below). */
enum W8DisplayMode { W8_DISPLAY_BORDERLESS = 0, W8_DISPLAY_FULLSCREEN = 1, W8_DISPLAY_WINDOW = 2 };
int DisplayModeSetting(void);
/* Videos go through the canvas (borderless and window), not exclusive 640x480. */
bool DisplayVideosOnCanvas(void);
void DisplayResolutionSetting(int* width, int* height);
/* What is currently selected in the settings (may differ from what the game was started with). */
void DisplaySaveSettings(int mode, int width, int height);
void DisplayPendingSettings(int* mode, int* width, int* height);
/* Before video starts: 3DVideo.CFG = D3D11 (the patch's render driver, srDD_D3D11.dll),
   the chosen resolution, 32 bits (the sound line is kept) - 3D Setup is no longer needed.
   A read-only file is made writable; when the file still cannot be written, wiz8wide.log
   says so and the game starts with what the file names. */
void DisplayPrepareVideoConfig(void);
/* Make the settings selection current (for switching without a restart) and
   rewrite 3DVideo.CFG. */
void DisplayActivatePendingSettings(void);
/* Windows desktop resolution and work area (not the current monitor mode). */
void DisplayDesktopSize(int* width, int* height);
void DisplayDesktopWorkArea(struct tagRECT* work); /* RECT */
/* For this launch only: /WINDOW on the command line or a fallback after an
   unsupported full-screen mode (the ini is not changed). */
void DisplayForceMode(int mode);
/* Video2.cpp: the render driver lists this size as a 32-bit full-screen mode (SurRender's
   getDisplayMode; srDD_D3D11 lists every 32-bit mode of the display, on Windows and under
   Wine). */
bool VideoFullscreenSizeSupported(int width, int height);
/* OptionsScreen.cpp: walk the monitor's mode list on a worker thread (it takes ~1 s). */
void StartScreenSizeScan(void);
/* Canvas width W for an output of this size: [Canvas] Width, or with auto by the aspect
   ratio. CanvasInitialize picks W with it. */
int CanvasWidthForOutput(int width, int height);

/* Where the canvas is seen in an output of output_w x output_h pixels (the render output). Its
   scale is height / 480 on both axes. The picture is the whole output, or stands between black
   bars when the output is narrower or wider than the canvas. first: the canvas x at the
   picture's left edge, 0 or a part of a pixel; as much is out of sight on the right. */
struct W8CanvasView {
    int left, top, width, height;
    double first;
};
void CanvasViewInOutput(int output_w, int output_h, W8CanvasView* view);
/* Video2.cpp: apply the display mode and resolution from the settings right away.
   false - a different canvas width is needed (another screen shape): no screen may be alive
   then, so the settings wait for GameLoop, which applies them between leaving a screen and
   entering the next (VideoApplyWaitingDisplaySettings; the caller asks for that change). */
bool VideoApplyDisplaySettings(void);
void VideoApplyWaitingDisplaySettings(void);

/* 2D layer as a single texture (wiz8wide.ini [Display] SingleTexture2D=1,
   default 1). The original cuts the 2D surface into 128x128 textures and draws
   them as separate quads; when stretched to a large screen with bilinear
   filtering, stripes show at the seams every 128 canvas pixels.
   0 - 128 tiles, as in the original. The size is chosen by SurfaceTileExtent
   (Video2.cpp). */
bool DisplaySingleTexture2DEnabled(void);

/* Wide map (wiz8wide.ini [Canvas] WideAutomap=1, default 1): when
   W > 640 the automap screen takes the canvas width, at most that of 16:9 (W8_WINDOW_MAX_W),
   with more of the map in view (AutomapScreen.cpp). 0 - a 640 map centered. Beside a map
   narrower than the canvas: stone wings. */
bool CanvasWideAutomapEnabled(void);

/* Wide UI windows (wiz8wide.ini [Canvas] WideWindows=1, default
   1): when W > 640, windows reworked for the wide canvas (options and saves,
   journal) turn on the canvas layout and stretch their panels to the edges
   (wiz8-widescreen docs/history/responsive-ui-plan.md). 0 - a 640 window centered with stone wings
   on the sides. */
bool CanvasWideWindowsEnabled(void);

/* Speed measurement (wiz8wide.ini [Debug] LogFps=1, default 0): called
   once per frame from RenderFrame, every 5 seconds writes the line
   "[Perf] ... fps" to wiz8wide.log. */
void CanvasCountFrame(void);

/* Frame rate limit (wiz8wide.ini [Display] MaxFps, default
   W8_DEFAULT_MAX_FPS; 0 - unlimited). The original engine is designed for
   tens of frames per second: it zeroes a per-frame movement step smaller than
   0.1 world units (AdvanceEnvironmentMotion), and from a standstill the party
   moves 112.5 * dt^2 in one frame (dt in tenths of a second). Above ~330 frames
   per second the movement is below the threshold, and on a slope (ground contact
   every frame) the party cannot start moving. The original runs at ~220 fps on
   this machine and gets through; the build without a limit ran at ~1000 and got
   stuck. Called once per frame from RenderFrame, after CanvasCountFrame.
   The default is 60 since 1.0.2 (120 before): the party has no step-up code and gets over a
   tall ledge only when one frame's travel jumps past the point where the riser stops it,
   so the shorter frames of a high rate make ledges and stairs harder (the Umpani camp
   doors); 60 is what the game had on a good 2001 PC. DisplaySetMaxFps (Options - Video,
   page 3) applies at once and writes the ini. */
enum { W8_DEFAULT_MAX_FPS = 60 };
int DisplayMaxFps(void);
void DisplaySetMaxFps(int fps);
void CanvasLimitFrameRate(void);
/* The next CanvasLimitFrameRate call returns at once (for a frame presented in two
   RenderFrame calls: the experimental map controls' redraw). */
void CanvasSkipNextFrameLimit(void);

/* Frame capture on request (for automated tests): if the file wiz8shot.req
   appears next to the exe, it is deleted and true is returned - RenderFrame then
   saves the frame with the stock SaveJpegScreenshot (Wiz8NNNNN.JPG next to the game).
   The renderer itself captures it, so it works even with the monitor off, when a
   Windows screenshot is black. The file is checked at most once per 200 ms. */
bool CanvasTakeScreenshotRequest(void);

/* Draw distance (wiz8wide.ini [Display] ViewDistance, multiplier k,
   1.0 = as in the original, capped at W8_MAX_VIEW_DISTANCE). The camera far
   plane, the fog's end and octree visibility are scaled by k; the fog still starts
   where the original's does (DisplayViewDistanceFogStartRatio), so what the original
   hid in its fog (such as the edge of a level's water) fades into a longer haze
   instead of showing in clear air. Gameplay distances (monster sight, group loading,
   AI, spells) stay unchanged (3d.h WorldGetFarClip / WorldGetRenderFarClip). Monster
   groups are loaded only closer than 1.5 x the gameplay distance, so k > 1.5 makes
   monsters appear in a haze. (The cap is of the ini value; with the Unlimited toggle
   below k follows the camera's place in the level.) */
#define W8_DEFAULT_VIEW_DISTANCE "1.5"
#define W8_MAX_VIEW_DISTANCE 2.0f
/* k in force: while the Unlimited toggle is on, the value the last drawn frame worked
   out (DisplaySetUnlimitedViewDistanceScale), else the slider's DisplayViewDistanceSetting.
   Every user of the multiplier reads this one. */
float DisplayViewDistanceScale(void);
/* The slider's value (ini ViewDistance, 1.0 .. W8_MAX_VIEW_DISTANCE), also while the
   Unlimited toggle is on: it comes back when the toggle is turned off. */
float DisplayViewDistanceSetting(void);
/* Slider in the graphics settings: the new distance (1.0 ..
   W8_MAX_VIEW_DISTANCE) goes into wiz8wide.ini; the caller applies it to the current
   world's camera. */
void DisplaySetViewDistanceScale(float scale);
/* "Unlimited" under the slider (wiz8wide.ini [Display] ViewDistanceUnlimited, 0 = off,
   the default): the haze reaches the level's far edge. Each drawn frame k is set so the
   fog ends at the corner of the level's box farthest from the camera (3d.cpp
   WorldUpdateUnlimitedViewDistance), at least the slider's value and at most
   W8_UNLIMITED_VIEW_DISTANCE; the fog still starts where the original's does
   (DisplayViewDistanceFogStartRatio), as at every k above 1, and the haze thickens up to
   the far edge. The original hides the ends of a level's border scenery in its fog; here
   the farthest ones stay in it and nearer ones show faintly.
   Monster groups still load only closer than 1.5 x the gameplay distance. */
#define W8_UNLIMITED_VIEW_DISTANCE 16.0f
bool DisplayViewDistanceUnlimited(void);
/* The toggle: into wiz8wide.ini; the caller applies it to the current world's camera.
   It also forgets the worked-out k: the next drawn frame works it out again. */
void DisplaySetViewDistanceUnlimited(bool unlimited);
/* Only WorldUpdateUnlimitedViewDistance sets it (not saved). */
void DisplaySetUnlimitedViewDistanceScale(float scale);
/* The fog start's share of the usual start (far x the level's start fraction): 1 / k for
   the k in force above 1, else 1, so the fog starts where the original's does (the level's
   distance x its start fraction) at every k and only its end moves out. */
float DisplayViewDistanceFogStartRatio(void);

/* Widest shape of the main game screen's HUD (wiz8wide.ini [Display] MaxHudAspect = auto |
   4:3 | 16:9 | 21:9, default auto = as wide as the screen; Options - Video, page 3). On a wider
   canvas the whole HUD, portraits and radar included, takes a centered layout of that width
   (CanvasSetWideLayout) with shorter ways for the mouse, and the 3D view runs on beside it over
   the full height of the screen (Video2.h SetViewportUnderHud). Read when the main screen
   opens. */
enum W8HudAspect { W8_HUD_AUTO, W8_HUD_4_3, W8_HUD_16_9, W8_HUD_21_9 };
int DisplayMaxHudAspect(void);
void DisplaySetMaxHudAspect(int aspect);
/* The canvas width of that shape (W8_CANVAS_MAX_W with auto). */
int DisplayMaxHudWidth(void);

/* Whether Hor+ is on (3D view out to the canvas edges). Only meaningful when ox > 0. */
bool CanvasHorPlusEnabled(void);

/* Does the 3D view touch the 4:3 edges (left <= 23, right >= 618)? Then it can be
   widened to the whole canvas. right is an exclusive bound (like g_viewport.right). */
bool CanvasHorPlusApplies(int left, int right_exclusive);

/* 2D sprite normalization: fraction of the canvas width per pixel (1 / W) and
   the top of the "square" camera (480 / W, 0.75 in the original). */
double CanvasInverseWidth(void);
double CanvasSquareTop(void);
/* The same 1 / W, but as float - replaces g_viewport_x_scale (float 1/640) where it
   was used to normalize sprite width (automap markers). At W = 640 the value
   is bit-for-bit equal to the original constant. */
float CanvasSpriteScaleX(void);

/* Row stride (pitch, bytes) of the canvas DirectDraw surface; remembered when
   it is created. Until known - 0x500 (as in the original at 640 pixels). */
void CanvasSetFrameBufferPitch(unsigned int pitch);
unsigned int CanvasFrameBufferPitch(void);

/* Mouse. "Screen" coordinates are what the original code sees: in full-screen
   mode, screen coordinates; in windowed mode, coordinates inside the client area.
   The canvas is seen in the window as CanvasViewInOutput says, so with the picture's scale
   (its height / 480) and its place in the window
     canvas_x = first + (screen_x - left) / scale,  canvas_y = (screen_y - top) / scale
   (rounded down). The reverse conversion picks a screen point that is
   guaranteed to map back to the same canvas cell. With MouseScale=0 both
   conversions are the identity (as in the original). */
void CanvasScreenToCanvas(int screen_x, int screen_y, int* canvas_x, int* canvas_y);
void CanvasCanvasToScreen(int canvas_x, int canvas_y, int* screen_x, int* screen_y);
bool CanvasMouseScaleEnabled(void);

/* Where the picture is in the game window's client area: the whole of it, less the black
   bars. Bars come from the canvas (CanvasViewInOutput) and in full screen also from the
   render driver (srDD_D3D11), which fits the chosen resolution into the monitor. false - no
   window yet. */
bool CanvasPictureRect(int* left, int* top, int* width, int* height);
/* Video2.cpp, OpenRendererWindow: the size of the display mode the output is open in,
   which the render driver fits into the window and whose proportions the mouse conversion
   and CanvasPictureRect then keep; 0, 0 - a window or borderless (the whole client area, also with
   Mode=fullscreen after the full-screen key). */
void CanvasSetScaledOutputSize(int width, int height);

/* Whether mouse coordinate conversion is on at all (canvas wider than 640 or MouseScale).
   If not, all mouse paths work exactly as in the original. */
bool CanvasMouseMapActive(void);

/* Does the canvas point lie in a side bar (outside the 640x480 window)? With ox = 0 - never. */
bool CanvasIsInSideBar(int canvas_x);

/* Canvas -> game coordinates, clamped to [0, min(max_x, 639)] x
   [0, min(max_y, 479)]. Clamping applies only if CanvasMouseMapActive(),
   otherwise values pass through as in the original. */
void CanvasToGame(int canvas_x, int canvas_y, int max_x, int max_y, int* game_x, int* game_y);

/* The full "screen/client area -> canvas -> game" path for mouse events
   (MouseHandler, wheel in WindowProcedure). in_side_bar (may be 0)
   reports that the cursor is in a side bar. */
void CanvasScreenToGame(int screen_x, int screen_y, int* game_x, int* game_y, bool* in_side_bar);

/* ---------------------------------------------------------------------------
   Layout "A" of the main game screen (HUD at the edges of the wide canvas), 2026-10-11.
   Details: wiz8-widescreen docs/wide-canvas.md, section "HUD layout "A"".

   Game coordinates stay "centered" (canvas_x = game_x + ox), but
   while the layout is on they are NOT clamped to 0..639: the mouse gives -ox .. 639+ox,
   i.e. the whole canvas. Each HUD element knows its "anchor":
     CENTER - as before, centered (shift 0);
     LEFT   - pinned to the left canvas edge  (shift -ox);
     RIGHT  - pinned to the right canvas edge (shift +ox);
     HUD_LEFT, HUD_RIGHT - the ends of the bottom panel's middle part, which stops at the
              16:9 width (CanvasHudOx): the same as LEFT / RIGHT up to 16:9, on a wider
              canvas the gaps to the edges are closed with carved stone (DrawHudGaps).
   The element's coordinates in the code do NOT change (they are still 640-based):
   - drawing: while the element is drawn, the "window origin" on the canvas is shifted
     (CanvasDrawScope) - everything drawn via LockPrimarySurface,
     InvalidateRegion, ClearSurfaceRect, 2D sprites lands where it should;
   - mouse: a mouse region stores its anchor, and the hit test subtracts its shift
     from the cursor coordinate (RegionManager, SGP mousesystem).
   Stretched elements (log, 3D view, roof, bottom panel) are CENTER with
   extended coordinates (left edge -ox, right +ox) or pieces with the three
   anchors. At W = 640 (ox = 0) all shifts are zero: the original's behavior.
   --------------------------------------------------------------------------- */
enum W8LayoutAnchor {
    W8_ANCHOR_CENTER = 0, /* default: everything unmarked behaves as before */
    W8_ANCHOR_LEFT = 1,
    W8_ANCHOR_RIGHT = 2,
    W8_ANCHOR_HUD_LEFT = 3,
    W8_ANCHOR_HUD_RIGHT = 4
};

/* Turn layout A on/off (entering/leaving the main screen). Turns on
   only when ox > 0. Turning off fills the surface side bars with zeros and
   marks the whole canvas dirty so the next screen does not see HUD leftovers. */
void CanvasSetWideLayout(bool active, int max_width = W8_CANVAS_MAX_W);
bool CanvasWideLayoutActive(void);

/* The layout's own width: the main screen takes the whole canvas or, with a narrower HUD
   chosen (DisplayMaxHudWidth), its middle; interface windows (options, saves, journal, map)
   pass W8_WINDOW_MAX_W and stay centered at that width on a wider canvas, with stone wings
   beside them (wide_art.h). LayoutOx: how far the
   layout reaches beyond the 640 window on each side (0 while it is off); LayoutLeft: the
   canvas x of its left edge (0 when it takes the whole canvas). */
int CanvasLayoutOx(void);
int CanvasLayoutLeft(void);

/* How far the stretched parts (message log, turn bar, caption, bottom-panel subscreens)
   reach beyond the 640 window on each side: LayoutOx, at most that of W8_WINDOW_MAX_W;
   HudLeft: the canvas x where they start. */
int CanvasHudOx(void);
int CanvasHudLeft(void);

/* Fill both side bars of the 2D surface with zeros (x < ox and x >= ox + 640),
   surface memory only; reaches the texture after InvalidateCanvas /
   ResetTransientRenderScenes. For screens that drew into the bars themselves
   (the wide main menu background). With ox = 0 does nothing. */
void CanvasClearSideBars(void);

/* Side bar clear counter: grows on every wipe of the whole surface
   or of the bars (ClearPrimarySurface, ResetVideoFrameState, CanvasClearSideBars,
   drawing a wide background on top). The "stone wings" (wide_art.h) use it to learn
   that they were wiped and must be redrawn. CanvasNoteSideBarsCleared is called by whoever wipes. */
void CanvasNoteSideBarsCleared(void);
unsigned int CanvasSideBarsClearCount(void);

/* Game x shift for an anchor: 0, -/+LayoutOx, -/+HudOx (0 while the layout is off). */
int CanvasAnchorShift(int anchor);

/* Where on the canvas game x = 0 currently is for 2D drawing (ox by default). */
int CanvasDrawOrigin(void);
void CanvasSetDrawOrigin(int canvas_x);

/* RAII (like try/finally in JS): the constructor shifts the drawing origin for the
   anchor, the destructor restores the previous one. Nested scopes work. */
struct CanvasDrawScope {
    explicit CanvasDrawScope(int anchor);
    ~CanvasDrawScope();
    int saved_origin;
};

/* The same, but the origin is given as a number (canvas_x of game zero) - for pieces
   of stretched images. */
struct CanvasOriginScope {
    explicit CanvasOriginScope(int canvas_origin);
    ~CanvasOriginScope();
    int saved_origin;
};

/* ---------------------------------------------------------------------------
   Window "zone layout" (2026-10-12). Details: wiz8-widescreen docs/wide-canvas.md,
   section "Window zone layout".

   A game window still draws itself entirely into the centered 640x480 window of the canvas
   (as now, the window code does not change). But what goes to the screen is not the canvas
   itself, but its "composite": pieces of the window (zones) are moved left/right on the
   canvas or stretched by repeating a strip, and the gaps between pieces are filled with
   marble. A web analogy: a page laid out with absolute 640x480 coordinates,
   and CSS transforms spread its blocks across a wide screen.
   The mouse is converted back (canvas -> game 0..639), so regions,
   buttons and dragging in the window code work without changes.

   Zone: the window rectangle [left, right) x [top, bottom) in game
   coordinates is placed on the canvas so that its x = left lands at canvas_x =
   dst_left. fill_right != 0 - instead of a single move, the strip [left, right)
   is repeated from dst_left up to canvas_x = fill_right (background stretching).
   Marble fill: a canvas rectangle.
   Modal windows (dialogs, messages) are shown centered on top of the layout
   while displayed: CanvasZoneOverlay reports their frame every frame. */
struct W8CanvasZone {
    short left, top, right, bottom; /* game coordinates */
    short dst_left;                 /* canvas_x where left lands */
    short fill_right;               /* 0 or the canvas_x where stretching ends */
};
struct W8CanvasFill {
    short left, top, right, bottom; /* canvas */
};

/* Turn the layout on (tables are copied, up to 32 zones and 16 fills). The whole
   canvas is recomposited. Only when ox > 0; at W = 640 does nothing. */
void CanvasSetZoneLayout(const W8CanvasZone* zones, int zone_count, const W8CanvasFill* fills,
                         int fill_count);
void CanvasClearZoneLayout(void);
bool CanvasZoneLayoutActive(void);
/* Game point -> canvas_x (by the zone it lies in; outside zones - x + ox). */
int CanvasZoneMapX(int game_x, int game_y);
/* Canvas -> game x: by the zone the point falls in; in a gap - the edge of the
   nearest zone in the same row. */
int CanvasZoneUnmapX(int canvas_x, int canvas_y);
/* A modal window (game rectangle) is drawn this frame: show it
   centered on top of the layout. When the call stops, the layout is restored. */
void CanvasZoneOverlay(int left, int top, int right, int bottom);

/* For Video2 (canvas compositing): the layout data. */
int CanvasZoneCount(void);
const W8CanvasZone* CanvasZoneAt(int index);
int CanvasZoneFillCount(void);
const W8CanvasFill* CanvasZoneFillAt(int index);
/* The modal rectangle in canvas coordinates; false - none. */
bool CanvasZoneOverlayRect(int* left, int* top, int* right, int* bottom);
/* Once per frame (FlushDirtyTiles): whether the modal rectangle expires, whether
   the whole canvas must be recomposited and the gaps filled. */
void CanvasZoneBeginFlush(bool* recomposite_all, bool* refill);

/* Portrait column anchor for a party slot: even slots - left column,
   odd - right. */
inline int CanvasPartySlotAnchor(int party_slot)
{
    return (party_slot & 1) != 0 ? W8_ANCHOR_RIGHT : W8_ANCHOR_LEFT;
}

#endif
