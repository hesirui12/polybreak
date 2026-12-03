// terrain.c - Perlin fBm heightfield, trenches, mesh build, sampling and raycast
#include "game.h"

Vector3 g_lightDir = { -0.42f, 0.86f, -0.28f };

// ---------------------------------------------------------------- helpers
static float Clamp01f(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static float Smoothstep(float e0, float e1, float x)
{
    float t = Clamp01f((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

static float Lerpf(float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------- perlin
static unsigned char g_perm[512];

static void PermSeed(uint32_t seed)
{
    for (int i = 0; i < 256; i++) g_perm[i] = (unsigned char)i;
    RngSeed(seed);
    for (int i = 255; i > 0; i--)
    {
        int j = RngInt(i + 1);
        unsigned char t = g_perm[i];
        g_perm[i] = g_perm[j];
        g_perm[j] = t;
    }
    for (int i = 0; i < 256; i++) g_perm[i + 256] = g_perm[i];
}

static float FadeCurve(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

static float Grad2(int hash, float x, float y)
{
    switch (hash & 7)
    {
        case 0: return x + y;
        case 1: return -x + y;
        case 2: return x - y;
        case 3: return -x - y;
        case 4: return x;
        case 5: return -x;
        case 6: return y;
        default: return -y;
    }
}

static float Noise2(float x, float y)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - (float)xi, yf = y - (float)yi;
    int X = xi & 255, Y = yi & 255;
    float u = FadeCurve(xf), v = FadeCurve(yf);
    int aa = g_perm[X + g_perm[Y]];
    int ab = g_perm[X + g_perm[Y + 1]];
    int ba = g_perm[X + 1 + g_perm[Y]];
    int bb = g_perm[X + 1 + g_perm[Y + 1]];
    float x1 = Lerpf(Grad2(aa, xf, yf), Grad2(ba, xf - 1.0f, yf), u);
    float x2 = Lerpf(Grad2(ab, xf, yf - 1.0f), Grad2(bb, xf - 1.0f, yf - 1.0f), u);
    return Lerpf(x1, x2, v) * 0.72f;
}

static float Fbm(float x, float y, int octaves, float lac, float gain)
{
    float amp = 1.0f, sum = 0.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++)
    {
        sum += amp * Noise2(x, y);
        norm += amp;
        x *= lac; y *= lac; amp *= gain;
    }
    return sum / norm;
}

// ---------------------------------------------------------------- trenches
typedef struct { float x, z; } P2;

static const P2 TRENCH_A[] = { { -70, -30 }, { -40, -12 }, { -10, -26 }, { 18, -8 }, { 52, -20 }, { 74, -6 } };
static const P2 TRENCH_B[] = { { 40, 55 }, { 52, 25 }, { 34, 0 }, { 46, -28 }, { 60, -52 } };
static const P2 TRENCH_C[] = { { -64, 58 }, { -48, 34 }, { -60, 10 }, { -44, -14 }, { -52, -44 } };

static const P2 *const TRENCHES[] = { TRENCH_A, TRENCH_B, TRENCH_C };
static const int TRENCH_LENS[]  = { (int)(sizeof(TRENCH_A) / sizeof(P2)), (int)(sizeof(TRENCH_B) / sizeof(P2)), (int)(sizeof(TRENCH_C) / sizeof(P2)) };
#define TRENCH_COUNT 3

static float DistToPolyline(const P2 *pts, int n, float x, float z)
{
    float best = 1e9f;
    for (int i = 0; i < n - 1; i++)
    {
        float ax = pts[i].x, az = pts[i].z;
        float bx = pts[i + 1].x, bz = pts[i + 1].z;
        float vx = bx - ax, vz = bz - az;
        float wx = x - ax, wz = z - az;
        float len2 = vx * vx + vz * vz;
        float t = (len2 > 1e-6f) ? (wx * vx + wz * vz) / len2 : 0.0f;
        t = Clamp01f(t);
        float dx = wx - vx * t, dz = wz - vz * t;
        float d = sqrtf(dx * dx + dz * dz);
        if (d < best) best = d;
    }
    return best;
}

static float TrenchOffset(float x, float z, unsigned char *mask)
{
    float d = 1e9f;
    for (int i = 0; i < TRENCH_COUNT; i++)
    {
        float di = DistToPolyline(TRENCHES[i], TRENCH_LENS[i], x, z);
        if (di < d) d = di;
    }
    if (d < TRENCH_HALF)
    {
        *mask = 1;
        return -TRENCH_DEPTH * (1.0f - Smoothstep(1.7f, TRENCH_HALF, d));
    }
    if (d < BERM_OUTER)
    {
        *mask = 2;
        return BERM_HEIGHT * (1.0f - Smoothstep(TRENCH_HALF + 0.5f, BERM_OUTER, d));
    }
    return 0.0f;
}

// ---------------------------------------------------------------- generation
static Color TerrainColor(float h, float shade, int mask, float x, float z, float slope)
{
    Color c;
    if (mask == 1)
    {
        // trench floor: dark packed dirt
        c = (Color){ 74, 64, 52, 255 };
    }
    else if (mask == 2)
    {
        // berm: warm loose dirt
        c = (Color){ 126, 108, 78, 255 };
    }
    else if (h < -4.0f)      c = (Color){ 96, 102, 82, 255 };   // lowland grass
    else if (h < 4.0f)       c = (Color){ 104, 116, 88, 255 };  // grass
    else if (h < 12.0f)      c = (Color){ 116, 119, 106, 255 }; // rocky
    else                     c = (Color){ 150, 152, 146, 255 }; // high rock

    if (mask == 0 && slope > 0.22f)
    {
        float t = Smoothstep(0.22f, 0.55f, slope);
        Color rock = { 118, 120, 116, 255 };
        c = ColorLerp(c, rock, t);
    }
    if (mask == 0)
    {
        float mottle = Noise2(x * 0.33f, z * 0.33f);
        float m = 1.0f + mottle * 0.10f;
        c.r = (unsigned char)fminf(255.0f, (float)c.r * m);
        c.g = (unsigned char)fminf(255.0f, (float)c.g * m);
        c.b = (unsigned char)fminf(255.0f, (float)c.b * m);
    }
    float k = 0.72f + 0.42f * shade;
    c.r = (unsigned char)fminf(255.0f, (float)c.r * k);
    c.g = (unsigned char)fminf(255.0f, (float)c.g * k);
    c.b = (unsigned char)fminf(255.0f, (float)c.b * k);
    return c;
}

static float BaseHeight(float x, float z)
{
    float h = Fbm(x * (1.0f / 30.0f), z * (1.0f / 30.0f), 2, 2.0f, 0.5f) * 2.4f;
    h += Fbm(x * (1.0f / 60.0f), z * (1.0f / 60.0f), 4, 2.0f, 0.5f) * 7.5f;
    h += Fbm(x * (1.0f / 140.0f), z * (1.0f / 140.0f), 2, 2.0f, 0.5f) * 12.0f;
    float r = sqrtf(x * x + z * z);
    float m = Smoothstep(84.0f, 108.0f, r);
    h += m * m * 46.0f;
    return h;
}

float TerrainBaseHeight(float x, float z) { return BaseHeight(x, z); }

static float RawHeight(float x, float z, unsigned char *mask)
{
    return BaseHeight(x, z) + TrenchOffset(x, z, mask);
}

static void BuildTerrainMesh(Terrain *t)
{
    int vcount = MAP_VERTS * MAP_VERTS;
    int icount = MAP_GRID * MAP_GRID * 6;

    float *verts = (float *)calloc((size_t)vcount * 3, sizeof(float));
    float *normals = (float *)calloc((size_t)vcount * 3, sizeof(float));
    float *uvs = (float *)calloc((size_t)vcount * 2, sizeof(float));
    unsigned char *colors = (unsigned char *)calloc((size_t)vcount * 4, sizeof(unsigned char));
    unsigned short *indices = (unsigned short *)calloc((size_t)icount, sizeof(unsigned short));

    for (int j = 0; j < MAP_VERTS; j++)
    {
        for (int i = 0; i < MAP_VERTS; i++)
        {
            int v = j * MAP_VERTS + i;
            float x = -MAP_HALF + (float)i * MAP_CELL;
            float z = -MAP_HALF + (float)j * MAP_CELL;
            float h = t->h[i][j];
            verts[v * 3 + 0] = x;
            verts[v * 3 + 1] = h;
            verts[v * 3 + 2] = z;
            Vector3 n = TerrainNormalAt(t, x, z);
            normals[v * 3 + 0] = n.x;
            normals[v * 3 + 1] = n.y;
            normals[v * 3 + 2] = n.z;
            uvs[v * 2 + 0] = (float)i / (float)MAP_GRID;
            uvs[v * 2 + 1] = (float)j / (float)MAP_GRID;

            int mask = 0;
            if (i < MAP_GRID && j < MAP_GRID) mask = t->mask[i][j];
            float shade = n.x * g_lightDir.x + n.y * g_lightDir.y + n.z * g_lightDir.z;
            float slope = 1.0f - n.y;
            Color c = TerrainColor(h, shade, mask, x, z, slope);
            colors[v * 4 + 0] = c.r;
            colors[v * 4 + 1] = c.g;
            colors[v * 4 + 2] = c.b;
            colors[v * 4 + 3] = 255;
        }
    }

    int k = 0;
    for (int j = 0; j < MAP_GRID; j++)
    {
        for (int i = 0; i < MAP_GRID; i++)
        {
            unsigned short a = (unsigned short)(j * MAP_VERTS + i);
            unsigned short b = (unsigned short)(j * MAP_VERTS + i + 1);
            unsigned short c = (unsigned short)((j + 1) * MAP_VERTS + i);
            unsigned short d = (unsigned short)((j + 1) * MAP_VERTS + i + 1);
            indices[k++] = a; indices[k++] = d; indices[k++] = b;
            indices[k++] = a; indices[k++] = c; indices[k++] = d;
        }
    }

    Mesh mesh = { 0 };
    mesh.vertexCount = vcount;
    mesh.triangleCount = icount / 3;
    mesh.vertices = verts;
    mesh.normals = normals;
    mesh.texcoords = uvs;
    mesh.colors = colors;
    mesh.indices = indices;

    t->model = LoadModelFromMesh(mesh);
    if (t->model.meshes[0].vaoId == 0) UploadMesh(&t->model.meshes[0], false);
}

void TerrainGenerateData(Terrain *t)
{
    memset(t, 0, sizeof(*t));
    PermSeed(MAP_SEED);
    RngSeed(MAP_SEED ^ 0x9E3779B9u);

    for (int j = 0; j < MAP_VERTS; j++)
    {
        for (int i = 0; i < MAP_VERTS; i++)
        {
            float x = -MAP_HALF + (float)i * MAP_CELL;
            float z = -MAP_HALF + (float)j * MAP_CELL;
            unsigned char mask = 0;
            float h = RawHeight(x, z, &mask);
            t->h[i][j] = h;
            if (i < MAP_GRID && j < MAP_GRID) t->mask[i][j] = mask;
        }
    }

    // no smoothing pass: the fBm is already band limited and blurring would
    // flatten the 1.6m trench profile (verified by selftest)

    // flattest spot near map center for the player start
    float bestSlope = 1e9f;
    t->start = (Vector3){ 0.0f, 0.0f, 0.0f };
    for (int j = -8; j <= 8; j++)
    {
        for (int i = -8; i <= 8; i++)
        {
            float x = (float)i * 3.0f, z = (float)j * 3.0f;
            float s = TerrainSlope(t, x, z);
            if (s < bestSlope)
            {
                bestSlope = s;
                t->start = (Vector3){ x, TerrainHeight(t, x, z), z };
            }
        }
    }
    t->start.y = TerrainHeight(t, t->start.x, t->start.z);
}

void TerrainGenerate(Terrain *t)
{
    TerrainGenerateData(t);
    BuildTerrainMesh(t);
}

void TerrainUnload(Terrain *t) { UnloadModel(t->model); }

// ---------------------------------------------------------------- sampling
float TerrainHeight(const Terrain *t, float x, float z)
{
    float fx = (x + MAP_HALF) / MAP_CELL;
    float fz = (z + MAP_HALF) / MAP_CELL;
    int i = (int)floorf(fx), j = (int)floorf(fz);
    float u = fx - (float)i, v = fz - (float)j;

    if (i < 0) { i = 0; u = 0.0f; }
    if (j < 0) { j = 0; v = 0.0f; }
    if (i > MAP_GRID - 1) { i = MAP_GRID - 1; u = 1.0f; }
    if (j > MAP_GRID - 1) { j = MAP_GRID - 1; v = 1.0f; }

    float ha = t->h[i][j];
    float hb = t->h[i + 1][j];
    float hc = t->h[i][j + 1];
    float hd = t->h[i + 1][j + 1];

    // must match mesh triangles: (a,d,b) and (a,c,d), split along u=v
    if (u >= v) return ha + u * (hb - ha) + v * (hd - hb);
    return ha + u * (hd - hc) + v * (hc - ha);
}

Vector3 TerrainNormalAt(const Terrain *t, float x, float z)
{
    const float e = 0.7f;
    float hl = TerrainHeight(t, x - e, z);
    float hr = TerrainHeight(t, x + e, z);
    float hd = TerrainHeight(t, x, z - e);
    float hu = TerrainHeight(t, x, z + e);
    Vector3 n = { hl - hr, 2.0f * e, hd - hu };
    return Vector3Normalize(n);
}

float TerrainSlope(const Terrain *t, float x, float z)
{
    return 1.0f - TerrainNormalAt(t, x, z).y;
}

bool TerrainInTrench(const Terrain *t, float x, float z)
{
    int i = (int)floorf((x + MAP_HALF) / MAP_CELL);
    int j = (int)floorf((z + MAP_HALF) / MAP_CELL);
    if (i < 0 || j < 0 || i >= MAP_GRID || j >= MAP_GRID) return false;
    return t->mask[i][j] != 0;
}

// ---------------------------------------------------------------- raycast
static bool TerrainBelow(const Terrain *t, Vector3 p, float margin)
{
    return p.y < TerrainHeight(t, p.x, p.z) + margin;
}

bool TerrainRaycast(const Terrain *t, Vector3 ro, Vector3 dir, float maxDist, float *outDist)
{
    if (outDist) *outDist = 0.0f;
    if (TerrainBelow(t, ro, 0.0f)) return false;   // starting inside the ground

    const float step = 0.4f;
    float t0 = 0.0f;
    float limit = fminf(maxDist, 260.0f);

    while (t0 < limit)
    {
        float t1 = t0 + step;
        Vector3 p = Vector3Add(ro, Vector3Scale(dir, t1));
        if (TerrainBelow(t, p, 0.0f))
        {
            float lo = t0, hi = t1;
            for (int k = 0; k < 7; k++)
            {
                float mid = 0.5f * (lo + hi);
                Vector3 pm = Vector3Add(ro, Vector3Scale(dir, mid));
                if (TerrainBelow(t, pm, 0.0f)) hi = mid; else lo = mid;
            }
            if (outDist) *outDist = hi;
            return true;
        }
        t0 = t1;
    }
    return false;
}

bool TerrainLOS(const Terrain *t, Vector3 a, Vector3 b)
{
    Vector3 d = Vector3Subtract(b, a);
    float dist = Vector3Length(d);
    if (dist < 0.001f) return true;
    d = Vector3Scale(d, 1.0f / dist);

    for (float s = 1.2f; s < dist - 1.2f; s += 1.2f)
    {
        Vector3 p = Vector3Add(a, Vector3Scale(d, s));
        if (p.y < TerrainHeight(t, p.x, p.z) + 0.15f) return false;
    }
    return true;
}

// ---------------------------------------------------------------- debug grid
void TerrainDrawGroundGrid(const Terrain *t)
{
    const Color c = (Color){ 150, 170, 170, 40 };
    const float step = 8.0f;
    const float seg = 4.0f;

    for (float x = -MAP_HALF + step; x < MAP_HALF; x += step)
    {
        for (float z = -MAP_HALF; z < MAP_HALF - seg; z += seg)
        {
            Vector3 a = { x, TerrainHeight(t, x, z) + 0.06f, z };
            Vector3 b = { x, TerrainHeight(t, x, z + seg) + 0.06f, z + seg };
            DrawLine3D(a, b, c);
        }
    }
    for (float z = -MAP_HALF + step; z < MAP_HALF; z += step)
    {
        for (float x = -MAP_HALF; x < MAP_HALF - seg; x += seg)
        {
            Vector3 a = { x, TerrainHeight(t, x, z) + 0.06f, z };
            Vector3 b = { x + seg, TerrainHeight(t, x + seg, z) + 0.06f, z };
            DrawLine3D(a, b, c);
        }
    }
}
