/* The marble beside an interface window (mod): composed for a bar of any width out of the game's
   own pieces. Not part of the original game. What and why: include/wiz8/wide_art.h and
   wiz8-widescreen docs/wide-canvas.md.

   The marble lies one level below the window, in its shade. A dark gap parts it from the window
   on both sides, as between the panels in the upper part of the character's page. The light of
   the game's windows comes from the upper left, so on the right the window also throws a soft
   shadow on the marble. The slab has the triple moulding of the conversation panel as its frame,
   at the monitor's edge and along the top and the bottom, where it runs on under the window. In
   the middle of a wing with room for it is the winged dragon in its frame. */
#include "wiz8/wide_art.h"
#include "wiz8/canvas.h"

#include "Types.h"
#include "himage.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace {

/* The marble itself: Data\Wide\WideWall.sti (wiz8-widescreen scripts/art/native_wings.py), one
   8-bit picture of the left and the right wing side by side, each as wide as the widest bar. A
   narrower bar shows the part next to the window. */
const char kWall[] = "Data\\Wide\\WideWall.sti";
const int kWallWing = (W8_CANVAS_MAX_W - W8_GAME_W) / 2;

/* The game's own pictures. */
const char kMouldingPath[] = "Data\\NPC Interaction\\NPC_BottomPanel.sti";
const char kDragonPath[] = "Data\\Review\\ReviewSkillsPage.sti";
enum {
    MOULDING_FRAME = 7, /* the panel's frame with the moulding */
    MOULDING_W = 141,
    MOULDING_H = 92,
    MOULDING_ROWS = 12,   /* its rows at the top and at the bottom */
    MOULDING_CORNER = 14, /* rows of the sides that belong to a corner */
    MOULDING_FROM = 16,   /* the columns of its top and bottom that repeat */
    MOULDING_TO = 124,
    JOINT = 4,            /* over so many pixels a repeat fades into the next */
    DRAGON_FRAME = 0,
    DRAGON_W = 330,
    DRAGON_H = 165,
    DRAGON_EDGE = 8,      /* the raised outer edge of the dragon's frame */
    SMALL_DRAGON_W = 204, /* where the whole one does not fit (21:9 beside a 640 window) */
    SMALL_DRAGON_H = 102,
    DRAGON_MARGIN = 14,   /* marble on each side of a dragon, else it does not fit */
    GAP = 4,              /* columns of the gap beside the window */
    SHADOW = 48           /* how far the window's shadow reaches on the right wing */
};
const int kMouldingSide[2] = {12, 13}; /* its columns at the left and at the right edge */
const float kShade = 0.74f;            /* the marble below the window */
const float kGap[GAP] = {0.35f, 0.40f, 0.55f, 0.80f}; /* brightness beside the window */
const float kShadow = 0.62f;                          /* brightness of the shadow at the window */
/* brightness of the marble 1, 2, 3 and 4 pixels from the dragon's frame */
const float kGroove[5] = {1.0f, 0.09f, 0.43f, 0.74f, 0.92f};

struct Color {
    float c[3];
};

/* w x h pixels, in rows. */
class Picture {
public:
    Picture() : w(0), h(0), pixels(0) {}
    ~Picture() { delete[] pixels; }
    void Create(int width, int height)
    {
        delete[] pixels;
        w = width;
        h = height;
        pixels = new Color[static_cast<size_t>(w) * h];
        memset(pixels, 0, static_cast<size_t>(w) * h * sizeof(Color));
    }
    Color* Row(int y) { return pixels + static_cast<size_t>(y) * w; }
    const Color* Row(int y) const { return pixels + static_cast<size_t>(y) * w; }
    int w;
    int h;

private:
    Picture(const Picture&);
    Picture& operator=(const Picture&);
    Color* pixels;
};

Color Mix(const Color& a, const Color& b, float share_of_a)
{
    Color out;
    for (int i = 0; i < 3; ++i) {
        out.c[i] = a.c[i] * share_of_a + b.c[i] * (1.0f - share_of_a);
    }
    return out;
}

void Scale(Color* color, float brightness)
{
    for (int i = 0; i < 3; ++i) {
        color->c[i] *= brightness;
    }
}

/* One frame of an 8-bit STI in its palette's colors. It must have this size: a mod may have
   replaced the game's picture by a different one. */
