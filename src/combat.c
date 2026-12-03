// combat.c - hitscan weapon, reload, enemy orbs, contact damage
#include "game.h"

static bool RaySphere(Vector3 ro, Vector3 rd, Vector3 c, float radius, float maxD, float *outT)
{
    Vector3 oc = Vector3Subtract(ro, c);
    float b = Vector3DotProduct(oc, rd);
    float cc = Vector3DotProduct(oc, oc) - radius * radius;
    float disc = b * b - cc;
    if (disc < 0.0f) return false;
    float sq = sqrtf(disc);
    float t = -b - sq;
    if (t < 0.0f) t = -b + sq;
    if (t < 0.0f || t > maxD) return false;
    if (outT) *outT = t;
    return true;
}

void CombatAimRay(World *w, Vector3 *origin, Vector3 *dir)
{
    Ray r = GetScreenToWorldRay((Vector2){ (float)GetScreenWidth() * 0.5f, (float)GetScreenHeight() * 0.5f }, w->player.cam);
    *origin = r.position;
    *dir = Vector3Normalize(r.direction);
}

static void StartReload(World *w)
{
    if (w->weapon.reload_timer > 0.0f || w->weapon.mag >= MAG_SIZE) return;
    w->weapon.reload_timer = RELOAD_TIME;
    SfxPlay(SFX_RELOAD);
}

void WeaponUpdate(World *w, float dt)
{
    Weapon *wp = &w->weapon;
    if (wp->fire_cd > 0.0f) wp->fire_cd -= dt;

    if (wp->reload_timer > 0.0f)
    {
        wp->reload_timer -= dt;
        if (wp->reload_timer <= 0.0f)
        {
            wp->reload_timer = 0.0f;
            wp->mag = MAG_SIZE;
        }
    }

    if (IsKeyPressed(KEY_R)) StartReload(w);
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) WeaponTryFire(w);
}

void WeaponTryFire(World *w)
{
    Weapon *wp = &w->weapon;
    Player *p = &w->player;
    if (!p->alive) return;
    if (wp->reload_timer > 0.0f) return;
    if (wp->fire_cd > 0.0f) return;
    if (wp->mag <= 0)
    {
        StartReload(w);
        return;
    }

    wp->mag--;
    wp->fire_cd = FIRE_INTERVAL;
    p->recoil = fminf(p->recoil + 1.0f, 3.5f);

    Vector3 origin, dir;
    CombatAimRay(w, &origin, &dir);
    dir.x += RngRange(-BULLET_SPREAD, BULLET_SPREAD);
    dir.y += RngRange(-BULLET_SPREAD, BULLET_SPREAD);
    dir.z += RngRange(-BULLET_SPREAD, BULLET_SPREAD);
    dir = Vector3Normalize(dir);

    float best = BULLET_RANGE;
    int hitEnemy = -1;
    Vector3 hitPos = Vector3Add(origin, Vector3Scale(dir, BULLET_RANGE));
    bool hitSomething = false;

    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &w->enemies[i];
        if (!e->alive || e->spawn_fade > 0.0f) continue;
        float t;
        if (RaySphere(origin, dir, e->pos, e->radius * 1.35f, best, &t))
        {
            best = t;
            hitEnemy = i;
        }
    }

    float tTerrain;
    if (TerrainRaycast(&w->terrain, origin, dir, best, &tTerrain) && tTerrain < best)
    {
        best = tTerrain;
        hitSomething = true;
    }

    float tTree;
    if (PropRaycast(w, origin, dir, best, &tTree) && tTree < best)
    {
        best = tTree;
        hitSomething = true;
        hitEnemy = -1;
    }

    if (hitEnemy >= 0)
    {
        hitPos = Vector3Add(origin, Vector3Scale(dir, best));
        EnemyDamage(w, hitEnemy, BULLET_DAMAGE, dir);
        FxBurst(w, hitPos, Vector3Scale(dir, -1.0f), (Color){ 255, 255, 240, 255 }, 8);
        FxFloat(w, Vector3Add(hitPos, (Vector3){ 0, 0.3f, 0 }), BULLET_DAMAGE, false);
        hitSomething = true;
    }
    else if (hitSomething)
    {
        hitPos = Vector3Add(origin, Vector3Scale(dir, best));
        Vector3 n = TerrainNormalAt(&w->terrain, hitPos.x, hitPos.z);
        FxBurst(w, hitPos, n, (Color){ 190, 180, 150, 255 }, 7);
    }

    FxBeam(w, Vector3Add(origin, Vector3Scale(dir, 0.6f)), hitPos);
    SfxPlay(SFX_SHOOT);
    FxShake(w, 0.035f);
}

