// props.c - trees and boundary rock spires, merged into static meshes
#include "game.h"
#include <assert.h>

// ---------------------------------------------------------------- mesh builder
typedef struct {
    float *v, *n;
    unsigned char *c;
    unsigned short *idx;
    int vc, ic, capv, capi;
} MeshBuilder;

static void MbInit(MeshBuilder *mb)
{
    memset(mb, 0, sizeof(*mb));
    mb->capv = 4096;
    mb->capi = 8192;
    mb->v = (float *)malloc((size_t)mb->capv * 3 * sizeof(float));
    mb->n = (float *)malloc((size_t)mb->capv * 3 * sizeof(float));
    mb->c = (unsigned char *)malloc((size_t)mb->capv * 4 * sizeof(unsigned char));
    mb->idx = (unsigned short *)malloc((size_t)mb->capi * sizeof(unsigned short));
}

static void MbGrowV(MeshBuilder *mb)
{
    if (mb->vc < mb->capv) return;
    mb->capv *= 2;
    mb->v = (float *)realloc(mb->v, (size_t)mb->capv * 3 * sizeof(float));
    mb->n = (float *)realloc(mb->n, (size_t)mb->capv * 3 * sizeof(float));
    mb->c = (unsigned char *)realloc(mb->c, (size_t)mb->capv * 4 * sizeof(unsigned char));
}

static void MbGrowI(MeshBuilder *mb)
{
    if (mb->ic + 3 <= mb->capi) return;
    mb->capi *= 2;
    mb->idx = (unsigned short *)realloc(mb->idx, (size_t)mb->capi * sizeof(unsigned short));
}

static int MbVert(MeshBuilder *mb, Vector3 p, Vector3 nrm, Color c)
{
    MbGrowV(mb);
    int i = mb->vc++;
    mb->v[i * 3 + 0] = p.x; mb->v[i * 3 + 1] = p.y; mb->v[i * 3 + 2] = p.z;
    mb->n[i * 3 + 0] = nrm.x; mb->n[i * 3 + 1] = nrm.y; mb->n[i * 3 + 2] = nrm.z;
    mb->c[i * 4 + 0] = c.r; mb->c[i * 4 + 1] = c.g;
    mb->c[i * 4 + 2] = c.b; mb->c[i * 4 + 3] = 255;
    return i;
}

static void MbTri(MeshBuilder *mb, int a, int b, int c)
{
    MbGrowI(mb);
    mb->idx[mb->ic++] = (unsigned short)a;
    mb->idx[mb->ic++] = (unsigned short)b;
    mb->idx[mb->ic++] = (unsigned short)c;
}

static Model MbFinish(MeshBuilder *mb)
{
    Mesh mesh = { 0 };
    mesh.vertexCount = mb->vc;
    mesh.triangleCount = mb->ic / 3;
    mesh.vertices = mb->v;
    mesh.normals = mb->n;
    mesh.colors = mb->c;
    mesh.indices = mb->idx;
    mb->v = NULL; mb->n = NULL; mb->c = NULL; mb->idx = NULL;

    Model model = LoadModelFromMesh(mesh);
    if (model.meshes[0].vaoId == 0) UploadMesh(&model.meshes[0], false);
    return model;
}

static Color Shade(Color base, Vector3 n, float ambient)
{
    float d = n.x * g_lightDir.x + n.y * g_lightDir.y + n.z * g_lightDir.z;
    if (d < 0.0f) d = 0.0f;
    float k = ambient + (1.0f - ambient) * d;
    return (Color){
        (unsigned char)fminf(255.0f, (float)base.r * k),
        (unsigned char)fminf(255.0f, (float)base.g * k),
        (unsigned char)fminf(255.0f, (float)base.b * k),
        255
    };
}

static Vector3 RotateXZ(Vector3 v, float ang)
{
    float c = cosf(ang), s = sinf(ang);
    return (Vector3){ v.x * c - v.z * s, v.y, v.x * s + v.z * c };
}

