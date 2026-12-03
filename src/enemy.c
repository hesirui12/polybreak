// enemy.c - archetypes, terrain-aware AI, damage and rendering
#include "game.h"

static float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

enum { ES_SEEK, ES_STRAFE, ES_FUSE, ES_DETOUR };

typedef struct {
    const char *name;
    float hp, speed, radius, contact, hover, scale, spin, score;
    Color color;
} EnemyDef;

static const EnemyDef DEFS[E_TYPE_COUNT] = {
    [E_TETRA]  = { "TETRA", 30.0f,  5.2f, 0.55f, 12.0f, 0.95f, 1.05f, 2.2f,  100.0f, { 226, 202, 70, 255 } },
    [E_CUBE]   = { "CUBE",  120.0f, 1.8f, 0.85f, 25.0f, 0.85f, 0.80f, 0.30f, 250.0f, { 214, 122, 44, 255 } },
    [E_OCTA]   = { "OCTA",  60.0f,  2.6f, 0.55f, 0.0f,  1.30f, 0.90f, 1.10f, 200.0f, { 62, 196, 210, 255 } },
    [E_TORUS]  = { "RING",  60.0f,  3.6f, 0.80f, 18.0f, 1.10f, 0.85f, 2.8f,  200.0f, { 208, 72, 170, 255 } },
    [E_SPHERE] = { "MINE",  30.0f,  4.2f, 0.55f, 0.0f,  0.90f, 0.75f, 0.7f,  150.0f, { 214, 64, 58, 255 } },
    [E_BOSS]   = { "CORE",  720.0f, 1.2f, 2.20f, 35.0f, 3.20f, 2.40f, 0.5f, 3000.0f, { 232, 232, 226, 255 } },
};

const char *EnemyName(EnemyType t) { return (t >= 0 && t < E_TYPE_COUNT) ? DEFS[t].name : "?"; }
static const EnemyDef *Def(EnemyType t) { return &DEFS[t]; }

int EnemySpawn(World *w, EnemyType type, Vector3 pos)
{
    int slot = -1;
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        if (!w->enemies[i].alive) { slot = i; break; }
    }
    if (slot < 0) return -1;

    const EnemyDef *d = Def(type);
    Enemy *e = &w->enemies[slot];
    memset(e, 0, sizeof(*e));
    e->type = type;
    e->alive = 1;
    e->state = ES_SEEK;
    e->pos = pos;
    e->pos.y = TerrainHeight(&w->terrain, pos.x, pos.z) + d->hover;
    e->hp = e->max_hp = d->hp;
    e->radius = d->radius;
    e->spin = RngRange(0.0f, 6.28f);
    e->spin_rate = d->spin;
    e->hover_phase = RngRange(0.0f, 6.28f);
    e->spawn_fade = 0.40f;
    e->attack_cd = (type == E_BOSS) ? 2.0f : RngRange(0.6f, 1.6f);

    if (type == E_BOSS) w->bossIndex = slot;
    return slot;
}

static Vector3 FlatTo(const Vector3 from, const Vector3 to)
{
    Vector3 d = { to.x - from.x, 0.0f, to.z - from.z };
    float l = Vector3Length(d);
    return (l > 0.0001f) ? Vector3Scale(d, 1.0f / l) : (Vector3){ 0, 0, 0 };
}

static void EnemyShootAtPlayer(World *w, Enemy *e, float spread)
{
    Vector3 origin = Vector3Add(e->pos, (Vector3){ 0, 0.2f, 0 });
    Vector3 target = w->player.cam.position;
    Vector3 dir = Vector3Normalize(Vector3Subtract(target, origin));
    if (spread > 0.0f)
    {
        dir.x += RngRange(-spread, spread);
        dir.z += RngRange(-spread, spread);
        dir = Vector3Normalize(dir);
    }
    OrbSpawn(w, origin, dir, (e->type == E_BOSS) ? 10.0f : 8.0f);
}