void OrbSpawn(World *w, Vector3 pos, Vector3 dir, float damage)
{
    for (int i = 0; i < MAX_ORBS; i++)
    {
        Orb *o = &w->orbs[i];
        if (o->alive) continue;
        o->alive = 1;
        o->pos = pos;
        o->vel = Vector3Scale(Vector3Normalize(dir), ORB_SPEED);
        o->life = ORB_LIFE;
        o->damage = damage;
        return;
    }
}

void OrbsUpdate(World *w, float dt)
{
    Player *p = &w->player;

    for (int i = 0; i < MAX_ORBS; i++)
    {
        Orb *o = &w->orbs[i];
        if (!o->alive) continue;

        o->pos = Vector3Add(o->pos, Vector3Scale(o->vel, dt));
        o->life -= dt;
        if (o->life <= 0.0f) { o->alive = 0; continue; }

        float ground = TerrainHeight(&w->terrain, o->pos.x, o->pos.z);
        if (o->pos.y <= ground + 0.2f)
        {
            FxBurst(w, (Vector3){ o->pos.x, ground + 0.2f, o->pos.z }, (Vector3){ 0, 1, 0 }, (Color){ 255, 140, 90, 255 }, 8);
            o->alive = 0;
            continue;
        }

        for (int t = 0; t < w->treeCount; t++)
        {
            const Tree *tr = &w->trees[t];
            float dx = o->pos.x - tr->base.x, dz = o->pos.z - tr->base.z;
            float rr = tr->radius + 0.25f;
            if (dx * dx + dz * dz < rr * rr && o->pos.y < tr->base.y + tr->height)
            {
                FxBurst(w, o->pos, (Vector3){ 0, 1, 0 }, (Color){ 255, 140, 90, 255 }, 8);
                o->alive = 0;
                break;
            }
        }
        if (!o->alive) continue;

        float dx = o->pos.x - p->pos.x, dz = o->pos.z - p->pos.z;
        float dy = o->pos.y - (p->pos.y + 1.1f);
        if (dx * dx + dz * dz < 0.75f * 0.75f && fabsf(dy) < 1.4f)
        {
            PlayerDamage(w, o->damage, o->pos);
            FxBurst(w, o->pos, (Vector3){ 0, 1, 0 }, (Color){ 255, 90, 70, 255 }, 12);
            o->alive = 0;
        }
    }
}

void CombatDrawOrbs(World *w)
{
    for (int i = 0; i < MAX_ORBS; i++)
    {
        Orb *o = &w->orbs[i];
        if (!o->alive) continue;
        BeginBlendMode(BLEND_ADDITIVE);
        DrawSphereEx(o->pos, 0.62f, 8, 8, (Color){ 255, 120, 60, 110 });
        EndBlendMode();
        DrawSphere(o->pos, 0.22f, (Color){ 255, 235, 200, 255 });
    }
}

void CombatContact(World *w, float dt)
{
    Player *p = &w->player;
    (void)dt;
    if (!p->alive) return;

    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &w->enemies[i];
        if (!e->alive || e->spawn_fade > 0.0f) continue;
        float contact = 0.0f;
        switch (e->type)
        {
            case E_TETRA: contact = 12.0f; break;
            case E_CUBE: contact = 25.0f; break;
            case E_TORUS: contact = 18.0f; break;
            case E_BOSS: contact = 35.0f; break;
            default: contact = 0.0f; break;
        }
        if (contact <= 0.0f) continue;

        float dx = e->pos.x - p->pos.x, dz = e->pos.z - p->pos.z;
        float minD = e->radius + PLAYER_RADIUS;
        if (dx * dx + dz * dz < minD * minD)
        {
            PlayerDamage(w, contact, e->pos);
        }
    }
}
