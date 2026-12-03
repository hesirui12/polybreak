// game.c - world lifecycle, wave director, frame order and rendering
#include "game.h"

// ---------------------------------------------------------------- waves
static const WaveDef WAVES[MAX_WAVES] = {
    { "FIRST CONTACT", { { E_TETRA, 4, 0.0f } }, 1 },
    { "HEAVY",         { { E_TETRA, 6, 0.0f }, { E_CUBE, 1, 0.0f } }, 2 },
    { "SWEEP",         { { E_TORUS, 3, 0.0f }, { E_TETRA, 4, 0.0f } }, 2 },
    { "SIGHTLINE",     { { E_OCTA, 2, 0.0f }, { E_TETRA, 6, 0.0f } }, 2 },
    { "PRESSURE",      { { E_SPHERE, 3, 0.0f }, { E_TORUS, 3, 0.0f } }, 2 },
    { "MIXED",         { { E_CUBE, 2, 0.0f }, { E_OCTA, 2, 0.0f }, { E_TETRA, 8, 0.0f } }, 3 },
    { "GAUNTLET",      { { E_TORUS, 5, 0.0f }, { E_SPHERE, 2, 0.0f }, { E_OCTA, 1, 0.0f } }, 3 },
    { "FINAL PUSH",    { { E_CUBE, 2, 0.0f }, { E_OCTA, 3, 0.0f }, { E_TETRA, 10, 0.0f }, { E_TORUS, 4, 0.0f } }, 4 },
    { "THE CORE",      { { E_BOSS, 1, 0.0f } }, 1 },
};

static int AliveCount(const World *w)
{
    int n = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) if (w->enemies[i].alive) n++;
    return n;
}

void GameInit(World *w)
{
    memset(w, 0, sizeof(*w));
    w->seed = MAP_SEED;
    w->bossIndex = -1;
    w->state = GS_MENU;
    w->timeScale = 1.0f;

    TerrainGenerate(&w->terrain);
    PropsGenerate(w);
    GeomLoad(w);
    AudioInit();
    PlayerSpawn(w);
    w->player.pos = w->terrain.start;
    PlayerUpdateCamera(w, 1.0f);
}

void GameUnload(World *w)
{
    AudioUnload();
    GeomUnload(w);
    PropsUnload(&w->props);
    TerrainUnload(&w->terrain);
}

void GameStartWave(World *w, int wave)
{
    w->wave = wave;
    w->pendingCount = 0;
    w->pendingHead = 0;
    w->spawnCd = 0.5f;
    w->waveDelay = 0.0f;
    w->bannerTimer = 2.1f;

    const WaveDef *def = &WAVES[wave - 1];
    for (int g = 0; g < def->group_count; g++)
    {
        for (int i = 0; i < def->groups[g].count && w->pendingCount < MAX_PENDING; i++)
            w->pending[w->pendingCount++] = def->groups[g].type;
    }
    // shuffle so mixed waves do not arrive in blocks
    for (int i = w->pendingCount - 1; i > 0; i--)
    {
        int j = RngInt(i + 1);
        int t = w->pending[i];
        w->pending[i] = w->pending[j];
        w->pending[j] = t;
    }
    SfxPlay(SFX_WAVE);
}

void GameStart(World *w)
{
    memset(w->enemies, 0, sizeof(w->enemies));
    memset(w->orbs, 0, sizeof(w->orbs));
    memset(w->particles, 0, sizeof(w->particles));
    memset(w->texts, 0, sizeof(w->texts));

    PlayerSpawn(w);
    w->score = 0;
    w->kills = 0;
    w->bossIndex = -1;
    w->shake = w->flash = w->hurtFlash = w->slowmo = 0.0f;
    w->hitStop = 0.0f;
    w->timeScale = 1.0f;
    w->state = GS_PLAY;
    w->stateTime = 0.0f;
    w->deathTimer = 0.0f;
    w->waveDelay = 0.0f;
    RngSeed(MAP_SEED ^ 0xC0FFEEu);

    DisableCursor();
    GameStartWave(w, 1);
}

