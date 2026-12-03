// geom.c - procedural polyhedra + colored primitives for enemies
#include "game.h"

static Color ShadeColor(Color base, Vector3 n, float ambient, float facet)
{
    float d = n.x * g_lightDir.x + n.y * g_lightDir.y + n.z * g_lightDir.z;
    if (d < 0.0f) d = 0.0f;
    float k = (ambient + (1.0f - ambient) * d) * facet;
    return (Color){
        (unsigned char)fminf(255.0f, (float)base.r * k),
        (unsigned char)fminf(255.0f, (float)base.g * k),
        (unsigned char)fminf(255.0f, (float)base.b * k),
        255
    };
}

static Model UploadMeshModel(Mesh mesh)
{
    Model model = LoadModelFromMesh(mesh);
    if (model.meshes[0].vaoId == 0) UploadMesh(&model.meshes[0], false);
    return model;
}

static void ApplyVertexShade(Mesh *m, Color base, float ambient)
{
    int n = m->vertexCount;
    m->colors = (unsigned char *)malloc((size_t)n * 4);
    for (int i = 0; i < n; i++)
    {
        Vector3 nrm = { m->normals[i * 3 + 0], m->normals[i * 3 + 1], m->normals[i * 3 + 2] };
        Color c = ShadeColor(base, nrm, ambient, 1.0f);
        m->colors[i * 4 + 0] = c.r;
        m->colors[i * 4 + 1] = c.g;
        m->colors[i * 4 + 2] = c.b;
        m->colors[i * 4 + 3] = 255;
    }
}

// ---------------------------------------------------------------- polyhedra
static Model BuildPoly(const Vector3 *verts, int vcount, const int (*faces)[3], int fcount, Color base, float ambient)
{
    int tris = fcount;
    int vc = tris * 3;
    float *pos = (float *)malloc((size_t)vc * 3 * sizeof(float));
    float *nrm = (float *)malloc((size_t)vc * 3 * sizeof(float));
    unsigned char *col = (unsigned char *)malloc((size_t)vc * 4 * sizeof(unsigned char));

    int o = 0;
    for (int f = 0; f < fcount; f++)
    {
        Vector3 a = verts[faces[f][0]];
        Vector3 b = verts[faces[f][1]];
        Vector3 c = verts[faces[f][2]];
        Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
        Vector3 centroid = Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
        if (Vector3DotProduct(n, centroid) < 0.0f)
        {
            Vector3 tmp = b; b = c; c = tmp;
            n = Vector3Scale(n, -1.0f);
        }
        n = Vector3Normalize(n);

        float facet = 0.85f + 0.15f * (float)((f * 37) % 7) / 6.0f;   // slight per-face variation
        Color fc = ShadeColor(base, n, ambient, facet);

        Vector3 tri[3] = { a, b, c };
        for (int k = 0; k < 3; k++)
        {
            pos[o * 3 + 0] = tri[k].x; pos[o * 3 + 1] = tri[k].y; pos[o * 3 + 2] = tri[k].z;
            nrm[o * 3 + 0] = n.x; nrm[o * 3 + 1] = n.y; nrm[o * 3 + 2] = n.z;
            col[o * 4 + 0] = fc.r; col[o * 4 + 1] = fc.g; col[o * 4 + 2] = fc.b; col[o * 4 + 3] = 255;
            o++;
        }
    }

    Mesh mesh = { 0 };
    mesh.vertexCount = vc;
    mesh.triangleCount = tris;
    mesh.vertices = pos;
    mesh.normals = nrm;
    mesh.colors = col;
    return UploadMeshModel(mesh);
}

static Model BuildTetra(float size, Color base)
{
    const float s = size / sqrtf(3.0f);
    Vector3 v[4] = { { s, s, s }, { s, -s, -s }, { -s, s, -s }, { -s, -s, s } };
    static const int faces[4][3] = { { 0, 1, 2 }, { 0, 3, 1 }, { 1, 3, 2 }, { 2, 3, 0 } };
    return BuildPoly(v, 4, faces, 4, base, 0.55f);
}

static Model BuildOcta(float size, Color base)
{
    Vector3 v[6];
    v[0] = (Vector3){ size, 0, 0 };  v[1] = (Vector3){ -size, 0, 0 };
    v[2] = (Vector3){ 0, size, 0 };  v[3] = (Vector3){ 0, -size, 0 };
    v[4] = (Vector3){ 0, 0, size };  v[5] = (Vector3){ 0, 0, -size };

    int faces[8][3];
    int f = 0;
    for (int sx = 0; sx < 2; sx++)
    {
        for (int sy = 0; sy < 2; sy++)
        {
            for (int sz = 0; sz < 2; sz++)
            {
                faces[f][0] = sx;          // +/-x
                faces[f][1] = 2 + sy;      // +/-y
                faces[f][2] = 4 + sz;      // +/-z
                f++;
            }
        }
    }
    return BuildPoly(v, 6, (const int(*)[3])faces, 8, base, 0.55f);
}

static Model BuildIcosa(float size, Color base)
{
    const float t = (1.0f + sqrtf(5.0f)) * 0.5f;
    Vector3 raw[12] = {
        { -1, t, 0 }, { 1, t, 0 }, { -1, -t, 0 }, { 1, -t, 0 },
        { 0, -1, t }, { 0, 1, t }, { 0, -1, -t }, { 0, 1, -t },
        { t, 0, -1 }, { t, 0, 1 }, { -t, 0, -1 }, { -t, 0, 1 }
    };
    float len = sqrtf(1.0f + t * t);
    Vector3 v[12];
    for (int i = 0; i < 12; i++) v[i] = Vector3Scale(raw[i], size / len);

    static const int faces[20][3] = {
        { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
        { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
        { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
        { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 }
    };
    return BuildPoly(v, 12, faces, 20, base, 0.50f);
}

static Model BuildBox(float size, Color base)
{
    Mesh m = GenMeshCube(size, size, size);
    ApplyVertexShade(&m, base, 0.50f);
    return UploadMeshModel(m);
}

static Model BuildSphere(Color base)
{
    Mesh m = GenMeshSphere(1.0f, 10, 14);
    ApplyVertexShade(&m, base, 0.45f);
    return UploadMeshModel(m);
}

static Model BuildTorus(Color base)
{
    Mesh m = GenMeshTorus(1.0f, 0.32f, 14, 10);
    ApplyVertexShade(&m, base, 0.45f);
    return UploadMeshModel(m);
}

void GeomLoad(World *w)
{
    w->enemyModels[E_TETRA] = BuildTetra(1.0f, (Color){ 226, 202, 70, 255 });
    w->enemyModels[E_CUBE] = BuildBox(2.0f, (Color){ 214, 122, 44, 255 });
    w->enemyModels[E_OCTA] = BuildOcta(1.0f, (Color){ 62, 196, 210, 255 });
    w->enemyModels[E_TORUS] = BuildTorus((Color){ 208, 72, 170, 255 });
    w->enemyModels[E_SPHERE] = BuildSphere((Color){ 214, 64, 58, 255 });
    w->enemyModels[E_BOSS] = BuildIcosa(1.0f, (Color){ 232, 232, 226, 255 });
    w->fragmentModel = BuildTetra(0.16f, (Color){ 220, 220, 210, 255 });
}

void GeomUnload(World *w)
{
    for (int i = 0; i < E_TYPE_COUNT; i++) UnloadModel(w->enemyModels[i]);
    UnloadModel(w->fragmentModel);
}
