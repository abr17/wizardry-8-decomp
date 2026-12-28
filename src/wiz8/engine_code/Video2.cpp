#include "wiz8/xstatus.h"
#include "wiz8/canvas.h"
#include "wiz8/experimental.h"
#include "wiz8/w8diff_port.h"
#include "wiz8/wide_art.h"
#ifdef WIZ8_RUNTIME_TESTS
#include "runtime_instrumentation.h"
#endif
#include "wiz8/engine_code/Video2.h"
#include "wiz8/engine_code/Quality.h"
#include "wiz8/layouts/screen_state.h"
#include "wiz8/local_code/Gameloop.h"
#include "wiz8/local_screens/Screens.h"
#include "wiz8/cursor.h"
#include "wiz8/engine_code/3dapi.h"
#include "wiz8/engine_code/Environment.h"
#include "wiz8/engine_code/GDCamera.h"
#include "wiz8/engine_code/Prop.h"
#include "wiz8/engine_code/Trigger.hpp"
#include "wiz8/engine_code/World.h"
#include "wiz8/engine_code/3d.h" /* mod: WorldUpdateUnlimitedViewDistance */
#include "wiz8/engine_code/Octree.h"
#include "wiz8/engine_code/game_timer.h"
#include "wiz8/engine_code/stModelInstance.h"
#include "wiz8/engine_code/Level.h"
#include "wiz8/engine_code/stCube.h"
#include "wiz8/engine_code/stLight.hpp" /* Experimental (FrameRateFix): the camera light moved with the camera */
#include "wiz8/engine_code/stMeshModel.h"
#include "wiz8/float_constants.h"
#include "wiz8/fonts.h"
#include "wiz8/local_code/TextBuffer.h"
#include "wiz8/local_code/Configuration.h"
#include "wiz8/local_screens/MainGameScreen.h"
#include "wiz8/regions.h"
#include "wiz8/engine_code/Quality.h"
#include "wiz8/sr_api.h"
#include "wiz8/startup_world.h"
#include "wiz8/surface2d.h"
#include "wiz8/utility.h"
#include "wiz8/virtual_file_stream.h"
#include "wiz8/wiz8_windows.h"
#include "surrender/srColorSurface.h"
#include "surrender/srConfig.h"
#include "surrender/srCore.h"
#include "surrender/srFilter.h"
#include "surrender/srExtension.h"
#include "surrender/srGERD.h"
#include "surrender/srImporter.h"
#include "surrender/srMaterial.h"
#include "surrender/srMeshModel.h"
#include "surrender/srModeler.h"
#include "surrender/srModelInstance.h"
#include "surrender/srPixelConvert.h"
#include "surrender/srPalette.h"
#include "surrender/srCamera.h"
#include "surrender/srTextureMap.h"
#include "wiz8/engine_code/stTextureAnim.h"
#include "surrender/srScene.h"
#include "surrender/srShader.h"
#include "surrender/srStatisticsManager.h"
#include "surrender/srStringTable.h"
#include "surrender/srTexture.h"
#include "surrender/srVertexProcessor.h"
#include "DirectDraw Calls.h"
#include "Types.h"
#include "himage.h"
#include "Font.h"
#include "input.h"
#include "mousesystem.h"
#include "sgp.h"
#include "soundman.h"
#include "vobject.h"
#include "vobject_blitters.h"
#include "line.h"
#include "vsurface.h"
#include "wiz8/local_code/ControlsRect.h"

#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wiz8/engine_code/GameData.h"
#include "wiz8/engine_code/Monster.h"
#include "wiz8/engine_code/Octree.h"

srModelInstance* Video2DRectToSquarePolygon(const W8ControlsRect* rect, void* source,
                                            int source_pitch, srNode* parent,
                                            unsigned char overlay);
srModelInstance* Video2DRectToPolygon(const W8ControlsRect* rect, void* source, int source_pitch,
                                      srNode* parent, unsigned char overlay);
unsigned char CopySurfaceWithBorder(srColorSurface* surface, const W8ControlsRect* rect,
                                    void* source, int source_pitch, float* scale_x, float* scale_y,
                                    float* mapping_x, float* mapping_y);
void SaveJpegScreenshot(void);
void FlushDirtyTiles(void);

/*
 * The renderer window and extension loading gate InitializeStandardGamingPlatform calls after the
 * input manager.
 */

/* The released SGP video unit owns this platform handle.  Wiz8 replaces the
   released video manager but keeps the same source-defined interface. */
// GLOBAL: WIZ8 0x006596CC
HWND ghWindow;

// GLOBAL: WIZ8 0x603c38
bool g_world_pick_enabled = true;
// GLOBAL: WIZ8 0x603c4c
unsigned char g_fullscreen_scene_last = 1;
// GLOBAL: WIZ8 0x603c60
bool g_cursor_scene_enabled = true;
// GLOBAL: WIZ8 0x603c6d
bool g_overlay_scenes_enabled = true;
// GLOBAL: WIZ8 0x603c68
int g_frame_reset_interval = 50;
// GLOBAL: WIZ8 0x603c39
unsigned char g_fullscreen = 1;
// GLOBAL: WIZ8 0x603c3a
bool g_flush_pending = true;
// GLOBAL: WIZ8 0x603c3c
int g_screen_width = 640;
// GLOBAL: WIZ8 0x603c40
int g_screen_height = 480;
// GLOBAL: WIZ8 0x603c44
int g_screen_depth = 16;
// GLOBAL: WIZ8 0x603c48
int g_pixel_format = 9;
// GLOBAL: WIZ8 0x603d74
int g_renderer_mode = 1;
// GLOBAL: WIZ8 0x65962c
srModelInstance* g_current_model_instance;
// GLOBAL: WIZ8 0x6596fc
int g_fps_frame_count;
// GLOBAL: WIZ8 0x659700
unsigned int g_fps_window_tick;
/* Per-page counters reset as each overlay page is retired; retail stores
   through g_active_page as an index, so this is one two-entry array. */
// GLOBAL: WIZ8 0x6596dc
int g_overlay_page_counters[2];
// GLOBAL: WIZ8 0x6596e8
unsigned char g_page_full_redraw[2];
// GLOBAL: WIZ8 0x654ac4
HINSTANCE g_app_instance;
// GLOBAL: WIZ8 0x659620
unsigned short g_show_command;
// GLOBAL: WIZ8 0x6595f8
WNDPROC g_window_proc;
// GLOBAL: WIZ8 0x659710
bool g_video_active;
// GLOBAL: WIZ8 0x65970e
bool g_world_blacked_out;
// GLOBAL: WIZ8 0x659711
bool g_screenshot_pending;
// GLOBAL: WIZ8 0x65970f
bool g_video_inspector_enabled;
// GLOBAL: WIZ8 0x00659634
srGERD* g_gerd;
// GLOBAL: WIZ8 0x65971c
srGERD* g_secondary_gerd;
// GLOBAL: WIZ8 0x65969c
LPDIRECTDRAW g_direct_draw;
// GLOBAL: WIZ8 0x6596a0
LPDIRECTDRAW2 g_direct_draw2;
// GLOBAL: WIZ8 0x6596a4
LPDIRECTDRAWSURFACE g_primary_surface1;
// GLOBAL: WIZ8 0x6596a8
LPDIRECTDRAWSURFACE2 g_primary_surface;
// GLOBAL: WIZ8 0x6596ac
LPDIRECTDRAWSURFACE g_video_primary_surface1;
// GLOBAL: WIZ8 0x6596b0
LPDIRECTDRAWSURFACE2 g_video_primary_surface2;
// GLOBAL: WIZ8 0x659610
RECT g_window_rect;

// GLOBAL: WIZ8 0x600088
unsigned int g_color_key = 0x3def;
// GLOBAL: WIZ8 0x65963c
srModeler* g_modeler;
// GLOBAL: WIZ8 0x659640
srScene* g_scene_user;
// GLOBAL: WIZ8 0x659644
srScene* g_scene_fullscreen;
// GLOBAL: WIZ8 0x659648
srScene* g_scene_permanent;
// GLOBAL: WIZ8 0x65964c
srScene* g_scene_prerender0;
// GLOBAL: WIZ8 0x659650
srScene* g_scene_prerender1;
// GLOBAL: WIZ8 0x659654
srScene* g_scene_overlay0;
// GLOBAL: WIZ8 0x659658
srScene* g_scene_overlay1;
// GLOBAL: WIZ8 0x65965c
srScene* g_scene_square;
// GLOBAL: WIZ8 0x659660
srColorSurface* g_primary_color_surface;
extern srColorSurface* g_work_color_surface; /* mod: window zone layout, below */
// GLOBAL: WIZ8 0x659664
class stSurface2D* g_surface_node;
// GLOBAL: WIZ8 0x659680
float g_surface_scale;
// GLOBAL: WIZ8 0x659670
srCamera* g_overlay_camera;
// GLOBAL: WIZ8 0x659674
srCamera* g_square_camera;
// GLOBAL: WIZ8 0x659688
srColorSurface* g_mouse_surface;
// GLOBAL: WIZ8 0x65967c
srMaterial* g_blit_material;
// GLOBAL: WIZ8 0x654adc
/* Wide canvas: retail 0x12c0 = 80x60 cells; sized for the widest canvas
   (214x60), only g_canvas_cells entries are used. */
srNode* g_surface_nodes[W8_CANVAS_MAX_CELLS];
// GLOBAL: WIZ8 0x6595dc
int g_surface_opaque_shader_bits;
// GLOBAL: WIZ8 0x654ad8
int g_surface_alpha_blend_shader_bits;
// GLOBAL: WIZ8 0x6595e8
W8ViewportRect g_viewport;
// GLOBAL: WIZ8 0x00659AB4
W8World* g_world;
// GLOBAL: WIZ8 0x00659AB8
W8World* g_secondary_world;
// GLOBAL: WIZ8 0x652da4
bool g_camera_sway_active;
// GLOBAL: WIZ8 0x5ebb1c
extern const float g_viewport_x_scale = 1.0f / 640.0f;
// GLOBAL: WIZ8 0x5ebb20
extern const float g_viewport_y_scale = 1.0f / 480.0f;

// GLOBAL: WIZ8 0x652ddc
/* Wide canvas: g_canvas_cols x 60 cells (retail 80x60). */
unsigned char g_tile_dirty_flags[W8_CANVAS_MAX_CELLS];
// GLOBAL: WIZ8 0x006596e4
unsigned int g_active_page;
// GLOBAL: WIZ8 0x006596d4
int g_video_inspector_mode;
// GLOBAL: WIZ8 0x6596d8
int g_dirty_tile_count;
// GLOBAL: WIZ8 0x006596ec
int g_overlay_render_mode;
// GLOBAL: WIZ8 0x006596f0
int g_paired_render_mode;
// GLOBAL: WIZ8 0x659668
const int* g_overlay_viewport;
// GLOBAL: WIZ8 0x65966c
srClass* g_render_object0;
// GLOBAL: WIZ8 0x659678
srClass* g_render_object1;
// GLOBAL: WIZ8 0x659720
HWND g_render_window;
// GLOBAL: WIZ8 0x65409c
unsigned int g_last_capture_tick;
// GLOBAL: WIZ8 0x659704
float g_frames_per_second;
// GLOBAL: WIZ8 0x659708
float g_seconds_per_frame;

// GLOBAL: WIZ8 0x65a118
W8RenderQuality* g_render_options;

// GLOBAL: WIZ8 0x659684
srScene* g_cursor_scene;
// GLOBAL: WIZ8 0x65968c
srMeshModel* g_cursor_model;
// GLOBAL: WIZ8 0x659690
srTexture* g_cursor_texture;
// GLOBAL: WIZ8 0x659694
srModelInstance* g_cursor_node;
// GLOBAL: WIZ8 0x659698
unsigned int g_cursor_move_tick;
// GLOBAL: WIZ8 0x654ad0
int g_cursor_width;
// GLOBAL: WIZ8 0x654ad4
int g_cursor_height;
// GLOBAL: WIZ8 0x6596b4
int g_cursor_image_width;
// GLOBAL: WIZ8 0x6596b8
int g_cursor_image_height;
// GLOBAL: WIZ8 0x00603c50
double g_cursor_image_u_extent = 1.0;
// GLOBAL: WIZ8 0x00603c58
double g_cursor_image_v_extent = 1.0;
// GLOBAL: WIZ8 0x6596bc
int g_cursor_hotspot_x;
// GLOBAL: WIZ8 0x6596c0
int g_cursor_hotspot_y;
// GLOBAL: WIZ8 0x6596c4
bool g_system_cursor_visible;

/* Wide canvas: where the cursor image is drawn, in canvas pixels (0..W).
   g_cursor_width/g_cursor_height above keep the game-space (640x480)
   position every caller reads; at W = 640 both pairs are equal. */
static int g_cursor_canvas_x;
static int g_cursor_canvas_y;

/* Wide canvas Hor+ state (see SetViewport): the world camera plane widened to
   the canvas edges, the plane the game asked for, and the camera it belongs
   to (a new world means a new camera with its own plane). */
static bool g_hor_plus_widened;
static srCamera* g_hor_plus_camera;
static srCamera::Rect g_hor_plus_plane;
static srCamera::Rect g_hor_plus_wide;

/* Layout A (main game HUD at the canvas edges): SetViewport gets the viewport
   widened by ox on both sides; remember the plane it installed and the plane
   of the retail (unwidened) rectangle, for the save-thumbnail capture. */
static bool g_layout_plane_valid;
static srCamera* g_layout_plane_camera;
static srCamera::Rect g_layout_wide_plane;
static srCamera::Rect g_layout_retail_plane;

/* HUD narrower than the canvas (SetViewportUnderHud). */
static bool g_view_under_hud;
static W8ScreenRect g_hud_rect;
static W8ScreenRect g_hud_opening;

/* Hor+ in effect for the current world camera: the world (and sky) passes are
   drawn over the full canvas width instead of the g_viewport rectangle. */
static bool IsWorldViewWidened(void)
{
    if (!g_hor_plus_widened || g_world == 0 || g_world->camera == 0 ||
        g_world->camera != g_hor_plus_camera) {
        return false;
    }
    if (g_camera_sway_active) {
        /* The sway effect rebuilds a symmetric plane every frame from the
           widened field of view: still wide. */
        return true;
    }
    /* Someone else installed a plane since SetViewport (automap, a new world
       whose camera reuses the freed address...): only a plane as wide as ours
       is drawn over the full canvas. */
    srCamera::Rect current;
    double depth;
    g_hor_plus_camera->getViewPlane(current, depth);
    double wide = g_hor_plus_wide.right - g_hor_plus_wide.left;
    double span = current.right - current.left;
    return fabs(span - wide) <= 1e-3 * fabs(wide);
}

/* Where the canvas is in the render output (canvas.h). */
static W8CanvasView ViewInRendererOutput()
{
    W8CanvasView view;
    CanvasViewInOutput(static_cast<int>(g_gerd->getWidth()), static_cast<int>(g_gerd->getHeight()),
                       &view);
    return view;
}

/* A canvas column's left edge in pixels of the picture, rounded down: retail's x * width / 640,
   counted from the first column in sight. Columns out of sight give the picture's edge. */
static int ColumnToPicture(const W8CanvasView& view, int column)
{
    /* (column - first) * height / 480, over 960 because first is a half of whole numbers */
    const long long scaled = static_cast<long long>(2 * column - g_canvas_w) * view.height +
                             static_cast<long long>(W8_GAME_H) * view.width;
    const int x = scaled <= 0 ? 0 : static_cast<int>(scaled / (2 * W8_GAME_H));
    return x < view.width ? x : view.width;
}

/* Where a scene is drawn: a viewport in renderer output pixels, and the part of the camera's
   view plane it shows (0 = the plane's left edge, 1 = its right one). A viewport that reaches the
   canvas's edge loses there the part of a column that is out of sight, and its plane the same
   part of its width: both ends stay exact, so the picture is not squeezed. */
struct SceneWindow {
    w8_ulong left, top, width, height;
    double from, to;
};

/* A 640-space rectangle (left, top, right, bottom) as a scene's window. `widen` stretches it over
   the full canvas width (Hor+). The integer arithmetic is retail's (width, not right edge), so
   W = 640 gives the same numbers. */
static SceneWindow MapRectToOutput(int left, int top, int right, int bottom, bool widen)
{
    const W8CanvasView view = ViewInRendererOutput();
    const int first_column = widen ? 0 : left + g_canvas_ox;
    const int end_column = widen ? g_canvas_w : right + g_canvas_ox;
    const double last = g_canvas_w - view.first; /* the canvas x at the picture's right edge */
    const double span = end_column - first_column;
    SceneWindow window;
    window.from = 0.0;
    window.to = 1.0;
    const int x = ColumnToPicture(view, first_column);
    int width = static_cast<int>(static_cast<long long>(end_column - first_column) * view.height /
                                 W8_GAME_H);
    if (first_column < view.first) {
        window.from = (view.first - first_column) / span;
        width = ColumnToPicture(view, end_column);
    }
    if (end_column > last) {
        window.to = (last - first_column) / span;
        width = view.width - x;
    }
    window.left = view.left + x;
    window.top = view.top + static_cast<w8_ulong>(top) * view.height / W8_GAME_H;
    window.width = width;
    window.height = static_cast<w8_ulong>(bottom - top) * view.height / W8_GAME_H;
    return window;
}

static SceneWindow WorldWindow()
{
    return MapRectToOutput(g_viewport.left, g_viewport.top, g_viewport.right, g_viewport.bottom,
                           IsWorldViewWidened());
}

/* The world has been drawn over the whole canvas: black behind the HUD, as where the world is
   not drawn. The HUD's own black is see-through (0 is the 2D layer's transparent color). */
static void ClearBehindHud(const srVector3T<float>& clear_color)
{
    if (!g_view_under_hud) {
        return;
    }
    const W8ScreenRect& hud = g_hud_rect;
    W8ScreenRect view = g_hud_opening;
    ++view.right;  /* the original's 3D view reaches one column and one row under the HUD: */
    ++view.bottom; /* SetViewport takes the last ones, the main screen passes the next */
    const W8ScreenRect parts[4] = {{hud.left, hud.top, hud.right, view.top},
                                   {hud.left, view.bottom, hud.right, hud.bottom},
                                   {hud.left, view.top, view.left, view.bottom},
                                   {view.right, view.top, hud.right, view.bottom}};
    const W8CanvasView picture = ViewInRendererOutput();
    g_gerd->setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    for (int index = 0; index < 4; ++index) {
        /* edges, not widths, are mapped: the parts meet without a gap */
        const int left = ColumnToPicture(picture, parts[index].left + g_canvas_ox);
        const int right = ColumnToPicture(picture, parts[index].right + g_canvas_ox);
        const int top = parts[index].top * picture.height / W8_GAME_H;
        const int bottom = parts[index].bottom * picture.height / W8_GAME_H;
        if (right > left && bottom > top) {
            g_gerd->setScissor(picture.left + left, picture.top + top, right - left, bottom - top);
            g_gerd->clear(srFlags<srGERD::e_buffer>(srGERD::BUFFER_COLOR | srGERD::BUFFER_DEPTH));
        }
    }
    g_gerd->setScissor(0, 0, g_gerd->getWidth(), g_gerd->getHeight());
    g_gerd->setClearColor(clear_color.x, clear_color.y, clear_color.z, 1.0f);
}

/* Mod (videos on the canvas): set when a video ends (FinishVideoPresentation). The next
   frame then starts on a black back buffer (the original's was cleared too, when it
   opened the renderer again). The videos share the back buffer with the game now, so
   without this the last video frame stayed wherever that next frame draws nothing: on a
   canvas 640 wide, around the 3D view in the one frame the main game renders before the
   fade after the Dark Savant ending video. Once is enough: the driver keeps one target. */
static bool s_clear_back_buffer_once;

/* A rectangle of the renderer output (edges, not sizes) in the current clear color. */
static void ClearOutputRect(int left, int top, int right, int bottom)
{
    if (right <= left || bottom <= top) {
        return;
    }
    g_gerd->setViewPort(left, top, right - left, bottom - top);
    g_gerd->setScissor(left, top, right - left, bottom - top);
    g_gerd->clear(srFlags<srGERD::e_buffer>(srGERD::BUFFER_COLOR | srGERD::BUFFER_DEPTH));
}

/* Paint the canvas side bars (outside the 640 window) black in the back buffer
   at the start of a frame. The 2D canvas is transparent there in game screens
   (alpha test on), so without this the bars would show whatever the previous
   frames left behind. A widened world pass (Hor+) draws over them afterwards.
   The same for the output outside the canvas (black bars of a screen narrower than 4:3 or
   wider than 32:9): nothing is ever drawn there. */
static void ClearCanvasSideBars(const srVector3T<float>& clear_color)
{
    const int width = static_cast<int>(g_gerd->getWidth());
    const int height = static_cast<int>(g_gerd->getHeight());
    const W8CanvasView view = ViewInRendererOutput();
    const bool black_bars = view.width < width || view.height < height;
    bool whole_back_buffer = CanvasWideLayoutActive();
    if (s_clear_back_buffer_once) {
        s_clear_back_buffer_once = false;
        whole_back_buffer = true;
    } else if (g_canvas_ox <= 0 && !black_bars) {
        return;
    }
    g_gerd->setClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    if (whole_back_buffer) {
        /* The first frame after a video (above), at any canvas width. And
           layout A: the widened 3D view reaches into the bars, so they cannot
           be cleared blindly; clear the whole back buffer instead. The world
           and sky passes draw over their (widened) viewport afterwards, and
           any spot the opaque HUD leaves uncovered (a centered sub-screen in
           the wide bottom panel) is black rather than an old frame. */
        ClearOutputRect(0, 0, width, height);
    } else {
        const int left_end = view.left + ColumnToPicture(view, g_canvas_ox);
        const int right_start = view.left + ColumnToPicture(view, g_canvas_ox + W8_GAME_W);
        ClearOutputRect(0, 0, left_end, height);
        ClearOutputRect(right_start, 0, width, height);
        ClearOutputRect(left_end, 0, right_start, view.top);
        ClearOutputRect(left_end, view.top + view.height, right_start, height);
    }
    g_gerd->setViewPort(0, 0, width, height);
    g_gerd->setScissor(0, 0, width, height);
    g_gerd->setClearColor(clear_color.x, clear_color.y, clear_color.z, 1.0f);
}

/* Move the OS cursor so that it maps to canvas point (x, y). Fullscreen uses
   screen coordinates, windowed mode the client area (as retail). With the
   output -> canvas mouse scale, the OS cursor is left alone when it already
   lies in that canvas cell: snapping it to the cell would eat small mouse
   movements (mouselook warps the cursor back every event). */
static void SetSystemCursorToCanvas(int x, int y)
{
    POINT origin;
    origin.x = 0;
    origin.y = 0;
    if (!g_fullscreen) {
        ClientToScreen(ghWindow, &origin);
    }
    if (CanvasMouseScaleEnabled()) {
        POINT current;
        if (GetCursorPos(&current)) {
            int canvas_x;
            int canvas_y;
            CanvasScreenToCanvas(current.x - origin.x, current.y - origin.y, &canvas_x,
                                 &canvas_y);
            if (canvas_x == x && canvas_y == y) {
                return;
            }
        }
    }
    int screen_x;
    int screen_y;
    CanvasCanvasToScreen(x, y, &screen_x, &screen_y);
    SetCursorPos(origin.x + screen_x, origin.y + screen_y);
}

// FUNCTION: WIZ8 0x00428ab0
void AssertFailureHandler(const char* expression, const char* file, w8_long line,
                          const char* message)
{
    {
        /* Mod: the stack at the moment of the check goes to Wiz8Runtime.assert.txt (see wiz8_crash_report.cpp). */
        extern void W8DumpStackToFile(const char* file_name);
        W8DumpStackToFile("Wiz8Runtime.assert.txt");
    }
    char text[2048];
    strcpy(text, "ERROR: You are viewing a message intended for the developers of "
                 "Wizardry 8. Please report the following information to technical "
                 "support. We apologize for this inconvenience.\n\n");
    char* details = text + strlen(text);
    if (message != 0 && *message != '\0') {
        _snprintf(details, 0x6d3,
                  "Debug assertion in module %s line %d failed:\n\n"
                  "Expression [ %s ] evaluates to false.\n\n%s\n",
                  file, line, expression, message);
    } else {
        _snprintf(details, 0x6d3,
                  "Debug assertion in module %s line %d failed:\n\n"
                  "Expression [ %s ] evaluates to false.\n",
                  file, line, expression);
    }
    g_pending_screen_state.id = W8_SCREEN_NONE;
    ShutdownWithErrorBox(text);
}

// FUNCTION: WIZ8 0x00421f70
PTR LockPrimarySurface(UINT32* pitch)
{
    DDSURFACEDESC description;

    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    *pitch = description.lPitch;
    /* Wide canvas: every 2D writer (SGP blitters, fonts, Bink, direct-lock
       screens) gets the centered 640x480 window inside the W-wide surface:
       the pointer moves ox pixels right, the pitch stays the real one. */
    if (description.lpSurface == 0) {
        return 0;
    }
    /* Layout A: the window start is the current draw origin (ox, or 0 / 2*ox
       while a left/right-anchored HUD element draws, see CanvasDrawScope). */
    return static_cast<unsigned char*>(description.lpSurface) + CanvasDrawOrigin() * 2;
}

/* Wide canvas: the whole W x 480 surface (not the centered window), for full
   clears. Unlock with UnlockPrimarySurface. */
PTR LockPrimarySurfaceFull(UINT32* pitch)
{
    DDSURFACEDESC description;

    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    *pitch = description.lPitch;
    return description.lpSurface;
}

/* Clear the software-facing frame and retire every transient 2D overlay.
   The four scene walks are the same typed operation used during renderer
   bring-up; keeping the reset here avoids reproducing SurRender's node ABI at
   the menu call site. */
