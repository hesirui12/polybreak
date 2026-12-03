// main.c - window, CLI modes (play / capture / sim / selftest)
#include "game.h"

static int g_fail = 0;
static void Check(bool ok, const char *what)
{
    printf("[%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) g_fail++;
}

// ---------------------------------------------------------------- selftest (no GL context)
static int SelfTest(void)
{
    printf("POLYBREAK selftest\n");

    Terrain t;
    TerrainGenerateData(&t);

    // heights are finite and in a sane range
    bool finite = true;
    for (int j = 0; j < MAP_VERTS && finite; j++)
        for (int i = 0; i < MAP_VERTS; i++)
        {
            float h = t.h[i][j];
            if (!isfinite(h) || h < -60.0f || h > 90.0f) { finite = false; break; }
        }
    Check(finite, "heightfield finite and in range");

    // sampling is exact at grid nodes and slope stays walkable outside trenches
    float worstNode = 0.0f;
    for (int j = 0; j < MAP_VERTS; j += 7)
        for (int i = 0; i < MAP_VERTS; i += 7)
        {
            float x = -MAP_HALF + (float)i * MAP_CELL;
            float z = -MAP_HALF + (float)j * MAP_CELL;
            worstNode = fmaxf(worstNode, fabsf(TerrainHeight(&t, x, z) - t.h[i][j]));
        }
    Check(worstNode < 1e-4f, TextFormat("sampling matches grid nodes (err %.5f)", worstNode));

    float maxOpenSlope = 0.0f;
    for (int j = 0; j < MAP_GRID; j += 2)
        for (int i = 0; i < MAP_GRID; i += 2)
        {
            if (t.mask[i][j] != 0) continue;
            float x = -MAP_HALF + ((float)i + 0.5f) * MAP_CELL;
            float z = -MAP_HALF + ((float)j + 0.5f) * MAP_CELL;
            maxOpenSlope = fmaxf(maxOpenSlope, TerrainSlope(&t, x, z));
        }
    Check(maxOpenSlope < 1.2f, TextFormat("open terrain slope bounded (max %.2f)", maxOpenSlope));

    // trenches are carved relative to the noise base, berms are raised
    int trenchCells = 0, bermCells = 0, deepCells = 0, raisedBerms = 0, sunkBerms = 0;
    float maxDepth = 0.0f;
    for (int j = 0; j < MAP_GRID; j++)
        for (int i = 0; i < MAP_GRID; i++)
        {
            int mask = t.mask[i][j];
            if (mask == 0) continue;
            float x = -MAP_HALF + (float)i * MAP_CELL;
            float z = -MAP_HALF + (float)j * MAP_CELL;
            float base = TerrainBaseHeight(x, z);
            float h = t.h[i][j];

            if (mask == 1)
            {
                trenchCells++;
                float depth = base - h;
                if (depth > 0.8f) deepCells++;
                maxDepth = fmaxf(maxDepth, depth);
            }
            else
            {
                bermCells++;
                if (h - base > 0.10f) raisedBerms++;
                if (h < base - 0.5f) sunkBerms++;
            }
        }
    Check(trenchCells > 500 && bermCells > 500, TextFormat("trench/berm cells present (%d/%d)", trenchCells, bermCells));
    Check(maxDepth > 1.45f && deepCells > trenchCells / 2,
          TextFormat("trench carved %.2fm deep (%d/%d cells > 0.8m)", maxDepth, deepCells, trenchCells));
    Check(raisedBerms > bermCells / 2 && sunkBerms == 0,
          TextFormat("berms raised (%d/%d, %d sunk)", raisedBerms, bermCells, sunkBerms));

    // terrain raycast lands where the surface is
    float worstRay = 0.0f;
    int hits = 0;
    for (int i = 0; i < 60; i++)
    {
        float x = RngRange(-70, 70), z = RngRange(-70, 70);
        float h = TerrainHeight(&t, x, z);
        Vector3 ro = { x, h + 40.0f, z };
        float d;
        if (TerrainRaycast(&t, ro, (Vector3){ 0, -1, 0 }, 120.0f, &d))
        {
            hits++;
            float y = ro.y - d;
            worstRay = fmaxf(worstRay, fabsf(y - h));
        }
    }
    Check(hits == 60 && worstRay < 0.15f, TextFormat("downward raycast accurate (%d/60, worst %.3fm)", hits, worstRay));

    // line of sight: above ground is clear, through a hill is blocked somewhere
    Check(TerrainLOS(&t, (Vector3){ 0, t.start.y + 30, 0 }, (Vector3){ 40, TerrainHeight(&t, 40, 0) + 30, 0 }),
          "LOS clear above terrain");

    // tree placement rules
    World w;
    memset(&w, 0, sizeof(w));
    w.terrain = t;
    PropsPlaceTrees(&w);
    bool treeOk = w.treeCount > 150;
    float minTreeDist = 1e9f;
    for (int i = 0; i < w.treeCount && treeOk; i++)
    {
        Tree *tr = &w.trees[i];
        if (TerrainSlope(&t, tr->base.x, tr->base.z) > 0.31f) treeOk = false;
        if (TerrainInTrench(&t, tr->base.x, tr->base.z)) treeOk = false;
        if (tr->base.y != TerrainHeight(&t, tr->base.x, tr->base.z)) treeOk = false;
        for (int j = i + 1; j < w.treeCount; j++)
        {
            float dx = w.trees[j].base.x - tr->base.x, dz = w.trees[j].base.z - tr->base.z;
            minTreeDist = fminf(minTreeDist, sqrtf(dx * dx + dz * dz));
        }
    }
    Check(treeOk, TextFormat("trees placed on valid ground (%d, min spacing %.2fm)", w.treeCount, minTreeDist));
    Check(minTreeDist >= 3.99f, "tree spacing >= 4m");

    // rng determinism
    RngSeed(123);
    uint32_t a1 = RngNext(), a2 = RngNext();
    RngSeed(123);
    Check(a1 == RngNext() && a2 == RngNext(), "rng deterministic per seed");

    // map determinism
    Terrain t2;
    TerrainGenerateData(&t2);
    Check(memcmp(t.h, t2.h, sizeof(t.h)) == 0 && memcmp(t.mask, t2.mask, sizeof(t.mask)) == 0, "map identical for same seed");

    // spawn selection never lands in a trench / too close to the player
    World sw;
    memset(&sw, 0, sizeof(sw));
    sw.terrain = t;
    sw.player.pos = t.start;
    PropsPlaceTrees(&sw);
    int spawnOk = 0;
    for (int i = 0; i < 200; i++)
    {
        Vector3 p = EnemyFindSpawn(&sw, (EnemyType)(i % E_TYPE_COUNT));
        bool ok = !TerrainInTrench(&t, p.x, p.z) && Vector3Distance(p, sw.player.pos) >= 13.9f;
        if (ok) spawnOk++;
    }
    Check(spawnOk >= 190, TextFormat("spawn points valid (%d/200)", spawnOk));

    printf("\n%s (%d failures)\n", g_fail ? "SELFTEST FAILED" : "SELFTEST OK", g_fail);
    return g_fail ? 1 : 0;
}

// ---------------------------------------------------------------- sim (hidden window)
static int NearestEnemy(const World *w)
{
    int best = -1;
    float bestD = 1e9f;
    for (int i = 0; i < MAX_ENEMIES; i++)
    {
        const Enemy *e = &w->enemies[i];
        if (!e->alive) continue;
        float d = Vector3Distance(e->pos, w->player.pos);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

static void AutoAim(World *w)
{
    int best = NearestEnemy(w);
    if (best < 0) return;
    Vector3 d = Vector3Normalize(Vector3Subtract(w->enemies[best].pos, w->player.cam.position));
    w->player.yaw = atan2f(-d.x, -d.z);
    w->player.pitch = asinf(Clamp(d.y, -1.0f, 1.0f));
    PlayerUpdateCamera(w, 0.0001f);
}

static void Simulate(World *w, float seconds, bool mortal, bool passive)
{
    int steps = (int)(seconds * 60.0f);
    int wins = 0, deaths = 0;
    float elapsed = 0.0f;

    for (int s = 0; s < steps; s++)
    {
        elapsed = (float)s / 60.0f;
        // godmode so the sim measures systems, not player skill
        if (!mortal) w->player.hp = PLAYER_HP;
        if (!w->player.alive && !mortal) { w->player.alive = true; w->state = GS_PLAY; }

        if (!passive)
        {
            AutoAim(w);
            int nearest = NearestEnemy(w);
            w->autopilot = true;
            if (nearest >= 0 && Vector3Distance(w->enemies[nearest].pos, w->player.pos) > 8.0f)
                w->autopilotTarget = w->enemies[nearest].pos;
            else
                w->autopilotTarget = w->player.pos;
        }

        GameUpdate(w, 1.0f / 60.0f);
        if (w->state == GS_PLAY && NearestEnemy(w) >= 0 && !passive) WeaponTryFire(w);

        if (w->state == GS_WIN) { wins++; break; }
        if (w->state == GS_DEAD) { deaths++; break; }
    }

    int alive = 0, orbs = 0;
    for (int i = 0; i < MAX_ENEMIES; i++) if (w->enemies[i].alive) alive++;
    for (int i = 0; i < MAX_ORBS; i++) if (w->orbs[i].alive) orbs++;

    printf("sim %.0fs -> state %d wave %d kills %d score %d alive %d orbs %d wins %d deaths %d hp %.0f elapsed %.1fs\n",
           seconds, w->state, w->wave, w->kills, w->score, alive, orbs, wins, deaths, w->player.hp, elapsed);
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (w->enemies[i].alive) printf("  left: %s hp %.0f\n", EnemyName(w->enemies[i].type), w->enemies[i].hp);
}

int main(int argc, char **argv)
{
    bool selftest = false, hidden = false, capture = false, mortal = false, passive = false, showMenu = false;
    float simSeconds = 0.0f;
    int captureFrames = 90;
    int winW = 1440, winH = 810;

    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--selftest")) selftest = true;
        else if (!strcmp(argv[i], "--sim") && i + 1 < argc) simSeconds = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--capture")) capture = true;
        else if (!strcmp(argv[i], "--mortal")) mortal = true;
        else if (!strcmp(argv[i], "--passive")) passive = true;
        else if (!strcmp(argv[i], "--menu")) showMenu = true;
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) captureFrames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--width") && i + 1 < argc) winW = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--height") && i + 1 < argc) winH = atoi(argv[++i]);
    }

    if (selftest) return SelfTest();

    hidden = (simSeconds > 0.0f);
    if (hidden) SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(winW, winH, "POLYBREAK");
    SetTargetFPS(144);
    SetExitKey(KEY_NULL);

    if (FileExists("assets/icon-128.png"))
    {
        Image icon = LoadImage("assets/icon-128.png");
        if (icon.data != NULL) { SetWindowIcon(icon); UnloadImage(icon); }
    }

    World w;
    GameInit(&w);

    if (simSeconds > 0.0f)
    {
        GameStart(&w);
        Simulate(&w, simSeconds, mortal, passive);
        if (w.state == GS_DEAD || w.state == GS_WIN)
        {
            int st = w.state;
            GameStart(&w);
            for (int i = 0; i < 120; i++) GameUpdate(&w, 1.0f / 60.0f);
            printf("restart from state %d -> state %d wave %d hp %.0f\n", st, w.state, w.wave, w.player.hp);
        }
        GameUnload(&w);
        CloseWindow();
        return 0;
    }

    if (capture && !showMenu)
    {
        GameStart(&w);
        Vector3 base = w.player.pos;
        const EnemyType types[6] = { E_TETRA, E_CUBE, E_OCTA, E_TORUS, E_SPHERE, E_BOSS };
        for (int i = 0; i < 6; i++)
        {
            Vector3 p = { base.x - 7.0f + (float)i * 2.8f, 0, base.z - 16.0f };
            p.y = TerrainHeight(&w.terrain, p.x, p.z);
            EnemySpawn(&w, types[i], p);
        }
        w.bannerTimer = 0.0f;
    }

    int frame = 0;
    while (!WindowShouldClose())
    {
        GameInput(&w);
        if (capture)
        {
            AutoAim(&w);
            if (NearestEnemy(&w) >= 0) WeaponTryFire(&w);
        }
        GameUpdate(&w, GetFrameTime());

        BeginDrawing();
        GameDraw(&w);
        EndDrawing();

        if (capture && ++frame >= captureFrames)
        {
            TakeScreenshot("shot_arena.png");
            printf("capture %dx%d fps %d\n", GetScreenWidth(), GetScreenHeight(), GetFPS());
            break;
        }
    }

    GameUnload(&w);
    CloseWindow();
    return 0;
}
