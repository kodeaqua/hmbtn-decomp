/* The UI icons: the sprite sheet they are drawn from and the numbered icons. */
#include "types.h"
#include "anim.h"
#include "farm_state.h"
#include "ui_icons.h"

static void ui_draw_icon(u_long *ot, s32 icon, s32 frame, s16 x, s16 y);

u8 ui_icon_cycle;
/* Frame counter kept as a seconds field: 0..59. */
u8 ui_icon_tick;

/* The blink cycle is UI_BLINK_CYCLE steps, and the icons change phase every UI_BLINK_PHASE. */
#define UI_BLINK_CYCLE 120
#define UI_BLINK_PHASE 30
#define UI_TICK_SECONDS 60

void ui_draw_icon_2a(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x2A, 0, x, y);
}

void ui_draw_icon_27_0(u_long *ot, short x, short y) {
    ui_draw_icon(ot, 0x27, 0, x, y);
}

void ui_draw_icon_27_2(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x27, 2, x, y);
}

void ui_draw_icon_27_1(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x27, 1, x, y);
}

void ui_draw_icon_27_3(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x27, 3, x, y);
}

/* Advance the blink cycle one step, or reset it when advance is -1. */
void ui_blink_tick(signed short advance) {
    if (advance != -1) {
        ui_icon_cycle = ui_icon_cycle + 1;
        ui_icon_cycle = ui_icon_cycle - ((ui_icon_cycle / UI_BLINK_CYCLE) * UI_BLINK_CYCLE);
    } else {
        ui_icon_cycle = 0;
    }
}

void ui_draw_icon_29_phase(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x29, (ui_icon_cycle / UI_BLINK_PHASE) & 0xFF, x, y);
}

void ui_draw_icon_28_phase(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0x28, (ui_icon_cycle / UI_BLINK_PHASE) & 0xFF, x, y);
}

void ui_draw_icon_0d_phase(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0xD, (ui_icon_cycle / UI_BLINK_PHASE) & 0xFF, x, y);
}

void ui_draw_icon_0c_phase(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0xC, (ui_icon_cycle / UI_BLINK_PHASE) & 0xFF, x, y);
}

void ui_draw_icon_0b_1(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 0xB, 1, x, y);
}

void ui_draw_icon_18_sub(u_long *ot, s16 x, s16 y, s16 sub) {
    ui_draw_icon(ot, 0x18, sub, x, y);
}

void ui_draw_icon_1e(u_long *ot, s16 x, s16 y) {
    ui_draw_icon(ot, 0x1E, 0, x, y);
}

/* Advance the seconds tick, or reset it when advance is -1. */
void ui_blink_tick_60(signed short advance) {
    if (advance != -1) {
        ui_icon_tick = (ui_icon_tick + 1) & 0xFF;
        ui_icon_tick = ui_icon_tick - ((ui_icon_tick / UI_TICK_SECONDS) * UI_TICK_SECONDS);
    } else {
        ui_icon_tick = 0;
    }
}

void ui_draw_icon_07_phase(u_long *ot, signed short x, signed short y) {
    ui_draw_icon(ot, 7, (ui_icon_tick / 30) & 0xFF, x, y);
}

void ui_draw_icon_2b_sub(u_long *ot, s16 x, s16 y, s16 sub) {
    ui_draw_icon(ot, 0x2B, sub, x, y);
}

AnimState ui_icon_anim;

/* Draw one UI icon from the shared icon animation, binding its file on first use. */
static void ui_draw_icon(u_long *ot, s32 icon, s32 frame, s16 x, s16 y) {
    if (ui_icon_anim.source != (AnimFile *)farm_area.stageData) {
        anim_bind_file(&ui_icon_anim, (AnimFile *)farm_area.stageData);
    }
    anim_draw_sprt_cursor(ot, &ui_icon_anim, icon & 0xFF, frame & 0xFF, x, y);
}
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
#include "main.h"
#include "prim.h"
/* An icon with its colors scaled by `shade`; 0x80 draws it as it is. */
void vbtn_icon_draw(u_long *ot, s32 icon, s16 x, s16 y, s32 shade) {
    PrimCursor work;
    u8 *end;

    work.bytes = gs_work_alloc(0);
    ui_draw_icon(ot, icon, 0, x, y);
    end = gs_work_alloc(0);
    while (work.bytes < end) {
        setRGB0(work.sprt, shade, shade, shade);
        work.sprt++;
        work.mode++;
    }
}

/* As vbtn_icon_draw, `scale` 0x1000 being its own size. */
void vbtn_icon_draw_scaled(u_long *ot, s32 icon, s16 x, s16 y, s32 scale, s32 shade) {
    POLY_FT4 *quad = gs_work_alloc(0);
    POLY_FT4 *end;

    if (ui_icon_anim.source != (AnimFile *)farm_area.stageData) {
        anim_bind_file(&ui_icon_anim, (AnimFile *)farm_area.stageData);
    }
    end = sprite_draw_frame(ot, quad, &ui_icon_anim, icon, 0, x, y, scale, scale, 0, 0, -1, -1, -1, -1);
    gs_work_release(end);
    for (; quad < end; quad++) {
        setRGB0(quad, shade, shade, shade);
    }
}

/* An item's picture, 32 x 32 of 4 bits in VRAM, drawn `size` wide and high. */
void vbtn_picture_draw(u_long *ot, s32 vramX, s32 vramY, s32 clutX, s32 clutY, s16 x, s16 y, s32 size, s32 shade) {
    POLY_FT4 *quad = gs_work_alloc(0);

    setPolyFT4(quad);
    setRGB0(quad, shade, shade, shade);
    setXYWH(quad, x, y, size, size);
    setUVWH(quad, (vramX & 0x3F) * 4, vramY & 0xFF, 32, 32);
    quad->tpage = getTPage(0, 0, vramX & ~0x3F, vramY & ~0xFF);
    quad->clut = getClut(clutX, clutY);
    addPrim(ot, quad);
    gs_work_release(quad + 1);
}
#endif
