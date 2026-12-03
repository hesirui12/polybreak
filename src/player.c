// player.c - terrain-following movement, stamina, dash, camera
#include "game.h"

static float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

Vector3 PlayerForward(const Player *p)
{
    float cp = cosf(p->pitch);
    return (Vector3){ -sinf(p->yaw) * cp, sinf(p->pitch), -cosf(p->yaw) * cp };
}

static Vector3 PlayerRight(const Player *p)
{
    return (Vector3){ cosf(p->yaw), 0.0f, -sinf(p->yaw) };
}

void PlayerSpawn(World *w)
{
    Player *p = &w->player;
    memset(p, 0, sizeof(*p));
    p->pos = w->terrain.start;
    p->pos.y = TerrainHeight(&w->terrain, p->pos.x, p->pos.z);
    p->hp = PLAYER_HP;
    p->stamina = STAMINA_MAX;
    p->alive = true;
    p->camY = p->pos.y + PLAYER_EYE;
    p->yaw = 0.0f;
    p->pitch = -0.04f;

    w->weapon.mag = MAG_SIZE;
    w->weapon.fire_cd = 0.0f;
    w->weapon.reload_timer = 0.0f;
    w->hitMarker = 0.0f;
}

void PlayerDamage(World *w, float dmg, Vector3 from)
{
    Player *p = &w->player;
    if (!p->alive || p->hit_cd > 0.0f || p->dash_timer > 0.0f) return;

    p->hp -= dmg;
    p->hit_cd = PLAYER_HIT_CD;
    w->hurtFlash = 0.55f;
    w->shake = fminf(w->shake + 0.20f, 0.55f);
    SfxPlay(SFX_HURT);

    Vector3 away = Vector3Subtract(p->pos, from);
    away.y = 0.0f;
    if (Vector3Length(away) > 0.01f) p->vel = Vector3Add(p->vel, Vector3Scale(Vector3Normalize(away), 2.2f));

    if (p->hp <= 0.0f)
    {
        p->hp = 0.0f;
        p->alive = false;
        w->state = GS_DEAD;
        w->deathTimer = 1.6f;
        w->slowmo = 1.4f;
        w->shake = 0.8f;
        SfxPlay(SFX_BOOM);
    }
}