Vector3 EnemyFindSpawn(World *w, EnemyType type)
{
    bool boss = (type == E_BOSS);
    float minDist = boss ? 22.0f : 14.0f;
    float minR = boss ? 24.0f : 52.0f;
    float maxR = boss ? 52.0f : 78.0f;
    float maxSlope = boss ? 0.16f : 0.42f;
    float treeClear = boss ? 12.0f : 1.6f;

    for (int attempt = 0; attempt < 48; attempt++)
    {
        float a = RngRange(0.0f, 2.0f * PI);
        float r = RngRange(minR, maxR);
        float x = cosf(a) * r, z = sinf(a) * r;
        Vector3 p = { x, TerrainHeight(&w->terrain, x, z), z };

        if (Vector3Distance(p, w->player.pos) < minDist) continue;
        if (TerrainSlope(&w->terrain, x, z) > maxSlope) continue;
        if (TerrainInTrench(&w->terrain, x, z)) continue;
        if (TerrainInTrench(&w->terrain, x + 2.5f, z) || TerrainInTrench(&w->terrain, x - 2.5f, z) ||
            TerrainInTrench(&w->terrain, x, z + 2.5f) || TerrainInTrench(&w->terrain, x, z - 2.5f)) continue;
        if (PropNearTree(w, x, z, treeClear)) continue;
        if (sqrtf(x * x + z * z) > BOUND_R - 4.0f) continue;
        return p;
    }

    // fallback: a ring position 40m from the player, along +x
    Vector3 f = { w->player.pos.x + 40.0f, 0, w->player.pos.z };
    f.y = TerrainHeight(&w->terrain, f.x, f.z);
    return f;
}

static void SpawnOne(World *w)
{
    EnemyType type = (EnemyType)w->pending[w->pendingHead++];
    Vector3 p = EnemyFindSpawn(w, type);
    int slot = EnemySpawn(w, type, p);
    if (slot < 0) return;
    FxBurst(w, Vector3Add(w->enemies[slot].pos, (Vector3){ 0, 1.0f, 0 }), (Vector3){ 0, 1, 0 },
            (Color){ 240, 240, 220, 255 }, (type == E_BOSS) ? 24 : 10);
}

void GameInput(World *w)
{
    if (IsKeyPressed(KEY_F1)) w->debug = !w->debug;

    if (IsKeyPressed(KEY_ESCAPE))
    {
        if (w->state == GS_PLAY)
        {
            w->state = GS_PAUSE;
            EnableCursor();
        }
        else if (w->state == GS_PAUSE)
        {
            w->state = GS_PLAY;
            DisableCursor();
        }
    }

    if (w->state == GS_MENU)
    {
        if (IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) GameStart(w);
    }
    else if ((w->state == GS_DEAD || w->state == GS_WIN) && w->stateTime > 0.9f)
    {
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER)) GameStart(w);
    }

    if (!IsWindowFocused() && w->state == GS_PLAY)
    {
        w->state = GS_PAUSE;
        EnableCursor();
    }
}

static void WaveDirector(World *w, float dt)
{
    if (w->waveDelay > 0.0f)
    {
        w->waveDelay -= dt;
        if (w->waveDelay <= 0.0f && w->wave < MAX_WAVES) GameStartWave(w, w->wave + 1);
        return;
    }

    if (w->pendingHead < w->pendingCount)
    {
        w->spawnCd -= dt;
        if (w->spawnCd <= 0.0f && AliveCount(w) < 12)
        {
            SpawnOne(w);
            w->spawnCd = 0.4f;
        }
        return;
    }

    if (AliveCount(w) == 0)
    {
        if (w->wave >= MAX_WAVES)
        {
            w->state = GS_WIN;
            w->stateTime = 0.0f;
            w->slowmo = 1.0f;
            SfxPlay(SFX_WAVE);
        }
        else
        {
            w->player.hp = fminf(PLAYER_HP, w->player.hp + 25.0f);
            w->waveDelay = 2.0f;
            w->bannerTimer = 0.0f;
            SfxPlay(SFX_WAVE);
        }
    }
}