// FUNCTION: WIZ8 0x00422b10
void ResetVideoFrameState(void)
{
    DDSURFACEDESC description;
    unsigned int active;

    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    memset(description.lpSurface, 0, description.lPitch * 480);
    DDUnlockSurface(g_primary_surface, NULL);
    CanvasNoteSideBarsCleared(); /* mod: stone wings wiped */
    memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
    memset(g_surface_nodes, 0, sizeof(g_surface_nodes));
    active = g_active_page;
    g_page_full_redraw[active ^ 1] = 0;
    g_page_full_redraw[active] = 0;
    g_dirty_tile_count = 0;
    PurgeInactiveSceneInstances(g_scene_prerender0);
    PurgeInactiveSceneInstances(g_scene_overlay0);
    PurgeInactiveSceneInstances(g_scene_prerender1);
    PurgeInactiveSceneInstances(g_scene_overlay1);
    InvalidateCanvas(0); /* wide canvas: whole W x 480 */
}

static bool MatchCanvasToFirstOutput(void);

/* Brings the renderer up, shows the window and, when the INSPECTOR switch was
   given, loads that extension from the DLL subdirectory before returning to the
   original working directory. Each gate that fails returns straight out with
   the callee's own false still in AL. */
// FUNCTION: WIZ8 0x00421bb0
unsigned char InitializeVideoManager(HINSTANCE instance, unsigned short show_command,
                                     void* window_proc)
{
    unsigned int active;
    MEMORYSTATUS status;
    /* /WINDOW on the command line (parsing happens earlier, VideoFullScreen(FALSE)
       cleared g_fullscreen): a window for this launch, whatever the ini says. */
    if (!g_fullscreen) {
        DisplayForceMode(W8_DISPLAY_WINDOW);
    }
    /* Wide canvas: pick W (wiz8wide.ini) before the window and the surface exist. */
    CanvasInitialize();
    /* Walk the monitor's mode list now, in the background (Options - Video needs it). */
    StartScreenSizeScan();
    /* Display mode from the settings (wiz8wide.ini [Display] Mode): borderless and
       full screen - a popup window the size of the monitor, window - with a frame. */
    g_fullscreen = DisplayModeSetting() == W8_DISPLAY_WINDOW ? 0 : 1;
    memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    g_world_pick_enabled = true;
    SetPickedModelInstance(0);
    g_fps_frame_count = 0;
    g_fps_window_tick = GetTickCount();
    g_overlay_page_counters[0] = 0;
    g_overlay_page_counters[1] = 0;
    g_page_full_redraw[0] = 0;
    g_page_full_redraw[1] = 0;
    g_app_instance = instance;
    g_show_command = show_command;
    g_window_proc = (WNDPROC)window_proc;
    Initialize16BitPixelFormatMasks();
    if (!CreateWizardryWindow()) {
        return 0;
    }
    if (!InitializePrimaryDirectDrawSurface()) {
        return 0;
    }
    if (!InitializeVideoDevice()) {
        return 0;
    }
    if (!MatchCanvasToFirstOutput()) {
        return 0;
    }
    InitializeRendererSceneObjects();
    if (!g_video_active) {
        if (gXStatus.world_update_blocked) {
            ResumeMainGameWorld();
        }
        if (ghWindow && g_gerd) {
            g_video_active = true;
            ShowWindow(ghWindow, 9);
            if (g_gerd->isWindowOpen() == 0) {
                if (!OpenRendererWindow()) {
                    goto done;
                }
            }
            OpenIcon(ghWindow);
            SetFocus(ghWindow);
            memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
            active = g_active_page;
            g_page_full_redraw[g_active_page ^ 1] = 0;
            g_dirty_tile_count = 0;
            g_page_full_redraw[active] = 0;
            PurgeInactiveSceneInstances(g_scene_prerender0);
            PurgeInactiveSceneInstances(g_scene_overlay0);
            PurgeInactiveSceneInstances(g_scene_prerender1);
            PurgeInactiveSceneInstances(g_scene_overlay1);
            InvalidateCanvas(0); /* wide canvas: whole W x 480 */
            SetRendererModePair();
        }
    }
done:
    SetViewport(0, 0, 0x280, 0x1e0);
    if (g_video_inspector_enabled) {
        _chdir("DLL");
        srExtension::load("INSPECTOR", 0);
        _chdir("..");
    }
    if (!InitializeStartupNavigation()) {
        return 0;
    }
    EnableAllRenderOptions();
    return InitializeMouseCursorScene();
}

// FUNCTION: WIZ8 0x00421dc0
void ShutdownVideoManager(void)
{
    ReleaseRendererObject(g_cursor_node);
    FreeMouseCursor();
    ShutdownVideoScenes();
    ShutdownStartupNavigation();
    SuspendVideoManager();
    if (g_primary_surface1) {
        g_primary_surface1->Release();
        g_primary_surface1 = 0;
    }
    if (g_primary_surface) {
        g_primary_surface->Release();
        g_primary_surface = 0;
    }
    if (g_direct_draw) {
        g_direct_draw->Release();
        g_direct_draw = 0;
    }
    if (g_direct_draw2) {
        g_direct_draw2->Release();
        g_direct_draw2 = 0;
    }
    if (ghWindow) {
        CloseWindow(ghWindow);
        ghWindow = 0;
    }
    if (g_render_window) {
        CloseWindow(g_render_window);
        g_render_window = 0;
    }
    if (g_gerd) {
        g_flush_pending = false;
        g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(0));
        g_gerd->deleteContext();
        g_gerd = 0;
    }
    if (g_secondary_gerd) {
        g_secondary_gerd->closeWindow(static_cast<srGERD::e_closeHint>(0));
        g_secondary_gerd->deleteContext();
        g_secondary_gerd = 0;
    }
    srConfig.removeAll();
    srExit();
}

/* Releases the renderer scene graph and 2D objects created by the video
   startup sequence; runs from ShutdownVideoManager before the DirectDraw
   teardown. */
// FUNCTION: WIZ8 0x00423f30
void ShutdownVideoScenes(void)
{
    if (g_modeler) {
        delete g_modeler;
        g_modeler = 0;
    }
    ReleaseRendererObject(g_scene_permanent);
    ReleaseRendererObject(g_scene_user);
    ReleaseRendererObject(g_scene_fullscreen);
    ReleaseRendererObject(g_scene_overlay0);
    ReleaseRendererObject(g_scene_overlay1);
    ReleaseRendererObject(g_scene_square);
    ReleaseRendererObject(g_scene_prerender0);
    ReleaseRendererObject(g_scene_prerender1);
    ReleaseRendererObject(g_render_object0);
    ReleaseRendererObject(g_render_object1);
    ReleaseRendererObject(g_blit_material);
    ReleaseRendererObject(g_mouse_surface);
    ReleaseRendererObject(g_primary_color_surface);
    ReleaseRendererObject(g_work_color_surface);
}

/* Derives the 16-bit channel masks and their leading-bit positions from the
   renderer's reviewed pixel-format selector.  The startup configuration uses
   format 9, RGB 5:5:5 with the high bit reserved. */
// FUNCTION: WIZ8 0x004265c0
void Initialize16BitPixelFormatMasks(void)
{
    unsigned short bit;

    if (g_pixel_format == 7) {
        gusAlphaMask = 0;
        gusRedMask = 0xf800;
        gusGreenMask = 0x07e0;
        g_color_key = 0x7bef;
    } else if (g_pixel_format == 8) {
        gusAlphaMask = 0;
        gusRedMask = 0x7c00;
        gusGreenMask = 0x03e0;
        g_color_key = 0x3def;
    } else if (g_pixel_format == 9) {
        gusAlphaMask = 0x8000;
        gusRedMask = 0x7c00;
        gusGreenMask = 0x03e0;
        g_color_key = 0x3def;
    } else {
        return;
    }

    gusBlueMask = 0x001f;
    gusRedShift = 8;
    for (bit = 0x8000; (gusRedMask & bit) == 0; bit >>= 1) {
        --gusRedShift;
    }
    gusGreenShift = 8;
    for (bit = 0x8000; (gusGreenMask & bit) == 0; bit >>= 1) {
        --gusGreenShift;
    }
    gusBlueShift = 8;
    for (bit = 0x8000; (0x001f & bit) == 0; bit >>= 1) {
        --gusBlueShift;
    }
}

/* Registers and creates the real top-level Wizardry window.  The odd use of
   the horizontal screen metric for both axes is present in the retail body and
   is preserved here; AdjustWindowRect turns the four stored client bounds into
   the outer window rectangle before CreateWindowEx. */
/* Window from the settings: g_window_rect = the client area of the chosen resolution
   centered in the work area (without the taskbar). */
static void SetSettingsWindowClientRect(void)
{
    int width;
    int height;
    RECT work;
    DisplayResolutionSetting(&width, &height);
    DisplayDesktopWorkArea(&work);
    RECT frame = {0, 0, width, height};
    AdjustWindowRect(&frame, WS_VISIBLE | (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX), FALSE);
    const int outer_w = frame.right - frame.left;
    const int outer_h = frame.bottom - frame.top;
    int left = work.left + ((work.right - work.left) - outer_w) / 2;
    int top = work.top + ((work.bottom - work.top) - outer_h) / 2;
    if (left < work.left) {
        left = work.left;
    }
    if (top < work.top) {
        top = work.top;
    }
    g_window_rect.left = left - frame.left;
    g_window_rect.top = top - frame.top;
    g_window_rect.right = g_window_rect.left + width;
    g_window_rect.bottom = g_window_rect.top + height;
}

/* ---- Mod: full screen (1.0.3) ----
   Full screen opens the output in a display mode of the chosen size (srGERD::getDisplayMode,
   openWindow(mode)), as the original does, and the render driver decides how that mode is
   shown. The patch's driver, srDD_D3D11 (3DVideo.CFG line 1, Canvas.cpp), by default leaves
   the monitor in its own mode and scales the picture to fit it, keeping the proportions, with
   black bars (FullscreenPresent=borderless in its ini; ShownOutput in Canvas.cpp, which the
   mouse code follows, computes the same rectangle). It does so on Windows and under Wine
   alike, so the monitor never switches and nothing stays switched after a crash. Up to 1.0.2
   dgVoodoo did this on Windows, and under Wine the patch replaced srDD_DirectX7's flipFrame
   to scale the picture itself; both are gone with that driver. */

/* The reason in wiz8wide.log when full screen was opened borderless for this launch instead
   (the ini is not changed): the render driver does not list the mode (ini edited by hand,
   monitor changed). */
static void NoteUnsupportedFullscreen(void)
{
    char text[160];
    _snprintf(text, sizeof(text), "[Display] fullscreen %dx%dx%d not supported, using borderless",
              g_screen_width, g_screen_height, g_screen_depth);
    text[sizeof(text) - 1] = '\0';
    CanvasLogLine(text);
}

/* After a full-screen open: the mode's size for the mouse (Canvas.cpp), and the picture's place
   in wiz8wide.log (the Linux bench's click640 reads the last such line). */
static void NoteFullscreenOutput(void)
{
    CanvasSetScaledOutputSize(g_screen_width, g_screen_height);
    RECT client;
    if (!GetClientRect(ghWindow, &client)) {
        SetRect(&client, 0, 0, 0, 0);
    }
    int left = 0;
    int top = 0;
    int width = 0;
    int height = 0;
    CanvasPictureRect(&left, &top, &width, &height);
    char text[256];
    _snprintf(text, sizeof(text),
              "[Display] fullscreen %dx%d: scaled into %dx%d at (%d,%d) of the %dx%d window",
              g_screen_width, g_screen_height, width, height, left, top,
              static_cast<int>(client.right), static_cast<int>(client.bottom));
    text[sizeof(text) - 1] = '\0';
    CanvasLogLine(text);
}

bool VideoFullscreenSizeSupported(int width, int height)
{
    if (g_gerd == 0) {
        return true; /* no device yet - OpenRendererWindow will check */
    }
    return g_gerd->getDisplayMode(width, height, 32) != -1;
}

/* Mod: a screen of another shape was asked for; GameLoop applies it between two screens. */
static bool s_display_settings_wait;

static bool ResizeCanvas(void);

static bool ApplyDisplaySettings(bool between_screens)
{
    int old_mode = DisplayModeSetting();
    int old_w;
    int old_h;
    DisplayResolutionSetting(&old_w, &old_h);
    int mode;
    int width;
    int height;
    DisplayPendingSettings(&mode, &width, &height);
    if (mode == W8_DISPLAY_BORDERLESS) {
        DisplayDesktopSize(&width, &height); /* not the monitor mode, if full screen right now */
    }
    if (CanvasWidthForOutput(width, height) != g_canvas_w && !between_screens) {
        return false; /* another shape, another canvas: not under a living screen */
    }
    /* Full screen toggled by the hotkey knocks g_fullscreen off the mode from the
       settings: then reopen even with the same settings. */
    const unsigned char want_fullscreen = mode == W8_DISPLAY_WINDOW ? 0 : 1;
    if (mode == old_mode && width == old_w && height == old_h && g_fullscreen == want_fullscreen) {
        return true;
    }
    /* Close the output first: from full screen this returns the monitor to the desktop
       mode, and the work area for the window is then computed from it. */
    if (ghWindow && g_gerd) {
        g_flush_pending = false;
        g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(1));
    }
    DisplayActivatePendingSettings();
    DisplayResolutionSetting(&width, &height);
    g_screen_width = width;
    g_screen_height = height;
    g_screen_depth = 32;
    g_fullscreen = want_fullscreen;
    if (!g_fullscreen) {
        SetSettingsWindowClientRect();
        AdjustWindowRect(&g_window_rect, WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX,
                         FALSE);
    }
    /* The canvas for it. Before the open, which logs the picture's place. */
    const int old_canvas_w = g_canvas_w;
    CanvasSetForOutput(width, height);
    CanvasLogSize();
    const bool resized = g_canvas_w != old_canvas_w;
    if (ghWindow && g_gerd) {
        if (!OpenRendererWindow()) {
            return true;
        }
        if (resized && !ResizeCanvas()) {
            ShutdownWithErrorBox("Not enough memory for the new screen size.");
            return true;
        }
        SetRendererModePair();
        ResetTransientRenderScenes();
    }
    return true;
}

bool VideoApplyDisplaySettings(void)
{
    s_display_settings_wait = !ApplyDisplaySettings(false);
    return !s_display_settings_wait;
}

void VideoApplyWaitingDisplaySettings(void)
{
    if (s_display_settings_wait) {
        s_display_settings_wait = false;
        ApplyDisplaySettings(true);
    }
}

// FUNCTION: WIZ8 0x00425ec0
unsigned char CreateWizardryWindow(void)
{
    WNDCLASSA window_class;
    int extent;
    DWORD style;

    memset(&window_class, 0, sizeof(window_class));
    window_class.style = CS_VREDRAW | CS_HREDRAW | CS_NOCLOSE | CS_DBLCLKS;
    window_class.lpfnWndProc = g_window_proc;
    window_class.hInstance = g_app_instance;
    window_class.hIcon = LoadIconA(g_app_instance, MAKEINTRESOURCEA(106));
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    window_class.lpszClassName = "Wizardry 8";
    RegisterClassA(&window_class);

    extent = GetSystemMetrics(SM_CXSCREEN);
    if (extent > 640) {
        extent = 640;
    }
    g_window_rect.left = GetSystemMetrics(SM_CXSCREEN) / 2 - extent / 2;
    extent = GetSystemMetrics(SM_CXSCREEN);
    if (extent > 640) {
        extent = 640;
    }
    g_window_rect.top = GetSystemMetrics(SM_CXSCREEN) / 2 - extent / 2;
    /* Wide canvas: the windowed client area is W x 480 (one canvas pixel per
       window pixel); left/top above keep retail's 640-based centering. */
    extent = GetSystemMetrics(SM_CXSCREEN);
    if (extent > g_canvas_w) {
        extent = g_canvas_w;
    }
    g_window_rect.right = g_window_rect.left + extent;
    extent = GetSystemMetrics(SM_CYSCREEN);
    if (extent > 480) {
        extent = 480;
    }
    g_window_rect.bottom = g_window_rect.top + extent;
    if (DisplayModeSetting() == W8_DISPLAY_WINDOW) {
        /* client rectangle: AdjustWindowRect below adds the frame */
        SetSettingsWindowClientRect();
    }

    if (!g_fullscreen) {
        style = WS_VISIBLE | (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX);
        AdjustWindowRect(&g_window_rect, style, FALSE);
        ghWindow = CreateWindowExA(0, "Wizardry 8", "Wizardry 8", style, g_window_rect.left,
                                   g_window_rect.top, g_window_rect.right - g_window_rect.left,
                                   g_window_rect.bottom - g_window_rect.top, NULL, NULL,
                                   g_app_instance, NULL);
    } else {
        style = WS_POPUP | WS_VISIBLE;
        ghWindow = CreateWindowExA(0, "Wizardry 8", "Wizardry 8", style, 0, 0,
                                   GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
                                   NULL, NULL, g_app_instance, NULL);
    }
    if (!ghWindow) {
        return 0;
    }
    SetFocus(ghWindow);
    return 1;
}

/* ---- What has the size of the canvas ----
   Made by three functions, at the start and again when the canvas changes while the game runs
   (ResizeCanvas): the memory surface the game draws into, the layer that shows it, and the two
   things that count in fractions of the canvas width (the square camera and the cursor's
   brush). The split into what depends on the device and what depends on the size of the output
   is that of Microsoft's Direct3D templates (CreateDeviceDependentResources and
   CreateWindowSizeDependentResources). */
static unsigned char CreateCanvasSurface(void);

/* Creates the 640x480 system-memory DirectDraw surface that SurRender uses as
   its color output.  Interface identities, flags and HRESULT semantics are
   from the published DirectDraw headers; only the orchestration is Wiz8 code. */
// FUNCTION: WIZ8 0x00426080
unsigned char InitializePrimaryDirectDrawSurface(void)
{
    HRESULT result;

    result = DirectDrawCreate(NULL, &g_direct_draw, NULL);
    if (result != DD_OK) {
        return 0;
    }
    result = g_direct_draw->QueryInterface(
        IID_IDirectDraw2,
        // reinterpret-ok: COM QueryInterface returns the interface through void**
        reinterpret_cast<void**>(&g_direct_draw2));
    if (result != DD_OK) {
        return 0;
    }
    result = g_direct_draw2->SetCooperativeLevel(NULL, DDSCL_NORMAL);
    if (result != DD_OK) {
        return 0;
    }
    return CreateCanvasSurface();
}

/* The second half of the original's function above. */
static unsigned char CreateCanvasSurface(void)
{
    DDSURFACEDESC description;
    HRESULT result;

    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    description.dwHeight = 480;
    description.dwWidth = g_canvas_w; /* wide canvas: W x 480 (retail 640) */
    description.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    description.ddpfPixelFormat.dwSize = sizeof(description.ddpfPixelFormat);
    description.ddpfPixelFormat.dwFlags = DDPF_RGB;
    description.ddpfPixelFormat.dwRGBBitCount = 16;
    description.ddpfPixelFormat.dwRBitMask = gusRedMask;
    description.ddpfPixelFormat.dwGBitMask = gusGreenMask;
    description.ddpfPixelFormat.dwBBitMask = gusBlueMask;

    result = g_direct_draw2->CreateSurface(&description, &g_primary_surface1, NULL);
    if (result != DD_OK) {
        return 0;
    }
    result = g_primary_surface1->QueryInterface(
        IID_IDirectDrawSurface2,
        // reinterpret-ok: COM QueryInterface returns the interface through void**
        reinterpret_cast<void**>(&g_primary_surface));
    if (result != DD_OK) {
        return 0;
    }

    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    memset(description.lpSurface, 0, description.lPitch * 480);
    /* Wide canvas: LineDraw users need the real pitch (retail hard-coded 0x500). */
    CanvasSetFrameBufferPitch(static_cast<unsigned int>(description.lPitch));
    DDUnlockSurface(g_primary_surface, NULL);
    CanvasNoteSideBarsCleared();
    return 1;
}

/* The counterpart of CreateCanvasSurface. */
static void ReleaseCanvasSurface(void)
{
    if (g_primary_surface != 0) {
        g_primary_surface->Release();
        g_primary_surface = 0;
    }
    if (g_primary_surface1 != 0) {
        g_primary_surface1->Release();
        g_primary_surface1 = 0;
    }
}

/* Mod: at the start, after the first open of the output. It may be another than the one the
   canvas was chosen for: the ini can name a full-screen size this monitor does not have, and
   OpenRendererWindow then goes over to borderless, the size of the monitor. The canvas follows
   it. Of all that has the size of the canvas only the memory surface exists by then. */
static bool MatchCanvasToFirstOutput(void)
{
    int width;
    int height;
    DisplayResolutionSetting(&width, &height);
    if (!g_fullscreen || !DisplayBorderlessEnabled() ||
        (width == g_screen_width && height == g_screen_height)) {
        return true;
    }
    g_screen_width = width;
    g_screen_height = height;
    const int old_canvas_w = g_canvas_w;
    CanvasSetForOutput(width, height);
    CanvasLogSize();
    if (g_canvas_w == old_canvas_w) {
        return true;
    }
    ReleaseCanvasSurface();
    return CreateCanvasSurface() != 0;
}

/* Mod: whether text starts with prefix, the letters A-Z compared without case. It stands in
   for _strnicmp(text, prefix, strlen(prefix)) == 0: code that runs in wiz8hy.dll must not
   call the C runtime's locale-dependent functions (see SameTextAscii in Canvas.cpp). */
static bool StartsWithAscii(const char* text, const char* prefix)
{
    for (; *prefix != '\0'; ++text, ++prefix) {
        char x = *text >= 'A' && *text <= 'Z' ? static_cast<char>(*text + 32) : *text;
        char y = *prefix >= 'A' && *prefix <= 'Z' ? static_cast<char>(*prefix + 32) : *prefix;
        if (x != y) {
            return false;
        }
    }
    return true;
}

/* Selects and starts the configured SurRender display driver, binds it to the
   top-level window, and retains the final 3DVideo.CFG line for the later sound
   manager.  Driver and API names come from the SR export table and retail
   strings; the file format is the five-line format emitted by 3DSetup.exe. */
// FUNCTION: WIZ8 0x00422240
unsigned char InitializeVideoDevice(void)
{
    FILE* config;
    char device[100] = "";
    char sound_provider[100] = "";
    char line[10] = "";
    char driver_name[100];
    char* newline;

    if (g_gerd) {
        return 1;
    }

    /* The path /VIDEOCFG sets (VideoSetConfigFile), 3DVideo.CFG by default: retail 0x004222CD
       pushes g_video_config_file for this fopen. */
    config = fopen(VideoGetConfigFile(), "r");
    if (config) {
        fgets(device, sizeof(device), config);
        newline = strchr(device, '\r');
        if (newline) {
            *newline = '\0';
        }
        newline = strchr(device, '\n');
        if (newline) {
            *newline = '\0';
        }
        fgets(line, sizeof(line), config);
        g_screen_width = atoi(line);
        fgets(line, sizeof(line), config);
        g_screen_height = atoi(line);
        fgets(line, sizeof(line), config);
        g_screen_depth = atoi(line);
        fgets(sound_provider, sizeof(sound_provider), config);
        newline = strchr(sound_provider, '\r');
        if (newline) {
            *newline = '\0';
        }
        newline = strchr(sound_provider, '\n');
        if (newline) {
            *newline = '\0';
        }
        fclose(config);
    }

    /* Mod: SetCurrentDirectoryA where the original calls _chdir. This function now runs in the
       patch's DLL, whose C runtime is not the one the game started with; the Windows call
       does the same change of folder without it. */
    SetCurrentDirectoryA("DLL");
    srInit();
    srConfig.set("DD_DIRECTX7", "DisablePrimaryHEL=1 DisableAttachedSecondaryDevices=1 "
                                "DisableDetachedSecondaryDevices=1 DisableNonDisplayDevices=1");
    srConfig.set("DD_DIRECTX6", "DisablePrimaryHEL=1 DisableAttachedSecondaryDevices=1 "
                                "DisableDetachedSecondaryDevices=1 DisableNonDisplayDevices=1");
    srStringTable devices;
    sprintf(driver_name, "srDD_%s", device);
    devices.addString(driver_name);
    g_gerd = srGERD::loadDevice(devices, 0);
    SetCurrentDirectoryA("..");
    if (!g_gerd) {
        /* Mod: the original's text sent the player to 3DSetup, which cannot help: the patch
           names its own driver in 3DVideo.CFG at every start (Canvas.cpp). SurRender does not
           tell why a driver did not start, so the text names the three reasons: the file is
           missing, it cannot be loaded, or it found no graphics device. */
        char text[640];
        _snprintf(text, sizeof(text),
                  "Video device cannot be started: the render driver Dll\\%s.dll is missing, "
                  "could not be loaded or found no graphics device it can use.\n\n"
                  "The widescreen patch draws the game through its own Direct3D 11 driver, "
                  "Dll\\srDD_D3D11.dll. If that file is missing, reinstall the patch. The driver "
                  "needs a graphics card of the Direct3D 10 class or newer and current graphics "
                  "drivers; its log, Dll\\srDD_D3D11.log, says what it found.",
                  driver_name);
        text[sizeof(text) - 1] = '\0';
        ShutdownWithErrorBox(text);
        return 0;
    }

    // reinterpret-ok: SurRender takes the window handle as an integer
    g_gerd->createContext(reinterpret_cast<w8_ulong_ptr>(ghWindow));
    OpenRendererWindow();
    srAssertSetFunc(AssertFailureHandler);
    /* Mod: the original compares with _strnicmp(sound_provider, "none", 4). */
    if (StartsWithAscii(sound_provider, "none")) {
        gfEnableStartup = FALSE;
    } else {
        Sound3DSetProvider(sound_provider);
    }
    InitializeVirtualFileImageImporters();
    return 1;
}

/* Applies the configured window style, asks SurRender for the matching display
   mode in fullscreen operation, and opens the renderer output window. */
