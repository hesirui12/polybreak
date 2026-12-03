// hud.c - 2D overlay: health (bottom-left), stamina + ammo (bottom-right)
#include "game.h"

static float U(void)
{
    float u = (float)GetScreenHeight() / 1080.0f;
    return (u < 0.62f) ? 0.62f : u;
}

static Color HpColor(const Player *p)
{
    if (p->hp > PLAYER_HP * 0.3f) return (Color){ 224, 78, 68, 255 };
    float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(GetTime() * 9.0f));
    return (Color){ 240, (unsigned char)(60 * pulse), (unsigned char)(50 * pulse), 255 };
}

static float Clamp01f(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static void DrawBar(float x, float y, float w, float h, float frac, Color fill, Color back)
{
    DrawRectangle((int)x, (int)y, (int)w, (int)h, back);
    int fw = (int)(w * Clamp01f(frac));
    if (fw > 0) DrawRectangle((int)x, (int)y, fw, (int)h, fill);
    DrawRectangleLinesEx((Rectangle){ x - 1, y - 1, w + 2, h + 2 }, 1.0f, (Color){ 255, 255, 255, 40 });
}

void HudDraw(World *w)
{
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float u = U();
    Player *p = &w->player;

    if (w->state == GS_PLAY || w->state == GS_PAUSE || w->state == GS_DEAD)
    {
        // ---------------- crosshair
        if (w->state == GS_PLAY)
        {
            int cx = sw / 2, cy = sh / 2;
            float kick = Clamp01f(w->weapon.fire_cd / FIRE_INTERVAL) * 7.0f * u;
            float gap = 8.0f * u + kick;
            float len = 10.0f * u;
            Color c = (Color){ 235, 245, 245, 220 };
            DrawLineEx((Vector2){ cx - gap - len, cy }, (Vector2){ cx - gap, cy }, 2.4f * u, c);
            DrawLineEx((Vector2){ cx + gap, cy }, (Vector2){ cx + gap + len, cy }, 2.4f * u, c);
            DrawLineEx((Vector2){ cx, cy - gap - len }, (Vector2){ cx, cy - gap }, 2.4f * u, c);
            DrawLineEx((Vector2){ cx, cy + gap }, (Vector2){ cx, cy + gap + len }, 2.4f * u, c);
            DrawCircle(cx, cy, 1.6f * u, c);

            if (w->hitMarker > 0.0f)
            {
                float m = 9.0f * u;
                float a = Clamp01f(w->hitMarker / 0.12f);
                Color hc = Fade((Color){ 255, 245, 210, 255 }, a);
                DrawLineEx((Vector2){ cx - m, cy - m }, (Vector2){ cx - m * 0.45f, cy - m * 0.45f }, 2.5f * u, hc);
                DrawLineEx((Vector2){ cx + m, cy - m }, (Vector2){ cx + m * 0.45f, cy - m * 0.45f }, 2.5f * u, hc);
                DrawLineEx((Vector2){ cx - m, cy + m }, (Vector2){ cx - m * 0.45f, cy + m * 0.45f }, 2.5f * u, hc);
                DrawLineEx((Vector2){ cx + m, cy + m }, (Vector2){ cx + m * 0.45f, cy + m * 0.45f }, 2.5f * u, hc);
            }
        }

        // ---------------- top: wave + score
        DrawText(TextFormat("WAVE %d / %d", (w->wave < 1) ? 1 : w->wave, MAX_WAVES), sw / 2 - MeasureText("WAVE 8 / 9", (int)(26 * u)) / 2, (int)(24 * u), (int)(26 * u), (Color){ 235, 240, 238, 220 });
        DrawText(TextFormat("SCORE %d", w->score), sw - (int)(28 * u) - MeasureText(TextFormat("SCORE %d", w->score), (int)(26 * u)), (int)(24 * u), (int)(26 * u), (Color){ 235, 240, 238, 200 });

        // ---------------- bottom-left: health
        {
            float barW = 260.0f * u, barH = 18.0f * u;
            float x = 28.0f * u;
            float y = (float)sh - 30.0f * u - barH;
            DrawText("HP", (int)x, (int)(y - 20 * u), (int)(15 * u), (Color){ 235, 240, 238, 150 });
            DrawBar(x, y, barW, barH, p->hp / PLAYER_HP, HpColor(p), (Color){ 12, 16, 18, 190 });
            DrawText(TextFormat("%d", (int)p->hp), (int)(x + barW + 14 * u), (int)(y - 4 * u), (int)(26 * u), HpColor(p));
        }

        // ---------------- bottom-right: stamina + ammo
        {
            float barW = 190.0f * u, barH = 10.0f * u;
            float x = (float)sw - 28.0f * u - barW;
            float y = (float)sh - 96.0f * u;
            Color sc = (Color){ 110, 220, 232, (unsigned char)(p->stamina >= STAMINA_MAX - 0.5f ? 110 : 235) };
            DrawBar(x, y, barW, barH, p->stamina / STAMINA_MAX, sc, (Color){ 12, 16, 18, 170 });
            DrawText("STAMINA", (int)x, (int)(y - 18 * u), (int)(13 * u), (Color){ 235, 240, 238, 120 });

            int mag = w->weapon.mag;
            Color ac = (mag <= 2) ? (Color){ 245, 150, 70, 255 } : (Color){ 240, 244, 240, 240 };
            const char *ammo = TextFormat("%d / INF", mag);
            int as = (int)(42 * u);
            DrawText(ammo, sw - (int)(28 * u) - MeasureText(ammo, as), (int)((float)sh - 62 * u), as, ac);

            if (w->weapon.reload_timer > 0.0f)
            {
                float t = 1.0f - w->weapon.reload_timer / RELOAD_TIME;
                float rw = 120.0f * u;
                float rx = (float)sw - 28.0f * u - rw;
                float ry = (float)sh - 14.0f * u;
                DrawRectangle((int)rx, (int)ry, (int)rw, (int)(4 * u), (Color){ 12, 16, 18, 170 });
                DrawRectangle((int)rx, (int)ry, (int)(rw * t), (int)(4 * u), (Color){ 110, 220, 232, 220 });
                DrawText("RELOADING", (int)(rx - 84 * u), (int)(ry - 8 * u), (int)(13 * u), (Color){ 200, 210, 208, 170 });
            }
        }

        // ---------------- wave banner
        if (w->bannerTimer > 0.0f && w->state == GS_PLAY)
        {
            float a = Clamp01f(w->bannerTimer / 0.6f);
            const char *txt = TextFormat("WAVE %d", w->wave);
            int size = (int)(64 * u);
            DrawText(txt, sw / 2 - MeasureText(txt, size) / 2, (int)(sh * 0.30f), size, Fade((Color){ 240, 245, 240, 255 }, a));
            const char *sub = (w->wave == MAX_WAVES) ? "CORE BREACH" : "INCOMING";
            int ss = (int)(20 * u);
            DrawText(sub, sw / 2 - MeasureText(sub, ss) / 2, (int)(sh * 0.30f + size + 8 * u), ss, Fade((Color){ 230, 180, 90, 255 }, a * 0.9f));
        }

        // ---------------- damage / heal feedback
        if (w->hurtFlash > 0.0f)
            DrawRectangle(0, 0, sw, sh, Fade((Color){ 190, 30, 30, 255 }, Clamp01f(w->hurtFlash) * 0.45f));

        if (p->hp > 0.0f && p->hp < PLAYER_HP * 0.3f)
        {
            float a = (0.18f + 0.12f * sinf(GetTime() * 6.0f)) * (1.0f - p->hp / (PLAYER_HP * 0.3f));
            Color rc = Fade((Color){ 170, 20, 20, 255 }, a);
            int edge = (int)(150 * u);
            DrawRectangleGradientV(0, 0, sw, edge, rc, BLANK);
            DrawRectangleGradientV(0, sh - edge, sw, edge, BLANK, rc);
            DrawRectangleGradientH(0, 0, edge, sh, rc, BLANK);
            DrawRectangleGradientH(sw - edge, 0, edge, sh, BLANK, rc);
        }

        if (w->flash > 0.0f)
            DrawRectangle(0, 0, sw, sh, Fade(WHITE, Clamp01f(w->flash) * 0.8f));
    }

    // ---------------- debug
    if (w->debug)
    {
        int y = 90;
        int alive = 0;
        for (int i = 0; i < MAX_ENEMIES; i++) if (w->enemies[i].alive) alive++;
        DrawText(TextFormat("FPS %d  enemies %d/48  orbs %d  part %d", GetFPS(), alive, MAX_ORBS, MAX_PARTICLES), 12, y, 18, GREEN); y += 20;
        DrawText(TextFormat("pos %.1f %.1f %.1f  ground %.1f  wave %d  seed %u", p->pos.x, p->pos.y, p->pos.z,
                            TerrainHeight(&w->terrain, p->pos.x, p->pos.z), w->wave, w->seed), 12, y, 18, GREEN); y += 20;
        DrawText(TextFormat("trees %d  hp %.0f  stamina %.0f  mag %d", w->treeCount, p->hp, p->stamina, w->weapon.mag), 12, y, 18, GREEN); y += 24;

        for (int i = 0; i < MAX_ENEMIES && y < sh - 40; i++)
        {
            Enemy *e = &w->enemies[i];
            if (!e->alive) continue;
            DrawText(TextFormat("%-5s %5.1f  v%4.1f  st%d  cd%.1f", EnemyName(e->type), e->hp, Vector3Length(e->vel), e->state, e->attack_cd),
                     12, y, 16, (Color){ 170, 220, 170, 220 });
            y += 18;
        }
    }
}
