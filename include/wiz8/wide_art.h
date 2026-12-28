/* Wide full-screen backgrounds (mod, 2026-10-12). Not part of the original game.
   Details: wiz8-widescreen docs/wide-canvas.md, section "Wide full-screen backgrounds".

   Any 16-bit 640x480 image from the catalog (level loading screens,
   camp, party death, endings, main menu...) can have a "wide pair":
   the same path with _<W> appended to the name, where W is the canvas width:
       Data\Level Load\Arnika.sti  ->  Data\Level Load\Arnika_768.sti
   The pair is a 16-bit STI of exactly W x 480, stored as a separate file next to
   the original (or in an SLF). The main art is drawn once, 1708 wide, and its middle columns
   serve every canvas; without the 1708 file the canvas's own or the next wider one is used
   (720, 768, 856, 1144). If the canvas is wider than 640 and the pair exists, it is drawn
   instead of the original - over the whole canvas, all W columns. No pair or W = 640 -
   everything as before.

   The image is read once (by the game's own STI loader, with the same color conversion
   as for the original surfaces) and kept in memory; "no pair" is also
   remembered, so the file is not searched for every frame. */
#ifndef WIZ8_WIDE_ART_H
#define WIZ8_WIDE_ART_H

/* Pixels of the wide pair for an original path (path - as in the catalog,
   "Data\\Level Load\\Arnika.sti"): W x 480, row = W pixels, in the
   SGP surface format (RGB 5:5:5 + alpha bit). 0 - canvas is 640 or there is no pair.
   The pointer lives until the next call into this module. */
const unsigned short* FindWideFullscreenArt(const char* path);

/* The same for the marble of the side wings beside a 640 window (UpdateWideSideWings). */
const unsigned short* FindWideWingsArt(void);

/* Draw the wide pair over the whole canvas (bypassing the 640 window and SGP clipping) and
   mark the side bars for re-upload; the center (640 window) is marked by the caller,
   as for the original. false - no pair, draw the original as before. */
bool DrawWideFullscreenArt(const char* path);

/* Put a piece of the wide background back on the canvas: the rectangle [left, right) x [top,
   bottom) in game coordinates (canvas_x = game_x + ox). false - no wide pair
   (W = 640 or no file), the caller restores the background the original way.
   For main menu items with a transparent background (Data\Options\introtext_*.sti). */
bool RestoreWideFullscreenArtRect(const char* path, int left, int top, int right, int bottom);

/* If a wide background is currently in the canvas side bars - wipe the bars
   (zeros: black/transparent) and re-upload them. Called when a screen with such a
   background ends (screen change in GameLoop, end of the death/ending screen),
   so the next screen does not see the old image on the sides. Otherwise nothing. */
void ReleaseWideFullscreenArt(void);

/* Whether a wide background is currently on the canvas (DrawWideFullscreenArt drew a pair,
   and the screen has not changed yet). The loading screen uses it to decide whether to stretch
   the caption strip and move the gears to the left edge. */
bool WideFullscreenArtOnCanvas(void);

/* "Stone wings" (2026-10-12): for UI windows made of marble panels
   (inventory and stats - the CAMP screen, character and party creation,
   map, options and saves, journal)
   the side bars are covered with marble instead of black (ComposeWideWings). Options, saves and
   the journal stop at 16:9: on a canvas wider than 856 the bars beside them are narrower than
   those beside a 640 window. Called from GameLoop every frame
   before the screen's frame: draws if the screen is in the list, it leaves bars at the sides,
   there is no wide background and the wings are not there yet or were wiped
   (CanvasSideBarsClearCount). No file or W = 640 - nothing. ReleaseWideFullscreenArt removes
   them on a screen change. */
void UpdateWideSideWings(int screen);

/* The marble for bars of any width (WideWings.cpp): the outer `bar` columns on both sides of a
   picture `width` x 480 in the SGP surface format, the rest is left alone. Composed out of the
   marble Data\Wide\WideWall.sti and the game's own moulding and dragon; what the bar has no
   room for is left out. false - no marble. */
bool ComposeWideWings(unsigned short* pixels, int width, int bar);

/* The same moulding without the marble and its shade, the rest see-through (0): the frame round
   the world beside a HUD narrower than the canvas. false - no such picture in the game. */
