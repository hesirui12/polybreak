// game.h - shared types, constants and cross-module declarations
#ifndef GAME_H
#define GAME_H

#include "raylib.h"
#include "raymath.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ---------------------------------------------------------------- limits
#define MAX_ENEMIES     48
#define MAX_ORBS        128
#define MAX_PARTICLES   640
#define MAX_TEXTS       32
#define MAX_TREES       260
#define MAX_WAVES       9
#define MAX_PENDING     64
#define MAX_GROUPS      6

// ---------------------------------------------------------------- world
#define MAP_SIZE        200.0f
#define MAP_GRID        200
#define MAP_VERTS       (MAP_GRID + 1)
#define MAP_CELL        (MAP_SIZE / (float)MAP_GRID)
#define MAP_HALF        (MAP_SIZE * 0.5f)
#define BOUND_R         86.0f
#define MAP_SEED        20250101u

#define TRENCH_DEPTH    1.6f
#define TRENCH_HALF     2.4f
#define BERM_OUTER      4.8f
#define BERM_HEIGHT     0.55f

// ---------------------------------------------------------------- player
#define PLAYER_HP           100.0f
#define PLAYER_EYE          1.7f
#define PLAYER_RADIUS       0.45f
#define PLAYER_SPEED        6.0f
#define PLAYER_SPRINT       8.4f
#define PLAYER_ACCEL        40.0f
#define PLAYER_FRICTION     12.0f
#define PLAYER_HIT_CD       0.45f

#define STAMINA_MAX         100.0f
#define STAMINA_DRAIN       22.0f
#define STAMINA_REGEN       28.0f
#define STAMINA_WAIT        1.0f

#define DASH_SPEED          22.0f
#define DASH_TIME           0.15f
#define DASH_COST           25.0f

#define MAG_SIZE            9
#define FIRE_INTERVAL       (1.0f / 6.0f)
#define RELOAD_TIME         1.1f
#define BULLET_DAMAGE       30.0f
#define BULLET_RANGE        80.0f
#define BULLET_SPREAD       0.0175f
#define HITSTOP_TIME        0.03f

#define ORB_SPEED           14.0f
#define ORB_LIFE            4.0f
#define ORB_RADIUS          0.35f

// ---------------------------------------------------------------- states
enum { GS_MENU, GS_PLAY, GS_PAUSE, GS_DEAD, GS_WIN };

// ---------------------------------------------------------------- terrain
typedef struct {
    float h[MAP_VERTS][MAP_VERTS];
    unsigned char mask[MAP_GRID][MAP_GRID];   // 0 none, 1 trench floor, 2 berm
    Model model;
    Vector3 start;                            // flattest spot near center
} Terrain;

typedef struct { Vector3 base; float radius, height, tilt; } Tree;
typedef struct { Model trunk, foliage, rock; } Props;

typedef enum { E_TETRA, E_CUBE, E_OCTA, E_TORUS, E_SPHERE, E_BOSS, E_TYPE_COUNT } EnemyType;

typedef struct {
    EnemyType type;
    int alive, state, phase;
    Vector3 pos, vel;
    float hp, max_hp, radius;
    float spin, spin_rate, hover_phase;
    float hit_flash, state_timer, attack_cd, contact_cd;
    float stuck_timer, stun, spawn_fade;
    float scale;
} Enemy;

typedef struct { int alive; Vector3 pos, vel; float life, damage; } Orb;

typedef struct {
    Vector3 pos, vel;
    float life, max_life, size, spin;
    Color color;
    int kind;        // 0 debris (gravity), 1 spark (fade in place)
    bool grounded;
} Particle;

typedef struct { Vector3 pos; float life; float value; bool big; } FloatText;

typedef struct {
    Camera3D cam;
    Vector3 pos, vel;
    float hp, stamina;
    float yaw, pitch;
    float dash_timer;
    Vector3 dash_dir;
    float stamina_wait;
    float hit_cd;
    float camY, bob, recoil;
    bool alive;
} Player;

typedef struct { int mag; float fire_cd, reload_timer; } Weapon;

typedef struct { int type; int count; float delay; } SpawnGroup;
typedef struct { const char *name; SpawnGroup groups[MAX_GROUPS]; int group_count; } WaveDef;