bool ReadFrame(const char* path, int frame, int width, int height, Picture* out)
{
    SGPFILENAME name;
    _snprintf(name, sizeof(name), "%s", path);
    name[sizeof(name) - 1] = '\0';
    HIMAGE image = CreateImage(name, IMAGE_ALLIMAGEDATA);
    if (image == 0) {
        return false;
    }
    const bool fits = image->ubBitDepth == 8 && image->pPalette != 0 && image->pPixData8 != 0 &&
                      (image->fFlags & IMAGE_TRLECOMPRESSED) != 0 && image->pETRLEObject != 0 &&
                      frame < image->usNumberOfObjects &&
                      image->pETRLEObject[frame].usWidth == width &&
                      image->pETRLEObject[frame].usHeight == height;
    if (fits) {
        out->Create(width, height);
        const ETRLEObject& object = image->pETRLEObject[frame];
        const unsigned char* data = image->pPixData8 + object.uiDataOffset;
        const unsigned char* const end = data + object.uiDataLength;
        for (int y = 0; y < height; ++y) {
            Color* row = out->Row(y);
            int x = 0;
            /* a run: 0x80 | n = n see-through pixels, n = n pixels that follow, 0 = end of row */
            while (data < end && *data != 0) {
                int count = *data & 0x7f;
                const bool see_through = (*data & 0x80) != 0;
                ++data;
                for (; count > 0; --count, ++x) {
                    if (see_through) {
                        continue;
                    }
                    if (data < end && x < width) {
                        const SGPPaletteEntry& color = image->pPalette[*data];
                        row[x].c[0] = color.peRed;
                        row[x].c[1] = color.peGreen;
                        row[x].c[2] = color.peBlue;
                    }
                    ++data;
                }
            }
            ++data;
        }
    }
    DestroyImage(image);
    return fits;
}

float Lanczos(float x)
{
    const float pi = 3.14159265f;
    x = fabsf(x);
    if (x >= 3.0f) {
        return 0.0f;
    }
    return x < 1e-6f ? 1.0f : 3.0f * sinf(pi * x) * sinf(pi * x / 3.0f) / (pi * pi * x * x);
}

/* The picture at another width, turned over (rows become columns): Lanczos filter, three lobes of
   the target's pixels. Twice in a row it scales both sides and has the picture upright again. */
void ScaleTurned(const Picture& from, int width, Picture* out)
{
    out->Create(from.h, width);
    const float step = static_cast<float>(from.w) / width;
    for (int x = 0; x < width; ++x) {
        const float center = (x + 0.5f) * step;
        int first = static_cast<int>(center - 3.0f * step);
        int last = static_cast<int>(center + 3.0f * step);
        first = first < 0 ? 0 : first;
        last = last > from.w - 1 ? from.w - 1 : last;
        float total = 0.0f;
        for (int i = first; i <= last; ++i) {
            const float weight = Lanczos((i + 0.5f - center) / step);
            total += weight;
            for (int y = 0; y < from.h; ++y) {
                for (int c = 0; c < 3; ++c) {
                    out->Row(x)[y].c[c] += from.Row(y)[i].c[c] * weight;
                }
            }
        }
        for (int y = 0; y < from.h; ++y) {
            for (int c = 0; c < 3; ++c) {
                float* value = &out->Row(x)[y].c[c];
                *value = *value <= 0.0f ? 0.0f : (*value > 255.0f * total ? 255.0f : *value / total);
            }
        }
    }
}

/* Pixel i of a row of pixels that repeats a piece of `length` pixels `step` apart: over the first
   JOINT pixels of a repeat the end of the one before fades out. */
Color Repeated(const Color* piece, int step, int stride, int i)
{
    const int at = i % step;
    const Color& color = piece[at * stride];
    if (i < step || at >= JOINT) {
        return color;
    }
    return Mix(color, piece[(step + at) * stride], (at + 1.0f) / (JOINT + 1));
}

