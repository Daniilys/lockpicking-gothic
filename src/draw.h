#ifndef DRAW_H
#define DRAW_H

#include "lock_sim.h"

void draw_lock(const LockGame *game, float *visual_positions, float delta_time,
               float shake, float flash_time, int flash_plate);
void draw_history(LockGame *game, int *scroll);
void draw_bottom(const LockGame *game);

#endif