typedef struct World {
    int state;
    Terrain terrain;
    Props props;
    Model enemyModels[E_TYPE_COUNT];
    Model fragmentModel;

    Player player;
    Weapon weapon;

    Enemy enemies[MAX_ENEMIES];
    Orb orbs[MAX_ORBS];
    Particle particles[MAX_PARTICLES];
    FloatText texts[MAX_TEXTS];
    Tree trees[MAX_TREES];
    int treeCount;

    int wave, kills, score;
    int pending[MAX_PENDING], pendingCount, pendingHead;
    float spawnCd, waveDelay;
    int bossIndex;

    float shake, flash, hurtFlash, slowmo, hitStop, timeScale;
    float stateTime, deathTimer;
    float hitMarker, banner, bannerTimer;
    bool debug;
    bool autopilot;            // test/capture hook: steer the player toward autopilotTarget
    Vector3 autopilotTarget;
    unsigned seed;
} World;

// ---------------------------------------------------------------- rng.c
void RngSeed(uint32_t seed);
uint32_t RngNext(void);
float RngFloat(void);
float RngRange(float lo, float hi);
int RngInt(int n);

// ---------------------------------------------------------------- terrain.c
void TerrainGenerate(Terrain *t);
void TerrainGenerateData(Terrain *t);
float TerrainBaseHeight(float x, float z);
void TerrainUnload(Terrain *t);
float TerrainHeight(const Terrain *t, float x, float z);
Vector3 TerrainNormalAt(const Terrain *t, float x, float z);
float TerrainSlope(const Terrain *t, float x, float z);
bool TerrainRaycast(const Terrain *t, Vector3 ro, Vector3 dir, float maxDist, float *outDist);
bool TerrainLOS(const Terrain *t, Vector3 a, Vector3 b);
bool TerrainInTrench(const Terrain *t, float x, float z);
void TerrainDrawGroundGrid(const Terrain *t);

// ---------------------------------------------------------------- props.c
void PropsGenerate(World *w);
void PropsPlaceTrees(World *w);
void PropsUnload(Props *p);
bool PropRaycast(const World *w, Vector3 ro, Vector3 dir, float maxDist, float *outDist);
void PropPushOut(const World *w, Vector3 *pos, float radius);
bool PropNearTree(const World *w, float x, float z, float minDist);

// ---------------------------------------------------------------- geom.c
void GeomLoad(World *w);
void GeomUnload(World *w);

// ---------------------------------------------------------------- enemy.c
int  EnemySpawn(World *w, EnemyType type, Vector3 pos);
void EnemyUpdateAll(World *w, float dt);
void EnemyDamage(World *w, int idx, float dmg, Vector3 dir);
void EnemyDraw(World *w);
const char *EnemyName(EnemyType t);

// ---------------------------------------------------------------- player.c
void PlayerSpawn(World *w);
void PlayerUpdate(World *w, float dt);
void PlayerDamage(World *w, float dmg, Vector3 from);
void PlayerUpdateCamera(World *w, float dt);

// ---------------------------------------------------------------- combat.c
void WeaponUpdate(World *w, float dt);
void WeaponTryFire(World *w);
void OrbsUpdate(World *w, float dt);
void CombatDrawOrbs(World *w);
void CombatContact(World *w, float dt);
void OrbSpawn(World *w, Vector3 pos, Vector3 dir, float damage);
void CombatAimRay(World *w, Vector3 *origin, Vector3 *dir);

// ---------------------------------------------------------------- fx.c
void FxUpdate(World *w, float dt);
void FxDraw3D(World *w);
void FxDrawText(World *w, Camera3D cam);
void FxBurst(World *w, Vector3 pos, Vector3 normal, Color color, int count);
void FxDebris(World *w, Vector3 pos, Color color, int count, float size);
void FxShake(World *w, float amount);
void FxFloat(World *w, Vector3 pos, float value, bool big);
void FxBeam(World *w, Vector3 a, Vector3 b);

// ---------------------------------------------------------------- hud.c
void HudDraw(World *w);

// ---------------------------------------------------------------- audio.c
enum { SFX_SHOOT, SFX_HIT, SFX_KILL, SFX_HURT, SFX_RELOAD, SFX_WAVE, SFX_DASH, SFX_BOOM, SFX_COUNT };
void AudioInit(void);
void AudioUnload(void);
void SfxPlay(int id);

// ---------------------------------------------------------------- game.c
void GameInit(World *w);
void GameUnload(World *w);
void GameStart(World *w);
void GameUpdate(World *w, float dt);
void GameDraw(World *w);
void GameInput(World *w);
void GameStartWave(World *w, int wave);
Vector3 EnemyFindSpawn(World *w, EnemyType type);

extern Vector3 g_lightDir;

#endif