/* The moulding round the slab: top, bottom and the monitor's side of the wing. */
void SetFrame(const Picture& moulding, int side, Picture* wing)
{
    const int step = MOULDING_TO - MOULDING_FROM - JOINT;
    for (int row = 0; row < MOULDING_ROWS; ++row) {
        const Color* top = moulding.Row(row) + MOULDING_FROM;
        const Color* bottom = moulding.Row(MOULDING_H - MOULDING_ROWS + row) + MOULDING_FROM;
        for (int x = 0; x < wing->w; ++x) {
            wing->Row(row)[x] = Repeated(top, step, 1, x);
            wing->Row(wing->h - MOULDING_ROWS + row)[x] = Repeated(bottom, step, 1, x);
        }
    }
    const int wide = kMouldingSide[side];
    const int from = side != 0 ? MOULDING_W - wide : 0;
    const int to = side != 0 ? wing->w - wide : 0;
    for (int y = 0; y < wing->h; ++y) {
        const int below = wing->h - y; /* rows down to the lower end */
        for (int x = 0; x < wide; ++x) {
            Color* pixel = wing->Row(y) + to + x;
            if (y < MOULDING_CORNER) {
                *pixel = moulding.Row(y)[from + x];
            } else if (below <= MOULDING_CORNER) {
                *pixel = moulding.Row(MOULDING_H - below)[from + x];
            } else {
                *pixel = Repeated(moulding.Row(MOULDING_CORNER) + from + x,
                                  MOULDING_H - 2 * MOULDING_CORNER - JOINT, moulding.w,
                                  y - MOULDING_CORNER);
            }
        }
    }
}

/* The dragon in the middle of the columns first .. last - 1. It sits in the marble as the windows
   do: a dark groove around it and a soft shadow to the lower right. On the left wing the relief
   is mirrored, so that both dragons face the window; its frame is not, the light stays at the
   upper left. */
void SetDragon(const Picture& dragon, int first, int last, Picture* wing)
{
    const int left = (first + last - dragon.w) / 2;
    const int top = (wing->h - dragon.h) / 2;
    for (int y = top - 5; y < top + dragon.h + 12; ++y) {
        for (int x = left - 5; x < left + dragon.w + 12; ++x) {
            if (x < first || x >= last || y < 0 || y >= wing->h) {
                continue;
            }
            Color* pixel = wing->Row(y) + x;
            const int right_of = x - (left + dragon.w - 1);
            const int below = y - (top + dragon.h - 1);
            int far_x = left - x > right_of ? left - x : right_of;
            int far_y = top - y > below ? top - y : below;
            if (far_x <= 0 && far_y <= 0) {
                *pixel = dragon.Row(y - top)[x - left];
                continue;
            }
            const int far_off = far_x > far_y ? far_x : far_y;
            /* the shadow's rectangle: 4 pixels in from the upper left, 2 out at the lower right */
            far_x = left + 4 - x > right_of - 2 ? left + 4 - x : right_of - 2;
            far_y = top + 4 - y > below - 2 ? top + 4 - y : below - 2;
            const float shade_x = 1.0f - (far_x > 0 ? far_x : 0) / 9.0f;
            const float shade_y = 1.0f - (far_y > 0 ? far_y : 0) / 9.0f;
            const float shadow = shade_x > 0.0f && shade_y > 0.0f ? 0.35f * shade_x * shade_y : 0.0f;
            Scale(pixel, (far_off < 5 ? kGroove[far_off] : 1.0f) * (1.0f - shadow));
        }
    }
}

void MirrorRelief(Picture* dragon)
{
    for (int y = DRAGON_EDGE; y < dragon->h - DRAGON_EDGE; ++y) {
        Color* row = dragon->Row(y);
        for (int a = DRAGON_EDGE, b = dragon->w - DRAGON_EDGE - 1; a < b; ++a, --b) {
            const Color kept = row[a];
            row[a] = row[b];
            row[b] = kept;
        }
    }
}

/* Shade, the gap beside the window and, on the right wing, the window's shadow. A 5:5:5 picture
   has only three steps from the marble's color down to black: inside the shadow the colors
   between two steps go up or down by chance, else the shadow would end in stripes. */
void SetLight(int side, Picture* wing)
{
    unsigned int chance = 21;
    for (int y = 0; y < wing->h; ++y) {
        for (int x = 0; x < wing->w; ++x) {
            Color* pixel = wing->Row(y) + x;
            const int distance = side != 0 ? x : wing->w - 1 - x;
            Scale(pixel, kShade * (distance < GAP ? kGap[distance] : 1.0f));
            if (side == 0 || distance >= SHADOW) {
                continue;
            }
            const float t = (distance + 0.5f) / SHADOW;
            Scale(pixel, kShadow + (1.0f - kShadow) * t * t * (3.0f - 2.0f * t));
            chance = chance * 214013u + 2531011u;
            const float shift = (((chance >> 16) & 0x7fff) / 32768.0f - 0.5f) * 8.0f * (1.0f - t);
            for (int c = 0; c < 3; ++c) {
                pixel->c[c] += shift;
            }
        }
    }
}