// FUNCTION: WIZ8 0x00422800
unsigned char OpenRendererWindow(void)
{
    srGERD::e_error error;
    w8_long mode;
    LPSTR error_message;
    bool scaled = false;      /* Mod: the output was opened in a display mode */
    bool unsupported = false; /* Mod: the render driver gave no display mode for full screen */

    CanvasSetScaledOutputSize(0, 0); /* Mod: only a full-screen open sets it (NoteFullscreenOutput) */
    if (!g_fullscreen) {
        SetLastError(0);
        SetWindowLongA(ghWindow, GWL_STYLE,
                       WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_VISIBLE);
        GetLastError();
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            // reinterpret-ok: FORMAT_MESSAGE_ALLOCATE_BUFFER writes an LPSTR through this argument.
            0, GetLastError(), 0x400, reinterpret_cast<LPSTR>(&error_message), 0, 0);
        SetWindowPos(ghWindow, NULL, g_window_rect.left, g_window_rect.top,
                     g_window_rect.right - g_window_rect.left,
                     g_window_rect.bottom - g_window_rect.top, 0);
        error = g_gerd->openWindow();
    } else {
        SetLastError(0);
        SetWindowLongA(ghWindow, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        GetLastError();
        FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                FORMAT_MESSAGE_IGNORE_INSERTS,
            // reinterpret-ok: FORMAT_MESSAGE_ALLOCATE_BUFFER writes an LPSTR through this argument.
            0, GetLastError(), 0x400, reinterpret_cast<LPSTR>(&error_message), 0, 0);
        SetWindowPos(ghWindow, NULL, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                     GetSystemMetrics(SM_CYSCREEN), 0);
        if (DisplayBorderlessEnabled()) {
            /* Borderless: the same popup window at monitor size, but the output
               is opened with mode -1 - SurRender's windowed opener, sized to the
               client rectangle (= the monitor), no display mode asked for.
               The 3DVideo.CFG resolution never switches the monitor. */
            mode = -1;
        } else {
            /* Full screen, on Windows and under Wine alike: a display mode of the chosen
               size; the render driver shows it ("Mod: full screen" above). */
            mode = g_gerd->getDisplayMode(g_screen_width, g_screen_height, g_screen_depth);
            if (mode == -1) {
                /* Mod: the mode is not available (ini edited by hand, monitor changed) - do not
                   quit the game, open borderless for this launch instead (the canvas follows:
                   MatchCanvasToFirstOutput). From a window (the full-screen key) only this
                   output is borderless and the mode stays "window": the key leads back. */
                unsupported = true;
                if (DisplayModeSetting() == W8_DISPLAY_FULLSCREEN) {
                    DisplayForceMode(W8_DISPLAY_BORDERLESS);
                }
            }
        }
        SetEnvironmentVariableA("FX_GLIDE_NO_SPLASH", "1");
        error = g_gerd->openWindow(mode);
        scaled = error == 0 && mode != -1;
        if (unsupported && error != srGERD::ERROR_NO_CONTEXT) {
            /* Mod: the reason is logged after the open, because only the open tells a missing
               mode from a missing device context: without one (createContext failed)
               getDisplayMode finds no mode whatever the size, and the open returns
               ERROR_NO_CONTEXT. Then the mode is not what is wrong, and the box below is the
               message. */
            NoteUnsupportedFullscreen();
        }
    }
    if (error != 0) {
        /* Mod: the patch's render driver writes what failed to its log. */
        ShutdownWithErrorBox("Could not open video output device. See the log of the widescreen "
                             "patch's render driver, Dll\\srDD_D3D11.log.");
        return 0;
    }
    if (scaled) {
        NoteFullscreenOutput();
    } else {
        /* Mod: every open names its output in wiz8wide.log (a full-screen one has its own
           line, NoteFullscreenOutput), so the last such line tells where the picture is now,
           also after a switch in Options; the Linux bench's click640 reads it. */
        CanvasLogLine(g_fullscreen ? "[Display] output: borderless, no scaling"
                                   : "[Display] output: window, no scaling");
    }
    g_flush_pending = true;
    return 1;
}

// FUNCTION: WIZ8 0x00423390
IDirectDrawSurface2* BeginVideoPresentation(void)
{
    DDSURFACEDESC description;

    if (DisplayVideosOnCanvas()) {
        /* Mod: videos go through the canvas in every display mode (since 1.0.1;
           DisplayVideosOnCanvas() is always true): no exclusive mode, no 640x480
           switch, the renderer stays open. Without a target surface the Bink player
           writes each frame into the 2D canvas (LockPrimarySurface: the centered
           640x480 window) and invalidates its dirty rectangles; IntroScreenFrame then
           renders the frame like any other screen. W8BinkVideo's constructor clears
           m_target, so the player never sees a stale pointer. */
        return 0;
    }
    /* The original's exclusive-mode video path, kept as transcribed; unreachable since 1.0.1. */
    if (g_gerd != 0) {
        g_flush_pending = false;
        g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(1));
        g_gerd->deleteContext();
    }
    g_direct_draw2->SetCooperativeLevel(ghWindow, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (g_direct_draw2->SetDisplayMode(640, 480, 16, 0, 0) != DD_OK) {
        NoOp();
        return 0;
    }
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    description.dwFlags = DDSD_CAPS;
    description.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE;
    if (g_direct_draw2->CreateSurface(&description, &g_video_primary_surface1, 0) != DD_OK) {
        NoOp();
        return 0;
    }
    if (g_video_primary_surface1->QueryInterface(
            IID_IDirectDrawSurface2,
            // reinterpret-ok: COM QueryInterface returns the interface through void**
            reinterpret_cast<void**>(&g_video_primary_surface2)) != DD_OK) {
        NoOp();
        return 0;
    }
    return g_video_primary_surface2;
}

// FUNCTION: WIZ8 0x004234A0
unsigned char FinishVideoPresentation(void)
{
    if (DisplayVideosOnCanvas()) {
        /* Mod (videos on the canvas, see BeginVideoPresentation): nothing was torn
           down; just make the next screen redraw the whole canvas over the last video
           frame, and start its first frame on a black back buffer
           (s_clear_back_buffer_once). */
        InvalidateCanvas(0);
        s_clear_back_buffer_once = true;
        return 1;
    }
    /* The original's exclusive-mode path, unreachable since 1.0.1 (as above). */
    if (g_video_primary_surface1 != 0) {
        g_video_primary_surface1->Release();
        g_video_primary_surface1 = 0;
    }
    if (g_video_primary_surface2 != 0) {
        g_video_primary_surface2->Release();
        g_video_primary_surface2 = 0;
    }
    g_direct_draw2->SetCooperativeLevel(NULL, DDSCL_NORMAL);
    // reinterpret-ok: SurRender takes the window handle as an integer
    g_gerd->createContext(reinterpret_cast<w8_ulong_ptr>(ghWindow));
    return OpenRendererWindow();
}

/* WM_SIZE only rebuilds the SurRender output in windowed mode.  Full-screen
   startup receives the same Windows notification while the device already
   owns its configured 640x480 mode, so there is no resize operation to do. */
// FUNCTION: WIZ8 0x00422550
unsigned char VideoResizeWindow(void)
{
    if (g_fullscreen || !ghWindow || !g_gerd || !g_flush_pending) {
        return 0;
    }
    g_flush_pending = false;
    g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(1));
    if (g_gerd->openWindow() == srGERD::ERROR_WINDOW_OPEN_FAILED) {
        return 0;
    }
    SetRendererModePair();
    ResetTransientRenderScenes();
    g_flush_pending = true;
    return 1;
}

// FUNCTION: WIZ8 0x00422970
void VideoFullScreen(unsigned char enabled)
{
    if (DisplayBorderlessEnabled()) {
        /* Borderless: /WINDOW, the fullscreen toggle and "maximize" (WM_SIZE)
           keep the popup window; g_fullscreen stays 1 so the mouse code keeps
           using screen coordinates (window origin = monitor origin). */
        (void)enabled;
        g_fullscreen = 1;
        return;
    }
    g_fullscreen = enabled;
    if (ghWindow && g_gerd && g_flush_pending) {
        g_flush_pending = false;
        g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(1));
        OpenRendererWindow();
    }
}

// FUNCTION: WIZ8 0x00422f10
void ResetTransientRenderScenes(void)
{
    memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
    unsigned int active = g_active_page;
    g_page_full_redraw[active ^ 1] = 0;
    g_page_full_redraw[active] = 0;
    g_dirty_tile_count = 0;
    PurgeInactiveSceneInstances(g_scene_prerender0);
    PurgeInactiveSceneInstances(g_scene_overlay0);
    PurgeInactiveSceneInstances(g_scene_prerender1);
    PurgeInactiveSceneInstances(g_scene_overlay1);
    InvalidateCanvas(0); /* wide canvas: whole W x 480 */
}

/* Same dirty-block / transient-scene reset as ResetTransientRenderScenes, but
   the full-screen invalidate uses flag 1 (the all-bits redraw path). */
// FUNCTION: WIZ8 0x00423150
void ClearVideoDirtyBlocks(void)
{
    memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
    unsigned int active = g_active_page;
    g_page_full_redraw[active ^ 1] = 0;
    g_page_full_redraw[active] = 0;
    g_dirty_tile_count = 0;
    PurgeInactiveSceneInstances(g_scene_prerender0);
    PurgeInactiveSceneInstances(g_scene_overlay0);
    PurgeInactiveSceneInstances(g_scene_prerender1);
    PurgeInactiveSceneInstances(g_scene_overlay1);
    InvalidateCanvas(1); /* wide canvas: whole W x 480 */
}

// FUNCTION: WIZ8 0x004277e0
unsigned char VideoInspectorIsEnabled(void)
{
    return g_video_inspector_enabled;
}

// FUNCTION: WIZ8 0x00422050
void SuspendVideoManager(void)
{
    if (g_video_active) {
        PauseMainGameWorld();
        g_video_active = false;
        if (g_gerd) {
            g_flush_pending = false;
            g_gerd->closeWindow(static_cast<srGERD::e_closeHint>(0));
        }
        if (!g_fullscreen) {
            GetWindowRect(ghWindow, &g_window_rect);
        }
        ShowWindow(ghWindow, SW_MINIMIZE);
        FreeMouseCursor();
    }
}

// FUNCTION: WIZ8 0x004220b0
unsigned char RestoreVideoManager(void)
{
    if (g_video_active) {
        return 1;
    }
    if (gXStatus.world_update_blocked) {
        ResumeMainGameWorld();
    }
    if (ghWindow && g_gerd) {
        g_video_active = true;
        ShowWindow(ghWindow, SW_RESTORE);
        if (g_gerd->isWindowOpen() != 0 || OpenRendererWindow()) {
            OpenIcon(ghWindow);
            SetFocus(ghWindow);
            memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
            g_dirty_tile_count = 0;
            g_page_full_redraw[g_active_page ^ 1] = 0;
            g_page_full_redraw[g_active_page] = 0;
            PurgeInactiveSceneInstances(g_scene_prerender0);
            PurgeInactiveSceneInstances(g_scene_overlay0);
            PurgeInactiveSceneInstances(g_scene_prerender1);
            PurgeInactiveSceneInstances(g_scene_overlay1);
            InvalidateCanvas(0); /* wide canvas: whole W x 480 */
            SetRendererModePair();
        }
    }
    return 0;
}

/* Releases the lock the frame tick takes on the primary surface. The second
   argument is the locked pointer SGP's wrapper wants; the original passes null
   because it unlocks the whole surface. */
// FUNCTION: WIZ8 0x00421fb0
void UnlockPrimarySurface(void)
{
    DDUnlockSurface(g_primary_surface, NULL);
}

/* The mode the engine falls back to: 640x480 at 16bpp, reported height first.
   Nothing here reads a configuration - the three constants are inline. */
// FUNCTION: WIZ8 0x00422af0
void GetCurrentVideoSettings(unsigned short* height, unsigned short* width, unsigned char* depth)
{
    *height = 0x1e0;
    *width = 0x280;
    *depth = 0x10;
}

/* Clears the primary surface. The dword count the original computes - the pitch
   times fifteen, masked, shifted left three - is VC6's inline memset over
   pitch times 480 bytes, which is why the byte-remainder loop that follows it
   runs zero times: the length is always a multiple of four. */
// FUNCTION: WIZ8 0x00421ff0
unsigned char ClearPrimarySurface(void)
{
    DDSURFACEDESC description;

    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    memset(description.lpSurface, 0, description.lPitch * 480);
    DDUnlockSurface(g_primary_surface, NULL);
    CanvasNoteSideBarsCleared(); /* mod: stone wings wiped */
    return 1;
}

void UpdateRenderElapsedTime(void);

/* Saturate the three components of a renderer colour in place and return it.
   The reviewed body performs these three scalar saturations in order. */
// FUNCTION: WIZ8 0x004299b0
srVector3T<float>* __fastcall SaturateColor(srVector3T<float>* color)
{
    if (color->x <= 0.0f)
        color->x = 0.0f;
    else if (color->x >= 1.0f)
        color->x = 1.0f;
    if (color->y <= 0.0f)
        color->y = 0.0f;
    else if (color->y >= 1.0f)
        color->y = 1.0f;
    if (color->z <= 0.0f)
        color->z = 0.0f;
    else if (color->z >= 1.0f)
        color->z = 1.0f;
    return color;
}

/* Render one scene into either the full output or a logical 640x480 viewport.
   Scene fog follows the current world's static scene for ordinary overlays;
   the world passes retain their own fog by selecting preserve_fog. */
#ifdef WIZ8_RUNTIME_TESTS
static RuntimeWorldRenderData ObserveWorldRenderState();
#endif

// FUNCTION: WIZ8 0x00427850
void RenderScene(srScene* scene, srCamera* camera, const int* viewport, bool preserve_fog)
{
    w8_ulong width = g_gerd->getWidth();
    w8_ulong height = g_gerd->getHeight();

    if (scene == 0 || scene->getChildCount() == 0) {
        return;
    }
    /* Wide canvas: (x + ox) * width / W; the world and sky passes (&g_viewport) span the whole
       canvas width while Hor+ is in effect. Without a viewport: the whole canvas, which is the
       whole output but for black bars. */
    const SceneWindow window =
        viewport != 0 ? MapRectToOutput(viewport[0], viewport[1], viewport[2], viewport[3],
                                        viewport == &g_viewport.left && IsWorldViewWidened())
                      : MapRectToOutput(0, 0, W8_GAME_W, W8_GAME_H, true);
    const bool in_window = viewport != 0 || window.width != width || window.height != height;
    if (in_window) {
        g_gerd->setViewPort(window.left, window.top, window.width, window.height);
        g_gerd->setScissor(window.left, window.top, window.width, window.height);
    }
    /* The camera shows the part of its plane that is in sight, for this pass only: the game reads
       the whole plane (picking, sprites, visibility). */
    const bool cut = window.from > 0.0 || window.to < 1.0;
    srCamera::Rect whole_plane;
    double plane_depth = 1.0;
    if (cut) {
        camera->getViewPlane(whole_plane, plane_depth);
        srCamera::Rect plane = whole_plane;
        plane.left = whole_plane.left + (whole_plane.right - whole_plane.left) * window.from;
        plane.right = whole_plane.left + (whole_plane.right - whole_plane.left) * window.to;
        camera->setViewPlane(plane, plane_depth);
    }
    if (viewport != 0) {
#ifdef WIZ8_RUNTIME_TESTS
        if (g_world != 0 && scene == g_world->static_scene) {
            RuntimeWorldRenderData data = ObserveWorldRenderState();
            data.applied_viewport[0] = window.left;
            data.applied_viewport[1] = window.top;
            data.applied_viewport[2] = window.width;
            data.applied_viewport[3] = window.height;
            RuntimeObserveWorld(RUNTIME_WORLD_VIEWPORT_APPLIED, data);
        }
#endif
    }
    if (!preserve_fog) {
        srVector3T<float> fog;
        if (g_world == 0) {
            fog.SetZero();
        } else {
            g_world->static_scene->getFogColor(fog);
            SaturateColor(&fog);
        }
        scene->setFogColor(fog);
    }
    scene->render(*g_gerd, camera);
    g_gerd->flushRenderers();
    if (cut) {
        camera->setViewPlane(whole_plane, plane_depth);
    }
    if (in_window) {
        g_gerd->setViewPort(0, 0, width, height);
        g_gerd->setScissor(0, 0, width, height);
    }
}

#ifdef WIZ8_RUNTIME_TESTS
static RuntimeWorldRenderData ObserveWorldRenderState()
{
    RuntimeWorldRenderData data;
    memset(&data, 0, sizeof(data));
    data.level = g_status.current_level;
    data.flags = (g_world_render_enabled ? 1UL : 0UL) | (g_world_blacked_out ? 2UL : 0UL) |
                 (g_video_active ? 4UL : 0UL) | (g_monster_shadow_updates_enabled ? 8UL : 0UL) |
                 (g_render_mesh_sky ? 16UL : 0UL) | (g_world_pick_enabled ? 32UL : 0UL);
    data.scene_children = g_world->static_scene->getChildCount();
    if (g_world->octree != 0 && g_world->psrMeshes != 0) {
        for (w8_ulong index = 0; index < g_world->octree->m_meshCount; ++index) {
            srModelInstance* instance = g_world->psrMeshes[index];
            if (instance != 0 && !instance->testFlag(srNode::FLAG_DISABLE)) {
                ++data.visible_meshes;
            }
        }
    }
    data.viewport[0] = g_viewport.left;
    data.viewport[1] = g_viewport.top;
    data.viewport[2] = g_viewport.right;
    data.viewport[3] = g_viewport.bottom;
    data.renderer_size[0] = g_gerd->getWidth();
    data.renderer_size[1] = g_gerd->getHeight();
    srGERD::Statistics statistics;
    g_gerd->getStatistics(statistics);
    data.draw_calls = statistics.draw_calls;
    srVector3T<float> camera;
    GetCameraPosition(&camera);
    data.camera[0] = camera.x;
    data.camera[1] = camera.y;
    data.camera[2] = camera.z;
    return data;
}
#endif

/* The central renderer frame transaction. It owns the page flip, every scene
   pass, optional world picking, transient-node retirement, and frame timing;
   callers do not reproduce any subset of that lifecycle. */
// FUNCTION: WIZ8 0x00426790
void RenderFrame(void)
{
    EnvironmentColour clear_color;
    srVector3T<float> saved_world_position;
    srVector3T<float> shifted_world_position;
    unsigned int next_page;
    w8_ulong now;
    float elapsed;
    float frames_per_second;
    srScene* first_page;
    srScene* second_page;
    srScene* retire_prerender;
    srScene* retire_overlay;

    clear_color.SetZero();
    SaturateColor(&clear_color);
    if (!g_video_active) {
        return;
    }

    if (g_trigger_action_active && GetWorld() != 0) {
        GetCameraPosition(&saved_world_position);
        shifted_world_position = saved_world_position + g_trigger_action_scene_offset;
        /* Experimental (experimental.h, FrameRateFix): shake around the point between the
           last two movement steps (below), not the last step */
        float shake_point[3] = {saved_world_position.x, saved_world_position.y, saved_world_position.z};
        float shake_draw[3];
        if (FixedTickRenderPoint(shake_point, shake_draw)) {
            shifted_world_position.Set(shake_draw[0] + g_trigger_action_scene_offset.x,
                                       shake_draw[1] + g_trigger_action_scene_offset.y,
                                       shake_draw[2] + g_trigger_action_scene_offset.z);
        }
        SetWorldScenePosition(GetWorld(), &shifted_world_position);
    }
    /* Experimental (experimental.h, FrameRateFix): the party moves in fixed steps; draw the
       world (and pick) from between the last two, the camera goes back after the frame. */
    srVector3T<double> fixed_tick_location;
    bool fixed_tick_drawn = false;
    if (g_world != 0 && g_world->camera != 0 && !g_trigger_action_active) {
        fixed_tick_location = g_world->camera->getLocation();
        float camera_point[3] = {static_cast<float>(fixed_tick_location.x),
                                 static_cast<float>(fixed_tick_location.y),
                                 static_cast<float>(fixed_tick_location.z)};
        float draw_point[3];
        if (FixedTickRenderPoint(camera_point, draw_point)) {
            srVector3T<double> draw_location(draw_point[0], draw_point[1], draw_point[2]);
            g_world->camera->setLocation(draw_location);
            if (g_world->camera_light != 0) {
                static_cast<srNode*>(g_world->camera_light)->setLocation(draw_location);
            }
            fixed_tick_drawn = true;
        }
    }
    if (g_world != 0) {
        if (!IsSkyEnabled()) {
            GetWorldLightValue(g_world, &clear_color);
        } else {
            clear_color.SetSaturated(g_world->static_scene->getFogColor());
        }
    }

    g_gerd->setClearColor(clear_color.x, clear_color.y, clear_color.z, 1.0f);
    SyncSystemCursor();
    RenderFastHelp();
    UpdateRegionHelp();
    /* Mod (wide canvas): the stone wings darken and brighten with the character screen's
       window (wide_art.h), before the changed cells go to the texture. */
    UpdateWideSideWingsShade();
    FlushDirtyTiles();
    if (g_gerd != 0) {
        g_gerd->resetStatistics();
    }
    srCore.getStatisticsManager()->reset();
    g_gerd->beginFrame();
#ifdef WIZ8_RUNTIME_TESTS
    RuntimeObserve(RUNTIME_FRAME_BEGIN, g_fps_frame_count, g_current_screen_state.id,
                   g_video_active);
#endif
    ClearCanvasSideBars(clear_color); /* wide canvas: black bars outside the 640 window */
    UpdateRenderElapsedTime();

    if (!g_monster_shadow_updates_enabled) {
        if (g_world_blacked_out) {
            goto clear_viewport;
        }
    } else if (g_world_blacked_out || !g_render_mesh_sky || g_secondary_world == 0) {
    clear_viewport: {
        w8_ulong height = g_gerd->getHeight();
        w8_ulong width = g_gerd->getWidth();
        /* Wide canvas: the world area as RenderScene draws it (full canvas
           width under Hor+), so the widened rows get the fog clear too. */
        const SceneWindow window = WorldWindow();
        g_gerd->setScissor(window.left, window.top, window.width, window.height);
        g_gerd->clear(srFlags<srGERD::e_buffer>(srGERD::BUFFER_COLOR | srGERD::BUFFER_DEPTH));
        g_gerd->setScissor(0, 0, width, height);
    }
    }

    first_page = g_active_page ? g_scene_prerender0 : g_scene_prerender1;
    second_page = g_active_page ? g_scene_prerender1 : g_scene_prerender0;
    RenderScene(first_page, g_overlay_camera, 0, false);
    RenderScene(second_page, g_overlay_camera, 0, false);
    g_gerd->setTextureReduction(g_resident_texture_policy);

    if (g_render_mesh_sky && g_secondary_world != 0 && g_monster_shadow_updates_enabled) {
        RenderScene(g_secondary_world->static_scene, g_secondary_world->camera, &g_viewport.left,
                    false);
    }
    if (g_world != 0 && g_world_render_enabled) {
        /* Mod (Unlimited view distance, canvas.h): far plane and fog from the camera's place */
        WorldUpdateUnlimitedViewDistance(g_world);
#ifdef WIZ8_RUNTIME_TESTS
        RuntimeWorldRenderData world_observation = ObserveWorldRenderState();
        RuntimeObserveWorld(RUNTIME_WORLD_RENDER_BEGIN, world_observation);
#endif
        g_gerd->setTextureReduction(g_resident_texture_policy);
        if (!g_world_pick_enabled ||
            IsHudOverView(g_cursor_hotspot_x + g_cursor_width,
                          g_cursor_hotspot_y + g_cursor_height) || /* mod: a narrower HUD */
            g_cursor_hotspot_x + g_cursor_width < g_viewport.left ||
            g_cursor_hotspot_y + g_cursor_height < g_viewport.top ||
            g_viewport.right < g_cursor_hotspot_x + g_cursor_width ||
            g_viewport.bottom < g_cursor_hotspot_y + g_cursor_height) {
            RenderScene(g_world->static_scene, g_world->camera, &g_viewport.left, true);
        } else {
            int half_width = (g_viewport.right - g_viewport.left) / 2;
            int half_height = (g_viewport.bottom - g_viewport.top) / 2;
            srGERD::Pick pick;
            pick.position.x = (g_cursor_hotspot_x - half_width - g_viewport.left + g_cursor_width) /
                              static_cast<float>(half_width);
            if (IsWorldViewWidened()) {
                /* Wide canvas Hor+: -1..1 now spans the whole canvas, which is
                   640-space -ox .. 640+ox (same math as our DLL's PickThunk). */
                double left_edge = -g_canvas_ox;
                double right_edge = 640 + g_canvas_ox;
                double cursor_x = g_cursor_hotspot_x + g_cursor_width;
                pick.position.x = static_cast<float>(
                    2.0 * (cursor_x - left_edge) / (right_edge - left_edge) - 1.0);
            }
            const SceneWindow window = WorldWindow();
            if (window.from > 0.0 || window.to < 1.0) {
                /* RenderScene draws only this part of the plane over -1..1 */
                const double across = (pick.position.x + 1.0) / 2;
                pick.position.x = static_cast<float>(
                    2.0 * (across - window.from) / (window.to - window.from) - 1.0);
            }
            pick.position.y = -static_cast<float>(g_cursor_hotspot_y - half_height -
                                                  g_viewport.top + g_cursor_height) /
                              half_height;
            pick.position.z = 1.0f;
            pick.selected_model = 0;
            pick.triangle_index = 0;
            g_gerd->setPickKey(0);
            g_gerd->pushPick(pick);
            RenderScene(g_world->static_scene, g_world->camera, &g_viewport.left, true);
            g_gerd->popPick(pick);
            SetPickedModelInstance(pick.selected_model);
            ResolvePickedProp(g_world);
        }
#ifdef WIZ8_RUNTIME_TESTS
        RuntimeObserveWorld(RUNTIME_WORLD_RENDER_END, ObserveWorldRenderState());
#endif
    }
    ClearBehindHud(clear_color); /* mod: a HUD narrower than the canvas */

    g_gerd->setTextureReduction(0);
#ifdef WIZ8_RUNTIME_TESTS
    if (getenv("WIZ8_RUNTIME_HIDE_OVERLAY") == 0)
#endif
        if (g_overlay_scenes_enabled) {
            const int* overlay_viewport = g_overlay_viewport;
            if (!g_fullscreen_scene_last) {
                RenderScene(g_scene_fullscreen, g_overlay_camera, overlay_viewport, false);
            }
            RenderScene(g_scene_overlay0, g_overlay_camera, 0, false);
            RenderScene(g_scene_user, g_overlay_camera, 0, false);
            RenderScene(g_scene_square, g_square_camera, overlay_viewport, false);
            if (g_fullscreen_scene_last) {
                RenderScene(g_scene_fullscreen, g_overlay_camera, overlay_viewport, false);
            }
            if (g_cursor_scene_enabled) {
                RenderScene(g_cursor_scene, g_overlay_camera, 0, false);
            }
        }
    g_gerd->endFrame();
#ifdef WIZ8_RUNTIME_TESTS
    RuntimeObserve(RUNTIME_FRAME_SUBMITTED, g_fps_frame_count, g_current_screen_state.id, 0);
#endif
    if (fixed_tick_drawn) { /* Experimental: the game logic sees the camera where the steps put it */
        g_world->camera->setLocation(fixed_tick_location);
        if (g_world->camera_light != 0) {
            static_cast<srNode*>(g_world->camera_light)->setLocation(fixed_tick_location);
        }
    }

    W8DiffPortPoll(); /* mod: comparison rig against the original, see w8diff_port.h */
    if (CanvasTakeScreenshotRequest()) { /* mod: automated tests, see canvas.h */
        g_screenshot_pending = true;
    }
    if (g_screenshot_pending) {
        SaveJpegScreenshot();
        g_screenshot_pending = false;
    }
    if (g_auto_capture) {
        now = GetTickCount();
        if (now < g_last_capture_tick || g_last_capture_tick + g_frame_reset_interval < now) {
            g_screenshot_pending = true;
            g_last_capture_tick = now;
        }
    }

    next_page = g_active_page ^ 1;
    g_active_page = next_page;
    g_overlay_page_counters[next_page] = 0;
    g_page_full_redraw[next_page] = 0;
    ++g_fps_frame_count;
    FrameRateCountFrame(); /* Experimental (experimental.h, FrameRateFix) */
    retire_prerender = next_page ? g_scene_prerender1 : g_scene_prerender0;
    retire_overlay = next_page ? g_scene_overlay1 : g_scene_overlay0;
    PurgeInactiveSceneInstances(retire_prerender);
    PurgeInactiveSceneInstances(retire_overlay);

    now = GetTickCount();
    elapsed = static_cast<float>(now - g_fps_window_tick);
    frames_per_second = g_fps_frame_count / elapsed * 1000.0f;
    if (g_fps_frame_count > 50) {
        g_fps_window_tick = GetTickCount();
        g_fps_frame_count = 0;
    }
    g_seconds_per_frame = 1.0f / frames_per_second;
    g_frames_per_second = frames_per_second;
    CanvasCountFrame();     /* mod: [Debug] LogFps=1 */
    CanvasLimitFrameRate(); /* mod: [Display] MaxFps, see canvas.h */

    if (g_trigger_action_active && GetWorld() != 0) {
        SetWorldScenePosition(GetWorld(), &saved_world_position);
    }
}

