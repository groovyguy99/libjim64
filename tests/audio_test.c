// Ticks Jim through jump / fire / whip, runs the game's audio each frame and writes tests/out/jim_audio.wav.
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static int16_t pcm[44100 * 2 * 20];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    if (jim64_global_init(rom, rn, st, sn, NULL, NULL)) return 1;
    jim64_jim_create(0, 0, 0);
    Jim64State s; Jim64SoundEvents ev;
    uint32_t total = 0, nonzero = 0;
    for (int f = 0; f < 300; f++) {
        Jim64Inputs in = { 0 };
        if (f >= 20 && f < 120) in.stick_y = 1;
        if ((f >= 40 && f < 50) || (f >= 200 && f < 210)) in.buttons |= JIM64_BTN_A;
        if (f >= 140 && f < 170) in.buttons |= JIM64_BTN_B;
        if (f >= 240 && f < 250) in.buttons |= JIM64_BTN_Z;
        jim64_jim_tick(0, &in, &s, NULL, &ev);
        for (int i = 0; i < ev.count; i++) printf("frame %3d sound %u (action %u)\n", f, ev.ids[i], s.action);
        // 30 Hz game: two audio frames per tick
        for (int k = 0; k < 2; k++) {
            if (total > 44100 * 19) break;
            uint32_t n = jim64_audio_tick(0, 735, pcm + total * 2);
            for (uint32_t i = 0; i < n * 2; i++) if (pcm[total * 2 + i]) nonzero++;
            total += n;
        }
    }
    FILE* o = fopen(argv[3], "wb");
    uint32_t bytes = total * 4, v;
    fwrite("RIFF", 1, 4, o); v = 36 + bytes; fwrite(&v, 4, 1, o); fwrite("WAVEfmt ", 1, 8, o);
    v = 16; fwrite(&v, 4, 1, o); uint16_t h = 1; fwrite(&h, 2, 1, o); h = 2; fwrite(&h, 2, 1, o);
    v = JIM64_AUDIO_RATE; fwrite(&v, 4, 1, o); v = JIM64_AUDIO_RATE * 4; fwrite(&v, 4, 1, o); h = 4; fwrite(&h, 2, 1, o); h = 16; fwrite(&h, 2, 1, o);
    fwrite("data", 1, 4, o); fwrite(&bytes, 4, 1, o); fwrite(pcm, 4, total, o); fclose(o);
    printf("audio frames %u, nonzero samples %u\n", total, nonzero);
    return 0;
}