// ---------------------------------------------------------------- shapes
static void AddTrunk(MeshBuilder *mb, Vector3 base, float radius, float height, float tilt)
{
    const int sides = 7;
    Color bark = { 96, 82, 66, 255 };
    Vector3 lean = { tilt * height, 0.0f, tilt * 0.6f * height };

    for (int s = 0; s < sides; s++)
    {
        float a0 = (float)s / (float)sides * 2.0f * PI;
        float a1 = (float)(s + 1) / (float)sides * 2.0f * PI;
        Vector3 nr0 = RotateXZ((Vector3){ cosf(a0), 0.25f, sinf(a0) }, tilt);
        Vector3 nr1 = RotateXZ((Vector3){ cosf(a1), 0.25f, sinf(a1) }, tilt);
        Color c0 = Shade(bark, Vector3Normalize(nr0), 0.72f);
        Color c1 = Shade(bark, Vector3Normalize(nr1), 0.72f);

        Vector3 b0 = { base.x + cosf(a0) * radius, base.y, base.z + sinf(a0) * radius };
        Vector3 b1 = { base.x + cosf(a1) * radius, base.y, base.z + sinf(a1) * radius };
        Vector3 t0 = { b0.x + lean.x, b0.y + height, b0.z + lean.z };
        Vector3 t1 = { b1.x + lean.x, b1.y + height, b1.z + lean.z };

        int i0 = MbVert(mb, b0, nr0, c0);
        int i1 = MbVert(mb, b1, nr1, c1);
        int i2 = MbVert(mb, t1, nr1, c1);
        int i3 = MbVert(mb, t0, nr0, c0);
        MbTri(mb, i0, i2, i1);
        MbTri(mb, i0, i3, i2);
    }
}

static void AddCone(MeshBuilder *mb, Vector3 base, float radius, float height, int sides, Color color, float ambient)
{
    Vector3 apex = { base.x, base.y + height, base.z };
    for (int s = 0; s < sides; s++)
    {
        float a0 = (float)s / (float)sides * 2.0f * PI;
        float a1 = (float)(s + 1) / (float)sides * 2.0f * PI;
        Vector3 p0 = { base.x + cosf(a0) * radius, base.y, base.z + sinf(a0) * radius };
        Vector3 p1 = { base.x + cosf(a1) * radius, base.y, base.z + sinf(a1) * radius };
        Vector3 n0 = Vector3Normalize((Vector3){ cosf(a0) * height, radius * 0.9f, sinf(a0) * height });
        Vector3 n1 = Vector3Normalize((Vector3){ cosf(a1) * height, radius * 0.9f, sinf(a1) * height });
        int i0 = MbVert(mb, p0, n0, Shade(color, n0, ambient));
        int i1 = MbVert(mb, p1, n1, Shade(color, n1, ambient));
        int i2 = MbVert(mb, apex, Vector3Normalize(Vector3Add(n0, n1)), Shade(color, Vector3Normalize(Vector3Add(n0, n1)), ambient));
        MbTri(mb, i0, i1, i2);
    }
}

// ---------------------------------------------------------------- generation
static bool TreeSpotOk(const World *w, const Tree *trees, int count, float x, float z)
{
    const Terrain *t = &w->terrain;
    if (x * x + z * z > 82.0f * 82.0f) return false;
    if (TerrainSlope(t, x, z) > 0.30f) return false;
    if (TerrainInTrench(t, x, z)) return false;
    float dx = x - t->start.x, dz = z - t->start.z;
    if (dx * dx + dz * dz < 9.0f * 9.0f) return false;
    for (int i = 0; i < count; i++)
    {
        float ex = trees[i].base.x - x, ez = trees[i].base.z - z;
        if (ex * ex + ez * ez < 4.0f * 4.0f) return false;
    }
    return true;
}

void PropsPlaceTrees(World *w)
{
    const Terrain *t = &w->terrain;
    RngSeed(MAP_SEED ^ 0x5bd1e995u);

    // ---- trees
    w->treeCount = 0;
    for (int attempt = 0; attempt < 9000 && w->treeCount < MAX_TREES; attempt++)
    {
        float r = sqrtf(RngFloat()) * 82.0f;
        float a = RngFloat() * 2.0f * PI;
        float x = cosf(a) * r, z = sinf(a) * r;
        if (!TreeSpotOk(w, w->trees, w->treeCount, x, z)) continue;

        Tree *tr = &w->trees[w->treeCount++];
        tr->base = (Vector3){ x, TerrainHeight(t, x, z), z };
        tr->radius = RngRange(0.26f, 0.42f);
        tr->height = RngRange(4.2f, 7.4f);
        tr->tilt = RngRange(-0.07f, 0.07f);
    }
}