/* Render the world into the locked frame buffer and copy the pixels onto a
   caller-owned color surface. The secondary render device (the second Voodoo
   board) takes over when present; `rect` selects a logical 640x480 viewport,
   otherwise the stored game viewport globals apply. SaveGame uses it for the
   SHOT screenshot; the automap uses it for its backdrop. */
/* space_w/space_ox: what the whole output stands for - retail's 640 (0), or
   the wide canvas W (ox) for the wide automap, whose rect is game space
   reaching -ox .. 640+ox and whose target is a W x 480 canvas-space surface. */
static unsigned char RenderWorldToSurfaceMapped(srColorSurface* target, W8ScreenRect* rect,
                                                bool render_secondary, int space_w, int space_ox)
{
    srGERD* gerd = g_secondary_gerd;
    EnvironmentColour clear_color;
    if (gerd == 0) {
        gerd = g_gerd;
    }
    gerd->beginFrame();
    gerd->setTextureReduction(g_resident_texture_policy);
    gerd->setScissor(0, 0, gerd->getWidth(), gerd->getHeight());
    if (rect != 0) {
        gerd->setViewPort((rect->left + space_ox) * gerd->getWidth() / space_w,
                          rect->top * gerd->getHeight() / 480,
                          (rect->right - rect->left) * gerd->getWidth() / space_w,
                          (rect->bottom - rect->top) * gerd->getHeight() / 480);
    } else {
        gerd->setViewPort(g_viewport.left * gerd->getWidth() / 640,
                          g_viewport.top * gerd->getHeight() / 480,
                          (g_viewport.right - g_viewport.left) * gerd->getWidth() / 640,
                          (g_viewport.bottom - g_viewport.top) * gerd->getHeight() / 480);
    }
    if (IsFogEnabled()) {
        GetLightDirection(&clear_color);
    } else {
        GetWorldLightValue(g_world, &clear_color);
    }
    gerd->setClearColor(clear_color.x, clear_color.y, clear_color.z, 1.0f);
    if (g_inverted_depth_render) {
        gerd->setClearDepth(0.0);
    }
    gerd->clear(srFlags<srGERD::e_buffer>(srGERD::BUFFER_COLOR | srGERD::BUFFER_DEPTH));
    /* Wide canvas: this capture keeps retail's 640-based mapping (the whole
       output, then the whole buffer is copied: save thumbnails stay the same
       80x60 picture). A Hor+ widened plane would squash it, so the cameras
       still holding our widened plane get the game's plane for the capture.
       The automap installs its own plane first and is left untouched. */
    srCamera* narrowed[2] = {0, 0};
    srCamera::Rect saved_plane[2];
    double saved_depth[2];
    /* Layout A (main game HUD at the canvas edges): the plane belongs to the
       viewport widened by ox on both sides; the capture gets the plane of the
       retail rectangle instead, so thumbnails look as before. */
    const srCamera::Rect* wide_plane = &g_hor_plus_wide;
    const srCamera::Rect* narrow_plane = &g_hor_plus_plane;
    bool narrow_capture = IsWorldViewWidened();
    if (!narrow_capture && g_layout_plane_valid && g_world != 0 &&
        g_world->camera == g_layout_plane_camera) {
        wide_plane = &g_layout_wide_plane;
        narrow_plane = &g_layout_retail_plane;
        narrow_capture = true;
    }
    if (narrow_capture) {
        srCamera* cameras[2];
        cameras[0] = g_world->camera;
        cameras[1] = g_secondary_world != 0 ? g_secondary_world->camera : 0;
        for (int index = 0; index < 2; ++index) {
            if (cameras[index] == 0) {
                continue;
            }
            cameras[index]->getViewPlane(saved_plane[index], saved_depth[index]);
            if (saved_plane[index].left == wide_plane->left &&
                saved_plane[index].right == wide_plane->right &&
                saved_plane[index].top == wide_plane->top &&
                saved_plane[index].bottom == wide_plane->bottom) {
                cameras[index]->setViewPlane(*narrow_plane, saved_depth[index]);
                narrowed[index] = cameras[index];
            }
        }
    }
    if (render_secondary && g_render_mesh_sky && g_secondary_world != 0) {
        g_secondary_world->static_scene->render(*gerd, g_secondary_world->camera);
    }
    g_world->static_scene->render(*gerd, g_world->camera);
    for (int index = 0; index < 2; ++index) {
        if (narrowed[index] != 0) {
            narrowed[index]->setViewPlane(saved_plane[index], saved_depth[index]);
        }
    }
    gerd->endFrame();
    if (g_inverted_depth_render) {
        gerd->setClearDepth(1.0);
    }
    gerd->flushRenderers();
    gerd->setTextureReduction(0);
    if (rect != 0) {
        gerd->setViewPort(0, 0, gerd->getWidth(), gerd->getHeight());
    }
    srColorSurfaceIFace* buffer = gerd->lockBuffer();
    if (buffer != 0) {
        target->setFilter(&srBoxFilter);
        target->copy(*buffer);
        gerd->unlockBuffer();
        return 1;
    }
    return 0;
}

// FUNCTION: WIZ8 0x00426f80
unsigned char RenderWorldToSurface(srColorSurface* target, W8ScreenRect* rect,
                                   bool render_secondary)
{
    return RenderWorldToSurfaceMapped(target, rect, render_secondary, 640, 0);
}

unsigned char RenderWorldToCanvasSurface(srColorSurface* target, W8ScreenRect* rect)
{
    return RenderWorldToSurfaceMapped(target, rect, false, g_canvas_w, g_canvas_ox);
}

// FUNCTION: WIZ8 0x00427440
void InvalidateRendererTextureCache(void)
{
    if (g_gerd != 0) {
        g_gerd->invalidateTextureCache();
    }
}

/* The renderer and both static scenes take the light direction as their fog
   colour. The renderer is flushed before the new colour lands. */
// FUNCTION: WIZ8 0x00427380
void PublishLightDirection(const EnvironmentColour* direction)
{
    if (g_gerd != 0) {
        g_gerd->flush();
        g_gerd->setFogColor(*direction);
    }
    if (g_world != 0) {
        g_world->static_scene->setFogColor(*direction);
    }
    if (g_secondary_world != 0) {
        g_secondary_world->static_scene->setFogColor(*direction);
    }
}

// FUNCTION: WIZ8 0x00427230
void SetRendererAutoFlipEnabled(bool enabled)
{
    if (g_gerd != 0) {
        if ((!enabled && g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP)) ||
            (enabled && !g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP))) {
            g_gerd->toggle(srGERD::ENABLE_AUTO_FLIP);
        }
    }
}

/* The static scene's fog colour clamped into 0..1 for the caller; an empty
   world reports black. */
// FUNCTION: WIZ8 0x00427290
void GetWorldColour(EnvironmentColour* colour)
{
    if (g_world != 0) {
        const srVector3T<float> fog = g_world->static_scene->getFogColor();
        colour->SetSaturated(fog);
        return;
    }
    colour->SetZero();
}

// FUNCTION: WIZ8 0x00428e20
int GetUsedPageFileBytes(void)
{
    MEMORYSTATUS status;
    memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    return status.dwTotalPageFile - status.dwAvailPageFile;
}

// FUNCTION: WIZ8 0x00427260
bool RendererBufferIsLockable(void)
{
    srColorSurfaceIFace* surface = g_gerd->lockBuffer();
    if (surface != 0) {
        g_gerd->unlockBuffer();
        return true;
    }
    return false;
}

// FUNCTION: WIZ8 0x00427830
void SetWorldModelPickingEnabled(bool enabled)
{
    g_world_pick_enabled = enabled;
    if (!enabled) {
        SetPickedModelInstance(0);
    }
}

/* Mouse cursor scene and rendering. */

// FUNCTION: WIZ8 0x00424EB0
srModelInstance* MakePolygonBrush(srNode* parent, srColorSurfaceIFace* surface, double width,
                                  double height, float mapping_x, float mapping_y,
                                  float mapping_width, float mapping_height, unsigned char overlay)
{
    srMeshModel* model;
    srTextureMap* texture;
    stModelInstance2D* instance;
    srVector3T<float> scale;
    srShader shader;

    model = SR_NEW(srMeshModel)(0L, 0L);
    if (!model) {
        return 0;
    }
    model->autoRelease();
    model->setName("Video2DMakePolygonBrush");

    g_modeler->createGrid(1, 1);
    srModeler::MappingInfo mapping(srModeler::AXIS_X, srModeler::AXIS_Y, mapping_width,
                                   mapping_height, mapping_x, mapping_y);
    g_modeler->planarMap(0, 0, mapping);
    scale.Set(static_cast<float>(width), static_cast<float>(height), 1.0f);
    g_modeler->scale(scale);
    g_modeler->convert(*model, 1);
    g_modeler->discard();

    shader.value = overlay ? g_surface_alpha_blend_shader_bits : g_surface_opaque_shader_bits;
    if (!surface) {
        shader.value &= ~srShader::MASK_TEXTURING;
    } else {
        texture = SR_NEW(srTextureMap)(static_cast<srColorSurfaceIFace*>(0));
        texture->autoRelease();
        texture->setName("Video2DMakePolygonBrush");
        texture->setSurfacePtr(surface);
        texture->setCorrection(srTextureIFace::CORRECTION_FASTEST);
        texture->setMagFilter(srTextureIFace::FILTER_BEST);
        texture->setMinFilter(srTextureIFace::FILTER_BEST);
        texture->setMipmap(srTextureIFace::MIPMAP_NONE);
        texture->setWrapS(srTextureIFace::WRAP_CLAMP);
        texture->setWrapT(srTextureIFace::WRAP_CLAMP);
        model->setMaterial(g_blit_material, 0, srMeshModel::SIDE_FRONT);
        model->setTexture(texture, 0, 0);
        texture->enableHint(overlay ? srTextureIFace::HINT_ONE_BIT_ALPHA
                                    : srTextureIFace::HINT_NO_ALPHA);
        texture->enableHint(srTextureIFace::HINT_NO_MIPMAPS);
    }
    model->setShader(shader, 0);

    instance = new stModelInstance2D(parent);
    instance->setName("Video2DMakePolygonBrush");
    instance->SetModel(model);
    /* Wide canvas: width is a fraction of the canvas width W (retail 640). */
    instance->configure2D(static_cast<unsigned short>(width * g_canvas_w),
                          static_cast<unsigned short>(height * 480.0));
    return instance;
}

// FUNCTION: WIZ8 0x00425190
stModelInstance2D* CreateSpriteFromTexture(srTextureIFace* texture, double width, double height,
                                           bool keep_aspect, bool overlay)
{
    srShader shader;
    srVector3T<float> scale;
    int w = static_cast<int>(width * g_canvas_w); /* wide canvas: fraction of W */
    int h = static_cast<int>(height * 480.0);

    srMeshModel* model = SR_NEW(srMeshModel)(0L, 0L);
    if (!model) {
        return 0;
    }
    model->autoRelease();
    model->setName("Video2DMakePolygonBrush");

    float step = g_surface_scale * (g_float_one / w);
    g_modeler->createGrid(1, 1);
    srModeler::MappingInfo mapping(srModeler::AXIS_X, srModeler::AXIS_Y,
                                   g_float_one - (step + step), g_float_one - (step + step), step,
                                   step);
    g_modeler->planarMap(0, 0, mapping);
    scale.Set(static_cast<float>(width), static_cast<float>(height), 1.0f);
    g_modeler->scale(scale);
    g_modeler->convert(*model, 1);
    g_modeler->discard();

    shader.value = keep_aspect ? g_surface_alpha_blend_shader_bits : g_surface_opaque_shader_bits;
    if (!texture) {
        shader.value &= ~srShader::MASK_TEXTURING;
    } else {
        model->setMaterial(g_blit_material, 0, srMeshModel::SIDE_FRONT);
        model->setTexture(texture, 0, 0);
    }
    model->setShader(shader, 0);

    stModelInstance2D* instance = new stModelInstance2D(0);
    if (instance) {
        instance->render_state.width = static_cast<unsigned short>(w);
        instance->render_state.height = static_cast<unsigned short>(h);
        instance->setName("Video2DMakePolygonBrush");
        instance->SetModel(model);
        if (overlay) {
            instance->overlay_scene_flag |= 1;
        }
    }
    return instance;
}

// FUNCTION: WIZ8 0x00484A40
/* Port fix (2026-10-12): x, y are signed 32-bit, as in the original
   (a negative offset of a large automap marker image is clipped instead of
   turning into 65532). */
BOOLEAN BlitVideoObjectToColorSurface(UINT32 video_object, UINT16 region,
                                      srColorSurface* destination, INT32 x, INT32 y)
{
    HVOBJECT object;
    ETRLEObject properties;

    if (!GetVideoObject(&object, video_object)) {
        return FALSE;
    }
    if (!GetVideoObjectETRLEProperties(object, &properties, region)) {
        return FALSE;
    }
    BltVideoObjectToBuffer(static_cast<UINT16*>(destination->getDataPtr()), destination->getPitch(),
                           object, region, x, y, VO_BLT_SRCTRANSPARENCY, 0);
    return TRUE;
}

/* Same blit as BlitVideoObjectToColorSurface with an already-resolved handle.
   Returns TRUE whenever the ETRLE properties lookup succeeds; the buffer blit
   result is not forwarded. */
// FUNCTION: WIZ8 0x00484AC0
BOOLEAN BlitHVObjectToColorSurface(HVOBJECT object, UINT16 region, srColorSurface* destination,
                                   int x, int y)
{
    ETRLEObject properties;

    if (!GetVideoObjectETRLEProperties(object, &properties, region)) {
        return FALSE;
    }
    BltVideoObjectToBuffer(static_cast<UINT16*>(destination->getDataPtr()), destination->getPitch(),
                           object, region, x, y, VO_BLT_SRCTRANSPARENCY, 0);
    return TRUE;
}

/* Wide canvas: (x, y) is a canvas point (the cursor image corner); converted
   to the OS cursor position by SetSystemCursorToCanvas. */
static void MoveSystemCursor(int x, int y)
{
    SetSystemCursorToCanvas(x, y);
}

/* The cursor's brush over g_mouse_surface (extent x extent pixels), which keeps its picture:
   the second half of the original's function below, also used when the canvas gets another
   width, of which the brush is a fraction. */
static void MakeCursorBrush(int extent, const char* name)
{
    g_cursor_node->release();
    g_cursor_texture->release();
    const float mapping_scale = g_surface_scale / extent;
    /* Wide canvas: brush width as a fraction of W; position in canvas pixels. */
    g_cursor_node =
        MakePolygonBrush(g_cursor_scene, g_mouse_surface, extent / static_cast<double>(g_canvas_w),
                         extent / 480.0, mapping_scale, mapping_scale, 1.0f, 1.0f, 1);
    g_cursor_node->setName(name);
    PositionMouseCursor(g_cursor_canvas_x, g_cursor_canvas_y, false);
    g_cursor_model = static_cast<srMeshModel*>(g_cursor_node->getModel());
    g_cursor_model->enable(srMeshModel::CONTROL_SORTED_RENDERING);
    g_cursor_model->setSortBias(-100000.0f);
    g_cursor_model->setName("Mouse Cursor Mesh");
    g_cursor_texture = static_cast<srTexture*>(g_cursor_model->getTexture(0, 0));
    g_cursor_texture->setWrapS(srTextureIFace::WRAP_CLAMP);
    g_cursor_texture->setWrapT(srTextureIFace::WRAP_CLAMP);
    g_cursor_texture->addReference();
}

// FUNCTION: WIZ8 0x00427c90
BOOLEAN ResizeMouseCursorSurface(int width, int height)
{
    int extent;

    if (g_cursor_image_width == width && g_cursor_image_height == height) {
        return TRUE;
    }
    extent = width > height ? width : height;
    if (extent <= 16)
        extent = 16;
    else if (extent <= 32)
        extent = 32;
    else if (extent <= 64)
        extent = 64;
    else if (extent <= 128)
        extent = 128;
    else if (extent <= 256)
        extent = 256;
    else
        extent = -1;
    if (!g_mouse_surface->resize(extent, extent)) {
        return FALSE;
    }
    MakeCursorBrush(extent, "MouseResize");
    return TRUE;
}

/* Move the OS/system cursor when the hotspot changes, then resync the rendered
   cursor. */
// FUNCTION: WIZ8 0x00427f00
void SetMouseCursorHotspot(short hotspot_x, short hotspot_y)
{
    int x;
    int y;

    if (g_cursor_hotspot_x != hotspot_x || g_cursor_hotspot_y != hotspot_y) {
        /* Wide canvas: keep the click point fixed in canvas pixels. */
        x = g_cursor_canvas_x - hotspot_x + g_cursor_hotspot_x;
        y = g_cursor_canvas_y - hotspot_y + g_cursor_hotspot_y;
        MoveSystemCursor(x, y);
        SyncSystemCursor();
        g_cursor_hotspot_x = hotspot_x;
        g_cursor_hotspot_y = hotspot_y;
    }
}

// FUNCTION: WIZ8 0x00427ab0
BOOLEAN SetMouseCursorFromVideoObject(UINT32 video_object, UINT16 region, INT16 offset_x,
                                      INT16 offset_y)
{
    ETRLEObject properties;
    int x;
    int y;

    if (!gfVideoObjectsInit) {
        return FALSE;
    }
    if (!GetVideoObjectETRLEPropertiesFromIndex(video_object, &properties, region)) {
        return FALSE;
    }
    if (!ResizeMouseCursorSurface(properties.usWidth + 1, properties.usHeight + 1)) {
        return FALSE;
    }
    if (g_cursor_hotspot_x != offset_x || g_cursor_hotspot_y != offset_y) {
        /* Wide canvas: keep the click point fixed in canvas pixels. */
        x = g_cursor_canvas_x - offset_x + g_cursor_hotspot_x;
        y = g_cursor_canvas_y - offset_y + g_cursor_hotspot_y;
        MoveSystemCursor(x, y);
        SyncSystemCursor();
        g_cursor_hotspot_x = offset_x;
        g_cursor_hotspot_y = offset_y;
    }
    g_cursor_image_width = properties.usWidth;
    g_cursor_image_height = properties.usHeight;
    g_cursor_image_u_extent = g_cursor_image_width * CanvasInverseWidth(); /* wide canvas: 1/W */
    g_cursor_image_v_extent = g_cursor_image_height * g_inverse_screen_height;
    ClearMouseSurface();
    return BlitVideoObjectToColorSurface(video_object, region, g_mouse_surface, 0, 0);
}

// FUNCTION: WIZ8 0x00427fc0
void BlitToMouseCursor(UINT32 video_object, UINT16 region, UINT16 x, UINT16 y)
{
    BlitVideoObjectToColorSurface(video_object, region, g_mouse_surface, x, y);
}

// FUNCTION: WIZ8 0x00427ff0
void RefreshMouseCursorTexture(void)
{
    g_mouse_surface->touch();
    g_cursor_texture->invalidate();
}

/* Whether the tracked cursor position lies inside the render viewport. The
   two automap callers use it, but nothing names the viewport as automap-only
   state; placed here with the neighbouring cursor bodies. */
// FUNCTION: WIZ8 0x00427e70
bool ClearMouseSurface(void)
{
    g_mouse_surface->fill(0);
    return true;
}

/* Distinct from IsCursorInsideViewport: the whole cursor image must fit
   inside the viewport, not just the hotspot point. */
// FUNCTION: WIZ8 0x00428030
bool IsCursorImageInsideViewport(void)
{
    if (g_cursor_width >= g_viewport.left && g_cursor_height >= g_viewport.top &&
        g_cursor_width + g_cursor_image_width <= g_viewport.right &&
        g_cursor_height + g_cursor_image_height <= g_viewport.bottom) {
        return true;
    }
    return false;
}

// FUNCTION: WIZ8 0x00428070
bool IsCursorInsideViewport(void)
{
    int x = g_cursor_hotspot_x + g_cursor_width;
    int y = g_cursor_hotspot_y + g_cursor_height;
    return x >= g_viewport.left && y >= g_viewport.top && x <= g_viewport.right &&
           y <= g_viewport.bottom;
}

// FUNCTION: WIZ8 0x004280c0
void WarpSystemCursor(int x, int y)
{
    /* Wide canvas: (x, y) is a game-space point; it lies ox pixels to the
       right on the canvas, and the canvas is scaled to the window. */
    SetSystemCursorToCanvas(CanvasZoneMapX(x, y), y); /* mod: window zone layout */
}

// FUNCTION: WIZ8 0x00428140
void PositionMouseCursor(int width, int height, bool reset_tick)
{
    srVector3T<double> location;

    if (g_mouse_surface) {
        /* Wide canvas: (width, height) is the cursor corner in canvas pixels.
           The image is drawn there; game logic gets the 640x480 position
           (canvas - ox, clamped to 0..639 / 0..479 like the mouse hook, so
           polled hover and click events agree). With no mouse mapping active
           (W = 640, MouseScale=0) CanvasToGame does not clamp: retail. */
        g_cursor_canvas_x = width < g_canvas_w + 1 ? width : g_canvas_w;
        g_cursor_canvas_y = height < 481 ? height : 480;
        CanvasToGame(g_cursor_canvas_x, g_cursor_canvas_y, 640, 480, &g_cursor_width,
                     &g_cursor_height);
        if (g_cursor_node) {
            location.x = g_cursor_canvas_x / static_cast<double>(g_canvas_w) +
                         g_mouse_surface->getWidth() / (2.0 * g_canvas_w);
            location.y = 1.0 - g_cursor_canvas_y / 480.0 - g_mouse_surface->getHeight() / 960.0;
            location.z = 0.0;
            g_cursor_node->setLocation(location);
            if (reset_tick) {
                g_cursor_move_tick = GetTickCount();
            }
        }
    }
}

/* Milliseconds since the cursor last moved (or was repositioned with the
   reset-tick arm). */
// FUNCTION: WIZ8 0x00428220
unsigned int GetMillisecondsSinceCursorMove(void)
{
    return GetTickCount() - g_cursor_move_tick;
}

/* The tracked cursor as viewport-relative 0..1 coordinates, or zero when it
   lies outside. Same tracked position and viewport as the query above. */
// FUNCTION: WIZ8 0x00428230
unsigned char GetCursorPositionInViewport(srVector3T<float>* position)
{
    int x = g_cursor_hotspot_x + g_cursor_width;
    int y = g_cursor_hotspot_y + g_cursor_height;
    if (x >= g_viewport.left && y >= g_viewport.top && x <= g_viewport.right &&
        y <= g_viewport.bottom) {
        position->x =
            (x - g_viewport.left) / static_cast<float>(g_viewport.right - g_viewport.left);
        position->y = (y - g_viewport.top) / static_cast<float>(g_viewport.bottom - g_viewport.top);
        position->z = 0.0f;
        return 1;
    }
    return 0;
}

/* The tracked cursor tip (hotspot + size) in pixel-scale units. DropHeldItem
   turns it into the toss direction. */
// FUNCTION: WIZ8 0x004282F0
void GetCursorScaledPosition(srVector3T<float>* position)
{
    position->Set((g_cursor_hotspot_x + g_cursor_width) * g_viewport_x_scale,
                  (g_cursor_hotspot_y + g_cursor_height) * g_viewport_y_scale, 0.0f);
}

/* Keep the rendered cursor synchronized with the OS cursor. In windowed mode
   the OS cursor is visible outside the client area and hidden while the game
   owns it; fullscreen coordinates are clamped to the 640x480 game surface. */
