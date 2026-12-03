// fx.c - particles, debris, tracers, screen shake, floating numbers
#include "game.h"

static float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static Particle *FxAlloc(World *w)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        if (w->particles[i].life <= 0.0f) return &w->particles[i];
    }
    return NULL;
}

void FxBurst(World *w, Vector3 pos, Vector3 normal, Color color, int count)
{
    for (int i = 0; i < count; i++)
    {
        Particle *p = FxAlloc(w);
        if (!p) return;
        Vector3 rnd = { RngRange(-1.0f, 1.0f), RngRange(-0.2f, 1.0f), RngRange(-1.0f, 1.0f) };
        Vector3 v = Vector3Add(Vector3Scale(normal, RngRange(2.0f, 7.0f)), Vector3Scale(rnd, RngRange(1.0f, 4.0f)));
        p->pos = pos;
        p->vel = v;
        p->life = p->max_life = RngRange(0.20f, 0.45f);
        p->size = RngRange(0.03f, 0.075f);
        p->spin = RngRange(0.0f, 6.28f);
        p->color = color;
        p->kind = 1;
        p->grounded = false;
    }
}

void FxDebris(World *w, Vector3 pos, Color color, int count, float size)
{
    for (int i = 0; i < count; i++)
    {
        Particle *p = FxAlloc(w);
        if (!p) return;
        float a = RngRange(0.0f, 2.0f * PI);
        float sp = RngRange(2.0f, 8.0f);
        p->pos = (Vector3){ pos.x + RngRange(-0.2f, 0.2f), pos.y + RngRange(-0.2f, 0.4f), pos.z + RngRange(-0.2f, 0.2f) };
        p->vel = (Vector3){ cosf(a) * sp, RngRange(1.5f, 6.5f), sinf(a) * sp };
        p->life = p->max_life = RngRange(2.6f, 4.8f);
        p->size = size * RngRange(0.5f, 1.3f);
        p->spin = RngRange(0.0f, 6.28f);
        p->color = color;
        p->kind = 0;
        p->grounded = false;
    }
}

void FxBeam(World *w, Vector3 a, Vector3 b)
{
    Particle *p = FxAlloc(w);
    if (!p) return;
    p->pos = a;
    p->vel = b;
    p->life = p->max_life = 0.055f;
    p->size = 1.0f;
    p->spin = 0.0f;
    p->color = (Color){ 255, 248, 205, 255 };
    p->kind = 2;
}

void FxShake(World *w, float amount)
{
    w->shake = fminf(w->shake + amount, 0.9f);
}

void FxFloat(World *w, Vector3 pos, float value, bool big)
{
    for (int i = 0; i < MAX_TEXTS; i++)
    {
        FloatText *t = &w->texts[i];
        if (t->life > 0.0f) continue;
        t->pos = pos;
        t->life = big ? 1.1f : 0.55f;
        t->value = value;
        t->big = big;
        return;
    }
}

void FxUpdate(World *w, float dt)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &w->particles[i];
        if (p->life <= 0.0f) continue;

        p->life -= dt;
        p->spin += dt * 6.0f;
        if (p->life <= 0.0f) { p->life = 0.0f; continue; }

        if (p->kind == 0)
        {
            p->vel.y -= 22.0f * dt;
            p->pos = Vector3Add(p->pos, Vector3Scale(p->vel, dt));

            float ground = TerrainHeight(&w->terrain, p->pos.x, p->pos.z);
            float half = p->size * 0.8f;
            if (p->pos.y < ground + half)
            {
                p->pos.y = ground + half;
                if (p->vel.y < -0.6f)
                {
                    p->vel.y = -p->vel.y * 0.34f;
                    p->vel.x *= 0.6f;
                    p->vel.z *= 0.6f;
                }
                else
                {
                    p->vel = Vector3Scale(p->vel, 1.0f - 6.0f * dt);
                }
            }
        }
        else if (p->kind == 1)
        {
            p->vel = Vector3Scale(p->vel, 1.0f - fminf(1.0f, 5.0f * dt));
            p->pos = Vector3Add(p->pos, Vector3Scale(p->vel, dt));
        }
    }

    for (int i = 0; i < MAX_TEXTS; i++)
    {
        if (w->texts[i].life > 0.0f)
        {
            w->texts[i].life -= dt;
            w->texts[i].pos.y += dt * 1.1f;
        }
    }

    w->shake *= expf(-9.0f * dt);
    w->flash *= expf(-6.0f * dt);
    w->hurtFlash *= expf(-5.0f * dt);
    if (w->hitMarker > 0.0f) w->hitMarker -= dt;
    if (w->bannerTimer > 0.0f) w->bannerTimer -= dt;
}

void FxDraw3D(World *w)
{
    // beams first (thin, bright)
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &w->particles[i];
        if (p->life <= 0.0f || p->kind != 2) continue;
        float a = Clamp01(p->life / p->max_life);
        DrawLine3D(p->pos, p->vel, Fade(p->color, a));
    }

    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &w->particles[i];
        if (p->life <= 0.0f) continue;
        if (p->kind == 1)
        {
            float a = Clamp01(p->life / p->max_life);
            DrawModelEx(w->fragmentModel, p->pos, (Vector3){ 0.4f, 1.0f, 0.3f }, p->spin * RAD2DEG,
                        (Vector3){ p->size * 6.5f, p->size * 6.5f, p->size * 6.5f },
                        Fade(p->color, 0.5f + 0.5f * a));
        }
    }
    EndBlendMode();

    for (int i = 0; i < MAX_PARTICLES; i++)
    {
        Particle *p = &w->particles[i];
        if (p->life <= 0.0f || p->kind != 0) continue;
        float a = Clamp01(p->life / p->max_life);
        Color c = p->color;
        c.a = (unsigned char)(255.0f * fminf(1.0f, a * 2.5f));
        DrawModelEx(w->fragmentModel, p->pos, (Vector3){ 0.5f, 1.0f, 0.2f }, p->spin * RAD2DEG,
                    (Vector3){ p->size * 5.5f, p->size * 5.5f, p->size * 5.5f }, c);
    }
}

void FxDrawText(World *w, Camera3D cam)
{
    for (int i = 0; i < MAX_TEXTS; i++)
    {
        FloatText *t = &w->texts[i];
        if (t->life <= 0.0f) continue;
        Vector3 head = Vector3Add(t->pos, (Vector3){ 0, 0.5f, 0 });
        Vector2 s = GetWorldToScreen(head, cam);
        if (s.x < -200 || s.y < -200 || s.x > GetScreenWidth() + 200 || s.y > GetScreenHeight() + 200) continue;
        float a = Clamp01(t->life / (t->big ? 1.1f : 0.55f));
        int size = t->big ? 34 : 20;
        const char *txt = TextFormat("%d", (int)t->value);
        int tw = MeasureText(txt, size);
        DrawText(txt, (int)(s.x - tw * 0.5f), (int)s.y, size, Fade(t->big ? GOLD : WHITE, a));
    }
}
