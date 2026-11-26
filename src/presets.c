#include "presets.h"

#include <stddef.h>

#define IDENTITY4 \
    { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } }

static const LockPreset presets[PRESET_COUNT] = {
    {
        "Tutorial Chest", 4,
        { -2, 1, 3, -1 },
        IDENTITY4
    },
    {
        "Guard's Footlocker", 4,
        { -1, -2, 2, -2 },
        {
            { 1, 1, 0, 0 },
            { 0, 1, 0, 0 },
            { 0, 0, 1, -1 },
            { 0, 0, 0, 1 }
        }
    },
    {
        "Merchant's Strongbox", 5,
        { 2, 1, -1, -2, -2 },
        {
            { 1, 1, 0, 0, 0 },
            { 0, 1, -1, 0, 0 },
            { 0, 0, 1, 0, 0 },
            { 0, 0, 0, 1, 1 },
            { 0, 0, 0, 0, 1 }
        }
    },
    {
        "Magistrate's Vault", 6,
        { -2, 2, -1, 1, -3, 2 },
        {
            { 1, 1, 0, 0, 0, 0 },
            { -1, 1, 0, 0, 0, 0 },
            { 0, 0, 1, -1, 0, 0 },
            { 0, 0, 0, 1, 0, 0 },
            { 0, 0, 0, 0, 1, 0 },
            { 0, 0, 0, 0, 0, 1 }
        }
    },
    {
        "Old Camp Treasury", 7,
        { 2, 2, 0, 2, 0, 2, 0 },
        {
            { 1, 1, 0, 0, 0, 0, 0 },
            { 0, 1, -1, 0, 0, 0, 0 },
            { 0, 0, 1, 1, 0, 0, 0 },
            { 0, 0, 0, 1, -1, 0, 0 },
            { 0, 0, 0, 0, 1, 1, 0 },
            { 0, 0, 0, 0, 0, 1, -1 },
            { 1, 0, 0, 0, 0, 0, 1 }
        }
    }
};

const LockPreset *presets_get(int index)
{
    if (index < 0 || index >= PRESET_COUNT) {
        return NULL;
    }
    return &presets[index];
}