// FUNCTION: WIZ8 0x00428340
void SyncSystemCursor(void)
{
    POINT cursor;
    RECT client;
    POINT top_left;
    POINT bottom_right;

    GetCursorPos(&cursor);
    if (!g_fullscreen) {
        GetClientRect(ghWindow, &client);
        top_left.x = client.left;
        top_left.y = client.top;
        bottom_right.x = client.right;
        bottom_right.y = client.bottom;
        ClientToScreen(ghWindow, &top_left);
        ClientToScreen(ghWindow, &bottom_right);
        if (cursor.x < top_left.x || cursor.x >= bottom_right.x || cursor.y < top_left.y ||
            cursor.y >= bottom_right.y) {
            if (!g_system_cursor_visible) {
                g_system_cursor_visible = true;
                ShowCursor(TRUE);
            }
            return;
        }
        cursor.x -= top_left.x;
        cursor.y -= top_left.y;
        /* Wide canvas: client pixels -> canvas pixels (the canvas fills the
           client area); the cursor state is kept in canvas pixels. */
        {
            int canvas_x;
            int canvas_y;
            CanvasScreenToCanvas(cursor.x, cursor.y, &canvas_x, &canvas_y);
            cursor.x = canvas_x;
            cursor.y = canvas_y;
        }
        if (cursor.x != g_cursor_canvas_x || cursor.y != g_cursor_canvas_y) {
            PositionMouseCursor(cursor.x, cursor.y, true);
        }
        if (g_system_cursor_visible) {
            g_system_cursor_visible = false;
            ShowCursor(FALSE);
        }
        return;
    }

    /* Mod: a window left for full screen while the pointer was outside it: the original leaves
       the system cursor visible over its own there. */
    if (g_system_cursor_visible) {
        g_system_cursor_visible = false;
        ShowCursor(FALSE);
    }

    /* Wide canvas: screen pixels -> canvas pixels first (render output is
       e.g. 2560x1600, the canvas W x 480), then retail's clamp on the canvas. */
    {
        int canvas_x;
        int canvas_y;
        CanvasScreenToCanvas(cursor.x, cursor.y, &canvas_x, &canvas_y);
        cursor.x = canvas_x;
        cursor.y = canvas_y;
    }
    POINT unclamped = cursor;
    if (cursor.x < 1)
        cursor.x = 0;
    else if (cursor.x >= g_canvas_w)
        cursor.x = g_canvas_w;
    if (cursor.y < 1)
        cursor.y = 0;
    else if (cursor.y >= 480)
        cursor.y = 480;
    if (cursor.x != g_cursor_canvas_x || cursor.y != g_cursor_canvas_y) {
        PositionMouseCursor(cursor.x, cursor.y, true);
        /* Retail pins the OS cursor to the clamped point on every change. With
           the mouse scale that would snap it to canvas cells and make it
           jitter, so it is only pulled back when the clamp really moved it. */
        if (CanvasMouseScaleEnabled()) {
            if (cursor.x != unclamped.x || cursor.y != unclamped.y) {
                SetSystemCursorToCanvas(cursor.x, cursor.y);
            }
        } else if (!g_fullscreen) {
            GetClientRect(ghWindow, &client);
            top_left.x = client.left;
            top_left.y = client.top;
            bottom_right.x = client.right;
            bottom_right.y = client.bottom;
            ClientToScreen(ghWindow, &top_left);
            ClientToScreen(ghWindow, &bottom_right);
            SetCursorPos(top_left.x + cursor.x, top_left.y + cursor.y);
        } else {
            SetCursorPos(cursor.x, cursor.y);
        }
    }
}

/* Fill a caller-supplied point with the sum of the two global pairs, after the
   refresh that recomputes them. Fifty callers reach this; what the two pairs
   mean is not established beyond the sum, so both keep address-qualified names. */
// FUNCTION: WIZ8 0x004284f0
void SGPMouseGetPos(POINT* point)
{
    if (point != 0) {
        SyncSystemCursor();
        point->x = g_cursor_hotspot_x + g_cursor_width;
        point->y = g_cursor_hotspot_y + g_cursor_height;
    }
}

// FUNCTION: WIZ8 0x00428520
bool IsCursorInRectangle(int left, int top, int right, int bottom)
{
    POINT point;

    SGPMouseGetPos(&point);
    return point.x >= left && point.x <= right && point.y >= top && point.y <= bottom;
}

/* The atom's packed mouse position plus the cursor hotspot, split into the
   screen-space x and y region input works in. */
// FUNCTION: WIZ8 0x00428580
int GetAtomCursorX(const InputAtom* atom)
{
    /* Wide canvas layout A: x may be negative (left canvas edge), carried as a
       16-bit two's complement value; read it signed. 0..639 reads the same. */
    return static_cast<short>(static_cast<unsigned short>(atom->uiParam)) + g_cursor_hotspot_x;
}

// FUNCTION: WIZ8 0x004285a0
int GetAtomCursorY(const InputAtom* atom)
{
    return static_cast<int>(atom->uiParam >> 16) + g_cursor_hotspot_y;
}

/* Creates the shipped 128x128 mouse polygon inside its dedicated scene. */
// FUNCTION: WIZ8 0x004285c0
unsigned char InitializeMouseCursorScene(void)
{
    srScene* cursor_scene = SR_NEW(srScene)(static_cast<srNode*>(0));
    cursor_scene->setAmbientLight(0.0f, 0.0f, 0.0f);
    cursor_scene->setFogColor(0.0f, 0.0f, 0.0f);
    g_cursor_scene = cursor_scene;
    g_cursor_scene->setName("Mouse Cursor Scene");
    if (!g_mouse_surface) {
        return 0;
    }
    ClearMouseSurface();
    if (g_cursor_texture) {
        g_cursor_texture->release();
    }
    /* Wide canvas: the 128x128 brush is 128/W wide (retail 0.2 = 128/640). */
    g_cursor_node = MakePolygonBrush(g_cursor_scene, g_mouse_surface,
                                     g_canvas_w == 640 ? 0.2 : 128.0 / g_canvas_w,
                                     0.26666666666666666, g_surface_scale / 128.0f,
                                     g_surface_scale / 128.0f, 1.0f, 1.0f, 1);
    if (g_cursor_node) {
        g_cursor_node->setName("MouseInit");
        g_cursor_model = static_cast<srMeshModel*>(g_cursor_node->getModel());
        g_cursor_model->enable(srMeshModel::CONTROL_SORTED_RENDERING);
        g_cursor_model->setSortBias(-100000.0f);
        g_cursor_texture = static_cast<srTexture*>(g_cursor_model->getTexture(0, 0));
        g_cursor_texture->setWrapS(srTextureIFace::WRAP_CLAMP);
        g_cursor_texture->setWrapT(srTextureIFace::WRAP_CLAMP);
        g_cursor_texture->addReference();
        PositionMouseCursor(640 + g_canvas_ox, 480, true); /* game (640, 480) on the canvas */
    }
    return 1;
}

/* Dirty-rectangle tracking and surface updates. */
/*
 * Marks a rectangle dirty on the current page.
 *
 * The screen is tracked as an 80x60 grid of eight-pixel cells - 0x50 cells per
 * row, which is 640/8 - and this walks the cells a rectangle covers, handing
 * each to InvalidateDirtyTile. A page already marked whole is skipped outright, and a
 * rectangle that turns out to cover the whole 640x480 marks it whole.
 *
 * InvalidateDirtyTile performs the per-cell write; the flag bits the caller passes
 * are only known by which bits they set.
 */

// GLOBAL: WIZ8 0x65970d
unsigned char g_world_render_enabled;
// GLOBAL: WIZ8 0x6596ea
bool g_viewport_tiles_dirty;
/* The initial full-screen invalidation runs before any 2D node occupies the
   tile table. A cell occupied by a 2D instance releases that instance and
   recursively invalidates the cells its extent covers; the flags the caller
   passes only mark this cell. */
/* Retire a 2D node: clear every tile-table slot that references it, invalidate
   the texture its model still exposes, and release the node itself. */
// FUNCTION: WIZ8 0x00425950
void ReleaseSurfaceNode(srNode* node)
{
    if (node == 0) {
        return;
    }
    for (int index = 0; index < g_canvas_cells; ++index) { /* wide canvas: W/8 x 60 */
        if (g_surface_nodes[index] == node) {
            g_surface_nodes[index] = 0;
            g_tile_dirty_flags[index] = 0;
        }
    }
    srMeshModel* model =
        static_cast<srMeshModel*>(static_cast<stModelInstance2D*>(node)->getModel());
    if (model != 0) {
        srTextureIFace* texture = model->getTexture(0, 0);
        if (texture != 0) {
            texture->invalidate();
        }
    }
    node->release();
}

// FUNCTION: WIZ8 0x004259b0
static void InvalidateDirtyTile(int cell, unsigned int flags)
{
    stModelInstance2D* node = static_cast<stModelInstance2D*>(g_surface_nodes[cell]);

    if (node != 0) {
        short position_x = node->render_state.position_x;
        short position_y = node->render_state.position_y;
        int columns = node->GetScaledWidth() >> 3;
        int rows = node->GetScaledHeight() >> 3;

        for (int index = 0; index != g_canvas_cells; ++index) { /* wide canvas */
            if (g_surface_nodes[index] == node) {
                g_surface_nodes[index] = 0;
                g_tile_dirty_flags[index] = 0;
            }
        }
        srMeshModel* model = static_cast<srMeshModel*>(node->getModel());
        if (model != 0) {
            srTextureIFace* texture = model->getTexture(0, 0);
            if (texture != 0) {
                texture->invalidate();
            }
        }
        node->release();
        /* Wide canvas: position is game space; the grid is canvas space. */
        int start = (position_y >> 3) * g_canvas_cols + ((position_x + g_canvas_ox) >> 3);
        for (int row = rows; row != 0; --row) {
            int row_cell = start;
            for (int column = columns; column != 0; --column) {
                InvalidateDirtyTile(row_cell, 0);
                ++row_cell;
            }
            start += g_canvas_cols;
        }
    }
    unsigned char state = g_tile_dirty_flags[cell] | static_cast<unsigned char>(flags) | 0x40;
    g_tile_dirty_flags[cell] = state;
    ++g_dirty_tile_count;
    /* Wide canvas: cell bounds back in game space to compare with g_viewport. */
    int bottom = (cell / g_canvas_cols) * 8 + 8;
    int top = (cell / g_canvas_cols) * 8;
    int right = (cell % g_canvas_cols) * 8 + 8 - g_canvas_ox;
    int left = (cell % g_canvas_cols) * 8 - g_canvas_ox;
    if (g_world_render_enabled &&
        ((g_viewport.left <= left && left <= g_viewport.right) ||
         (g_viewport.left <= right && right <= g_viewport.right)) &&
        ((g_viewport.top <= top && top <= g_viewport.bottom) ||
         (g_viewport.top <= bottom && bottom <= g_viewport.bottom))) {
        g_tile_dirty_flags[cell] = state | 3;
        g_viewport_tiles_dirty = true;
    }
}

/* Wide canvas: retail InvalidateRegion body working in canvas pixels
   (0..W x 0..480) with a W/8-cell row. InvalidateRegion clamps the game-space
   rectangle to the 640 window and shifts it by ox before calling this. */
static void InvalidateCanvasRegion(int left, int top, int right, int bottom, unsigned int flags)
{
    unsigned char cell_flags;
    unsigned int clipped_left;
    unsigned int clipped_right;
    unsigned int x;

    cell_flags = 0;
    if (g_page_full_redraw[g_active_page] == 0) {
        /* To the end of the last cell: the canvas may stop inside it (W = 854), and a region is
           walked in steps of a cell from its own left edge. */
        const int cells_end = g_canvas_cols * W8_DIRTY_CELL;
        clipped_right = cells_end;
        /* The low clamp is a conditional expression because the original is
           branchless there and branches on the high one, and it is written
           <= 0 rather than < 1: the two are the same test and VC6 encodes them
           differently, setle against setl. */
        clipped_left = left <= 0 ? 0 : left;
        if (static_cast<int>(clipped_left) > g_canvas_w - 1) {
            clipped_left = cells_end;
        }
        top = top <= 0 ? 0 : top;
        if (top > 0x1df) {
            top = 0x1e0;
        }
        /* Rounded up to the next cell boundary, with C's truncating division so
           a negative right edge collapses rather than wrapping. */
        right = ((right + 7) / 8) * 8;
        if (right <= 0 || right < cells_end) {
            clipped_right = right <= 0 ? 0 : right;
        }
        bottom = ((bottom + 7) / 8) * 8;
        if (bottom <= 0 || bottom < 0x1e0) {
            bottom = bottom <= 0 ? 0 : bottom;
        } else {
            bottom = 0x1e0;
        }
        if (static_cast<int>(clipped_right - clipped_left) > 0 && bottom - top > 0) {
            /* "Whole page dirty" means the whole 640x480 window (the side bars
               never change). At W = 640 this is retail's 640x480 test. */
            /* Layout A (main game, HUD at the canvas edges): the side bars
               change too, so only the whole canvas counts as a full page. */
            int full_left = CanvasWideLayoutActive() ? 0 : g_canvas_ox;
            int full_right = CanvasWideLayoutActive() ? g_canvas_w : g_canvas_ox + 0x280;
            if (static_cast<int>(clipped_left) <= full_left &&
                static_cast<int>(clipped_right) >= full_right && bottom - top == 0x1e0) {
                g_page_full_redraw[g_active_page] = 1;
            }
            if (flags & 4) {
                cell_flags = 0x80;
            }
            if (flags & 1) {
                cell_flags |= 2;
            }
            for (; top < bottom; top = top + 8) {
                if (static_cast<int>(clipped_left) < static_cast<int>(clipped_right)) {
                    x = clipped_left;
                    do {
                        InvalidateDirtyTile(static_cast<int>(x) / 8 + (top / 8) * g_canvas_cols,
                                            cell_flags);
                        x += 8;
                    } while (static_cast<int>(x) < static_cast<int>(clipped_right));
                }
            }
        }
    }
}

// FUNCTION: WIZ8 0x00422d50
void InvalidateRegion(int left, int top, int right, int bottom, unsigned int flags)
{
    /* Wide canvas: (left..right) is game space. Clamp it to the 640 window
       (retail clamps to the screen) and move it ox pixels right; rounding to
       8-pixel cells then happens on the canvas, where the window may start
       mid-cell (ox = 108 at W = 856). */
    if (g_page_full_redraw[g_active_page] != 0) {
        return;
    }
    /* Layout A: game x may run from -origin to W - origin (the whole canvas);
       the shift is the current draw origin (ox, or 0 / 2*ox in an anchored
       HUD element's CanvasDrawScope). Otherwise retail's 0..640 window. */
    int origin = CanvasDrawOrigin();
    int low = 0;
    int high = 0x280;
    if (CanvasWideLayoutActive()) {
        low = -origin;
        high = g_canvas_w - origin;
    }
    left = left <= low ? low : (left > high ? high : left);
    right = right <= low ? low : (right > high ? high : right);
    InvalidateCanvasRegion(left + origin, top, right + origin, bottom, flags);
}

/* Wide canvas: every cell of the W x 480 canvas (the full-screen resets). */
void InvalidateCanvas(unsigned int flags)
{
    InvalidateCanvasRegion(0, 0, g_canvas_w, 0x1e0, flags);
}

/* Wide backgrounds (wide_art.h): mark both canvas side bars (x < ox and
   x >= ox + 640), even if the page is already "entirely dirty" - outside layout A
   this flag covers only the 640 window, and the bars would not get marked.
   The page flag is restored as it was. With ox = 0 does nothing. */
void InvalidateCanvasSideBars(unsigned int flags)
{
    if (g_canvas_ox <= 0) {
        return;
    }
    unsigned char saved = g_page_full_redraw[g_active_page];
    g_page_full_redraw[g_active_page] = 0;
    InvalidateCanvasRegion(0, 0, g_canvas_ox, 0x1e0, flags);
    InvalidateCanvasRegion(g_canvas_ox + 0x280, 0, g_canvas_w, 0x1e0, flags);
    g_page_full_redraw[g_active_page] = saved;
}

/* Mod (2D seams, canvas.h DisplaySingleTexture2DEnabled): side length of a square
   stSurface2D tile. The original is 128: the layer is cut into 128x128 textures, and
   when stretched to the screen the bilinear filter does not blend pixels of neighboring
   tiles - a stripe shows every 128 pixels. One texture for the whole
   layer (nearest power of two: 1024 or 2048 for W x 480) removes all seams.
   If the renderer cannot handle that size - 128, as before. */
int SurfaceTileExtent(int width, int height)
{
    static int logged_width; /* W may change while the game runs: then once more */
    int extent = 0x80;
    if (!DisplaySingleTexture2DEnabled() || g_gerd == 0) {
        return extent;
    }
    int need = width > height ? width : height;
    while (extent < need) {
        extent <<= 1;
    }
    w8_long max_width = g_gerd->getMaxTextureWidth();
    w8_long max_height = g_gerd->getMaxTextureHeight();
    bool fits = max_width >= extent && max_height >= extent;
    if (logged_width != width) {
        char text[160];
        _snprintf(text, sizeof(text),
                  "[Display] SingleTexture2D: %dx%d layer -> %s %dx%d (renderer max %ldx%ld)",
                  width, height, fits ? "one texture" : "too big, 128 tiles instead of",
                  extent, extent, static_cast<long>(max_width), static_cast<long>(max_height));
        text[sizeof(text) - 1] = '\0';
        CanvasLogLine(text);
        logged_width = width;
    }
    return fits ? extent : 0x80;
}

/* Invalidate each rectangle in a run; a flagged region cancels the rest. */
// FUNCTION: WIZ8 0x00422ec0
void InvalidateScreenRects(W8ScreenRect* rects, unsigned int count, int flags)
{
    unsigned int index;

    for (index = 0; index < count; ++index) {
        if (g_page_full_redraw[g_active_page] != 0) {
            return;
        }
        InvalidateRegion(rects[index].left, rects[index].top, rects[index].right,
                         rects[index].bottom, flags);
    }
}

/* ---- Mod: canvas compositing (window zone layout, canvas.h) ----
   The game draws into the DirectDraw surface (the work canvas), while the 2D layer texture
   takes pixels from a separate display buffer. Without a layout the display buffer is a
   1:1 copy of the work canvas (by dirty cells). With a layout, pieces of the window are
   copied to their places and the gaps are filled with marble. */
static unsigned short* s_display_pixels; /* W x 480, source of the 2D texture */
srColorSurface* g_work_color_surface;     /* the same DD memory the game draws into */
/* A copy of the work canvas without the modal window: while a dialog is open, the window pieces
   that the layout shows next to it are taken from here (under the dialog the
   work canvas already holds the dialog itself). Updated everywhere except the dialog frame. */
static unsigned short* s_clean_pixels;

/* Update the clean copy with a rectangle of the work canvas (excluding the dialog frame). */
static void UpdateCleanCopy(const unsigned char* work, unsigned int pitch, int left, int top,
                            int right, int bottom)
{
    int o_left, o_top, o_right, o_bottom;
    bool overlay = CanvasZoneOverlayRect(&o_left, &o_top, &o_right, &o_bottom);
    for (int y = top; y < bottom; ++y) {
        const unsigned short* source = reinterpret_cast<const unsigned short*>( // reinterpret-ok: DD bytes
            work + static_cast<size_t>(y) * pitch);
        unsigned short* target = s_clean_pixels + static_cast<size_t>(y) * g_canvas_w;
        if (!overlay || y < o_top || y >= o_bottom) {
            memcpy(target + left, source + left, static_cast<size_t>(right - left) * 2);
            continue;
        }
        int a = left < o_left ? (right < o_left ? right : o_left) : left;
        if (a > left) {
            memcpy(target + left, source + left, static_cast<size_t>(a - left) * 2);
        }
        int b = right > o_right ? (left > o_right ? left : o_right) : right;
        if (right > b) {
            memcpy(target + b, source + b, static_cast<size_t>(right - b) * 2);
        }
    }
}

/* Mod (HUD narrower than the canvas): the HUD's shadow on the frame right of it, W8_HUD_SHADOW_W
   columns wide, like a window's shadow on the marble: the light comes from the left. The world
   gets none. A pixel keeps 15 % of its light at the HUD and all of it at the shadow's end, by the
   square of the distance to that end; the alpha bit stays. */
enum { W8_HUD_SHADOW_W = 24 };

static unsigned short ShadeHudFrame(unsigned short pixel, int column)
{
    if (column >= W8_HUD_SHADOW_W) {
        return pixel;
    }
    const int rest = 2 * (W8_HUD_SHADOW_W - column) - 1; /* from the column's middle, in halves */
    const int light = 256 - 218 * rest * rest / (4 * W8_HUD_SHADOW_W * W8_HUD_SHADOW_W);
    const int red = (((pixel >> 10) & 0x1f) * light + 128) >> 8;
    const int green = (((pixel >> 5) & 0x1f) * light + 128) >> 8;
    const int blue = ((pixel & 0x1f) * light + 128) >> 8;
    return static_cast<unsigned short>((pixel & 0x8000) | (red << 10) | (green << 5) | blue);
}

/* Mod (HUD narrower than the canvas): the frame round the world beside the HUD (wide_art.h
   FindWideHudFrame), wherever the game has drawn nothing. It lies in the display buffer only: the
   game takes away what it draws beside the HUD (names at the pointer) by making the work canvas
   see-through again, and the frame has to come back there. */
static void DrawHudFrame(int left, int top, int right, int bottom)
{
    if (!g_view_under_hud) {
        return;
    }
    const int hud_left = g_hud_rect.left + g_canvas_ox;
    const int hud_right = g_hud_rect.right + g_canvas_ox;
    if (left >= hud_left && right <= hud_right) {
        return;
    }
    const unsigned short* frame = FindWideHudFrame();
    if (frame == 0) {
        return;
    }
    const int sides[2][2] = {{0, hud_left}, {hud_right, g_canvas_w}};
    for (int side = 0; side < 2; ++side) {
        const int first = left > sides[side][0] ? left : sides[side][0];
        const int end = right < sides[side][1] ? right : sides[side][1];
        for (int y = top; y < bottom; ++y) {
            unsigned short* row = s_display_pixels + static_cast<size_t>(y) * g_canvas_w;
            const unsigned short* art = frame + static_cast<size_t>(y) * g_canvas_w;
            for (int x = first; x < end; ++x) {
                if ((row[x] & 0x8000) == 0 && art[x] != 0) {
                    row[x] = side == 1 ? ShadeHudFrame(art[x], x - hud_right) : art[x];
                }
            }
        }
    }
}

/* Mod (HUD narrower than the canvas): the bilinear filter mixes the HUD's outermost columns
   with the transparent texels beside them, whose color is black: a dark line along the HUD.
   Give these texels the HUD's color and leave them transparent (alpha bleeding; the layer is
   alpha-tested, not blended, so premultiplied alpha would not help). Only the HUD's two outer
   edges get it: with a HUD as wide as the canvas the picture stays as it was. An upload that
   reaches such a pair of columns, one in the HUD and one outside, is widened to both. */
static void BleedHudEdges(int* left, int top, int* right, int bottom)
{
    if (!g_view_under_hud) {
        return;
    }
    const int hud_left = g_hud_rect.left + g_canvas_ox;
    const int hud_right = g_hud_rect.right + g_canvas_ox;
    const int pairs[2][2] = {{hud_left, hud_left - 1}, {hud_right - 1, hud_right}};
    for (int index = 0; index < 2; ++index) {
        const int inside = pairs[index][0];
        const int outside = pairs[index][1];
        const int first = inside < outside ? inside : outside;
        if (first < 0 || first + 1 >= g_canvas_w || first + 1 < *left || first >= *right) {
            continue;
        }
        for (int y = top; y < bottom; ++y) {
            unsigned short* row = s_display_pixels + static_cast<size_t>(y) * g_canvas_w;
            if ((row[outside] & 0x8000) == 0) {
                row[outside] = static_cast<unsigned short>(row[inside] & 0x7fff);
            }
        }
        *left = first < *left ? first : *left;
        *right = first + 2 > *right ? first + 2 : *right;
    }
}

static void UploadDisplayRect(int left, int top, int right, int bottom)
{
    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right > g_canvas_w ? g_canvas_w : right;
    bottom = bottom > 0x1e0 ? 0x1e0 : bottom;
    if (left >= right || top >= bottom || g_surface_node == 0) {
        return;
    }
    DrawHudFrame(left, top, right, bottom);
    BleedHudEdges(&left, top, &right, bottom);
    /* In whole cells, as the original uploads: a rectangle one column wider (BleedHudEdges), that
       is with an odd number of columns, left its last column empty in the texture. The columns
       added here are right in the display buffer. */
    left &= ~7;
    right = (right + 7) & ~7;
    right = right > g_canvas_w ? g_canvas_w : right;
    g_surface_node->updateRectangle(g_gerd, s_display_pixels, g_canvas_w * 2, left, top, right,
                                    bottom);
}

/* Rows [top, bottom) of the work canvas, x = source .. source+width, into the display
   buffer at x = target. */
static void CopyWorkToDisplay(const unsigned char* work, unsigned int pitch, int source, int target,
                              int width, int top, int bottom)
{
    if (target < 0) {
        source -= target;
        width += target;
        target = 0;
    }
    if (target + width > g_canvas_w) {
        width = g_canvas_w - target;
    }
    if (source < 0 || source + width > g_canvas_w || width <= 0) {
        return;
    }
    for (int y = top; y < bottom; ++y) {
        memcpy(s_display_pixels + static_cast<size_t>(y) * g_canvas_w + target,
               work + static_cast<size_t>(y) * pitch + static_cast<size_t>(source) * 2,
               static_cast<size_t>(width) * 2);
    }
}

/* Like CopyWorkToDisplay, but for layout pieces: whatever in the work canvas
   lies under an open dialog is taken from the clean copy (without the dialog). */
static void CopyZoneToDisplay(const unsigned char* work, unsigned int pitch, int source, int target,
                              int width, int top, int bottom)
{
    int o_left, o_top, o_right, o_bottom;
    if (s_clean_pixels == 0 || !CanvasZoneOverlayRect(&o_left, &o_top, &o_right, &o_bottom)) {
        CopyWorkToDisplay(work, pitch, source, target, width, top, bottom);
        return;
    }
    if (target < 0) {
        source -= target;
        width += target;
        target = 0;
    }
    if (target + width > g_canvas_w) {
        width = g_canvas_w - target;
    }
    if (source < 0 || source + width > g_canvas_w || width <= 0) {
        return;
    }
    for (int y = top; y < bottom; ++y) {
        unsigned short* row = s_display_pixels + static_cast<size_t>(y) * g_canvas_w + target;
        const unsigned short* live = reinterpret_cast<const unsigned short*>( // reinterpret-ok: DD bytes
            work + static_cast<size_t>(y) * pitch);
        const unsigned short* clean = s_clean_pixels + static_cast<size_t>(y) * g_canvas_w;
        bool covered_row = y >= o_top && y < o_bottom;
        for (int x = 0; x < width; ++x) {
            int sx = source + x;
            row[x] = covered_row && sx >= o_left && sx < o_right ? clean[sx] : live[sx];
        }
    }
}

