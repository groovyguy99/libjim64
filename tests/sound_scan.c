// sound_scan <rom> <state> <voice 0/1> <first hex> <last hex> [wavdir]
// Plays each id through jim64_play_sound and reports how long it is audible (and writes WAVs).
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static void wav(const char* path, const int16_t* pcm, uint32_t frames) {
    FILE* f = fopen(path, "wb"); if (!f) return;
    uint32_t data = frames * 4, rate = 44100, br = rate * 4, sz = 36 + data; uint16_t fmt = 1, ch = 2, ba = 4, bits = 16; uint32_t sixteen = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&sixteen, 4, 1, f);
    fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(pcm, 4, frames, f); fclose(f);
}
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    int voice = atoi(argv[3]); int first = strtol(argv[4], 0, 16), last = strtol(argv[5], 0, 16);
    const char* dir = argc > 6 ? argv[6] : NULL;
    jim64_global_init(rom, rn, st, sn, NULL, NULL);
    static int16_t all[44100 * 2 * 8];
    for (int id = first; id <= last; id++) {
        jim64_jim_create(0, 0, 0);
        Jim64Inputs in = {0}; in.cam_look_z = 1; Jim64State s;
        for (int t = 0; t < 10; t++) { jim64_jim_tick(0, &in, &s, NULL, NULL); int16_t tmp[4096]; jim64_audio_tick(0, 1470, tmp); }
        jim64_play_sound(0, (uint16_t)id, voice);
        uint32_t total = 0; int last_loud = -1, first_loud = -1; long peak = 0;
        for (int t = 0; t < 30 * 6; t++) {
            jim64_jim_tick(0, &in, &s, NULL, NULL);
            int16_t tmp[4096]; uint32_t n = jim64_audio_tick(0, 1470, tmp);
            int loud = 0;
            for (uint32_t i = 0; i < n * 2; i++) { int v = abs(tmp[i]); if (v > 800) loud = 1; if (v > peak) peak = v; }
            if (loud) { last_loud = t; if (first_loud < 0) first_loud = t; }
            if (total + n <= 44100 * 8) { memcpy(all + total * 2, tmp, n * 4); total += n; }
        }
        jim64_jim_delete(0);
        if (last_loud >= 0) {
            printf("%s %03X  %.2fs peak %ld\n", voice ? "voice" : "sfx", id, (last_loud - first_loud + 1) / 30.0, peak);
            if (dir) { char p[512]; snprintf(p, sizeof p, "%s/%s_%03X.wav", dir, voice ? "voice" : "sfx", id); wav(p, all, total); }
        }
        fflush(stdout);
    }
}