static void BossVolley(World *w, Enemy *e)
{
    int count = (e->phase == 0) ? 3 : (e->phase == 1 ? 6 : 12);
    float base = atan2f(w->player.pos.z - e->pos.z, w->player.pos.x - e->pos.x);
    float arc = (e->phase == 0) ? 0.35f : 0.0f;

    if (e->phase == 0)
    {
        for (int i = 0; i < count; i++)
        {
            float a = base + (float)(i - 1) * arc;
            Vector3 dir = { cosf(a), 0.03f, sinf(a) };
            OrbSpawn(w, e->pos, Vector3Normalize(dir), 10.0f);
        }
    }
    else
    {
        int rings = (e->phase == 1) ? 1 : 2;
        for (int r = 0; r < rings; r++)
        {
            for (int i = 0; i < count; i++)
            {
                float a = base + (float)i / (float)count * 2.0f * PI + (float)r * 0.26f;
                Vector3 dir = { cosf(a), (r == 0) ? 0.0f : -0.18f, sinf(a) };
                OrbSpawn(w, e->pos, Vector3Normalize(dir), 10.0f);
            }
        }
    }
    SfxPlay(SFX_SHOOT);
    FxShake(w, 0.12f);
}

static void BossPhaseChange(World *w, Enemy *e, int phase)
{
    e->phase = phase;
    e->state = ES_SEEK;
    e->state_timer = 0.0f;
    e->attack_cd = 1.2f;
    w->flash = 0.35f;
    w->shake = 0.45f;
    SfxPlay(SFX_WAVE);

    for (int i = 0; i < MAX_ORBS; i++) w->orbs[i].alive = 0;

    int adds = (phase == 1) ? 4 : 6;
    for (int i = 0; i < adds; i++)
    {
        float a = (float)i / (float)adds * 2.0f * PI;
        Vector3 p = { e->pos.x + cosf(a) * 7.0f, e->pos.y, e->pos.z + sinf(a) * 7.0f };
        EnemySpawn(w, E_TETRA, p);
    }
    FxBurst(w, e->pos, (Vector3){ 0, 1, 0 }, DEFS[E_BOSS].color, 26);
}

static void EnemyAvoidTrees(World *w, Enemy *e)
{
    for (int i = 0; i < w->treeCount; i++)
    {
        const Tree *tr = &w->trees[i];
        float dx = e->pos.x - tr->base.x;
        float dz = e->pos.z - tr->base.z;
        float minD = tr->radius + e->radius;
        float d2 = dx * dx + dz * dz;
        if (d2 >= minD * minD || d2 < 1e-6f) continue;
        float dd = sqrtf(d2);
        float push = (minD - dd) / dd;
        e->pos.x += dx * push;
        e->pos.z += dz * push;
        if (e->type == E_CUBE || e->type == E_TORUS || e->type == E_TETRA) e->stun = fmaxf(e->stun, 0.25f);
    }
}

