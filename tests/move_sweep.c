// Scripted input sweep: prints Jim's action / anim / sounds whenever they change.
// move_sweep <rom> <state> "<n>:<btn hex>[:sx:sy]|dmg:<amt>|kill|wait:<n>, ..."
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
// Test world: flat floor at 0; for z > 20 the floor has surface $SURF; $LEDGE: a 9-high block for z > 40.
static int g_surf, g_ledge; static float g_lh = 9.0f;
static float t_floor(void* u, float x, float y, float z, float n[3], int* surf) {
    n[0] = 0; n[1] = 1; n[2] = 0; *surf = z > 20 ? g_surf : 0;
    if (g_ledge && z > 40 && y >= g_lh - 0.5f) return g_lh;
    if (getenv("PIT") && z > 20) { *surf = 7; return -10000.0f; }
    return 0.0f;
}
static int t_walls(void* u, float p[3], float r, float n[3]) {
    if (g_ledge && p[1] < g_lh - 0.1f && p[2] + r > 40.0f) { p[2] = 40.0f - r; n[0] = 0; n[1] = 0; n[2] = -1; return 1; }
    return 0;
}
static float t_ceil(void* u, float x, float y, float z) { return getenv("CEIL") ? (float)atof(getenv("CEIL")) : 20000.0f; }
static float t_water(void* u, float x, float z) { return (getenv("WATER") && z > 20) ? 3.0f : -10000.0f; }
static const Jim64Collision t_col = { t_floor, t_walls, t_ceil, t_water };
static int frame; static Jim64State s; static unsigned last_action = 999, last_anim = 999; static int last_hp = -1;
static long loud;
static void step(unsigned btn, float sx, float sy) {
    Jim64Inputs in = {0}; in.cam_look_z = 1; in.buttons = (uint16_t)btn; in.stick_x = sx; in.stick_y = sy;
    Jim64SoundEvents snd = {0};
    jim64_jim_tick(0, &in, &s, NULL, &snd);
    static int16_t pcm[4096]; uint32_t n = jim64_audio_tick(0, 1470, pcm);
    for (uint32_t i = 0; i < n * 2; i++) if (pcm[i] > 2000 || pcm[i] < -2000) loud++;
    if (getenv("TRACE") || s.action != last_action || s.anim_id != last_anim || snd.count || s.health != last_hp) { last_hp = s.health;
        printf("f%04d btn %04X action %2u anim %3u pos %7.1f %6.1f %7.1f hp %3d lives %d ground %d water %d dying %d", frame, btn, s.action, s.anim_id, s.position[0], s.position[1], s.position[2], s.health, s.lives, s.on_ground, s.in_water, s.dying);
        for (int i = 0; i < snd.count; i++) printf(" %s %X", snd.kinds[i] ? "VOICE" : "snd", snd.ids[i]);
        printf("\n");
        last_action = s.action; last_anim = s.anim_id;
    }
    frame++;
}
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); if (getenv("SURF") || getenv("LEDGE") || getenv("CEIL")) { g_surf = getenv("SURF") ? atoi(getenv("SURF")) : 0; g_ledge = getenv("LEDGE") != NULL; if (g_ledge && atof(getenv("LEDGE")) > 1.5) g_lh = (float)atof(getenv("LEDGE")); jim64_set_collision(&t_col, NULL); }
    jim64_jim_create(0, 0, 0);
    char* script = strdup(argc > 3 ? argv[3] : "30:0");
    for (char* tok = strtok(script, ","); tok; tok = strtok(NULL, ",")) {
        while (*tok == ' ') tok++;
        if (!strncmp(tok, "dmg:", 4)) { jim64_take_damage(0, (int16_t)atoi(tok + 4), s.position[0] + 5, s.position[1], s.position[2]); printf("-- damage %s\n", tok + 4); continue; }
        if (!strcmp(tok, "kill")) { jim64_kill(0); printf("-- kill\n"); continue; }
        if (!strncmp(tok, "give:", 5)) { jim64_give_weapon(0, (int16_t)atoi(tok + 5), 50); continue; }
        int n = 0; unsigned b = 0; float sx = 0, sy = 0;
        sscanf(tok, "%d:%x:%f:%f", &n, &b, &sx, &sy);
        for (int i = 0; i < n; i++) step(b, sx, sy);
    }
    printf("loud samples %ld\n", loud);
}