/* A modal window on top of the layout: its area in the display buffer is always
   the work canvas 1:1. Call after any write into [left, right) x [top, bottom). */
static void ApplyZoneOverlay(const unsigned char* work, unsigned int pitch, int left, int top,
                             int right, int bottom)
{
    int o_left, o_top, o_right, o_bottom;
    if (!CanvasZoneOverlayRect(&o_left, &o_top, &o_right, &o_bottom)) {
        return;
    }
    left = left > o_left ? left : o_left;
    top = top > o_top ? top : o_top;
    right = right < o_right ? right : o_right;
    bottom = bottom < o_bottom ? bottom : o_bottom;
    if (left >= right || top >= bottom) {
        return;
    }
    CopyWorkToDisplay(work, pitch, left, left, right - left, top, bottom);
    UploadDisplayRect(left, top, right, bottom);
}

/* Dirty rectangle of the work canvas -> display buffer (+ upload to the texture). */
static void ComposeCanvasRect(const unsigned char* work, unsigned int pitch, int left, int top,
                              int right, int bottom)
{
    int zone_count = CanvasZoneCount();
    if (zone_count == 0) {
        CopyWorkToDisplay(work, pitch, left, left, right - left, top, bottom);
        UploadDisplayRect(left, top, right, bottom);
        return;
    }
    left = left < 0 ? 0 : left;
    right = right > g_canvas_w ? g_canvas_w : right;
    top = top < 0 ? 0 : top;
    bottom = bottom > 0x1e0 ? 0x1e0 : bottom;
    if (s_clean_pixels != 0 && left < right && top < bottom) {
        UpdateCleanCopy(work, pitch, left, top, right, bottom);
    }
    for (int index = 0; index < zone_count; ++index) {
        const W8CanvasZone* zone = CanvasZoneAt(index);
        int source_left = zone->left + g_canvas_ox; /* the zone in the work canvas */
        int source_right = zone->right + g_canvas_ox;
        int x0 = left > source_left ? left : source_left;
        int x1 = right < source_right ? right : source_right;
        int y0 = top > zone->top ? top : zone->top;
        int y1 = bottom < zone->bottom ? bottom : zone->bottom;
        if (x0 >= x1 || y0 >= y1) {
            continue;
        }
        if (zone->fill_right == 0) {
            int target = x0 - source_left + zone->dst_left;
            CopyZoneToDisplay(work, pitch, x0, target, x1 - x0, y0, y1);
            UploadDisplayRect(target, y0, target + (x1 - x0), y1);
            ApplyZoneOverlay(work, pitch, target, y0, target + (x1 - x0), y1);
            continue;
        }
        /* Stretching: the changed part of the strip goes into all its repeats. */
        int slice = source_right - source_left;
        for (int start = zone->dst_left; start < zone->fill_right; start += slice) {
            int target = start + (x0 - source_left);
            int width = x1 - x0;
            if (target + width > zone->fill_right) {
                width = zone->fill_right - target;
            }
            if (width <= 0) {
                continue;
            }
            CopyZoneToDisplay(work, pitch, x0, target, width, y0, y1);
            UploadDisplayRect(target, y0, target + width, y1);
            ApplyZoneOverlay(work, pitch, target, y0, target + width, y1);
        }
    }
    ApplyZoneOverlay(work, pitch, left, top, right, bottom);
}

/* Marble gaps of the layout: from the stone wings image
   (Data\Wide\WideFrame_<W>.sti, wide_art.h). The left half of a gap is the
   left edge of the right wing (bevel next to the panel on the left), the right half is the right
   edge of the left wing (bevel next to the panel on the right). No image - dark gray. */
static void FillZoneGaps(const unsigned char* work, unsigned int pitch)
{
    const unsigned short* marble = FindWideWingsArt();
    int fill_count = CanvasZoneFillCount();
    for (int index = 0; index < fill_count; ++index) {
        const W8CanvasFill* fill = CanvasZoneFillAt(index);
        int left = fill->left < 0 ? 0 : fill->left;
        int right = fill->right > g_canvas_w ? g_canvas_w : fill->right;
        int top = fill->top < 0 ? 0 : fill->top;
        int bottom = fill->bottom > 0x1e0 ? 0x1e0 : fill->bottom;
        int width = fill->right - fill->left;
        for (int y = top; y < bottom; ++y) {
            unsigned short* row = s_display_pixels + static_cast<size_t>(y) * g_canvas_w;
            for (int x = left; x < right; ++x) {
                unsigned short pixel = 0x8421; /* dark gray, alpha bit */
                if (marble != 0 && width <= 2 * g_canvas_ox) {
                    int column = x - fill->left;
                    int art_x;
                    if (column < width / 2) {
                        art_x = g_canvas_ox + 0x280 + column; /* right wing */
                    } else {
                        art_x = g_canvas_ox - (width - column); /* left wing */
                    }
                    pixel = marble[static_cast<size_t>(y) * g_canvas_w + art_x];
                }
                row[x] = pixel;
            }
        }
        UploadDisplayRect(left, top, right, bottom);
        ApplyZoneOverlay(work, pitch, left, top, right, bottom);
    }
}

/* Coalesces dirty 8x8 cells into rectangular texture updates. Retail keeps the
   software surface locked for the complete batch and clears only the uploaded
   bit, preserving the lower per-cell state for the page lifecycle. */
// FUNCTION: WIZ8 0x00425b40
void FlushDirtyTiles(void)
{
    DDSURFACEDESC description;

    /* Mod: window zone layout - recomposite the whole canvas and fill the gaps. */
    bool recomposite_all = false;
    bool refill = false;
    CanvasZoneBeginFlush(&recomposite_all, &refill);
    if (s_display_pixels != 0 && (recomposite_all || refill)) {
        DDLockSurface(g_primary_surface, 0, &description, 0, 0);
        const unsigned char* work = static_cast<const unsigned char*>(description.lpSurface);
        unsigned int pitch = static_cast<unsigned int>(description.lPitch);
        if (recomposite_all) {
            ComposeCanvasRect(work, pitch, 0, 0, g_canvas_w, 0x1e0);
        }
        if (refill || recomposite_all) {
            FillZoneGaps(work, pitch);
        }
        DDUnlockSurface(g_primary_surface, 0);
    }
    if (g_dirty_tile_count == 0) {
        return;
    }
    DDLockSurface(g_primary_surface, 0, &description, 0, 0);
    /* Wide canvas: W/8 cells per row (retail 80); coordinates are canvas pixels. */
    const int columns = g_canvas_cols;
    for (int row = 0; row != 60; ++row) {
        int column = 0;
        while (column < columns) {
            int cell = row * columns + column;
            if ((g_tile_dirty_flags[cell] & 0x40) == 0) {
                ++column;
                continue;
            }

            int width = 0;
            while (column + width < columns && (g_tile_dirty_flags[cell + width] & 0x40) != 0) {
                ++width;
            }
            int height = 0;
            while (row + height < 60 &&
                   (g_tile_dirty_flags[cell + height * columns] & 0x40) != 0) {
                ++height;
            }

            if (s_display_pixels != 0) {
                /* Mod: via the display buffer (1:1 or by the window layout). */
                ComposeCanvasRect(static_cast<const unsigned char*>(description.lpSurface),
                                  static_cast<unsigned int>(description.lPitch), column * 8,
                                  row * 8, (column + width) * 8, (row + height) * 8);
            } else {
                g_surface_node->updateRectangle(g_gerd, description.lpSurface, description.lPitch,
                                                column * 8, row * 8, (column + width) * 8,
                                                (row + height) * 8);
            }
            for (int y = 0; y != height; ++y) {
                for (int x = 0; x != width; ++x) {
                    g_tile_dirty_flags[cell + y * columns + x] &= 0x3f;
                }
            }
            column += width;
        }
    }
    DDUnlockSurface(g_primary_surface, 0);
    g_dirty_tile_count = 0;
}

/* Viewport. */
/* Scale a 640x480 design-space rect onto the GERD viewport and remember it;
   no-ops when the stored bounds already match. */
// FUNCTION: WIZ8 0x00425C90
void SetAutomapScaledViewport(int left, int top, int right, int bottom)
{
    if (left == g_viewport.left && top == g_viewport.top && right == g_viewport.right &&
        bottom == g_viewport.bottom) {
        return;
    }
    /* Wide canvas: map through the centered window; the automap's own view
       plane replaces any Hor+ widening, so the world is drawn narrow again. */
    const SceneWindow window = MapRectToOutput(left, top, right, bottom, false);
    g_gerd->setViewPort(window.left, window.top, window.width, window.height);
    g_hor_plus_widened = false;
    EndViewUnderHud();
    g_viewport.left = left;
    g_viewport.top = top;
    g_viewport.right = right;
    g_viewport.bottom = bottom;
}

/*
 * Sets the viewport and rebuilds the camera view plane to match it.
 *
 * The srCamera and srGERD entry points are declared to produce exactly the
 * decorated names Wiz8.exe imports, taken from its import table: two
 * setViewPlane overloads, the const getViewPlane, and srGERD::flush. The
 * dllimport is not decoration - without it VC6 emits a direct call to the
 * thunk where the canonical has an indirect call through the import table.
 */

// FUNCTION: WIZ8 0x00426250
void SetViewport(int left, int top, int right, int bottom)
{
    float fractional_left;
    float fractional_top;
    float fractional_right;
    float fractional_bottom;
    srCamera::Rect view;
    srCamera::Rect plane;
    double depth;

    if (g_gerd != 0 && g_flush_pending) {
        g_gerd->flush();
    }
    fractional_left = left * g_viewport_x_scale;
    g_viewport.right = right + 1;
    g_viewport.left = left;
    g_viewport.bottom = bottom + 1;
    fractional_top = top * g_viewport_y_scale;
    g_viewport.top = top;
    fractional_right = g_viewport.right * g_viewport_x_scale;
    fractional_bottom = g_viewport.bottom * g_viewport_y_scale;
    g_hor_plus_widened = false; /* wide canvas: set again below if Hor+ applies */
    EndViewUnderHud();          /* SetViewportUnderHud calls this function first */

    if (g_world != 0 && g_world->camera != 0) {
        g_world->camera->setViewPlane(
            3.14159265358979323846 * g_float_inverse_half_turn_degrees * 85.0f,
            3.14159265358979323846 * g_float_inverse_half_turn_degrees * 71.0f);
        g_world->camera->getViewPlane(view, depth);

        plane.left = fractional_left * (view.right - view.left) + view.left;
        plane.right = fractional_right * (view.right - view.left) + view.left;
        plane.bottom = (g_double_one - fractional_bottom) * (view.top - view.bottom) + view.bottom;
        plane.top = (g_double_one - fractional_top) * (view.top - view.bottom) + view.bottom;

        /* Wide canvas Hor+ (ported from our DLL, hooks_view3d.cpp): when the
           3D view touches the 4:3 edges (modes 0, 1, 6 and full-screen menus)
           the plane is extended along the same line to the canvas edges,
           640-space -ox .. 640+ox. Same degrees per pixel, same vertical angle;
           RenderScene then draws the world over the full canvas width. */
        srCamera::Rect applied = plane;
        if (CanvasHorPlusApplies(left, g_viewport.right)) {
            double span = view.right - view.left;
            applied.left = -g_canvas_ox * static_cast<double>(g_viewport_x_scale) * span + view.left;
            applied.right =
                (640 + g_canvas_ox) * static_cast<double>(g_viewport_x_scale) * span + view.left;
            g_hor_plus_widened = true;
            g_hor_plus_camera = g_world->camera;
            g_hor_plus_plane = plane;
            g_hor_plus_wide = applied;
        }

        /* Layout A: (left, right) is the retail rectangle widened by ox; keep
           the retail plane too (RenderWorldToSurface narrows the thumbnail). */
        g_layout_plane_valid = false;
        if (CanvasWideLayoutActive()) {
            double span = view.right - view.left;
            g_layout_retail_plane = plane;
            g_layout_retail_plane.left =
                (left + g_canvas_ox) * static_cast<double>(g_viewport_x_scale) * span + view.left;
            g_layout_retail_plane.right =
                (g_viewport.right - g_canvas_ox) * static_cast<double>(g_viewport_x_scale) * span +
                view.left;
            g_layout_wide_plane = applied;
            g_layout_plane_camera = g_world->camera;
            g_layout_plane_valid = true;
        }

        g_world->camera->setViewPlane(applied, 1.0);
        if (g_secondary_world != 0) {
            g_secondary_world->camera->setViewPlane(applied, 1.0);
        }
        if (g_camera_sway_active) {
            SetCameraSwayMode(g_world->camera, 1);
        }
    }
}

void SetViewportUnderHud(const W8ScreenRect& hud, const W8ScreenRect& view)
{
    /* SetViewport takes the last column and row, the camera plane follows linearly: the picture
       in the opening is the one the original shows there, and more of it lies around. */
    SetViewport(-g_canvas_ox, 0, W8_GAME_W - 1 + g_canvas_ox, W8_GAME_H - 1);
    g_hud_rect = hud;
    g_hud_opening = view;
    g_view_under_hud = true;
    FindWideHudFrame(); /* reads its file here, not while DrawHudFrame has the canvas locked */
    InvalidateCanvasSideBars(0);
    InvalidateCanvasRegion(hud.left + g_canvas_ox - 1, 0, hud.left + g_canvas_ox + 1, W8_GAME_H, 0);
    InvalidateCanvasRegion(hud.right + g_canvas_ox - 1, 0, hud.right + g_canvas_ox + 1, W8_GAME_H,
                           0); /* BleedHudEdges */
    if (g_layout_plane_valid) {
        /* Save thumbnails: the plane of the original's rectangle, as SetViewport itself makes it
           for a HUD as wide as the canvas (with that call's extra column and row). */
        const srCamera::Rect whole = g_layout_wide_plane;
        const double per_x = (whole.right - whole.left) / g_canvas_w;
        const double per_y = (whole.bottom - whole.top) / W8_GAME_H;
        const int shift = CanvasLayoutOx() + g_canvas_ox;
        g_layout_retail_plane.left = whole.left + (view.left + shift) * per_x;
        g_layout_retail_plane.right =
            whole.left + (view.right + 1 - CanvasLayoutOx() + g_canvas_ox) * per_x;
        g_layout_retail_plane.top = whole.top + view.top * per_y;
        g_layout_retail_plane.bottom = whole.top + (view.bottom + 1) * per_y;
    }
}

void EndViewUnderHud(void)
{
    if (g_view_under_hud) {
        g_view_under_hud = false;
        InvalidateCanvasSideBars(0); /* DrawHudFrame's pixels go: they are in the 2D layer only */
    }
}

bool IsHudOverView(int x, int y)
{
    return g_view_under_hud && x >= g_hud_rect.left && x < g_hud_rect.right &&
           y >= g_hud_rect.top && y < g_hud_rect.bottom &&
           !(x >= g_hud_opening.left && x < g_hud_opening.right && y >= g_hud_opening.top &&
             y < g_hud_opening.bottom);
}

// GLOBAL: WIZ8 0x00603c70
char g_video_config_file[260] = "3DVideo.CFG";

// FUNCTION: WIZ8 0x004229d0
void PrintScreen(void)
{
    g_screenshot_pending = true;
}

/* The debug stats readout drawn over the primary surface: a black band plus
   the frame-rate line always, the object/poly/vertex counters, texture and
   pagefile memory in mode 2, or the scaled camera position in mode 3. */
// FUNCTION: WIZ8 0x00427460
void DrawVideoInspector(int left, unsigned int top)
{
    DDSURFACEDESC description;
    srGERD::Statistics statistics;
    MEMORYSTATUS memory_status;
    srVector3T<float> position;
    unsigned int bottom;
    unsigned char* row;
    int rows;
    /* Retail left the band height uninitialised for inspector modes outside
       1..3 and read that storage into bottom; the recovery keeps that read. */
    int height;

    if (g_video_inspector_mode == 1) {
        height = 0xb;
    } else if (g_video_inspector_mode == 2) {
        height = 0x9a;
    } else if (g_video_inspector_mode == 3) {
        height = 0x2c;
    }
    bottom = top + height;
    DDLockSurface(g_primary_surface, NULL, &description, 0, NULL);
    if (description.lpSurface != 0) {
        if (top < bottom) {
            row = static_cast<unsigned char*>(description.lpSurface) + description.lPitch * top +
                  (left + CanvasDrawOrigin()) * 2; /* wide canvas: game x -> canvas x */
            for (rows = bottom - top; rows != 0; --rows) {
                memset(row, 0, 0x226);
                row += description.lPitch;
            }
        }
        DDUnlockSurface(g_primary_surface, NULL);
    }
    InvalidateRegion(left, top, left + 0x113, bottom, 0);
    if (g_gerd != 0) {
        g_gerd->getStatistics(statistics);
        SetFont(g_smfnt_font);
        SetFontObjectPalette16BPP(g_smfnt_font, g_font_state_palettes[W8_FONT_PALETTE_YELLOW]);
        gprintfDirty(left, top, L"FR: %4.1f", g_frames_per_second);
        if (g_video_inspector_mode == 2) {
            gprintfDirty(left, top + 0xa, L"OC: %d", g_world->level->m_submitted_polygons);
            gprintfDirty(left, top + 0x14, L"PI: %d", statistics.input_triangles);
            gprintfDirty(left, top + 0x1e, L"PO: %d", statistics.device_triangles);
            gprintfDirty(left, top + 0x28, L"VI: %d", statistics.input_vertices);
            gprintfDirty(left, top + 0x32, L"VO: %d", statistics.device_vertices);
            gprintfDirty(left, top + 0x3c, L"DD: %d", statistics.device_calls);
            gprintfDirty(left, top + 0x46, L"TC: %d", statistics.texture_binds);
            gprintfDirty(left, top + 0x50, L"TT: %d", statistics.texture_transfer);
            gprintfDirty(left, top + 0x5a, L"RM: %dK", g_gerd->getResidentTextureMemUsed() >> 10);
            gprintfDirty(left, top + 0x64, L"TM: %dK", g_gerd->getTextureCacheUsed());
            gprintfDirty(left, top + 0x6e, L"DR: %3d", GetCameraYawAndRotation(0));
            memset(&memory_status, 0, sizeof(memory_status));
            memory_status.dwLength = sizeof(memory_status);
            GlobalMemoryStatus(&memory_status);
            gprintfDirty(left, top + 0x78, L"MU: %dK",
                         (memory_status.dwTotalPageFile - memory_status.dwAvailPageFile) >> 10);
            gprintfDirty(left, top + 0x82, L"MM: %dK",
                         static_cast<unsigned int>(g_decompressed_mesh_bytes) >> 10);
            return;
        }
        if (g_video_inspector_mode == 3) {
            float scaled;

            GetCameraPosition(&position);
            if (gfKeyState[0x70] != 0) {
                position.x *= g_world_cursor_scale;
                scaled = position.y * g_world_cursor_scale;
                position.y = position.z * g_world_cursor_scale;
                position.z = scaled;
            }
            gprintfDirty(left, top + 0xa, L" X: %.2f", position.x);
            gprintfDirty(left, top + 0x14, L" Y: %.2f", position.y);
            gprintfDirty(left, top + 0x1e, L" Z: %.2f", position.z);
        }
    }
}

// FUNCTION: WIZ8 0x004277d0
void VideoInspectorEnable(void)
{
    g_video_inspector_enabled = true;
}

// GLOBAL: WIZ8 0x006548a0
INT32 g_help_box_width;
// GLOBAL: WIZ8 0x00654acc
INT32 g_help_box_height;

// GLOBAL: WIZ8 0x00654aac
int g_screen_transition_object_count;
// GLOBAL: WIZ8 0x00654ab4
srClass** g_screen_transition_objects;

// FUNCTION: WIZ8 0x00429770
void VideoRemoveToolTip(void)
{
    int index;
    srClass* object;

    while (g_screen_transition_object_count != 0) {
        object = g_screen_transition_objects[0];
        if (g_screen_transition_object_count > 0) {
            for (index = 0; index < g_screen_transition_object_count - 1; ++index) {
                g_screen_transition_objects[index] = g_screen_transition_objects[index + 1];
            }
            --g_screen_transition_object_count;
        }
        object->release();
    }
}

// FUNCTION: WIZ8 0x00424A90
srNode* VideoMakePoster(srColorSurfaceIFace* surface, float width, float height, bool additive)
{
    srTextureIFace::e_hint hint;
    srTextureMap* texture = SR_NEW(srTextureMap)(static_cast<srColorSurfaceIFace*>(0));
    texture->setMipmapBias(-8.0f);
    texture->autoRelease();
    texture->setName("VideoMakePoster");
    texture->setSurfacePtr(surface);
    texture->setWrapS(srTextureIFace::WRAP_CLAMP);
    texture->setWrapT(srTextureIFace::WRAP_CLAMP);
    if (!additive) {
        hint = srTextureIFace::HINT_NO_ALPHA;
    } else {
        hint = srTextureIFace::HINT_ONE_BIT_ALPHA;
    }
    texture->enableHint(hint);
    return MakePosterQuad(texture, width, height, additive);
}

void PresentMenuOverlayFrame(void)
{
    srNode::ProcessInfo process;

    FlushDirtyTiles();
    g_gerd->beginFrame();
    process.renderer = g_gerd;
    g_surface_node->process(process, srNode::PROCESS_RENDER);
    g_gerd->flushRenderers();
    g_gerd->endFrame();
}

// FUNCTION: WIZ8 0x00425570
void SetPrimarySurfaceTextureHint2Enabled(bool enabled)
{
    if (g_surface_node) {
        g_surface_node->setAlphaTestEnabled(enabled);
    }
}

// FUNCTION: WIZ8 0x00424040
unsigned char InitializeMouseSurface(void)
{
    if (g_pixel_format == 7) {
        g_mouse_surface = SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_RGB565, 128UL, 128UL);
        if (!g_mouse_surface) {
            srAssertFail("psrMouseSurface", "C:\\Projects\\Wizardry 8\\Engine Code\\Video2.cpp",
                         0x641, 0);
        }
    } else if (g_pixel_format == 8) {
        g_mouse_surface = SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_RGB555, 128UL, 128UL);
        if (!g_mouse_surface) {
            srAssertFail("psrMouseSurface", "C:\\Projects\\Wizardry 8\\Engine Code\\Video2.cpp",
                         0x635, 0);
        }
    } else if (g_pixel_format == 9) {
        g_mouse_surface = SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, 128UL, 128UL);
        if (!g_mouse_surface) {
            srAssertFail("psrMouseSurface", "C:\\Projects\\Wizardry 8\\Engine Code\\Video2.cpp",
                         0x63b, 0);
        }
    } else {
        return 0;
    }
    g_mouse_surface->setFilter(&srBoxFilter);
    ClearMouseSurface();
    return 1;
}

static void SetSquareCameraPlane(void)
{
    srCamera::Rect view;
    view.left = 0.0;
    view.bottom = 0.0;
    view.right = 1.0;
    /* Wide canvas: equal units on both axes = 480/W (retail 0.75 = 480/640). */
    view.top = g_canvas_w == 640 ? 0.75 : CanvasSquareTop();
    g_square_camera->setViewPlane(view, 1.0);
}

/* The two views of the canvas the renderer works with, over the surface made by
   CreateCanvasSurface. */
static bool CreateCanvasColorSurfaces(void)
{
    DDSURFACEDESC surface_description;

    memset(&surface_description, 0, sizeof(surface_description));
    surface_description.dwSize = sizeof(surface_description);
    DDLockSurface(g_primary_surface, 0, &surface_description, 0, 0);
    DDUnlockSurface(g_primary_surface, 0);
    /* Wide canvas: the renderer-side view of the whole W x 480 surface; the
       tiler makes W/128 columns (856 needs a partial 7th, like the partial
       4th row 480/128 retail already has). */
    /* Mod (window zone layout): the 2D texture takes pixels from a separate display
       buffer (FlushDirtyTiles composites it from the DD surface); the game's direct writes
       to the surface (DrawColorSurface) go through g_work_color_surface. */
    const size_t pixels = static_cast<size_t>(g_canvas_w) * 480;
    delete[] s_display_pixels;
    delete[] s_clean_pixels;
    s_display_pixels = new unsigned short[pixels];
    s_clean_pixels = new unsigned short[pixels];
    if (s_display_pixels == 0 || s_clean_pixels == 0) {
        return false; /* the game's operator new returns 0, it does not throw */
    }
    memset(s_display_pixels, 0, pixels * 2);
    memset(s_clean_pixels, 0, pixels * 2);
    ReleaseRendererObject(g_work_color_surface);
    g_work_color_surface = SR_NEW(W8ColorSurface)(
        srPixelConvert::SURFACE_ARGB1555, surface_description.lpSurface,
        static_cast<w8_ulong>(g_canvas_w), 480UL, static_cast<w8_ulong>(surface_description.lPitch));
    g_primary_color_surface =
        SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, s_display_pixels,
                               static_cast<w8_ulong>(g_canvas_w), 480UL,
                               static_cast<w8_ulong>(g_canvas_w) * 2);
    return g_primary_color_surface != 0 && g_work_color_surface != 0;
}

/* The canvas has another width (CanvasSetForOutput) while the game runs: makes everything of
   its size anew. Called between two screens (GameLoop), so nothing drawn is lost: the next
   screen lays itself out and draws from the start. */
static bool ResizeCanvas(void)
{
    ReleaseCanvasSurface();
    if (!CreateCanvasSurface()) {
        return false;
    }
    /* The layer's textures hold the old view until they get the new one. */
    srColorSurface* const old_view = g_primary_color_surface;
    if (!CreateCanvasColorSurfaces()) {
        return false;
    }
    g_surface_node->setSource(g_primary_color_surface, g_canvas_w, 480,
                              SurfaceTileExtent(g_canvas_w, 480));
    old_view->release();
    if (!SetPrimaryVideoSurfaces()) { /* SGP's FRAME_BUFFER */
        return false;
    }
    SetClippingRegionAndImageWidth(CanvasFrameBufferPitch(), 0, 0, 0x280, 0x1e0);
    SetSquareCameraPlane();
    MakeCursorBrush(g_mouse_surface->getWidth(), "MouseCanvas");
    ResetVideoFrameState();
    return true;
}