void PropsGenerate(World *w)
{
    const Terrain *t = &w->terrain;
    PropsPlaceTrees(w);

    MeshBuilder trunk, foliage, rock;
    MbInit(&trunk); MbInit(&foliage); MbInit(&rock);

    for (int i = 0; i < w->treeCount; i++)
    {
        const Tree *tr = &w->trees[i];
        AddTrunk(&trunk, tr->base, tr->radius, tr->height, tr->tilt);

        float vary = RngRange(-0.10f, 0.10f);
        Color leaf = {
            (unsigned char)fmaxf(0.0f, 70.0f + vary * 130.0f),
            (unsigned char)fmaxf(0.0f, 104.0f + vary * 95.0f),
            (unsigned char)fmaxf(0.0f, 70.0f + vary * 75.0f),
            255
        };
        float fr = tr->radius * RngRange(3.6f, 4.8f);
        AddCone(&foliage, (Vector3){ tr->base.x, tr->base.y + tr->height * 0.50f, tr->base.z }, fr, tr->height * 0.52f, 6, leaf, 0.58f);
        AddCone(&foliage, (Vector3){ tr->base.x, tr->base.y + tr->height * 0.74f, tr->base.z }, fr * 0.64f, tr->height * 0.48f, 6, leaf, 0.62f);
    }

    // ---- boundary rock spires, outside the playable radius
    Color stone = { 124, 124, 122, 255 };
    int spires = 120;
    for (int i = 0; i < spires; i++)
    {
        float a = (float)i / (float)spires * 2.0f * PI + RngRange(-0.02f, 0.02f);
        float r = RngRange(90.0f, 98.0f);
        float x = cosf(a) * r, z = sinf(a) * r;
        float baseY = TerrainHeight(t, x, z);
        float h = RngRange(16.0f, 34.0f);
        float rad = RngRange(6.0f, 11.0f);
        AddCone(&rock, (Vector3){ x, baseY - 2.0f, z }, rad, h, 5, stone, 0.55f);
    }

    w->props.trunk = MbFinish(&trunk);
    w->props.foliage = MbFinish(&foliage);
    w->props.rock = MbFinish(&rock);
}

void PropsUnload(Props *p)
{
    UnloadModel(p->trunk);
    UnloadModel(p->foliage);
    UnloadModel(p->rock);
    memset(p, 0, sizeof(*p));
}

// ---------------------------------------------------------------- collision
static bool RayCircleXZ(Vector3 ro, Vector3 dir, float cx, float cz, float radius, float maxDist, float *outT)
{
    float ox = ro.x - cx, oz = ro.z - cz;
    float a = dir.x * dir.x + dir.z * dir.z;
    if (a < 1e-8f) return false;
    float b = 2.0f * (ox * dir.x + oz * dir.z);
    float c = ox * ox + oz * oz - radius * radius;
    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) return false;
    float sq = sqrtf(disc);
    float t1 = (-b - sq) / (2.0f * a);
    float t2 = (-b + sq) / (2.0f * a);
    float t = (t1 > 0.05f) ? t1 : t2;
    if (t < 0.05f || t > maxDist) return false;
    if (outT) *outT = t;
    return true;
}

bool PropRaycast(const World *w, Vector3 ro, Vector3 dir, float maxDist, float *outDist)
{
    bool hit = false;
    float best = maxDist;
    for (int i = 0; i < w->treeCount; i++)
    {
        const Tree *tr = &w->trees[i];
        float t;
        if (!RayCircleXZ(ro, dir, tr->base.x, tr->base.z, tr->radius + 0.05f, best, &t)) continue;
        Vector3 p = Vector3Add(ro, Vector3Scale(dir, t));
        if (p.y < tr->base.y - 0.2f || p.y > tr->base.y + tr->height) continue;
        best = t;
        hit = true;
    }
    if (hit && outDist) *outDist = best;
    return hit;
}

void PropPushOut(const World *w, Vector3 *pos, float radius)
{
    for (int i = 0; i < w->treeCount; i++)
    {
        const Tree *tr = &w->trees[i];
        if (pos->y > tr->base.y + tr->height) continue;
        float dx = pos->x - tr->base.x;
        float dz = pos->z - tr->base.z;
        float minD = tr->radius + radius;
        float d2 = dx * dx + dz * dz;
        if (d2 >= minD * minD || d2 < 1e-8f) continue;
        float d = sqrtf(d2);
        float push = (minD - d) / d;
        pos->x += dx * push;
        pos->z += dz * push;
    }
}

bool PropNearTree(const World *w, float x, float z, float minDist)
{
    for (int i = 0; i < w->treeCount; i++)
    {
        float dx = w->trees[i].base.x - x, dz = w->trees[i].base.z - z;
        if (dx * dx + dz * dz < minDist * minDist) return true;
    }
    return false;
}
