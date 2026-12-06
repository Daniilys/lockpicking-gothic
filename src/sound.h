#ifndef SOUND_H
#define SOUND_H

#include "raylib.h"

#include <stdbool.h>

typedef struct {
    Sound move;
    Sound aligned;
    Sound wall;
    Sound broken;
    Sound unlock;
    bool ready;
} GameSounds;

GameSounds sound_load(void);
void sound_unload(GameSounds *sounds);

#endif
