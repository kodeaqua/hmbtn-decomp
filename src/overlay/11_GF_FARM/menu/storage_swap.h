#ifndef STORAGE_SWAP_H
#define STORAGE_SWAP_H

/* Swapping items between the stores and the player. */

#include <sys/types.h>
#include <libgte.h>
#include <libgpu.h>
#include <libgs.h>

void storage_swap_begin(void);
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
void storage_swap_set_bin(s32 bin);
#endif
void storage_swap_tick(void);


#endif /* STORAGE_SWAP_H */
