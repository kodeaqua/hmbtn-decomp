/* The farm's menu screens, run every frame in order, and their open and close hooks. */

#include <sys/types.h>
#include <libgte.h>
#include <libgpu.h>
#include <memory.h>
#include "calendar.h"
#include "farm_main.h"
#include "house.h"
#include "item_storage.h"
#include "menus.h"
#include "options_menu.h"
#include "photo_album.h"
#include "shop_page.h"
#include "status_pages.h"
#include "storage_swap.h"
#include "ui_icons.h"

#if defined(VBTN_NATIVE) && VBTN_ENHANCE
#include "afile.h"
#include "event_flags.h"
#include "farm_state.h"
#include "main.h"
#include "menu_window.h"
#include "player.h"
#include "prim.h"
#include "texture_pack.h"

/* The swimming race's file and the place of its texture pack; its five faces, best first, are 24x24
 * sprites with a palette each. What is drawn of them, 15x15 from (4, 5), goes above the chore art of
 * player.c. No art of the farm uses that part of VRAM, but an event's sprites can (hud_art_restore). */
#define FACES_FILE 0x7F7D000
#define FACES_SIZE 0x12800
#define FACES_PACK 0x1C88
#define FACES_COUNT 5
#define FACE_LEFT 4
#define FACE_TOP 5
#define FACE_SIZE 15
#define FACE_CLUT_Y 490
#define FACE_X(face) (816 + (face) % 4 * 4)
#define FACE_Y(face) (304 + (face) / 4 * FACE_SIZE)
#define FACE_VRAM_CLUT_X 816
#define FACE_VRAM_CLUT_Y 334
/* Where a whole face is unpacked: the first slot of the rucksack's pictures. */
#define FACE_UNPACK_X 832
#define FACE_UNPACK_Y 187
/* The shared icon sheet's small heart. */
#define HEART_X 867
#define HEART_Y 53
#define HEART_CLUT_X 832
#define HEART_CLUT_Y 121
#define HEART_STAMINA 10 /* what a heart stands for, and what a power berry adds */

/* Load the faces without their speech bubble: its light greys become clear in the palettes. Call it
 * before the rucksack's pictures are loaded. */
void condition_load(void)
{
    static const s16 places[FACES_COUNT][2] = {{338, 256}, {344, 256}, {414, 324}, {489, 390}, {459, 396}};
    ImageBank *pack = (ImageBank *)(STAGING_BUFFER + FACES_PACK);
    BankImage *image = pack->images, *next;
    s32 count, i, j;

    afile_read_sectors(0, FACES_FILE, FACES_SIZE, 0, STAGING_BUFFER);
    for (count = pack->count; count > 0; count--, image = next) {
        next = BANK_NEXT(image, image->sizeFlags & 0xFFFFFF);
        for (i = 0; i < FACES_COUNT; i++) {
            if (image->x == places[i][0] && image->y == places[i][1]) {
                /* A pack of this one image: its header takes the place of the last bytes before it. */
                ImageBank *one = (ImageBank *)image - 1;
                RECT rect = {FACE_UNPACK_X + FACE_LEFT / 4, FACE_UNPACK_Y + FACE_TOP, 4, FACE_SIZE};
                one->type = 0x0D;
                one->count = 1;
                texture_pack_load_at(one, FACE_UNPACK_X - image->x, FACE_UNPACK_Y - image->y, 0, 0);
                MoveImage(&rect, FACE_X(i), FACE_Y(i));
                DrawSync(0);
            } else if (image->x == 256 && image->y == FACE_CLUT_Y + i) {
                RECT rect = {FACE_VRAM_CLUT_X, FACE_VRAM_CLUT_Y + i, 16, 1};
                u16 colors[16];
                memcpy(colors, image->data, sizeof(colors));
                for (j = 0; j < 16; j++) {
                    s32 red = colors[j] & 31;
                    if (red > 12 && red == (colors[j] >> 5 & 31) && red == (colors[j] >> 10 & 31)) {
                        colors[j] = 0;
                    }
                }
                LoadImage(&rect, (u_long *)colors);
                DrawSync(0);
            }
        }
    }
}

/* The faces and the chore art of player.c, as VRAM holds them. */
static RECT hud_art_rect = {816, 304, 16, 200};
static u32 hud_art[16 * 200 / 2];

/* Keep a copy of that art, for hud_art_restore. */
void hud_art_keep(void)
{
    DrawSync(0);
    StoreImage(&hud_art_rect, (u_long *)hud_art);
    DrawSync(0);
}

