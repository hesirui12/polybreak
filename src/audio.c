// audio.c - procedurally synthesised sound effects, no audio assets
#include "game.h"

static Sound g_snd[SFX_COUNT];
static bool g_ready = false;
static uint32_t g_noise = 0x1234567u;

static float Noise(void)
{
    g_noise ^= g_noise << 13;
    g_noise ^= g_noise >> 17;
    g_noise ^= g_noise << 5;
    return (float)(g_noise >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

static float Square(float phase) { return (sinf(phase) > 0.0f) ? 1.0f : -1.0f; }

typedef struct { float a, b, c; } Synth;

static float SampleSynth(int kind, float t)
{
    switch (kind)
    {
    case SFX_SHOOT:
    {
        float env = expf(-t * 42.0f);
        float f = 240.0f * expf(-t * 16.0f) + 55.0f;
        return (Noise() * 0.55f + Square(2.0f * PI * f * t) * 0.35f) * env;
    }
    case SFX_HIT:
    {
        float env = expf(-t * 90.0f);
        return (Noise() * 0.5f + sinf(2.0f * PI * 1200.0f * t) * 0.35f) * env;
    }
    case SFX_KILL:
    {
        float env = expf(-t * 13.0f);
        float f = 560.0f * expf(-t * 9.0f) + 80.0f;
        float body = sinf(2.0f * PI * f * t) * 0.6f + Square(2.0f * PI * f * 0.5f * t) * 0.2f;
        return (body + Noise() * 0.30f * expf(-t * 26.0f)) * env;
    }
    case SFX_HURT:
    {
        float env = expf(-t * 8.0f);
        return (sinf(2.0f * PI * 92.0f * t) * 0.75f + Noise() * 0.35f) * env;
    }
    case SFX_RELOAD:
    {
        float click1 = expf(-fabsf(t - 0.02f) * 190.0f);
        float click2 = expf(-fabsf(t - 0.42f) * 150.0f);
        float clack = Noise() * 0.55f + sinf(2.0f * PI * 320.0f * t) * 0.15f;
        return clack * (click1 * 0.9f + click2 * 0.7f);
    }
    case SFX_WAVE:
    {
        float f = 300.0f + 520.0f * fminf(1.0f, t * 2.6f);
        float trem = 0.7f + 0.3f * sinf(2.0f * PI * 9.0f * t);
        float env = expf(-t * 4.0f) * fminf(1.0f, t * 22.0f);
        return sinf(2.0f * PI * f * t) * 0.55f * trem * env;
    }
    case SFX_DASH:
    {
        float env = expf(-t * 16.0f);
        return Noise() * env * 0.5f;
    }
    case SFX_BOOM:
    {
        float env = expf(-t * 6.0f);
        float low = sinf(2.0f * PI * (70.0f * expf(-t * 4.0f) + 34.0f) * t);
        return (low * 0.8f + Noise() * 0.5f * expf(-t * 14.0f)) * env;
    }
    default: return 0.0f;
    }
}

static Sound MakeSound(int kind, float seconds, float volume)
{
    const int rate = 44100;
    int frames = (int)(seconds * (float)rate);
    short *data = (short *)calloc((size_t)frames, sizeof(short));

    for (int i = 0; i < frames; i++)
    {
        float t = (float)i / (float)rate;
        float v = SampleSynth(kind, t) * volume;
        // soft clip
        if (v > 0.98f) v = 0.98f;
        if (v < -0.98f) v = -0.98f;
        data[i] = (short)(v * 32767.0f);
    }

    Wave wave = { 0 };
    wave.frameCount = (unsigned int)frames;
    wave.sampleRate = (unsigned int)rate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = data;

    Sound s = LoadSoundFromWave(wave);
    free(data);
    return s;
}

void AudioInit(void)
{
    InitAudioDevice();
    g_ready = IsAudioDeviceReady();
    if (!g_ready) return;

    SetMasterVolume(0.55f);
    g_snd[SFX_SHOOT] = MakeSound(SFX_SHOOT, 0.14f, 0.55f);
    g_snd[SFX_HIT] = MakeSound(SFX_HIT, 0.06f, 0.45f);
    g_snd[SFX_KILL] = MakeSound(SFX_KILL, 0.30f, 0.55f);
    g_snd[SFX_HURT] = MakeSound(SFX_HURT, 0.28f, 0.65f);
    g_snd[SFX_RELOAD] = MakeSound(SFX_RELOAD, 0.55f, 0.45f);
    g_snd[SFX_WAVE] = MakeSound(SFX_WAVE, 0.55f, 0.50f);
    g_snd[SFX_DASH] = MakeSound(SFX_DASH, 0.18f, 0.40f);
    g_snd[SFX_BOOM] = MakeSound(SFX_BOOM, 0.55f, 0.70f);
}

void AudioUnload(void)
{
    if (!g_ready) return;
    for (int i = 0; i < SFX_COUNT; i++) UnloadSound(g_snd[i]);
    CloseAudioDevice();
    g_ready = false;
}

void SfxPlay(int id)
{
    if (!g_ready || id < 0 || id >= SFX_COUNT) return;
    PlaySound(g_snd[id]);
}