// FUNCTION: WIZ8 0x00423500
unsigned char InitializeRendererSceneObjects(void)
{
    srCamera::Rect view;
    srMaterial* material;
    srVector4T<float> material_value;
    char renderer_name[128];

    InitializeMouseSurface();
    g_modeler = new srModeler;
    g_scene_permanent = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_permanent->setName("2D Permanent Overlay Scene");
    g_scene_permanent->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_permanent->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_user = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_user->setName("2D User Overlay Scene");
    g_scene_user->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_user->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_fullscreen = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_fullscreen->setName("Full Screen Overlay Scene");
    g_scene_fullscreen->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_fullscreen->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_overlay0 = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_overlay0->setName("2D Overlay Scene (0)");
    g_scene_overlay0->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_overlay0->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_overlay1 = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_overlay1->setName("2D Overlay Scene (1)");
    g_scene_overlay1->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_overlay1->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_square = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_square->setName("2D Square Overlay Scene");
    g_scene_square->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_square->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_prerender0 = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_prerender0->setName("2D Pre-render Overlay Scene (0)");
    g_scene_prerender0->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_prerender0->setFogColor(0.0f, 0.0f, 0.0f);

    g_scene_prerender1 = SR_NEW(srScene)(static_cast<srNode*>(0));
    g_scene_prerender1->setName("2D Pre-render Overlay Scene (1)");
    g_scene_prerender1->setAmbientLight(0.0f, 0.0f, 0.0f);
    g_scene_prerender1->setFogColor(0.0f, 0.0f, 0.0f);

    g_overlay_camera = SR_NEW(srCamera)(static_cast<srNode*>(0));
    g_overlay_camera->setName("2D Overlay Camera");
    g_overlay_camera->setClipRange(0.01, 2.0);
    g_overlay_camera->setLocation(0.0, 0.0, -1.0);
    g_overlay_camera->setRotation(0.0, 0.0, 0.0);
    view.left = 0.0;
    view.bottom = 0.0;
    view.right = 1.0;
    view.top = 1.0;
    g_overlay_camera->setViewPlane(view, 1.0);
    g_overlay_camera->setEnvironmentRange(0.0f, 0.0f);

    g_square_camera = SR_NEW(srCamera)(g_scene_square);
    g_square_camera->setName("2D Square Overlay Camera");
    g_square_camera->setClipRange(0.01, 2.0);
    g_square_camera->setLocation(0.0, 0.0, -1.0);
    g_square_camera->setRotation(0.0, 0.0, 0.0);
    SetSquareCameraPlane();
    g_square_camera->setEnvironmentRange(0.0f, 0.0f);

    material = SR_NEW(srMaterial);
    g_blit_material = material;
    material->setName("Blit Rect Material");
    material_value = 1.0f;
    material->setEmissive(material_value);
    material_value = 0.0f;
    material->setDiffuse(material_value);
    material->setSpecular(material_value);
    material->setOpacity(1.0);

    memset(g_surface_nodes, 0, sizeof(g_surface_nodes));
    memset(g_tile_dirty_flags, 0, sizeof(g_tile_dirty_flags));
    g_viewport.left = 0;
    g_viewport.top = 0;
    g_viewport.right = 0;
    g_surface_opaque_shader_bits = 0x100a017;
    g_surface_alpha_blend_shader_bits = 0x100c0b7;
    g_dirty_tile_count = 0;
    g_viewport.bottom = 0;

    if (!CreateCanvasColorSurfaces())
        return 0;

    g_surface_node = new stSurface2D(g_primary_color_surface, g_canvas_w, 480, g_scene_overlay0,
                                     SurfaceTileExtent(g_canvas_w, 480));
    if (!g_surface_node)
        return 0;

    strncpy(renderer_name, g_gerd->getName(), 127);
    renderer_name[127] = 0;
    _strupr(renderer_name);
    if (strstr(renderer_name, "GLIDE")) {
        g_surface_node->enableTextureUpdateFlags(stSurface2D::UPDATE_FULL_TILE);
    }
    g_renderer_mode = strstr(renderer_name, "DIRECT3D") || strstr(renderer_name, "GLIDE") ||
                      strstr(renderer_name, "SOFTWARE2");
    return 1;
}

/* Zero a rectangle of the primary surface, one row at a time. The span is
   doubled because the surface holds sixteen-bit pixels, and the row clear is an
   ordinary memset that VC6 expands into a dword run with a byte remainder.

   Unlike the other lock site in this unit, the descriptor is not cleared before
   locking. That is the original's own sequence, reproduced. */
// FUNCTION: WIZ8 0x004263f0
void ClearSurfaceRect(int left, unsigned int top, int right, unsigned int bottom)
{
    DDSURFACEDESC surface_description;
    unsigned char* row;
    int rows;

    DDLockSurface(g_primary_surface, 0, &surface_description, 0, 0);
    if (surface_description.lpSurface != 0) {
        if (top < bottom) {
            row = static_cast<unsigned char*>(surface_description.lpSurface) +
                  (left + CanvasDrawOrigin()) * 2 + /* wide canvas: game x -> canvas x */
                  surface_description.lPitch * top;
            rows = bottom - top;
            do {
                memset(row, 0, (right - left) * 2);
                row += surface_description.lPitch;
                --rows;
            } while (rows != 0);
        }
        DDUnlockSurface(g_primary_surface, 0);
    }
}

// FUNCTION: WIZ8 0x00426500
void PurgeInactiveSceneInstances(srScene* scene)
{
    srNode* node;

    if (!scene)
        return;
    node = scene->first_child_;
    while (node) {
        srNode* next = node->next_sibling_;
        w8_ulong class_id = node->getClassID();
        unsigned char display_state = 0;
        if (class_id == 0x10004) {
            /* Retail also applies the 2D byte test to 3D highlight alpha.
               This representation read does not establish a 3D state member. */
            memcpy(&display_state, &static_cast<stModelInstance*>(node)->highlight_colour.w,
                   sizeof(display_state));
        } else if (class_id == 0x10005) {
            display_state = static_cast<stModelInstance2D*>(node)->displayState();
        }
        if ((class_id == 0x10004 || class_id == 0x10005) && display_state != 3) {
            ReleaseSurfaceNode(node);
        }
        node = next;
    }
}

// FUNCTION: WIZ8 0x00425820
void ClearNodeFlag(srNode* node)
{
    if (node) {
        node->setFlag(srNode::FLAG_DISABLE);
    }
}

// FUNCTION: WIZ8 0x00427810
srModelInstance* GetPickedModelInstance(void)
{
    return g_current_model_instance;
}

// FUNCTION: WIZ8 0x00427820
void SetPickedModelInstance(srModelInstance* value)
{
    g_current_model_instance = value;
}

// FUNCTION: WIZ8 0x00428010
unsigned char DisableCursorScene(void)
{
    g_cursor_scene_enabled = false;
    return 1;
}

// FUNCTION: WIZ8 0x00428020
unsigned char EnableCursorScene(void)
{
    g_cursor_scene_enabled = true;
    return 1;
}

/* Release an srClass, leaving the renderer in 2D mode, or in the paired
   mode when overlay_scene_flag bit 0 says otherwise. Recovered callers pass
   stModelInstance2D sprites (highlight / formation board). */
// FUNCTION: WIZ8 0x004257F0
void ReleaseObject(srClass* object)
{
    if ((static_cast<stModelInstance2D*>(object)->overlay_scene_flag & 1) != 0) {
        SetOverlayRenderMode();
    } else {
        SetRendererModePair();
    }
    object->release();
}

/* Rotate a 2D sprite node by `degrees` about z and dirty the renderer mode
   word its overlay_scene_flag bit 0 selects. */
// FUNCTION: WIZ8 0x00425840
void RotateNodeInDegrees(srNode* node, int degrees)
{
    node->setRotation(0.0, 0.0, 3.141592653589793 * g_float_inverse_half_turn_degrees * degrees);
    if ((static_cast<stModelInstance2D*>(node)->overlay_scene_flag & 1) != 0) {
        SetOverlayRenderMode();
    } else {
        SetRendererModePair();
    }
}

// FUNCTION: WIZ8 0x00428A90
void SetOverlayRenderMode(void)
{
    g_overlay_render_mode = 2;
}

// FUNCTION: WIZ8 0x00428AA0
void SetRendererModePair(void)
{
    g_paired_render_mode = 2;
    SetOverlayRenderMode();
}

/* Install a texture (often an stTextureAnim) on the mouse-cursor mesh. A null
   argument reuses the current cursor texture. */
// FUNCTION: WIZ8 0x00429170
void SetMouseCursorTexture(srTextureIFace* texture)
{
    if (texture == 0) {
        texture = g_cursor_texture;
    }
    g_cursor_model->setTexture(texture, 0, 0);
    g_cursor_model->setDirty(srMeshModel::DIRTY_TRI_MESH);
}

// FUNCTION: WIZ8 0x004291C0
unsigned char GetRendererModeByte(void)
{
    return static_cast<unsigned char>(g_renderer_mode);
}

// FUNCTION: WIZ8 0x00429200
void SetOverlayViewport(const int* value)
{
    g_overlay_viewport = value;
}

// FUNCTION: WIZ8 0x004297D0
bool HasScreenTransitionObjects(void)
{
    return g_screen_transition_object_count != 0;
}

// FUNCTION: WIZ8 0x004297e0
void SetSurfaceScale(float scale)
{
    g_surface_node->setScale(scale);
    g_surface_scale = scale;
}

// FUNCTION: WIZ8 0x004298E0
void SetFullscreenSceneLast(unsigned char value)
{
    g_fullscreen_scene_last = value;
}

// FUNCTION: WIZ8 0x004298F0
bool HasEnoughFreeDiskSpace(void)
{
    FARPROC extended;
    LARGE_INTEGER available;
    LARGE_INTEGER capacity;
    LARGE_INTEGER free_bytes;
    DWORD sectors_per_cluster;
    DWORD bytes_per_sector;
    DWORD free_clusters;
    DWORD total_clusters;
    unsigned int megabytes;
    bool enough;

    extended = GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetDiskFreeSpaceExA");
    if (extended != NULL) {
        GetDiskFreeSpaceExA(NULL, (PULARGE_INTEGER)&available, (PULARGE_INTEGER)&capacity,
                            (PULARGE_INTEGER)&free_bytes);
        megabytes = static_cast<unsigned int>(free_bytes.QuadPart / 0x100000);
        enough = megabytes >= 0x100;
        return enough;
    }
    GetDiskFreeSpaceA(NULL, &sectors_per_cluster, &bytes_per_sector, &free_clusters,
                      &total_clusters);
    megabytes = static_cast<unsigned int>((__int64)sectors_per_cluster * bytes_per_sector *
                                          free_clusters / 0x400 / 0x400);
    enough = megabytes >= 0x100;
    return enough;
}

// FUNCTION: WIZ8 0x00429AF0
void __fastcall ReleaseOwnedClass(srClass** owner)
{
    if (*owner) {
        (*owner)->release();
    }
}

// FUNCTION: WIZ8 0x00427a30
void VideoSetConfigFile(const char* path)
{
    strcpy(g_video_config_file, path);
}

// FUNCTION: WIZ8 0x00427a60
char* VideoGetConfigFile(void)
{
    return g_video_config_file;
}

// FUNCTION: WIZ8 0x004229b0
unsigned char VideoIsFullScreen(void)
{
    return g_fullscreen;
}

// FUNCTION: WIZ8 0x00428b80
int VideoDumpMemoryLeaks(void)
{
    return 0;
}

/* The retail linker folds this trivial TRUE stub with other returns; its
   0x42B830 address sits past the proven Video2 hull, so its placement stays
   provisional. */
// FUNCTION: WIZ8 0x0042b830
BOOLEAN CheckCdPresent(void)
{
    return TRUE;
}

// FUNCTION: WIZ8 0x00427a70
void VideoGetClientRect(RECT* rect)
{
    GetClientRect(ghWindow, rect);
    ClientToScreen(ghWindow, (POINT*)rect);
    ClientToScreen(ghWindow, (POINT*)&rect->right);
}

// FUNCTION: WIZ8 0x00421f20
IDirectDrawSurface2* GetFrameBufferObject(void)
{
    return g_primary_surface;
}

// FUNCTION: WIZ8 0x00421f40
unsigned char GetPrimaryRGBDistributionMasks(unsigned int* red, unsigned int* green,
                                             unsigned int* blue)
{
    *red = gusRedMask;
    *green = gusGreenMask;
    *blue = gusBlueMask;
    return 1;
}

// FUNCTION: WIZ8 0x00421fd0
void* LockMouseBuffer(unsigned int* pitch)
{
    *pitch = g_mouse_surface->getPitch();
    return g_mouse_surface->getDataPtr();
}

/* The retail linker folds this empty body with other empty C functions. */
void UnlockMouseBuffer(void) {}

/* The retail empty video-capture entry folds with the shared 0x4023a0 ret. */
void VideoCaptureToggle(void) {}

// FUNCTION: WIZ8 0x00421f30
IDirectDraw2* GetDirectDraw2Object(void)
{
    return g_direct_draw2;
}

// GLOBAL: WIZ8 0x006596f4
bool g_auto_capture;
// GLOBAL: WIZ8 0x00659724
int g_screenshot_index;
// GLOBAL: WIZ8 0x00659728
int g_screenshot_page;

// FUNCTION: WIZ8 0x004229e0
void SaveJpegScreenshot(void)
{
    srSurfaceIOManager* surface_io_manager = srCore.getSurfaceIOManager();
    srExtension::load("JPEGImporter", 0);

    srColorSurfaceIFace* surface = g_gerd->lockBuffer();
    if (surface != 0) {
        char filename[32];
        srSurfaceIOManager::ExportInfo options;

        if (g_auto_capture) {
            int screenshot_index = g_screenshot_index++;
            options.unknown_00 = 0;
            options.unknown_04 = 1;
            options.option_string = "QUALITY=0.35";
            sprintf(filename, "Wiz8%5.5d.JPG", screenshot_index);
            PauseSharedGameTimers();
            surface_io_manager->exportSurface(filename, *surface, options);
            ResumeSharedGameTimers();
        } else {
            int screenshot_index = g_screenshot_index++;
            sprintf(filename, "Wiz8%5.5d.JPG", screenshot_index);
            options.unknown_00 = 0;
            options.unknown_04 = 1;
            options.option_string = 0;
            surface_io_manager->exportSurface(filename, *surface, options);
        }
        g_gerd->unlockBuffer();
    }
    g_screenshot_page = (g_screenshot_page - 1) & 1;
}

/* Tooltip placement state. The left/top pair records the last position the
   tooltip builder used; the scale participates in the texture mapping. */
// GLOBAL: WIZ8 0x00654ab8
int g_help_box_x;
// GLOBAL: WIZ8 0x00654abc
int g_help_box_y;
// GLOBAL: WIZ8 0x00654ab0
int g_screen_transition_object_capacity;

// GLOBAL: WIZ8 0x005ebe88
const double g_inverse_screen_height = 0.0020833333333333333;
// GLOBAL: WIZ8 0x005ebe90
const double g_inverse_screen_width = 0.0015625;
// GLOBAL: WIZ8 0x005ebf40
const double g_double_three_quarters = 0.75;

/* Pack normalized alpha/red/green/blue into the surface's high-to-low
   bytes, using the current x87 rounding mode. */
// FUNCTION: WIZ8 0x00429700
void __fastcall PackColourBytes(unsigned char* colour, double alpha, double red, double green,
                                double blue)
{
    colour[3] = static_cast<unsigned char>(srFloatToInt(alpha * g_color_byte_scale));
    colour[2] = static_cast<unsigned char>(srFloatToInt(red * g_color_byte_scale));
    colour[1] = static_cast<unsigned char>(srFloatToInt(green * g_color_byte_scale));
    colour[0] = static_cast<unsigned char>(srFloatToInt(blue * g_color_byte_scale));
}

static const double OVERLAY_NODE_LIFT = 0.0001; /* the nodes stand before the view plane */

/* Places one tooltip node at a screen position in normalized coordinates.
   With positional set, the position is snapped to the renderer's pixel grid;
   the node keeps the screen x/y in its right/bottom extent fields. */
// FUNCTION: WIZ8 0x004255F0
void PositionToolTipNode(srNode* node, int x, int y, bool positional)
{
    stModelInstance2D* instance = static_cast<stModelInstance2D*>(node);
    /* Wide canvas: (x, y) is game space; the node sits ox pixels right on the
       canvas and widths are fractions of W (radar, formation board, automap
       markers, tooltips all come through here). */
    const double inverse_width = CanvasInverseWidth();
    /* Layout A: CanvasDrawOrigin() is ox, or 0 / 2*ox inside a CanvasDrawScope
       (radar and formation board are anchored to the canvas edges). */
    /* Window zone layout: the tooltip and markers go where the layout moved their point. */
    double position_x =
        (CanvasZoneLayoutActive() && CanvasDrawOrigin() == g_canvas_ox ? CanvasZoneMapX(x, y)
                                                                        : x + CanvasDrawOrigin()) *
        inverse_width;
    double position_y = y * g_inverse_screen_height;

    if (positional && g_gerd != 0) {
        double whole;
        /* Wide canvas: the pixels of the picture; its left edge may lie inside a canvas column. */
        const W8CanvasView view = ViewInRendererOutput();
        const double width = static_cast<double>(g_canvas_w) * view.height / W8_GAME_H;
        double fraction =
            modf(width * position_x - view.first * view.height / W8_GAME_H, &whole);
        position_x -= fraction / width;
        fraction = modf(view.height * position_y, &whole);
        position_y -= fraction / view.height;
    }
    /* Mod (interface narrower than the canvas): the overlay camera is one unit away from its view
       plane, so a node is drawn OVERLAY_NODE_LIFT too far to the right for every unit from the
       canvas's left edge. Without the share of the interface's own left edge it looks as on a
       canvas of the interface's width; with it the radar's frame lost a column of pixels. */
    position_x -= CanvasLayoutLeft() * inverse_width * OVERLAY_NODE_LIFT;

    int width = instance->GetScaledWidth();
    double half_width = width * inverse_width * g_double_half;
    int height = instance->GetScaledHeight();
    double half_height = height * g_inverse_screen_height * g_double_half;

    srVector3T<double> location;
    location.x = half_width + position_x;
    location.z = -OVERLAY_NODE_LIFT;
    if ((instance->overlay_scene_flag & 1U) == 0) {
        location.y = g_double_one - (half_height + position_y);
        g_paired_render_mode = 2;
    } else {
        /* Wide canvas: the square camera's top is 480/W (retail 0.75). */
        const double square_top = g_canvas_w == 640 ? g_double_three_quarters : CanvasSquareTop();
        location.y = square_top - (half_height + position_y) * square_top;
    }
    node->setLocation(location);
    SetOverlayRenderMode();
    instance->render_state.position_x = static_cast<short>(x);
    instance->render_state.position_y = static_cast<short>(y);
}

/* Builds a square power-of-two polygon brush from a surface rectangle. The
   larger source extent (including a one-pixel border) is rounded up to 16..256,
   then CopySurfaceWithBorder / MakePolygonBrush install it on the square
   overlay scene. */
// FUNCTION: WIZ8 0x00424560
srModelInstance* Video2DRectToSquarePolygon(const W8ControlsRect* rect, void* source,
                                            int source_pitch, srNode* parent, unsigned char overlay)
{
    int extent = (rect->bottom - rect->top) + 2;
    int width_extent = (rect->right - rect->left) + 2;
    /* Wide canvas: fraction of W (the square scene uses it for both axes). */
    double width = rect->right * CanvasInverseWidth() - rect->left * CanvasInverseWidth();
    if (extent < width_extent) {
        extent = width_extent;
    }
    if (extent <= 0x100) {
        w8_ulong size;
        if (extent > 0x80) {
            size = 0x100;
        } else if (extent > 0x40) {
            size = 0x80;
        } else if (extent > 0x20) {
            size = 0x40;
        } else {
            size = ((extent <= 0x10) - 1 & 0x10) + 0x10;
        }

        srColorSurface* surface =
            SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, size, size);
        surface->autoRelease();
        surface->fill(0);
        surface->setFilter(&srBoxFilter);

        float scale_x;
        float scale_y;
        float mapping_x;
        float mapping_y;
        if (CopySurfaceWithBorder(surface, rect, source, source_pitch, &scale_x, &scale_y,
                                  &mapping_x, &mapping_y)) {
            srModelInstance* node = MakePolygonBrush(parent, surface, width, width, scale_x,
                                                     scale_y, mapping_x, mapping_y, overlay);
            node->setName("Video2DRectToSquarePolygon");
            stModelInstance2D* instance = static_cast<stModelInstance2D*>(node);
            instance->render_state.display_state = static_cast<unsigned char>(g_active_page);
            instance->overlay_scene_flag |= 1;
            instance->render_state.width = static_cast<unsigned short>(size);
            instance->render_state.height = static_cast<unsigned short>(size);
            PositionToolTipNode(node, rect->left, rect->top, false);
            return node;
        }
        surface->release();
    }
    return 0;
}

/* Locks a video surface (or negative target id), copies the requested rectangle
   into either the user overlay polygon path or the square overlay path, and
   records the resulting 2D instance extents. */
// FUNCTION: WIZ8 0x004253F0
stModelInstance2D* CreateSpriteFromVideoSurface(int target, const W8ControlsRect* bounds,
                                                int square, int, char overlay)
{
    HVSURFACE surface;
    unsigned short width;
    unsigned short height;
    W8ControlsRect source_rect;
    UINT32 pitch;
    BYTE* pixels;
    srModelInstance* node;
    stModelInstance2D* instance;
    char mode = static_cast<char>(square);

    if (!GetVideoSurface(&surface, static_cast<UINT32>(target))) {
        return 0;
    }
    if (bounds == 0) {
        source_rect.left = 0;
        source_rect.top = 0;
        source_rect.right = surface->usWidth;
        source_rect.bottom = surface->usHeight;
        width = surface->usWidth;
        height = surface->usHeight;
    } else {
        width = static_cast<unsigned short>(static_cast<short>(bounds->right) -
                                            static_cast<short>(bounds->left));
        height = static_cast<unsigned short>(static_cast<short>(bounds->bottom) -
                                             static_cast<short>(bounds->top));
        source_rect.left = bounds->left;
        source_rect.top = bounds->top;
        source_rect.right = bounds->right;
        source_rect.bottom = bounds->bottom;
        if (width > surface->usWidth) {
            return 0;
        }
        if (height > surface->usHeight) {
            return 0;
        }
    }
    if (width > 0x100 || height > 0x100) {
        return 0;
    }
    pixels = LockVideoSurface(static_cast<UINT32>(target), &pitch);
    if (pixels == 0) {
        return 0;
    }
    if (mode != 0) {
        node = Video2DRectToSquarePolygon(&source_rect, pixels, static_cast<int>(pitch),
                                          g_scene_square, overlay);
    } else {
        node = Video2DRectToPolygon(&source_rect, pixels, static_cast<int>(pitch), g_scene_user,
                                    overlay);
        g_paired_render_mode = 2;
    }
    SetOverlayRenderMode();
    UnLockVideoSurface(static_cast<UINT32>(target));
    instance = static_cast<stModelInstance2D*>(node);
    if (instance != 0) {
        if (mode != 0) {
            unsigned short extent = width;
            if (width <= height) {
                extent = height;
            }
            instance->render_state.height = extent;
            if (width <= height) {
                width = height;
            }
        } else {
            instance->render_state.height = height;
        }
        instance->render_state.width = width;
    }
    /* Retail writes display_state even when the node factory returned null. */
    SetModelInstance2DDisplayState(instance, 3);
    return instance;
}

/* Builds a solid-color quad sprite. Width/height are pixel counts; color becomes
   the material emissive. Radar blip templates are the observed callers. */
// FUNCTION: WIZ8 0x00424790
stModelInstance2D* CreateColoredPolygonSprite(int width, int height, const srVector4T<float>* color,
                                              bool fullscreen)
{
    double scale_x = width * CanvasInverseWidth(); /* wide canvas: fraction of W */
    double scale_y = height * g_inverse_screen_height;
    if (!fullscreen) {
        /* Wide canvas: the radar's blips are drawn in the square scene, which is CanvasSquareTop()
           high (retail 0.75). Without this a blip grows taller with the canvas. */
        scale_y *= CanvasSquareTop() / g_double_three_quarters;
    }
    srMeshModel* model = SR_NEW(srMeshModel)(0L, 0L);
    model->autoRelease();

    g_modeler->createGrid(1, 1);
    srVector3T<float> scale;
    scale.Set(static_cast<float>(scale_x), static_cast<float>(scale_y), 1.0f);
    g_modeler->scale(scale);
    g_modeler->convert(*model, 1);
    g_modeler->discard();

    srMaterial* material = SR_NEW(srMaterial)();
    material->autoRelease();
    material->setEmissive(*color);
    srVector4T<float> zero;
    zero.Set(0.0f, 0.0f, 0.0f, 0.0f);
    material->setDiffuse(zero);
    material->setSpecular(zero);
    material->parms.shininess = 1.0f;
    material->parms.diffuse.w = 1.0f;
    material->dirty = 1;
    model->setMaterial(material, 0, srMeshModel::SIDE_FRONT);

    stModelInstance2D* instance = new stModelInstance2D(g_scene_user);
    instance->setName("Video2DPolyColored");
    instance->SetModel(model);
    instance->setRotation(0.0, 0.0, 0.0);

    srShader shader;
    shader.value = 0x2417;
    model->setShader(shader, 0);

    instance->render_state.width = static_cast<unsigned short>(width);
    instance->render_state.height = static_cast<unsigned short>(height);
    SetModelInstance2DDisplayState(instance, 3);
    if (fullscreen) {
        instance->setParent(g_scene_fullscreen, 1);
    }
    return instance;
}

