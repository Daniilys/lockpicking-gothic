#include "sound.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void write_u16(unsigned char *bytes, unsigned int value)
{
    bytes[0] = (unsigned char)(value & 0xffU);
    bytes[1] = (unsigned char)((value >> 8U) & 0xffU);
}

static void write_u32(unsigned char *bytes, unsigned int value)
{
    bytes[0] = (unsigned char)(value & 0xffU);
    bytes[1] = (unsigned char)((value >> 8U) & 0xffU);
    bytes[2] = (unsigned char)((value >> 16U) & 0xffU);
    bytes[3] = (unsigned char)((value >> 24U) & 0xffU);
}

static Sound make_tone(float frequency, float end_frequency, float seconds,
                       float amplitude, bool noise, bool major_chord)
{
    const unsigned int sample_rate = 22050;
    const unsigned int samples = (unsigned int)(sample_rate * seconds);
    const unsigned int data_size = samples * 2U;
    const unsigned int file_size = 44U + data_size;
    unsigned char *wav = calloc(file_size, 1U);
    if (wav == NULL) {
        return (Sound){ 0 };
    }

    memcpy(wav, "RIFF", 4);
    write_u32(wav + 4, file_size - 8U);
    memcpy(wav + 8, "WAVEfmt ", 8);
    write_u32(wav + 16, 16U);
    write_u16(wav + 20, 1U);
    write_u16(wav + 22, 1U);
    write_u32(wav + 24, sample_rate);
    write_u32(wav + 28, sample_rate * 2U);
    write_u16(wav + 32, 2U);
    write_u16(wav + 34, 16U);
    memcpy(wav + 36, "data", 4);
    write_u32(wav + 40, data_size);

    double phase = 0.0;
    double chord_phases[3] = { 0.0, 0.0, 0.0 };
    float previous_noise = 0.0f;
    uint32_t noise_state = 0x6d2b79f5U;
    const float chord_frequencies[3] = { 523.25f, 659.25f, 783.99f };
    for (unsigned int i = 0; i < samples; ++i) {
        const float progress = (float)i / (float)samples;
        const float current_frequency = frequency + (end_frequency - frequency) * progress;
        const float envelope = (1.0f - progress) * amplitude;
        float signal = sinf((float)phase);
        if (major_chord) {
            signal = 0.0f;
            for (int note = 0; note < 3; ++note) {
                const float note_start = (float)note * 0.22f;
                const float note_envelope =
                    fmaxf(0.0f, fminf(1.0f, (progress - note_start) * 8.0f));
                signal += sinf((float)chord_phases[note]) * note_envelope / 3.0f;
                chord_phases[note] += (double)(2.0f * PI * chord_frequencies[note] /
                                               (float)sample_rate);
            }
        }
        if (noise) {
            noise_state ^= noise_state << 13U;
            noise_state ^= noise_state >> 17U;
            noise_state ^= noise_state << 5U;
            const float white_noise = (float)(noise_state & 0xffffU) / 32767.5f - 1.0f;
            signal += (white_noise - previous_noise) * 0.22f;
            previous_noise = white_noise;
        }
        const int16_t sample = (int16_t)(signal * envelope * 32767.0f);
        write_u16(wav + 44U + i * 2U, (uint16_t)sample);
        phase += (double)(2.0f * PI * current_frequency / (float)sample_rate);
    }

    Wave wave = LoadWaveFromMemory(".wav", wav, (int)file_size);
    Sound sound = (Sound){ 0 };
    if (wave.data != NULL) {
        sound = LoadSoundFromWave(wave);
        UnloadWave(wave);
    }
    free(wav);
    return sound;
}

GameSounds sound_load(void)
{
    GameSounds sounds = { 0 };
    sounds.move = make_tone(600.0f, 520.0f, 0.04f, 0.35f, true, false);
    sounds.aligned = make_tone(880.0f, 880.0f, 0.14f, 0.45f, false, false);
    sounds.wall = make_tone(140.0f, 95.0f, 0.16f, 0.65f, false, false);
    sounds.broken = make_tone(900.0f, 180.0f, 0.22f, 0.7f, false, false);
    sounds.unlock = make_tone(523.25f, 1046.5f, 0.42f, 0.5f, false, true);
    sounds.ready = true;
    return sounds;
}

void sound_unload(GameSounds *sounds)
{
    if (!sounds->ready) {
        return;
    }
    UnloadSound(sounds->move);
    UnloadSound(sounds->aligned);
    UnloadSound(sounds->wall);
    UnloadSound(sounds->broken);
    UnloadSound(sounds->unlock);
    sounds->ready = false;
}
