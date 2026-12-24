#ifndef HEART_H
#define HEART_H


/* The heart shown for a villager, by affection level. */
#include <sys/types.h>
#include <libgte.h>
#include <libgpu.h>
#include <libgs.h>

void heart_icon_draw(void);
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
void vbtn_heart_draw(u_long *ot, s32 slot, s16 x, s16 y);
#endif

#endif /* HEART_H */