// FUNCTION: WIZ8 0x004255c0
stModelInstance2D* CreateSpriteFromSurface(unsigned int image, const W8ControlsRect* rect, int mode,
                                           int unused, int overlay)
{
    return CreateSpriteFromVideoSurface(image, rect, mode, unused, overlay);
}

// FUNCTION: WIZ8 0x004257D0
void Position2DNodeUnsnapped(srNode* node, int x, int y)
{
    PositionToolTipNode(node, x, y, false);
}

// FUNCTION: WIZ8 0x004264F0
void SetModelInstance2DDisplayState(stModelInstance2D* object, unsigned char state)
{
    object->render_state.display_state = state;
}

/* Positions every live tooltip object left to right starting at x, advancing
   the cursor by each node's scaled width. With no live objects, just record
   the requested position. */
// FUNCTION: WIZ8 0x00429210
void VideoPositionToolTip(INT32 x, INT32 y)
{
    if (g_screen_transition_object_count > 0) {
        INT32 offset = x;
        for (int index = 0; index < g_screen_transition_object_count; ++index) {
            srNode* node = static_cast<srNode*>(g_screen_transition_objects[index]);
            PositionToolTipNode(node, offset, y, true);
            offset += static_cast<stModelInstance2D*>(node)->GetScaledWidth();
        }
        g_help_box_y = y;
        g_help_box_x = x;
        return;
    }
    g_help_box_x = x;
    g_help_box_y = y;
}

/* Copies the tooltip source rectangle into a size-rounded 16-bit surface,
   repeating its border one pixel outward, and reports the texture mapping
   scales for the resulting polygon brush. */
// FUNCTION: WIZ8 0x00428B90
unsigned char CopySurfaceWithBorder(srColorSurface* surface, const W8ControlsRect* rect,
                                    void* source, int source_pitch, float* scale_x, float* scale_y,
                                    float* mapping_x, float* mapping_y)
{
    if (surface == 0 || rect == 0 || source == 0 || source_pitch == 0 || scale_x == 0 ||
        scale_y == 0 || mapping_x == 0 || mapping_y == 0) {
        return 0;
    }
    int width = (rect->right > 0x27f ? 0x280 : rect->right) - rect->left;
    int height = (rect->bottom > 0x1df ? 0x1e0 : rect->bottom) - rect->top;
    UINT16* dest = (UINT16*)surface->getDataPtr();
    UINT32 dest_pitch = static_cast<UINT32>(surface->getPitch());
    UINT16* src = (UINT16*)source;
    UINT32 src_pitch = static_cast<UINT32>(source_pitch);
    int right = width + 1;
    int bottom = height + 1;

    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 1, 1, rect->left, rect->top, width, height);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 1, 0, rect->left, rect->top, width, 1);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 1, bottom, rect->left, rect->top - 1 + height,
                    width, 1);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 0, 1, rect->left, rect->top, 1, height);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, right, 1, rect->left - 1 + width, rect->top,
                    1, height);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 0, 0, rect->left, rect->top, 1, 1);
    /* Retail 0x428D28 pushes (iDestX = 0, iDestY = width + 1) here - an
       original slip that writes this corner texel into the left border column.
       Kept as the obviously intended top-right corner (one texel; tooltips
       look the same). Found by the 2026-10-12 call-order audit. */
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, right, 0, rect->left - 1 + width, rect->top,
                    1, 1);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, 0, bottom, rect->left, rect->top - 1 + height,
                    1, 1);
    Blt16BPPTo16BPP(dest, dest_pitch, src, src_pitch, right, bottom, rect->left - 1 + width,
                    rect->top - 1 + height, 1, 1);

    float scale = 1.0f / surface->getWidth();
    *scale_x = scale;
    *scale_x = scale * g_surface_scale + scale;
    scale = 1.0f / surface->getHeight();
    *scale_y = scale;
    *scale_y = scale * g_surface_scale + scale;
    *mapping_x = (rect->right - rect->left) / static_cast<float>(surface->getWidth());
    *mapping_y = (rect->bottom - rect->top) / static_cast<float>(surface->getHeight());
    return 1;
}

/* Builds a polygon brush from a tooltip surface rectangle. The larger source
   extent is rounded up to the next power of two between 16 and 256, the copy
   repeats its border, and the node records the rectangle extents. */
// FUNCTION: WIZ8 0x00424280
srModelInstance* Video2DRectToPolygon(const W8ControlsRect* rect, void* source, int source_pitch,
                                      srNode* parent, unsigned char overlay)
{
    /* Wide canvas: the rect is game space; placed ox pixels right on the
       canvas, widths as fractions of W. */
    double left = (rect->left + CanvasDrawOrigin()) * CanvasInverseWidth();
    int extent = rect->right - rect->left;
    double top = rect->top * g_inverse_screen_height;
    int rect_height = rect->bottom - rect->top;
    double width = (rect->right + CanvasDrawOrigin()) * CanvasInverseWidth() - left;
    double height = rect->bottom * g_inverse_screen_height - top;

    if (extent <= rect_height) {
        extent = rect_height;
    }
    if (extent < 0x10) {
        extent = 0x10;
    } else if (extent < 0x20) {
        if (extent != 0x10) {
            extent = 0x20;
        }
    } else if (extent < 0x40) {
        if (extent != 0x20) {
            extent = 0x40;
        }
    } else if (extent < 0x80) {
        if (extent != 0x40) {
            extent = 0x80;
        }
    } else {
        if (0x100 < extent) {
            return 0;
        }
        if (extent != 0x80) {
            extent = 0x100;
        }
    }

    srColorSurface* surface =
        SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, static_cast<w8_ulong>(extent),
                               static_cast<w8_ulong>(extent));
    if (surface == 0) {
        return 0;
    }
    /* as retail (0x0042440e): the brush's texture becomes the only owner; without it every
       tooltip, radar backdrop and overlay sprite leaked its surface (128 KB a tooltip) */
    surface->autoRelease();
    surface->setFilter(&srBoxFilter);
    float scale_x;
    float scale_y;
    float mapping_x;
    float mapping_y;
    if (!CopySurfaceWithBorder(surface, rect, source, source_pitch, &scale_x, &scale_y, &mapping_x,
                               &mapping_y)) {
        surface->release();
        return 0;
    }
    surface->getDataPtr();
    srModelInstance* node = MakePolygonBrush(parent, surface, width, height, scale_x, scale_y,
                                             mapping_x, mapping_y, overlay);
    if (node != 0) {
        stModelInstance2D* instance = static_cast<stModelInstance2D*>(node);
        instance->render_state.display_state = static_cast<unsigned char>(g_active_page);
        instance->render_state.width = static_cast<unsigned short>(rect->right - rect->left);
        instance->render_state.height = static_cast<unsigned short>(rect->bottom - rect->top);
        instance->render_state.position_x = static_cast<short>(rect->left);
        instance->render_state.position_y = static_cast<short>(rect->top);
        srVector3T<double> location;
        location.Set(width * g_double_half + left, g_double_one - (height * g_double_half + top),
                     -0.0001);
        node->setLocation(location);
        instance->setName("Video2DRectToPolygon");
    }
    return node;
}

/* Builds the help box: renders the text into an ARGB1555 surface, draws the
   border, converts the surface to a polygon brush, appends it to the live
   tooltip objects and positions them above the cursor. Only one tooltip is
   alive at a time. */
// FUNCTION: WIZ8 0x00429290
void VideoToolTip(CHAR16* text)
{
    if (g_screen_transition_object_count != 0) {
        return;
    }
    srColorSurface* surface =
        SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, 0xfeUL, 0xfeUL);
    if (surface == 0) {
        return;
    }
    W8ControlsRect bounds;
    bounds.left = 0;
    bounds.top = 0;
    bounds.right = 0xfa;
    bounds.bottom = 0xfa;
    W8TextBuffer* buffer = new W8TextBuffer(&bounds, text, g_font10arial,
                                            g_W8TextBufferAlignTop | g_W8TextBufferAlignLeft, 4);
    if (buffer == 0) {
        return;
    }
    g_help_box_width = static_cast<int>(buffer->m_maxLineWidth) + 4;
    g_help_box_height = GetFontHeight(g_font10arial) * buffer->m_lineCount + 2;
    surface->fill(0);
    void* data = surface->getDataPtr();
    unsigned char colour[4];
    /* Port fix (2026-10-12): srColorSurface::setHLine(y, x_start,
       x_end) - the row comes first. The reconstructed code passed (0, y, w):
       all the "background rows" and the bottom border were drawn in row 0, the tooltip
       background was transparent, and there was no bottom border. In the original Wiz8.exe (checked
       live) the background is black and the border is complete. */
    for (int y = 0; y < g_help_box_height; ++y) {
        PackColourBytes(colour, 1.0, 0.0, 0.0, 0.0);
        surface->setHLine(y, 0, g_help_box_width, *(w8_ulong*)colour);
    }
    buffer->RenderText(static_cast<unsigned char*>(data),
                       static_cast<unsigned int>(surface->getPitch()), 2, 1, true);
    w8_ulong border_colour;
    PackColourToLong(&border_colour, 1.0, 0.93, 0.6, 0.33);
    surface->setHLine(0, 0, g_help_box_width, border_colour);
    PackColourToLong(&border_colour, 1.0, 0.93, 0.6, 0.33);
    surface->setHLine(g_help_box_height - 1, 0, g_help_box_width, border_colour);
    PackColourToLong(&border_colour, 1.0, 0.93, 0.6, 0.33);
    surface->setVLine(0, 0, g_help_box_height, border_colour);
    PackColourToLong(&border_colour, 1.0, 0.93, 0.6, 0.33);
    surface->setVLine(g_help_box_width - 1, 0, g_help_box_height, border_colour);

    W8ControlsRect rect;
    rect.left = 0;
    rect.top = 0;
    rect.right = 0xfe;
    rect.bottom = 0xfe;
    srModelInstance* node =
        Video2DRectToPolygon(&rect, data, static_cast<int>(surface->getPitch()), g_cursor_scene, 1);
    if (node != 0) {
        int count = g_screen_transition_object_count;
        bool append = true;
        if (g_screen_transition_object_capacity < count + 1) {
            srClass** objects = new srClass*[count + 1];
            if (objects == 0) {
                append = false;
            } else {
                for (int index = 0; index < count; ++index) {
                    objects[index] = g_screen_transition_objects[index];
                }
                delete[] g_screen_transition_objects;
                g_screen_transition_objects = objects;
                g_screen_transition_object_capacity = count + 1;
            }
        }
        if (append) {
            g_screen_transition_objects[count] = static_cast<srClass*>(node);
            g_screen_transition_object_count = count + 1;
        }
    }

    int position_y = g_cursor_height - g_help_box_height;
    int position_x = g_cursor_width;
    int offset = position_x;
    for (int index = 0; index < g_screen_transition_object_count; ++index) {
        srNode* object = static_cast<srNode*>(g_screen_transition_objects[index]);
        PositionToolTipNode(object, offset, position_y, true);
        offset += static_cast<stModelInstance2D*>(object)->GetScaledWidth();
    }
    g_help_box_x = position_x;
    g_help_box_y = position_y;
    surface->release();
    delete buffer;
}

/* Renderer configuration helpers reached from the video device, not the
   persisted configuration block. */
// GLOBAL: WIZ8 0x659714
int g_resident_texture_policy;

// FUNCTION: WIZ8 0x004266e0
void SetResidentTexturePolicy(int policy)
{
    if (policy != g_resident_texture_policy) {
        g_gerd->invalidateResidentTextures();
        g_gerd->invalidateTextureCache();
        g_resident_texture_policy = policy;
    }
}

// GLOBAL: WIZ8 0x659718
bool g_swap_interval_enabled;

// FUNCTION: WIZ8 0x00426710
void SetSwapInterval(bool enabled)
{
    g_swap_interval_enabled = enabled;
    g_gerd->setSwapInterval(enabled ? 1 : 0);
}

// FUNCTION: WIZ8 0x00426740
void SetTextureCacheSize(w8_ulong bytes)
{
    if (bytes > 0x7fffff && bytes != g_gerd->getTextureCacheSize()) {
        g_gerd->invalidateResidentTextures();
        g_gerd->invalidateTextureCache();
        g_gerd->setTextureCacheSize(bytes);
    }
}

// FUNCTION: WIZ8 0x00428e60
unsigned int GetTotalPhysicalMemory(void)
{
    MEMORYSTATUS status;
    memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    return status.dwTotalPhys;
}

/* Build an stTextureAnim whose frames are consecutive VObject subimages starting
   at start_frame. use_argb1555 selects SURFACE_ARGB1555 versus SURFACE_RGB555 for
   each frame surface. The setName string is the retail identity. */
// FUNCTION: WIZ8 0x00428E90
stTextureAnim* VideoVObjectToTextureAnim(HVOBJECT object, unsigned short start_frame,
                                         unsigned short frame_count, bool use_argb1555)
{
    ETRLEObject properties;
    unsigned short frame;
    unsigned short end_frame;
    w8_ulong extent;
    unsigned short largest;

    if (!gfVideoObjectsInit) {
        return 0;
    }

    stTextureAnim* animation = new stTextureAnim;
    animation->autoRelease();
    animation->setName("VideoVObjecttoTextureAnim");
    animation->setMipmapBias(-8.0f);

    frame = start_frame;
    end_frame = static_cast<unsigned short>(start_frame + frame_count);
    while (frame < end_frame) {
        if (GetVideoObjectETRLEProperties(object, &properties, frame)) {
            largest = properties.usHeight;
            if (properties.usHeight < properties.usWidth) {
                largest = properties.usWidth;
            }
            if (largest < 0x101) {
                if (largest < 0x81) {
                    if (largest < 0x41) {
                        if (largest < 0x21) {
                            extent = ((largest < 0x11) - 1 & 0x10) + 0x10;
                        } else {
                            extent = 0x40;
                        }
                    } else {
                        extent = 0x80;
                    }
                } else {
                    extent = 0x100;
                }
            } else {
                extent = static_cast<w8_ulong>(-1);
            }

            srColorSurface* surface;
            if (!use_argb1555) {
                surface = SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_RGB555, extent, extent);
            } else {
                surface = SR_NEW(W8ColorSurface)(srPixelConvert::SURFACE_ARGB1555, extent, extent);
            }
            surface->setName("VideoVObjecttoTextureAnim:srColorSurface");
            surface->autoRelease();
            surface->fill(0);
            if (BlitHVObjectToColorSurface(object, frame, surface, 0, 0)) {
                srTextureMap* texture = SR_NEW(srTextureMap)(static_cast<srColorSurfaceIFace*>(0));
                texture->autoRelease();
                texture->setName("VideoVObjecttoTextureAnim");
                texture->setMipmapBias(-8.0f);
                texture->setSurfacePtr(surface);
                texture->setCorrection(srTextureIFace::CORRECTION_FASTEST);
                texture->setWrapS(srTextureIFace::WRAP_CLAMP);
                texture->setWrapT(srTextureIFace::WRAP_CLAMP);
                texture->setMagFilter(srTextureIFace::FILTER_NONE);
                texture->setMinFilter(srTextureIFace::FILTER_NONE);
                texture->enableHint(srTextureIFace::HINT_NO_MIPMAPS);
                texture->setMipmap(srTextureIFace::MIPMAP_NONE);
                texture->enableHint(use_argb1555 ? srTextureIFace::HINT_ONE_BIT_ALPHA
                                                 : srTextureIFace::HINT_NO_ALPHA);
                animation->AddTexture(texture);
            }
        }
        ++frame;
    }
    return animation;
}

// FUNCTION: WIZ8 0x00429800
int GetRendererFamily(void)
{
    char name[128];
    if (!g_gerd) {
        return -1;
    }
    strncpy(name, g_gerd->getName(), sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    _strupr(name);
    if (strstr(name, "OPENGL"))
        return 0;
    if (strstr(name, "GLIDE"))
        return 2;
    if (strstr(name, "DIRECT3D"))
        return 1;
    return strstr(name, "SOFTWARE") ? 3 : 4;
}

// FUNCTION: WIZ8 0x004291d0
void SetDisplayGamma(float value)
{
    srVector3T<float> gamma;
    gamma = value;
    g_gerd->setGamma(gamma);
}

/* The option-4-suppressed variant of the render probe: with the positional
   option forced off, draw the node between the camera's bracketing
   passes, restore the option and return the sampled statistic. */
// FUNCTION: WIZ8 0x00428830
unsigned int MeasureNodeRenderWithoutPositionalOption(srNode* node)
{
    if (g_gerd != 0 && g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP)) {
        g_gerd->toggle(srGERD::ENABLE_AUTO_FLIP);
    }
    unsigned int pixels_drawn = MeasureNodeRender(node);
    if (g_gerd != 0 && !g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP)) {
        g_gerd->toggle(srGERD::ENABLE_AUTO_FLIP);
    }
    return pixels_drawn;
}

/* Open the render-probe pass: force renderer option 4 off, reset the frame
   to a solid blue clear and prime the scissor before the measured draw. */
// FUNCTION: WIZ8 0x00428910
void BeginRenderProbe(void)
{
    if (g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP)) {
        g_gerd->toggle(srGERD::ENABLE_AUTO_FLIP);
    }
    g_gerd->setClearColor(0.0f, 0.0f, 1.0f, 1.0f);
    g_gerd->setAmbientLight(1.0f, 1.0f, 1.0f, 1.0f);
    g_gerd->beginFrame();
    g_gerd->setScissor(0, 0, g_gerd->getWidth(), g_gerd->getHeight());
    g_gerd->clear(srFlags<srGERD::e_buffer>(srGERD::BUFFER_COLOR | srGERD::BUFFER_DEPTH));
    g_gerd->endFrame();
}

/* Draw the node between the camera's bracketing passes and return the
   renderer statistic the probe samples. */
// FUNCTION: WIZ8 0x004289e0
unsigned int MeasureNodeRender(srNode* node)
{
    srGERD::Statistics statistics;
    srNode::ProcessInfo process;

    g_gerd->flushRenderers();
    g_gerd->resetStatistics();
    g_gerd->beginFrame();
    srNode::lockSceneGraph();
    process.renderer = g_gerd;
    g_world->camera->process(process, srNode::PROCESS_PUSH);
    node->process(process, srNode::PROCESS_RENDER);
    g_world->camera->process(process, srNode::PROCESS_POP);
    srNode::unlockSceneGraph();
    g_gerd->endFrame();
    g_gerd->flushRenderers();
    g_gerd->getStatistics(statistics);
    return static_cast<unsigned int>(statistics.pixels_drawn);
}

/* Close the render-probe pass: restore renderer option 4 and present. */
// FUNCTION: WIZ8 0x004289c0
void EndRenderProbe(void)
{
    if (!g_gerd->isEnabled(srGERD::ENABLE_AUTO_FLIP)) {
        g_gerd->toggle(srGERD::ENABLE_AUTO_FLIP);
    }
    g_gerd->flipFrame();
}

// VTABLE: WIZ8 0x005EBE98
// class srClientSupport<srMeshModel,8208>

/* 0x00424A50 calls the imported ~srMeshModel: it is the local
   ??_GsrMeshModel thunk, not the support-class deleting destructor. */

/* CVDUMP includes the class tag on the repeated self-type argument in each
   vftable symbol below. These remain ordinary self-support instantiations. */
// VTABLE: WIZ8 0x005EBEEC
// class srClientSupport<srTextureMap,8465>

/* 0x00424B70 calls the imported ~srTextureMap: it is the local
   ??_GsrTextureMap thunk, not the support-class deleting destructor. */

/* The constructor at 0x00429D70 registers class 8720 under the 8704 class
   node owned by srMaterialIFace through srMaterial::sGetClassNode: the
   client layer is srClientSupport<srMaterial,8720>, whose canonical class
   already chains that registration. */
// VTABLE: WIZ8 0x005EBDE0
// class srClientSupport<srMaterial,8720>

/* 0x00423E50 calls the imported ~srMaterial: it is the local ??_GsrMaterial
   thunk, not the support-class deleting destructor. */

/* CVDUMP includes the class tag on the repeated self-type argument in the
   vftable symbol.  It is still the ordinary srCamera self-support template. */
// VTABLE: WIZ8 0x005EBE14
// class srClientSupport<srCamera,5120>

/* 0x00423E80 calls the imported ~srCamera: it is the local ??_GsrCamera
   thunk, not the support-class deleting destructor. */

/* CVDUMP includes the class tag on the repeated self-type argument in the
   vftable symbol.  It is still the ordinary srScene self-support template. */
// VTABLE: WIZ8 0x005EBE48
// class srClientSupport<srScene,4112>

/* 0x00423EB0 calls the imported ~srScene: it is the local ??_GsrScene
   thunk, not the support-class deleting destructor. */

/* 0x00423EE0 calls the imported ~srModeler: it is the local ??_GsrModeler
   thunk emitted for the g_modeler delete, not a support-class deleting
   destructor. */

/* 0x004229C0 is a bare JMP to RenderFrame: a tail-jump thunk with no
   distinct source entity. */

// VTABLE: WIZ8 0x005EBD10
// class srClientSupport<srColorSurface,12560>

/* 0x00423F00 calls the imported ~srColorSurface: it is the local
   ??_GsrColorSurface thunk, not the support-class deleting destructor. */

// FUNCTION: WIZ8 0x00424BA0
srNode* MakePosterQuad(srTextureIFace* texture, float width, float height, bool additive)
{
    srShader shader;
    srPtr<srPalette> palette;
    srTextureIFace::Dimensions dimensions;
    srPixelConvert::PixelFormat format;
    format.fourcc = 0;
    dimensions.width = 64;
    dimensions.height = 64;
    palette = srCore.getPalette();
    srFilter* filter = srCore.getFilter();
    srPixelConvert::mapPixelFormat(srPixelConvert::SURFACE_ARGB4444, format);

    stMeshModel* model = new stMeshModel(0, 0);
    if (model == 0) {
        return 0;
    }
    float extent_w = g_float_one / dimensions.width * g_surface_scale;
    float extent_h = g_float_one / dimensions.height * g_surface_scale;
    model->autoRelease();
    model->setName("VideoMakePoster");
    texture->getDimensions(dimensions);
    g_modeler->createGrid(1, 1);
    srModeler::MappingInfo mapping(srModeler::AXIS_X, srModeler::AXIS_Y, g_float_one - extent_w,
                                   g_float_one - extent_h, extent_w, extent_h);
    g_modeler->planarMap(0, 0, mapping);
    srVector3T<float> scale;
    scale.Set(width, height, 1.0f);
    g_modeler->scale(scale);
    g_modeler->convert(*model, 1);
    g_modeler->discard();

    shader.value = 0x100a013;
    if (additive) {
        shader.value = 0x100c0b3;
        model->enable(srMeshModel::CONTROL_SORTED_RENDERING);
    }
    model->setMaterial(g_blit_material, 0, srMeshModel::SIDE_FRONT);
    model->setTexture(texture, 0, 0);
    model->setShader(shader, 0);

    stModelInstance* instance = new stModelInstance(static_cast<srNode*>(0));
    instance->setName("VideoMakePoster");
    if (instance != 0) {
        instance->setModel(model);
    }
    instance->render_flags |= stModelInstance::RENDER_NO_PICK;
    return instance;
}

/* Exception-scope cleanup for the small MakePosterQuad local whose managed
   pointer lives at +0x08 (the palette slot). */
struct Video2PosterQuadInfo {
    w8_ulong width;
    w8_ulong height;
    srClass* pointer;
};

// FUNCTION: WIZ8 0x00424EA0
void __fastcall ReleaseOwnedMember(Video2PosterQuadInfo* object)
{
    if (object->pointer != 0) {
        object->pointer->release();
    }
}

// FUNCTION: WIZ8 0x00425590
void DrawColorSurface(srColorSurface* surface, int x, int y)
{
    /* Wide canvas: the work surface (DD memory the game draws into) covers the
       whole W-wide canvas; the display buffer is composed from it. */
    g_work_color_surface->blit(x + CanvasDrawOrigin(), y, *surface, 0, 0, surface->getWidth(),
                               surface->getHeight());
}

// FUNCTION: WIZ8 0x00425DA0
void SetWorldScaledViewport(int left, int top, int right, int bottom)
{
    if (left == g_viewport.left && top == g_viewport.top && right == g_viewport.right &&
        bottom == g_viewport.bottom) {
        return;
    }
    if (left == g_viewport.left) {
        if (top == g_viewport.top && right == g_viewport.right && bottom == g_viewport.bottom) {
            goto store;
        }
    }
    {
        /* Wide canvas: same mapping as RenderScene (x + ox) * width / W. */
        const SceneWindow window = MapRectToOutput(left, top, right, bottom, false);
        g_gerd->setViewPort(window.left, window.top, window.width, window.height);
    }
store:
    g_hor_plus_widened = false; /* wide canvas: g_viewport no longer SetViewport's */
    EndViewUnderHud();
    g_viewport.left = left;
    g_viewport.top = top;
    g_viewport.right = right;
    g_viewport.bottom = bottom;
}

// FUNCTION: WIZ8 0x00426490
void DrawBufferLine(w8_long x0, w8_long y0, w8_long x1, w8_long y1, w8_ulong* pixel)
{
    if (x0 != 0 && y0 != 0 && x1 != 0 && y1 != 0) {
        srColorSurfaceIFace* surface = g_gerd->lockBuffer();
        if (surface != 0) {
            surface->setLine(x0, y0, x1, y1, *pixel);
            g_gerd->unlockBuffer();
        }
    }
}

// FUNCTION: WIZ8 0x004273F0
void GetScaledViewportBounds(srVector2T<float>* left_top, srVector2T<float>* right_bottom)
{
    left_top->x = g_viewport.left * g_viewport_x_scale;
    left_top->y = g_viewport.top * g_viewport_y_scale;
    right_bottom->x = g_viewport.right * g_viewport_x_scale;
    right_bottom->y = g_viewport.bottom * g_viewport_y_scale;
}

// FUNCTION: WIZ8 0x004277F0
void SetPickKey(void* key)
{
    if (g_gerd) {
        g_gerd->setPickKey(
            reinterpret_cast<w8_ulong_ptr>(key)); // reinterpret-ok: opaque pick token
    }
}

/* srVertexProcessor::MaterialInfo's inline ctor emitted out-of-line inside
   srMaterial's locally-compiled constructor; the primary is in
   srVertexProcessor.h. */