/* Put the art back once an event is over: its sprites, not used after it, may lie there. */
static void hud_art_restore(void)
{
    static s32 busy;
    s32 before = busy;

    busy = event_flag_get(EVENT_FLAG_REQUEST_BUSY);
    if (before && !busy) {
        LoadImage(&hud_art_rect, (u_long *)hud_art);
    }
}

/* A 4-bit picture from VRAM, `shade` 0x80 as it is. */
void vbtn_vram_sprite(u_long *ot, s32 vramX, s32 vramY, s32 left, s32 clutX, s32 clutY, s32 x, s32 y,
                      s32 w, s32 h, s32 shade)
{
    PrimCursor work;

    work.bytes = gs_work_alloc(0);
    setSprt(work.sprt);
    setRGB0(work.sprt, shade, shade, shade);
    setXY0(work.sprt, x, y);
    setWH(work.sprt, w, h);
    setUV0(work.sprt, (vramX & 0x3F) * 4 + left, vramY);
    work.sprt->clut = getClut(clutX, clutY);
    addPrim(ot, work.sprt);
    work.sprt++;
    setDrawTPage(work.mode, 1, 1, getTPage(0, 0, vramX & ~0x3F, vramY & ~0xFF));
    addPrim(ot, work.mode);
    work.mode++;
    gs_work_release(work.bytes);
}

/* The player's condition at the top left: a face for the fatigue and a heart for every ten of the
 * maximum stamina, dark where it is used up. */
static void condition_draw(void)
{
    const FarmPlayer *player = &game_state.player;
    u_long *ot = current_frame->otTags[0];
    s32 count = (player->maxStamina + HEART_STAMINA - 1) / HEART_STAMINA;
    s32 rows = (count + 9) / 10;
    s32 face = player->fatigue / 20;
    s32 i;

    if (face >= FACES_COUNT) {
        face = FACES_COUNT - 1;
    }
    window_frame_draw_at(&ot[36], 1, 14, 16, 112, rows > 2 ? 6 + 9 * rows : 24);
    vbtn_vram_sprite(&ot[35], FACE_X(face), FACE_Y(face), 0, FACE_VRAM_CLUT_X, FACE_VRAM_CLUT_Y + face,
                     19, 20, FACE_SIZE, FACE_SIZE, 0x80);
    for (i = 0; i < count; i++) {
        s32 x = 40 + 8 * (i % 10);
        s32 y = (rows == 1 ? 24 : 19) + 9 * (i / 10);
        s32 left = player->stamina - HEART_STAMINA * i;
        s32 w = left >= HEART_STAMINA ? 8 : left > 0 ? 4 : 0;

        if (w) { /* the first one added is drawn last */
            vbtn_vram_sprite(&ot[35], HEART_X, HEART_Y, 0, HEART_CLUT_X, HEART_CLUT_Y, x, y, w, 8, 0x80);
        }
        if (w < 8) {
            vbtn_vram_sprite(&ot[35], HEART_X, HEART_Y, 0, HEART_CLUT_X, HEART_CLUT_Y, x, y, 8, 8, 0x26);
        }
    }
}
#endif
/* Run each menu screen's per-frame step, in order. */
void item_storage_reset(void) {
    ui_blink_tick(0);
    item_result_step();
    farm_calendar_frame();
    storage_swap_tick();
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
    extern int vbtn_condition_on(void);
    hud_art_restore();
    const u_long *clock = current_frame->otTags[0] ? &current_frame->otTags[0][36] : NULL; /* its window's layer */
    u_long before = clock ? *clock : 0;
#endif
    status_latch_draw_clock();
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
    if (clock && *clock != before && vbtn_condition_on()) { /* shown exactly when the clock is */
        condition_draw();
    }
#endif
    options_menu_close();
    cooking_menu_tick();
    options_pick_tick();
    status_page_step();
    shop_menu_tick();
    photo_viewer_step();
    photo_sequence_tick();
}

/* Empty hook, called by the farm reset. */
void farm_reset_hook(void) {
}

/* Empty hook: called when the calendar opens. */
void calendar_open_hook(void) {
}

/* Empty hook: called when the calendar closes. */
void calendar_close_hook(void) {
}

/* The calendar's close hook runs when this is 1 (it always is). */
int calendar_close_hook_enabled(void) {
    return 1;
}

/* Unused: unpauses the farm. */
static void item_storage_unpause(void) {
    farm_unpause();
}

/* Unused empty stub. */
static void item_storage_stub_1(void) {
}

/* Unused: always 1. */
static int item_storage_stub_2(void) {
    return 1;
}
