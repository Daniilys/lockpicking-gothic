#ifndef CUSTOM_LOCKS_H
#define CUSTOM_LOCKS_H

#include "lock_sim.h"

#define MAX_CUSTOM_LOCKS 32

int custom_locks_load(const char *path, LockPreset *locks, int capacity);
bool custom_locks_save(const char *path, const LockPreset *locks, int count);

#endif