void GameUpdate(World *w, float dt)
{
    if (dt > 0.05f) dt = 0.05f;
    w->stateTime += dt;

    if (w->state == GS_MENU)
    {
        w->player.yaw += dt * 0.045f;
        PlayerUpdateCamera(w, dt);
        FxUpdate(w, dt);
        return;
    }

    if (w->state == GS_PAUSE) return;

    if (w->state == GS_DEAD)
    {
        if (w->deathTimer > 0.0f) w->deathTimer -= dt;
        if (w->slowmo > 0.0f) w->slowmo -= dt;
        float ts = (w->deathTimer > 0.0f) ? 0.35f : 1.0f;
        FxUpdate(w, dt * ts);
        return;
    }

    if (w->state == GS_WIN)
    {
        if (w->slowmo > 0.0f) w->slowmo -= dt;
        FxUpdate(w, dt * 0.5f);
        return;
    }

    // ---- time scaling
    w->timeScale = (w->slowmo > 0.0f) ? 0.4f : 1.0f;
    if (w->slowmo > 0.0f) w->slowmo -= dt;
    float sdt = dt * w->timeScale;

    if (w->hitStop > 0.0f)
    {
        w->hitStop -= dt;
        FxUpdate(w, dt * 0.15f);
        return;
    }

    // ---- fixed frame order (see DESIGN 9.3)
    PlayerUpdate(w, sdt);
    WeaponUpdate(w, sdt);
    EnemyUpdateAll(w, sdt);
    OrbsUpdate(w, sdt);
    CombatContact(w, sdt);
    FxUpdate(w, sdt);
    WaveDirector(w, sdt);

    if (w->state == GS_PLAY && w->wave == MAX_WAVES && w->bossIndex < 0 && AliveCount(w) == 0 &&
        w->pendingHead >= w->pendingCount && w->waveDelay <= 0.0f)
    {
        w->state = GS_WIN;
        w->stateTime = 0.0f;
    }
}

static void DrawDebugWorld(World *w)
{
    Player *p = &w->player;
    DrawCircle3D((Vector3){ p->pos.x, p->pos.y + 0.1f, p->pos.z }, PLAYER_RADIUS, (Vector3){ 1, 0, 0 }, 90.0f, GREEN);
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        Enemy *e = &w->enemies[i];
        if (!e->alive) continue;
        DrawCircle3D((Vector3){ e->pos.x, e->pos.y, e->pos.z }, e->radius, (Vector3){ 1, 0, 0 }, 90.0f, YELLOW);
        DrawLine3D(e->pos, Vector3Add(e->pos, e->vel), ORANGE);
    }
    for (int i = 0; i < w->treeCount; i++)
    {
        const Tree *t = &w->trees[i];
        DrawCircle3D((Vector3){ t->base.x, t->base.y + 0.2f, t->base.z }, t->radius, (Vector3){ 1, 0, 0 }, 90.0f, (Color){ 120, 200, 120, 120 });
    }
    DrawCircle3D((Vector3){ 0, 0, 0 }, BOUND_R, (Vector3){ 1, 0, 0 }, 90.0f, RED);
}