void PlayerUpdate(World *w, float dt)
{
    Player *p = &w->player;
    if (!p->alive) return;

    // ---- look
    Vector2 md = GetMouseDelta();
    if (md.x > 200.0f || md.y > 200.0f || md.x < -200.0f || md.y < -200.0f) md = (Vector2){ 0, 0 };
    p->yaw -= md.x * 0.0026f;
    p->pitch -= md.y * 0.0026f;
    p->pitch = Clampf(p->pitch, -1.48f, 1.48f);

    // ---- movement intent
    Vector3 fwd = PlayerForward(p);
    fwd.y = 0.0f;
    if (Vector3Length(fwd) > 0.0001f) fwd = Vector3Normalize(fwd);
    Vector3 right = PlayerRight(p);

    float ax = (IsKeyDown(KEY_D) ? 1.0f : 0.0f) - (IsKeyDown(KEY_A) ? 1.0f : 0.0f);
    float az = (IsKeyDown(KEY_W) ? 1.0f : 0.0f) - (IsKeyDown(KEY_S) ? 1.0f : 0.0f);
    Vector3 wish = Vector3Add(Vector3Scale(fwd, az), Vector3Scale(right, ax));
    float wishLen = Vector3Length(wish);
    if (wishLen > 0.0001f) wish = Vector3Scale(wish, 1.0f / wishLen);

    // test/capture hook: steer toward a target without reading input
    if (w->autopilot)
    {
        Vector3 to = { w->autopilotTarget.x - p->pos.x, 0.0f, w->autopilotTarget.z - p->pos.z };
        float len = Vector3Length(to);
        if (len > 0.001f)
        {
            wish = Vector3Scale(to, 1.0f / len);
            wishLen = 1.0f;

        }
    }

    // ---- stamina / sprint
    bool wantSprint = IsKeyDown(KEY_LEFT_SHIFT) && wishLen > 0.01f && p->stamina > 1.0f;
    bool sprinting = false;

    if (wantSprint && p->dash_timer <= 0.0f)
    {
        p->stamina -= STAMINA_DRAIN * dt;
        p->stamina_wait = STAMINA_WAIT;
        sprinting = true;
        if (p->stamina <= 0.0f) { p->stamina = 0.0f; sprinting = false; }
    }
    else
    {
        p->stamina_wait -= dt;
        if (p->stamina_wait <= 0.0f) p->stamina = fminf(STAMINA_MAX, p->stamina + STAMINA_REGEN * dt);
    }

    // ---- dash
    if (IsKeyPressed(KEY_SPACE) && p->dash_timer <= 0.0f && p->stamina >= DASH_COST)
    {
        p->dash_timer = DASH_TIME;
        p->stamina -= DASH_COST;
        p->stamina_wait = STAMINA_WAIT;
        p->dash_dir = (wishLen > 0.01f) ? wish : fwd;
        p->hit_cd = fmaxf(p->hit_cd, DASH_TIME + 0.05f);
        SfxPlay(SFX_DASH);
        FxBurst(w, Vector3Add(p->pos, (Vector3){ 0, 0.4f, 0 }), (Vector3){ 0, 1, 0 }, (Color){ 110, 220, 230, 255 }, 6);
    }

    if (p->dash_timer > 0.0f)
    {
        p->dash_timer -= dt;
        p->vel = Vector3Scale(p->dash_dir, DASH_SPEED);
        if (p->dash_timer <= 0.0f) p->vel = Vector3Scale(p->vel, 0.35f);
    }
    else
    {
        float baseSpeed = sprinting ? PLAYER_SPRINT : PLAYER_SPEED;

        // slope cost: uphill slows, downhill gives a little back
        float hHere = TerrainHeight(&w->terrain, p->pos.x, p->pos.z);
        Vector3 probe = Vector3Add(p->pos, Vector3Scale(wish, 1.3f));
        float hAhead = TerrainHeight(&w->terrain, probe.x, probe.z);
        float grade = (hAhead - hHere) / 1.3f;
        float speedMul = Clampf(1.0f - grade * 0.55f, 0.72f, 1.08f);

        Vector3 desired = Vector3Scale(wish, baseSpeed * speedMul);
        float rate = (wishLen > 0.01f) ? 11.0f : 8.0f;
        float k = 1.0f - expf(-rate * dt);
        p->vel.x += (desired.x - p->vel.x) * k;
        p->vel.z += (desired.z - p->vel.z) * k;
    }

    p->pos.x += p->vel.x * dt;
    p->pos.z += p->vel.z * dt;
    p->pos.y = TerrainHeight(&w->terrain, p->pos.x, p->pos.z);

    // ---- blockers: boundary, trees
    float r = sqrtf(p->pos.x * p->pos.x + p->pos.z * p->pos.z);
    float limit = BOUND_R - PLAYER_RADIUS;
    if (r > limit)
    {
        float s = limit / r;
        p->pos.x *= s;
        p->pos.z *= s;
        p->vel.x *= 0.2f;
        p->vel.z *= 0.2f;
    }
    PropPushOut(w, &p->pos, PLAYER_RADIUS);
    p->pos.y = TerrainHeight(&w->terrain, p->pos.x, p->pos.z);

    if (p->hit_cd > 0.0f) p->hit_cd -= dt;
    PlayerUpdateCamera(w, dt);
}

void PlayerUpdateCamera(World *w, float dt)
{
    Player *p = &w->player;
    float targetY = p->pos.y + PLAYER_EYE;

    if (p->camY <= 0.0f) p->camY = targetY;
    p->camY += (targetY - p->camY) * (1.0f - expf(-16.0f * dt));

    float speed = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);
    p->bob += dt * (4.0f + speed * 1.1f);
    float bob = sinf(p->bob) * 0.028f * Clampf(speed / PLAYER_SPEED, 0.0f, 1.4f);

    p->recoil *= expf(-10.0f * dt);

    p->cam.position = (Vector3){ p->pos.x, p->camY + bob, p->pos.z };
    Vector3 f = PlayerForward(p);
    f.y += p->recoil * 0.02f;
    p->cam.target = Vector3Add(p->cam.position, Vector3Scale(f, 10.0f));
    p->cam.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    p->cam.fovy = 75.0f;
    p->cam.projection = CAMERA_PERSPECTIVE;
}