void EnemyUpdateAll(World *w, float dt)
{
    Player *p = &w->player;

    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &w->enemies[i];
        if (!e->alive) continue;
        const EnemyDef *d = Def(e->type);

        e->spin += e->spin_rate * dt;
        e->hover_phase += 2.2f * dt;
        if (e->hit_flash > 0.0f) e->hit_flash -= dt;
        if (e->stun > 0.0f) e->stun -= dt;

        if (e->spawn_fade > 0.0f)
        {
            e->spawn_fade -= dt;
            e->pos.y = TerrainHeight(&w->terrain, e->pos.x, e->pos.z) + d->hover;
            continue;
        }

        Vector3 toPlayer = FlatTo(e->pos, p->pos);
        float dist = Vector3Distance(e->pos, p->pos);
        Vector3 desired = { 0, 0, 0 };
        float speed = d->speed;

        if (e->stun > 0.0f) speed = 0.0f;

        switch (e->type)
        {
        case E_TETRA:
        {
            desired = Vector3Scale(toPlayer, speed);
            float sway = sinf(e->hover_phase * 1.7f) * 0.5f;
            desired.x += -toPlayer.z * sway;
            desired.z += toPlayer.x * sway;
            break;
        }
        case E_CUBE:
        {
            desired = Vector3Scale(toPlayer, speed);
            break;
        }
        case E_OCTA:
        {
            Vector3 side = { -toPlayer.z, 0, toPlayer.x };
            bool los = TerrainLOS(&w->terrain, Vector3Add(e->pos, (Vector3){ 0, 0.4f, 0 }), p->cam.position);
            if (!los || dist > 15.0f) desired = Vector3Scale(toPlayer, speed);
            else if (dist < 9.0f) desired = Vector3Scale(toPlayer, -speed);
            else desired = Vector3Scale(side, speed * (0.8f + 0.2f * sinf(e->hover_phase)));

            e->attack_cd -= dt;
            if (los && dist < 26.0f && e->attack_cd <= 0.0f)
            {
                EnemyShootAtPlayer(w, e, 0.02f);
                SfxPlay(SFX_SHOOT);
                e->attack_cd = 1.5f;
            }
            break;
        }
        case E_TORUS:
        {
            Vector3 side = { -toPlayer.z, 0, toPlayer.x };
            float want = 6.5f;
            float radial = (dist - want) * 1.4f;
            desired = Vector3Add(Vector3Scale(side, speed), Vector3Scale(toPlayer, Clampf(radial, -speed, speed)));
            if (dist < 4.2f) desired = Vector3Scale(toPlayer, speed * 1.35f);
            break;
        }
        case E_SPHERE:
        {
            if (e->state == ES_FUSE)
            {
                e->state_timer -= dt;
                speed = 0.0f;
                if (e->state_timer <= 0.0f)
                {
                    float dmg = 30.0f;
                    Vector3 away = Vector3Subtract(p->pos, e->pos);
                    if (Vector3Length(away) < 3.5f) PlayerDamage(w, dmg, e->pos);
                    FxBurst(w, e->pos, (Vector3){ 0, 1, 0 }, d->color, 34);
                    FxDebris(w, e->pos, d->color, 8, 0.24f);
                    FxShake(w, 0.45f);
                    SfxPlay(SFX_BOOM);
                    e->alive = 0;
                    continue;
                }
            }
            else
            {
                desired = Vector3Scale(toPlayer, speed);
                if (dist < 2.6f) { e->state = ES_FUSE; e->state_timer = 0.6f; }
            }
            break;
        }
        case E_BOSS:
        {
            int phase = (e->hp > e->max_hp * 0.66f) ? 0 : (e->hp > e->max_hp * 0.33f ? 1 : 2);
            if (phase != e->phase) BossPhaseChange(w, e, phase);

            if (dist > 13.0f) desired = Vector3Scale(toPlayer, speed * (1.0f + 0.25f * (float)phase));
            else if (dist < 7.0f) desired = Vector3Scale(toPlayer, -speed);
            else
            {
                Vector3 side = { -toPlayer.z, 0, toPlayer.x };
                desired = Vector3Scale(side, speed * 0.8f);
            }

            e->attack_cd -= dt;
            if (e->attack_cd <= 0.0f)
            {
                BossVolley(w, e);
                e->attack_cd = (phase == 0) ? 3.0f : (phase == 1 ? 2.5f : 2.0f);
            }
            break;
        }
        default: break;
        }

        // detour when stuck
        float spd = sqrtf(e->vel.x * e->vel.x + e->vel.z * e->vel.z);
        if (speed > 0.2f && spd < speed * 0.25f) e->stuck_timer += dt; else e->stuck_timer = 0.0f;
        if (e->stuck_timer > 0.8f)
        {
            e->stuck_timer = 0.0f;
            e->state = ES_DETOUR;
            e->state_timer = 0.7f;
            Vector3 side = { -toPlayer.z, 0, toPlayer.x };
            desired = Vector3Scale(side, speed * ((RngInt(2) == 0) ? 1.0f : -1.0f));
        }
        if (e->state == ES_DETOUR)
        {
            e->state_timer -= dt;
            if (e->state_timer <= 0.0f) e->state = ES_SEEK;
        }

        float accel = (e->type == E_BOSS) ? 3.0f : 7.0f;
        float k = 1.0f - expf(-accel * dt);
        e->vel.x += (desired.x - e->vel.x) * k;
        e->vel.z += (desired.z - e->vel.z) * k;

        e->pos.x += e->vel.x * dt;
        e->pos.z += e->vel.z * dt;

        EnemyAvoidTrees(w, e);

        float r = sqrtf(e->pos.x * e->pos.x + e->pos.z * e->pos.z);
        float limit = BOUND_R - e->radius;
        if (r > limit)
        {
            float s = limit / r;
            e->pos.x *= s;
            e->pos.z *= s;
            e->vel.x *= 0.3f;
            e->vel.z *= 0.3f;
        }

        e->pos.y = TerrainHeight(&w->terrain, e->pos.x, e->pos.z) + d->hover + sinf(e->hover_phase) * 0.12f;
    }

    // ---- separation between enemies
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *a = &w->enemies[i];
        if (!a->alive) continue;
        for (int j = i + 1; j < MAX_ENEMIES; j++)
        {
            Enemy *b = &w->enemies[j];
            if (!b->alive) continue;
            float dx = b->pos.x - a->pos.x;
            float dz = b->pos.z - a->pos.z;
            float minD = a->radius + b->radius;
            float d2 = dx * dx + dz * dz;
            if (d2 >= minD * minD || d2 < 1e-6f) continue;
            float d = sqrtf(d2);
            float push = (minD - d) * 0.5f / d;
            float wa = (a->type == E_BOSS) ? 0.0f : 1.0f;
            float wb = (b->type == E_BOSS) ? 0.0f : 1.0f;
            a->pos.x -= dx * push * (wa * 2.0f);
            a->pos.z -= dz * push * (wa * 2.0f);
            b->pos.x += dx * push * (wb * 2.0f);
            b->pos.z += dz * push * (wb * 2.0f);
        }
    }
}