void GameDraw(World *w)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    ClearBackground((Color){ 42, 52, 62, 255 });

    Camera3D cam = w->player.cam;
    if (w->shake > 0.001f)
    {
        float s = w->shake;
        Vector3 off = { RngRange(-s, s) * 0.6f, RngRange(-s, s) * 0.6f, 0 };
        cam.position = Vector3Add(cam.position, off);
        cam.target = Vector3Add(cam.target, Vector3Scale(off, 0.35f));
    }
    w->player.cam = cam;

    BeginMode3D(cam);
    DrawModel(w->terrain.model, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    DrawModel(w->props.trunk, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    DrawModel(w->props.foliage, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    DrawModel(w->props.rock, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    TerrainDrawGroundGrid(&w->terrain);

    EnemyDraw(w);
    CombatDrawOrbs(w);
    FxDraw3D(w);
    if (w->debug) DrawDebugWorld(w);
    EndMode3D();

    FxDrawText(w, cam);
    if (w->state != GS_MENU) HudDraw(w);

    // ---------------- overlays
    if (w->state == GS_MENU)
    {
        DrawRectangle(0, 0, sw, sh, (Color){ 8, 12, 16, 140 });
        float u = (float)sh / 1080.0f;
        if (u < 0.62f) u = 0.62f;
        const char *title = "POLYBREAK";
        int ts = (int)(92 * u);
        DrawText(title, sw / 2 - MeasureText(title, ts) / 2, (int)(sh * 0.26f), ts, (Color){ 240, 244, 240, 255 });
        const char *sub = "geometric arena shooter";
        int ss = (int)(24 * u);
        DrawText(sub, sw / 2 - MeasureText(sub, ss) / 2, (int)(sh * 0.26f + ts + 6 * u), ss, (Color){ 150, 200, 205, 220 });

        const char *keys = "WASD move   MOUSE aim   LMB fire   R reload   SHIFT sprint   SPACE dash   ESC pause";
        int ks = (int)(18 * u);
        DrawText(keys, sw / 2 - MeasureText(keys, ks) / 2, (int)(sh * 0.72f), ks, (Color){ 200, 210, 208, 200 });

        const char *start = "PRESS ENTER  /  CLICK TO START";
        int st = (int)(26 * u);
        float pulse = 0.6f + 0.4f * sinf(GetTime() * 3.0f);
        DrawText(start, sw / 2 - MeasureText(start, st) / 2, (int)(sh * 0.80f), st, Fade((Color){ 235, 200, 110, 255 }, pulse));
    }
    else if (w->state == GS_PAUSE)
    {
        DrawRectangle(0, 0, sw, sh, (Color){ 6, 10, 12, 165 });
        const char *txt = "PAUSED";
        int size = (int)((float)sh * 0.08f);
        DrawText(txt, sw / 2 - MeasureText(txt, size) / 2, sh / 2 - size, size, WHITE);
        const char *hint = "ESC to resume";
        DrawText(hint, sw / 2 - MeasureText(hint, 22) / 2, sh / 2 + 16, 22, (Color){ 190, 200, 198, 220 });
    }
    else if (w->state == GS_DEAD)
    {
        DrawRectangle(0, 0, sw, sh, Fade((Color){ 40, 4, 4, 255 }, 0.45f));
        const char *txt = "DECOMPRESSED";
        int size = (int)((float)sh * 0.07f);
        DrawText(txt, sw / 2 - MeasureText(txt, size) / 2, sh / 2 - size, size, (Color){ 240, 90, 80, 255 });
        const char *info = TextFormat("SCORE %d   WAVE %d   KILLS %d", w->score, w->wave, w->kills);
        DrawText(info, sw / 2 - MeasureText(info, 26) / 2, sh / 2 + 14, 26, (Color){ 230, 230, 225, 220 });
        if (w->stateTime > 0.9f)
        {
            const char *hint = "PRESS R TO RESTART";
            float pulse = 0.55f + 0.45f * sinf(GetTime() * 4.0f);
            DrawText(hint, sw / 2 - MeasureText(hint, 24) / 2, sh / 2 + 64, 24, Fade(WHITE, pulse));
        }
    }
    else if (w->state == GS_WIN)
    {
        DrawRectangle(0, 0, sw, sh, Fade((Color){ 4, 20, 24, 255 }, 0.55f));
        const char *txt = "ARENA CLEARED";
        int size = (int)((float)sh * 0.07f);
        DrawText(txt, sw / 2 - MeasureText(txt, size) / 2, sh / 2 - size, size, (Color){ 120, 235, 230, 255 });
        const char *info = TextFormat("SCORE %d   KILLS %d   WAVE %d/%d", w->score, w->kills, w->wave, MAX_WAVES);
        DrawText(info, sw / 2 - MeasureText(info, 26) / 2, sh / 2 + 14, 26, (Color){ 230, 230, 225, 220 });
        if (w->stateTime > 0.9f)
            DrawText("PRESS R TO PLAY AGAIN", sw / 2 - MeasureText("PRESS R TO PLAY AGAIN", 24) / 2, sh / 2 + 64, 24, WHITE);
    }

    if (w->debug) DrawFPS(12, 12);
}
