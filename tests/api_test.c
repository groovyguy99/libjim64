#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static int fails = 0;
#define CHECK(c, ...) do { printf("%s: ", (c) ? "PASS" : "FAIL"); printf(__VA_ARGS__); printf("%c", 10); if (!(c)) fails++; } while (0)
static Jim64State s;
static void tick(int n, float sx, float sy, uint16_t b) { for (int i = 0; i < n; i++) { Jim64Inputs in = {0}; in.stick_x = sx; in.stick_y = sy; in.buttons = b; in.cam_look_z = -1; jim64_jim_tick(0, &in, &s, NULL, NULL); } }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    tick(30, 0, 0, 0);
    CHECK(s.health == 100, "initial health %d", s.health);
    CHECK(s.lives >= 1, "lives %d", s.lives);
    jim64_take_damage(0, 10, 0, 0, 0); tick(1, 0, 0, 0);
    CHECK(s.health == 90, "after 10 dmg: %d", s.health);
    jim64_take_damage(0, 10, 0, 0, 0); tick(1, 0, 0, 0);
    CHECK(s.health == 90, "invulnerable right after hit: %d", s.health);
    tick(60, 0, 0, 0); jim64_take_damage(0, 10, 0, 0, 0); tick(1, 0, 0, 0);
    CHECK(s.health == 80, "after invuln window: %d", s.health);
    jim64_set_health(0, 55); tick(1, 0, 0, 0); CHECK(s.health == 55, "set_health 55: %d", s.health);
        jim64_heal(0, 20); tick(1, 0, 0, 0); CHECK(s.health == 75, "heal 20 from 55: %d", s.health);
    jim64_set_invincibility(0, 100); jim64_take_damage(0, 10, 0, 0, 0); tick(1, 0, 0, 0); CHECK(s.health == 75, "invincible: %d", s.health);
    jim64_set_invincibility(0, 0); jim64_take_damage(0, 10, 0, 0, 0); tick(1, 0, 0, 0); CHECK(s.health == 65, "not invincible: %d", s.health);
    jim64_set_health(0, 300); tick(1, 0, 0, 0); CHECK(s.health == 100, "set_health clamps: %d", s.health);
    jim64_set_lives(0, 7); tick(1, 0, 0, 0); CHECK(s.lives == 7, "set_lives: %d", s.lives);
    jim64_set_angle(0, 1.5707963f); tick(1, 0, 0, 0); CHECK(fabsf(s.facing_angle - 1.5707963f) < 0.05f, "set_angle pi/2 -> %.3f", s.facing_angle);
    jim64_set_angle(0, -2.0f); tick(1, 0, 0, 0); CHECK(fabsf(s.facing_angle + 2.0f) < 0.05f, "set_angle -2 -> %.3f", s.facing_angle);
    jim64_set_weapon(0, 0, 123); tick(1, 0, 0, 0); CHECK(s.weapon == 0 && s.ammo == 123, "set_weapon 0/123: %d %d", s.weapon, s.ammo);
    tick(90, 0, 0, 0); float y0 = s.position[1]; jim64_set_velocity(0, 0, 3, 0); tick(3, 0, 0, 0);
    CHECK(s.position[1] > y0 + 0.2f, "set_velocity up: y %.2f -> %.2f", y0, s.position[1]);
    tick(60, 0, 0, 0); CHECK(fabsf(s.position[1] - y0) < 0.5f, "falls back to floor: %.2f", s.position[1]);
    jim64_set_position(0, 10, 0, 10); tick(1, 0, 0, 0); CHECK(fabsf(s.position[0] - 10) < 0.5f && fabsf(s.position[2] - 10) < 0.5f, "set_position: %.2f %.2f", s.position[0], s.position[2]);
    { uint8_t* r = jim64_debug_rdram(); uint32_t J = 0xC6810; uint32_t* w = (uint32_t*)r; printf("  pre: C8w %08X 2A0w %08X C0w %08X 318 %08X fC %d f800080EC %u%c", w[(J+0xC8)/4], w[(J+0x2A0)/4], w[(J+0xC0)/4], w[(J+0x318)/4], (int)w[(J+0xFC)/4], jim64_debug_call(0x800080EC,0,0,0,0), 10); }
    jim64_kill(0);
    for (int i = 0; i < 120; i++) { tick(10, 0, 0, 0); if (i % 4 == 0) { uint32_t* w = (uint32_t*)jim64_debug_rdram(); float fe; memcpy(&fe, &w[0xA6EFC/4], 4); printf("  lethal +%d: health %d lives %d action %u y %.2f 0534=%u EF0=%u EF4=%08X EF8=%u EFC=%.2f C8=%08X F4=%u%c", i * 10, s.health, s.lives, s.action, s.position[1], w[0xE0534/4], w[0xA6EF0/4], w[0xA6EF4/4], w[0xA6EF8/4], fe, w[(0xC6810+0xC8)/4], w[(0xC6810+0xF4)/4], 10); } }
    CHECK(s.lives == 6, "lethal damage costs a life: %d", s.lives);
    printf("%d failures%c", fails, 10); return fails;
}