void EnemyDamage(World *w, int idx, float dmg, Vector3 dir)
{
    Enemy *e = &w->enemies[idx];
    if (!e->alive || e->spawn_fade > 0.0f) return;
    const EnemyDef *d = Def(e->type);

    e->hp -= dmg;
    e->hit_flash = 0.09f;
    Vector3 push = dir;
    push.y = 0.0f;
    if (Vector3Length(push) > 0.001f) e->pos = Vector3Add(e->pos, Vector3Scale(Vector3Normalize(push), 0.06f));

    if (e->hp <= 0.0f)
    {
        e->alive = 0;
        w->kills++;
        w->score += (int)(d->score * (1.0f + 0.10f * (float)(w->wave - 1)));
        FxDebris(w, e->pos, d->color, (e->type == E_BOSS) ? 26 : 9, (e->type == E_BOSS) ? 0.42f : 0.20f);
        FxBurst(w, e->pos, (Vector3){ 0, 1, 0 }, d->color, (e->type == E_BOSS) ? 40 : 10);
        SfxPlay(SFX_KILL);
        FxShake(w, (e->type == E_BOSS) ? 0.75f : 0.14f);
        w->hitStop = HITSTOP_TIME;
        if (e->type == E_BOSS)
        {
            w->bossIndex = -1;
            w->slowmo = 0.7f;
            w->flash = 0.5f;
        }
    }
    else
    {
        SfxPlay(SFX_HIT);
        w->hitStop = HITSTOP_TIME;
        w->hitMarker = 0.12f;
    }
}

void EnemyDraw(World *w)
{
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &w->enemies[i];
        if (!e->alive) continue;
        const EnemyDef *d = Def(e->type);

        float grow = 1.0f;
        if (e->spawn_fade > 0.0f) grow = 1.0f - (e->spawn_fade / 0.40f) * 0.75f;
        float scale = d->scale * grow;

        if (e->type == E_SPHERE && e->state == ES_FUSE)
        {
            float t = 1.0f - Clampf(e->state_timer / 0.6f, 0.0f, 1.0f);
            scale *= 1.0f + t * 0.55f;
        }

        Vector3 axis = { 0.37f, 1.0f, 0.21f };
        float angle = e->spin * RAD2DEG;
        Vector3 sv = { scale, scale, scale };

        DrawModelEx(w->enemyModels[e->type], e->pos, axis, angle, sv, WHITE);

        if (e->type != E_SPHERE && e->type != E_TORUS)
        {
            float wf = 1.012f;
            Vector3 wsv = { scale * wf, scale * wf, scale * wf };
            DrawModelWiresEx(w->enemyModels[e->type], e->pos, axis, angle, wsv, (Color){ 48, 54, 60, 255 });
        }

        if (e->hit_flash > 0.0f)
        {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawModelEx(w->enemyModels[e->type], e->pos, axis, angle,
                        (Vector3){ scale * 1.03f, scale * 1.03f, scale * 1.03f },
                        (Color){ 255, 255, 255, 130 });
            EndBlendMode();
        }

        if (e->type == E_SPHERE && e->state == ES_FUSE)
        {
            BeginBlendMode(BLEND_ADDITIVE);
            float pulse = 0.4f + 0.6f * fabsf(sinf(e->state_timer * 30.0f));
            DrawModelEx(w->enemyModels[e->type], e->pos, axis, angle,
                        (Vector3){ scale * 1.06f, scale * 1.06f, scale * 1.06f },
                        (Color){ 255, 90, 60, (unsigned char)(60.0f + pulse * 120.0f) });
            EndBlendMode();
        }
    }
}
