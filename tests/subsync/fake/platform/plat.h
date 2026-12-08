/* tests/subsync: the one call subsync.c makes into the platform layer (the real header pulls SDL in) */
#ifndef SB_PLAT_H
#define SB_PLAT_H
static inline void plat_thread_background(int nice) { (void)nice; }
#endif
