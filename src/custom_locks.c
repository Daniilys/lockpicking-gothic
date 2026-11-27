#include "custom_locks.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CUSTOM_NAME_MAX 64

static const char *skip_space(const char *text)
{
    while (*text != '\0' && isspace((unsigned char)*text)) {
        ++text;
    }
    return text;
}

static bool parse_int(const char **cursor, int *value)
{
    char *end = NULL;
    *cursor = skip_space(*cursor);
    long parsed = strtol(*cursor, &end, 10);
    if (end == *cursor) {
        return false;
    }
    *value = (int)parsed;
    *cursor = end;
    return true;
}

static bool find_key(const char **cursor, const char *object_end, const char *key)
{
    const char *found = strstr(*cursor, key);
    if (found == NULL || found >= object_end) {
        return false;
    }
    found = strchr(found + strlen(key), ':');
    if (found == NULL || found >= object_end) {
        return false;
    }
    *cursor = found + 1;
    return true;
}

static bool parse_int_array(const char **cursor, const char *object_end,
                            int8_t *values, int count)
{
    *cursor = skip_space(*cursor);
    if (**cursor != '[') {
        return false;
    }
    ++*cursor;
    for (int i = 0; i < count; ++i) {
        int value = 0;
        if (!parse_int(cursor, &value) || value < MIN_POS || value > MAX_POS) {
            return false;
        }
        values[i] = (int8_t)value;
        *cursor = skip_space(*cursor);
        if (i + 1 < count) {
            if (**cursor != ',') {
                return false;
            }
            ++*cursor;
        }
    }
    *cursor = skip_space(*cursor);
    if (**cursor != ']' || *cursor >= object_end) {
        return false;
    }
    ++*cursor;
    return true;
}

static bool parse_name(const char **cursor, const char *object_end, char *name)
{
    *cursor = skip_space(*cursor);
    if (**cursor != '"') {
        return false;
    }
    ++*cursor;
    size_t length = 0;
    while (**cursor != '"' && *cursor < object_end &&
           **cursor != '\\' && length + 1 < CUSTOM_NAME_MAX) {
        name[length++] = **cursor;
        ++*cursor;
    }
    name[length] = '\0';
    if (**cursor != '"' || length == 0) {
        return false;
    }
    ++*cursor;
    return true;
}

static bool parse_link_array(const char **cursor, const char *object_end,
                             int8_t links[MAX_PLATES][MAX_PLATES], int count)
{
    *cursor = skip_space(*cursor);
    if (**cursor != '[') {
        return false;
    }
    ++*cursor;
    for (int row = 0; row < count; ++row) {
        int8_t row_values[MAX_PLATES] = { 0 };
        if (!parse_int_array(cursor, object_end, row_values, count)) {
            return false;
        }
        for (int col = 0; col < count; ++col) {
            if (row_values[col] < -1 || row_values[col] > 1) {
                return false;
            }
            links[row][col] = row_values[col];
        }
        *cursor = skip_space(*cursor);
        if (*cursor >= object_end) {
            return false;
        }
        if (row + 1 < count) {
            if (**cursor != ',') {
                return false;
            }
            ++*cursor;
        }
    }
    *cursor = skip_space(*cursor);
    return **cursor == ']' && *cursor < object_end;
}

static bool parse_object(const char *object_start, const char *object_end,
                         LockPreset *lock)
{
    memset(lock, 0, sizeof(*lock));

    const char *cursor = object_start;
    if (!find_key(&cursor, object_end, "\"name\"")) {
        return false;
    }
    char name[CUSTOM_NAME_MAX];
    if (!parse_name(&cursor, object_end, name)) {
        return false;
    }
    char *owned_name = (char *)malloc(strlen(name) + 1U);
    if (owned_name == NULL) {
        return false;
    }
    strcpy(owned_name, name);
    lock->name = owned_name;

    cursor = object_start;
    if (!find_key(&cursor, object_end, "\"plate_count\"")) {
        return false;
    }
    int plate_count = 0;
    if (!parse_int(&cursor, &plate_count) ||
        plate_count < 4 || plate_count > MAX_PLATES) {
        return false;
    }
    lock->plate_count = plate_count;

    cursor = object_start;
    if (!find_key(&cursor, object_end, "\"initial_pins\"")) {
        return false;
    }
    if (!parse_int_array(&cursor, object_end, lock->initial_pins, plate_count)) {
        return false;
    }

    cursor = object_start;
    if (!find_key(&cursor, object_end, "\"initial_links\"")) {
        return false;
    }
    if (!parse_link_array(&cursor, object_end, lock->initial_links, plate_count)) {
        return false;
    }

    for (int i = 0; i < plate_count; ++i) {
        if (lock->initial_links[i][i] != 1) {
            return false;
        }
    }
    return true;
}

int custom_locks_load(const char *path, LockPreset *locks, int capacity)
{
    if (path == NULL || locks == NULL || capacity <= 0) {
        return 0;
    }
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }
    long size = ftell(file);
    if (size <= 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    char *text = (char *)malloc((size_t)size + 1U);
    if (text == NULL) {
        fclose(file);
        return 0;
    }
    const size_t read_size = fread(text, 1, (size_t)size, file);
    fclose(file);
    text[read_size] = '\0';

    int count = 0;
    const char *cursor = text;
    while (count < capacity) {
        cursor = strchr(cursor, '{');
        if (cursor == NULL) {
            break;
        }
        const char *end = strchr(cursor, '}');
        if (end == NULL) {
            break;
        }
        LockPreset lock;
        if (parse_object(cursor, end + 1, &lock)) {
            locks[count++] = lock;
        }
        cursor = end + 1;
    }
    free(text);
    return count;
}

static void write_string(FILE *file, const char *text)
{
    fputc('"', file);
    for (; *text != '\0'; ++text) {
        if (*text == '"' || *text == '\\') {
            fputc('\\', file);
        }
        fputc((unsigned char)*text, file);
    }
    fputc('"', file);
}

bool custom_locks_save(const char *path, const LockPreset *locks, int count)
{
    if (path == NULL || (count > 0 && locks == NULL)) {
        return false;
    }
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }

    fputs("[\n", file);
    for (int i = 0; i < count; ++i) {
        if (locks[i].plate_count < 4 || locks[i].plate_count > MAX_PLATES) {
            fclose(file);
            return false;
        }
        fputs("  {\n    \"name\": ", file);
        write_string(file, locks[i].name);
        fprintf(file, ",\n    \"plate_count\": %d,\n    \"initial_pins\": [", locks[i].plate_count);
        for (int pin = 0; pin < locks[i].plate_count; ++pin) {
            if (pin > 0) fputs(", ", file);
            fprintf(file, "%d", locks[i].initial_pins[pin]);
        }
        fputs("],\n    \"initial_links\": [\n", file);
        for (int row = 0; row < locks[i].plate_count; ++row) {
            fputs("      [", file);
            for (int col = 0; col < locks[i].plate_count; ++col) {
                if (col > 0) fputs(", ", file);
                fprintf(file, "%d", locks[i].initial_links[row][col]);
            }
            fputs(row + 1 < locks[i].plate_count ? "],\n" : "]\n", file);
        }
        fputs("    ]\n  }", file);
        fputs(i + 1 < count ? ",\n" : "\n", file);
    }
    fputs("]\n", file);
    bool ok = fflush(file) == 0 && !ferror(file);
    fclose(file);
    return ok;
}
