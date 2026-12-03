// rng.c - deterministic PRNG (xorshift32)
#include "game.h"

static uint32_t g_state = MAP_SEED;

void RngSeed(uint32_t seed) { g_state = seed ? seed : 1u; }

uint32_t RngNext(void)
{
    uint32_t x = g_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_state = x;
    return x;
}

float RngFloat(void) { return (float)(RngNext() >> 8) * (1.0f / 16777216.0f); }

float RngRange(float lo, float hi) { return lo + (hi - lo) * RngFloat(); }

int RngInt(int n) { return (n > 0) ? (int)(RngNext() % (uint32_t)n) : 0; }