bool ComposeWideHudFrame(unsigned short* pixels, int width, int bar);

/* The wings darken together with the screen. The character screen darkens its whole 640
   window while a voice sample plays (the original shades the window when the sample is
   started and repaints it when the sample's dialog is gone), and the wings beside it would
   stay bright. This shades the wings in both bars with the game's own shade table while that
   dialog is up, and paints them afresh when the screen has no dialog any more. Called from
   RenderFrame right before the changed cells go to the texture, so the bars change in the
   same frame as the window. Does nothing without wings in the bars, and nothing on any
   other screen. */
void UpdateWideSideWingsShade(void);

/* Marble inset (2026-10-16): cover the canvas rectangle [left, right) x
   [top, bottom) with wing marble. bevels: like the window zone layout gaps -
   the left half is the left edge of the right wing (bevel next to the left neighbor), the right half is
   the right edge of the left wing (bevel next to the right neighbor); otherwise - stone from the middle
   of the left wing without bevels (mirrored repeats). brightness: 256 - as is,
   less - darker ("muted" stone, like the dark strip at the left edge of the
   info panel). Canvas coordinates, bypassing the 640 window and clipping. false -
   no wings file or the inset is wider than 2*ox. */
bool DrawWideMarbleGap(int left, int top, int right, int bottom, int brightness, bool bevels);

/* A piece of a wide pair (path - as for FindWideFullscreenArt) onto the canvas: the image
   rectangle [src_left, src_left + width) x [src_top, src_top + height) to the canvas
   point (dst_left, dst_top), bypassing the 640 window and clipping. For prepared art where
   one W x 480 image holds several pieces (slots of the lockpick panel, 2026-10-16).
   art_width: the width of the image, i.e. which file: <name>_<art_width>.sti.
   false - no pair. */
bool DrawWideArtPiece(const char* path, int art_width, int src_left, int src_top, int width,
                      int height, int dst_left, int dst_top);

/* Carved stone from Data\Wide\HudGaps_1708.sti and HudNiche_1708.sti (wiz8-widescreen
   scripts/art/hud_gaps.py): it closes the gaps between the edge parts of the main screen's HUD and
   its middle on a canvas wider than 16:9. The files are made for the widest canvas; for another one
   the niches are narrowed inside, empty where the dragon has no room, and the stone of the bottom
   line and the roof ends earlier. The rectangle [src_left, src_left + width) x [top, top + height)
   of the W x 480 image goes to the canvas point (dst_left, top). false - no file. */
bool DrawWideHudGap(int src_left, int top, int width, int height, int dst_left);

/* The frame round the world beside a HUD narrower than the canvas (canvas.h DisplayMaxHudAspect):
   W x 480 in the SGP surface format, alpha bit clear = see-through (ComposeWideHudFrame; drawn by
   Video2.cpp, DrawHudFrame). 0 - none. */
const unsigned short* FindWideHudFrame(void);

/* A stretched catalog image without seams (2026-10-16, the owner saw the seams
   of repeated slices at turned-up brightness). Prepared art
   Data\Wide\Stretch\S<object hex>_<frame>_<image>_856.sti (wiz8-widescreen
   scripts/art/stretch_panels.py): the image grows the same way as in DrawCatalogImageWide (its left
   end stays, its right end lies 2*ox further right), but between them its own stone goes on, rather
   than a repeated slice. There is one file, 856 x 960, for every canvas: the panel at its widest,
   and under it the right end that is laid over it (WideArt.cpp, LoadStrip).
   Drawn onto the canvas at (left, top); 0 - transparent; clipping [clip_*) - in
   640-window coordinates by the same column rule as for the slice repeat.
   false - no prepared art (then the old repeat is drawn). */
bool DrawWideStretchStrip(int object, int frame, int image, int left, int top, int width,
                          int cut_left, int cut_right, int clip_left, int clip_top,
                          int clip_right, int clip_bottom);

/* For full-screen render overlays (the camp image is not a drawing in the 2D window,
   but a separate full-screen layer): a copy of the wide pair, W x 480 in the
   SGP surface format. No pair or W = 640 - 0, and the caller takes the original
   640x480 as before. The buffer belongs to the module, is never freed and
   is overwritten by the next call (only one such overlay lives at a time). */
const unsigned short* BuildWideFullscreenOverlay(const char* path);

#endif
