#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint8_t* jim64_debug_rdram(void);
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    Jim64State s; unsigned btn = argc > 3 ? strtoul(argv[3], 0, 16) : JIM64_BTN_B;
    for (int f = 0; f < 50; f++) {
        Jim64Inputs in = {0}; in.cam_look_z = 1;
        if (f >= 5 && f < (getenv("HOLD") ? 5 + atoi(getenv("HOLD")) : 7)) in.buttons = (uint16_t)btn;
        jim64_jim_tick(0, &in, &s, NULL, NULL);
        Jim64Attack at[JIM64_MAX_ATTACKS]; int na = jim64_get_attacks(0, at, JIM64_MAX_ATTACKS);
        for (int i = 0; i < na; i++) printf("   attack kind %d w %d pos %.1f %.1f %.1f r %.1f h %08X\n", at[i].kind, at[i].weapon, at[i].position[0], at[i].position[1], at[i].position[2], at[i].radius, at[i].handle);
        if (getenv("HITAT") && f == atoi(getenv("HITAT")) && na) jim64_attack_hit(0, at[na-1].handle);
        printf("f%02d action %u anim %d pos %.1f %.1f %.1f\n", f, s.action, s.anim_id, s.position[0], s.position[1], s.position[2]);
    }
}