unsigned short ScreenColor(const Color& color)
{
    unsigned int level[3];
    for (int i = 0; i < 3; ++i) {
        const float value = color.c[i] + 0.5f;
        /* not under one step: 0 is the see-through color */
        level[i] = value < 8.0f ? 1u : (value > 255.0f ? 31u : static_cast<unsigned int>(value) >> 3);
    }
    return static_cast<unsigned short>(0x8000u | (level[0] << 10) | (level[1] << 5) | level[2]);
}

/* The wing into the outer columns of a picture. */
void PutWing(const Picture& wing, int side, unsigned short* pixels, int width)
{
    for (int y = 0; y < wing.h; ++y) {
        unsigned short* row = pixels + static_cast<size_t>(y) * width + (side != 0 ? width - wing.w : 0);
        for (int x = 0; x < wing.w; ++x) {
            row[x] = ScreenColor(wing.Row(y)[x]);
        }
    }
}

} // namespace

bool ComposeWideWings(unsigned short* pixels, int width, int bar)
{
    Picture wall;
    if (!ReadFrame(kWall, 0, 2 * kWallWing, W8_GAME_H, &wall)) {
        CanvasLogLine("[WideArt] Data\\Wide\\WideWall.sti: missing or not 1068x480, no marble");
        return false;
    }
    Picture moulding;
    Picture dragon;
    const bool framed = bar >= kMouldingSide[1] + GAP &&
                        ReadFrame(kMouldingPath, MOULDING_FRAME, MOULDING_W, MOULDING_H, &moulding);
    /* the free marble between moulding and gap */
    const int room = bar - kMouldingSide[1] - GAP - 2 * DRAGON_MARGIN;
    const bool relief = framed && room >= SMALL_DRAGON_W &&
                        ReadFrame(kDragonPath, DRAGON_FRAME, DRAGON_W, DRAGON_H, &dragon);
    for (int side = 1; side >= 0; --side) {
        Picture wing;
        wing.Create(bar, W8_GAME_H);
        for (int y = 0; y < W8_GAME_H; ++y) {
            const Color* source = wall.Row(y) + (side != 0 ? kWallWing : kWallWing - bar);
            memcpy(wing.Row(y), source, static_cast<size_t>(bar) * sizeof(Color));
        }
        if (framed) {
            SetFrame(moulding, side, &wing);
        }
        if (relief) {
            if (side == 0) {
                MirrorRelief(&dragon);
            }
            const int first = side != 0 ? GAP : kMouldingSide[0];
            const int last = side != 0 ? bar - kMouldingSide[1] : bar - GAP;
            if (room >= DRAGON_W) {
                SetDragon(dragon, first, last, &wing);
            } else {
                Picture turned;
                Picture small;
                ScaleTurned(dragon, SMALL_DRAGON_W, &turned);
                ScaleTurned(turned, SMALL_DRAGON_H, &small);
                SetDragon(small, first, last, &wing);
            }
        }
        SetLight(side, &wing);
        PutWing(wing, side, pixels, width);
    }
    return true;
}

bool ComposeWideHudFrame(unsigned short* pixels, int width, int bar)
{
    Picture moulding;
    if (bar < kMouldingSide[1] ||
        !ReadFrame(kMouldingPath, MOULDING_FRAME, MOULDING_W, MOULDING_H, &moulding)) {
        return false;
    }
    for (int side = 0; side < 2; ++side) {
        Picture wing;
        wing.Create(bar, W8_GAME_H);
        SetFrame(moulding, side, &wing);
        PutWing(wing, side, pixels, width);
        /* only the moulding: the world is seen through the rest */
        const int inner = side != 0 ? width - bar : kMouldingSide[0];
        const int inner_w = bar - kMouldingSide[side];
        for (int y = MOULDING_ROWS; y < W8_GAME_H - MOULDING_ROWS; ++y) {
            memset(pixels + static_cast<size_t>(y) * width + inner, 0,
                   static_cast<size_t>(inner_w) * sizeof(*pixels));
        }
    }
    return true;
}
