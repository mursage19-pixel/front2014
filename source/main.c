#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "game.h"

#define RGB(r,g,b) ((u32)((r) | ((g) << 8) | ((b) << 16) | 0xFF000000u))
#define WHITE RGB(255,255,255)
#define GREYT RGB(170,175,185)
#define GOLD  RGB(245,210,110)

static const u8 PAL[NOWN][3] = {{70,115,205},{165,55,55},{205,115,60},{115,145,85},{155,105,135},{185,165,75},{135,75,95},{205,175,65},{185,125,85},{95,155,125},{165,195,215},{85,165,175},{195,95,135},{175,95,170},{140,70,70},{90,190,200},{120,200,170},{150,210,225},{225,150,90},{230,180,100},{200,130,120}};
static u32 scol(int s) { return s ? RGB(230,95,85) : RGB(100,160,240); }
static u32 ocol(int o) { return RGB(PAL[o][0], PAL[o][1], PAL[o][2]); }

static C2D_TextBuf tbuf;
static void text(float x, float y, float s, u32 col, const char *fmt, ...) {
    char str[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(str, sizeof str, fmt, ap);
    va_end(ap);
    C2D_Text t;
    C2D_TextParse(&t, tbuf, str);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, s, s, col);
}
static void box(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.4f, w, h, c); }

/* ---------- карта в текстуре ---------- */
static C3D_Tex tex;
static const Tex3DS_SubTexture SUB = {MAP_W, MAP_H, 0.0f, 1.0f, 1.0f, 0.25f};
static u16 grid[MAP_W * MAP_H];
static int sel = 60, who = 0, mode = 0;

static void load_grid(void) {
    const unsigned short (*r)[2] = map_rle();
    int k = 0;
    for (int i = 0; k < MAP_W * MAP_H; i++)
        for (int n = 0; n < r[i][0] && k < MAP_W * MAP_H; n++) grid[k++] = r[i][1];
}

static const char *MODE[5] = {"контроль", "местность", "границы 1991", "разрушения", "идеологии"};
static const u8 ICOL[NIDEO][3] = {{80,140,220},{125,95,80},{60,60,65},{200,50,50},{150,100,190},{105,130,70}};
static void paint_map(void) {
    static const u8 TER[5][3] = {{150,180,100},{150,125,100},{70,120,75},{100,140,140},{180,180,190}};
    u16 *out = tex.data;
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++) {
            int v = grid[y * MAP_W + x], r = 35, g = 55, b = 80;
            if (v == 1001) { r = g = 120; b = 115; }
            else if (v == 1000) { r = 90; g = 165; b = 235; }
            else if (v < NPROV) {
                const Province *p = &prov[v];
                const u8 *c = mode == 1 ? TER[p->terrain] : mode == 4 ? ICOL[ideo[p->owner]] : PAL[mode == 2 ? p->home : p->owner];
                r = c[0]; g = c[1]; b = c[2];
                if (mode == 0 && p->owner != p->home && (x + y) % 5 < 2)       /* занятая земля: штриховка */
                    r = PAL[p->home][0], g = PAL[p->home][1], b = PAL[p->home][2];
                if (mode == 3) { r = 80 + p->damage * 2; g = 150 - p->damage; b = 90 - p->damage; }
                int pct = 100;
                for (int k = 0; k < 2; k++) {
                    int nx = x + !k, ny = y + k;
                    if (nx >= MAP_W || ny >= MAP_H) continue;
                    int u = grid[ny * MAP_W + nx];
                    if (u != v && u < NPROV) {
                        int q = prov[u].owner == p->owner ? 78 : 25;
                        if (q < pct) pct = q;
                    }
                }
                r = r * pct / 100; g = g * pct / 100; b = b * pct / 100;
                if (v == sel) { r = (r + 255) / 2; g = (g + 255) / 2; b = (b + 200) / 2; }
            }
            int m = 0;
            for (int i = 0; i < 3; i++) m |= ((x >> i & 1) << (2 * i)) | ((y >> i & 1) << (2 * i + 1));
            out[((y >> 3) * 64 + (x >> 3)) * 64 + m] = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3);
        }
    C3D_TexFlush(&tex);
}

/* ---------- нижний экран ---------- */
static const float ZOOM[3] = {0.625f, 1.25f, 2.5f};
static int zoom = 0;
static float ox, oy;

static void clamp_view(void) {
    float mx = MAP_W - 320 / ZOOM[zoom], my = MAP_H - 240 / ZOOM[zoom];
    if (ox > mx) ox = mx;
    if (oy > my) oy = my;
    if (ox < 0) ox = 0;
    if (oy < 0) oy = 0;
}

static void draw_map(void) {
    float z = ZOOM[zoom];
    C2D_Image img = {&tex, &SUB};
    C2D_DrawImageAt(img, -ox * z, -oy * z, 0.1f, NULL, z, z);
    static short n[NPROV];
    static u8 own[NPROV];
    memset(n, 0, sizeof n);
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used) continue;
        if (d->target < 0) { n[d->prov]++; own[d->prov] = d->side; continue; }
        float k = d->total ? 1.0f - (float)d->days / d->total : 0;
        float ax = (prov[d->prov].x - ox) * z, ay = (prov[d->prov].y - oy) * z;
        float bx = (prov[d->target].x - ox) * z, by = (prov[d->target].y - oy) * z;
        float x = ax + (bx - ax) * k, y = ay + (by - ay) * k;
        if (x < -8 || y < -8 || x > 328 || y > 248) continue;
        float w = zoom ? 8 : 3, h = zoom ? 6 : 3;
        if (side_of(prov[d->target].owner) != d->side) C2D_DrawLine(x, y, WHITE, bx, by, scol(d->side), zoom ? 1.5f : 1, 0.25f);
        box(x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, WHITE);
        box(x - w / 2, y - h / 2, w, h, scol(d->side));
    }
    for (int p = 0; p < NPROV; p++) {
        float x = (prov[p].x - ox) * z, y = (prov[p].y - oy) * z;
        if (x < -8 || y < -8 || x > 328 || y > 248) continue;
        if (prov[p].industry >= 5 || (zoom == 2 && prov[p].industry >= 3)) text(x - 14, y + 6, 0.35f, WHITE, "%s", prov[p].name);
        if (!n[p]) continue;
        if (zoom == 0) { float s = n[p] > 3 ? 4 : 2; box(x - s / 2 - 1, y - s / 2 - 1, s + 2, s + 2, RGB(0,0,0)); box(x - s / 2, y - s / 2, s, s, scol(own[p])); }
        else {
            box(x - 7, y - 6, 14, 12, RGB(0,0,0));
            box(x - 7, y + 4, 14, 2, scol(own[p]));
            text(x - (n[p] > 9 ? 6 : 3), y - 7, 0.38f, WHITE, "%d", n[p]);
        }
    }
    /* дроны и самолёты у фронта */
    static unsigned tick;
    tick++;
    for (int i = 0, shown = 0; war && i < MAXDIV && shown < 10; i += 11) {
        const Division *d = &divs[i];
        if (!d->used || d->target < 0 || side_of(prov[d->target].owner) == d->side) continue;
        shown++;
        float t = ((tick * 2 + i * 13) % 100) / 100.0f;
        const Province *a = &prov[d->prov], *b = &prov[d->target];
        float x = (a->x + (b->x - a->x) * t - ox) * z, y = (a->y + (b->y - a->y) * t - 6 - oy) * z;
        C2D_DrawLine(x - 3, y, WHITE, x + 3, y, WHITE, 1.2f, 0.45f);
        C2D_DrawLine(x, y - 2, scol(d->side), x, y + 2, scol(d->side), 1.2f, 0.45f);
    }
    text(4, 2, 0.4f, WHITE, "%s, %s", MODE[mode], SEASON[season_now]);
    if (day - news_day < 12 && !finished) { box(0, 216, 320, 24, RGB(30,30,45)); text(6, 221, 0.4f, GOLD, "%s", news); }
    if (!war && !history_mode && !finished) { box(180, 0, 140, 16, RGB(50,90,60)); text(186, 2, 0.4f, WHITE, "перемирие: %d дн.", truce_until - day); }
    if (finished) { box(92, 200, 136, 30, RGB(50,110,70)); text(110, 206, 0.55f, WHITE, "Продолжить"); }
}

/* ---------- верхний экран ---------- */
enum { PG_LOG, PG_SIDE, PG_CMP, PG_PROV, PG_DESIGN, PG_RESEARCH, PG_FOCUS, PG_AIR, PG_GRAPH, PG_PEACE, PG_WORLD, PG_WARS, PG_IDEO, NPAGE };
static const char *PAGE[NPAGE] = {"Хроника", "Страна", "Сравнение", "Провинция", "Бригады", "Исследования", "Фокусы", "Удары, небо, море", "Графики", "Переговоры", "Другие страны", "Летопись войн", "Идеологии"};
static int tpl = 0, bat = 0;

static void pg_log(void) {
    float y = 36;
    for (int i = 0; i < 13; i++) {
        int when; char d[32];
        const char *s = log_line(i, &when);
        if (!s) break;
        date_str(when, d, sizeof d);
        text(4, y, 0.38f, i ? GREYT : WHITE, "%s  %s", d, s);
        y += 14;
    }
}

static void pg_side(void) {
    Side *k = &side[who];
    int dv = 0, str = 0, cut = 0, att = 0, held = 0, owned = 0;
    for (int i = 0; i < MAXDIV; i++)
        if (divs[i].used && divs[i].side == who) { dv++; str += divs[i].str; cut += !divs[i].supplied; att += divs[i].target >= 0 && side_of(prov[divs[i].target].owner) != who; }
    for (int p = 0; p < NPROV; p++)
        if (side_of(prov[p].owner) == who) { owned++; held += prov[p].home != prov[p].owner && prov[p].nat != 2; }
    text(8, 36, 0.6f, scol(who), "%s", SIDE_NAME[who]);
    text(8, 58, 0.45f, WHITE, "Боевой дух: %d     провинций: %d     занятых чужих: %d", k->morale, owned, held);
    text(8, 73, 0.45f, WHITE, "Людской резерв: %d     снаряжение: %d", k->men, k->equip);
    text(8, 88, 0.45f, WHITE, "Промышленность: %d     внешняя помощь: %d", side_industry(who), k->aid);
    text(8, 103, 0.45f, WHITE, "Бригад: %d     средняя укомплектованность: %d%%", dv, dv ? str / dv : 0);
    text(8, 118, 0.45f, WHITE, "Наступают: %d     в окружении: %d", att, cut);
    text(8, 133, 0.45f, WHITE, "Сформировано: %d     разбито: %d", k->raised, k->destroyed);
    text(8, 148, 0.45f, WHITE, "Потери людьми (условно): %d тыс.", k->losses / 1000);
    text(8, 163, 0.45f, WHITE, "Взято провинций: %d     сдано: %d     экономика: %d%%", k->taken, k->lost_prov, k->economy);
    text(8, 200, 0.45f, GREYT, "Сезон: %s     курс после войны: %s     обменяно пленных: %d", SEASON[season_now], COURSE[course[who]], k->prisoners);
    text(8, 184, 0.45f, GOLD, "Разведданные: +%d%%     удачных операций: %d", k->intel, k->spy_ok);
}

static void row(float y, const char *name, int a, int b) {
    text(8, y, 0.45f, WHITE, "%s", name);
    text(180, y, 0.45f, scol(0), "%d", a);
    text(290, y, 0.45f, scol(1), "%d", b);
}
static void pg_cmp(void) {
    Side *a = &side[0], *b = &side[1];
    text(180, 34, 0.45f, scol(0), "%s", SIDE_NAME[0]);
    text(290, 34, 0.45f, scol(1), "%s", SIDE_NAME[1]);
    row(52, "Бригады", side_divs(0), side_divs(1));
    row(66, "Боевой дух", a->morale, b->morale);
    row(80, "Резерв людей", a->men, b->men);
    row(94, "Снаряжение", a->equip, b->equip);
    row(108, "Промышленность", side_industry(0), side_industry(1));
    row(122, "Дроны", a->drones, b->drones);
    row(136, "Ракеты", a->missiles, b->missiles);
    row(150, "ПВО", a->airdef, b->airdef);
    row(164, "Самолёты", a->planes, b->planes);
    row(178, "Потери, тыс.", a->losses / 1000, b->losses / 1000);
    text(8, 198, 0.45f, GOLD, "Украина контролирует %d%% своей территории", ua_land());
}

static void pg_prov(void) {
    Province *p = &prov[sel];
    text(8, 34, 0.6f, GOLD, "%s", p->name);
    text(8, 56, 0.45f, ocol(p->owner), "Контроль: %s", OWN_NAME[p->owner]);
    if (p->home != p->owner) text(200, 56, 0.45f, ocol(p->home), "в 1991: %s", OWN_NAME[p->home]);
    text(8, 71, 0.45f, WHITE, "Местность: %s     промышленность: %d", TERRAIN_NAME[p->terrain], p->industry);
    text(8, 86, 0.45f, WHITE, "Разрушения: %d%%     укрепления: %d%s", p->damage, p->fort, p->nat ? "" : p->bank ? "     правый берег" : "     левый берег");
    float y = 104;
    int shown = 0, more = 0;
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used || d->prov != sel) continue;
        if (shown == 8) { more++; continue; }
        text(8, y, 0.4f, scol(d->side), "%s %s бригада", SIDE_NAME[d->side], TPL_NAME[d->tpl]);
        text(240, y, 0.4f, d->supplied ? WHITE : RGB(255,120,100), "сила %d орг %d%s", d->str, d->org,
             !d->supplied ? " окружена" : d->target >= 0 ? " идёт" : "");
        y += 13; shown++;
    }
    if (more) text(8, y, 0.4f, GREYT, "и ещё %d", more);
    if (!shown) text(8, y, 0.45f, GREYT, "Войск нет");
}

static void pg_design(void) {
    Stats s = tpl_stats(who, tpl);
    text(8, 34, 0.5f, scol(who), "%s: бригада «%s»", SIDE_NAME[who], TPL_NAME[tpl]);
    for (int b = 0; b < NBAT; b++) {
        float y = 56 + b * 16;
        if (b == bat) box(4, y, 196, 15, RGB(60,70,100));
        text(8, y, 0.45f, WHITE, "%s", BAT_NAME[b]);
        text(155, y, 0.45f, WHITE, "< %d >", side[who].tpl[tpl][b]);
    }
    text(230, 56, 0.45f, GOLD, "Атака: %d", s.attack);
    text(230, 72, 0.45f, GOLD, "Защита: %d", s.defense);
    text(230, 88, 0.45f, GOLD, "Организация: %d", s.org);
    text(230, 104, 0.45f, GOLD, "Людей: %d", s.men);
    text(230, 120, 0.45f, GOLD, "Снаряжение: %d", s.cost);
    text(230, 136, 0.45f, GOLD, "Марш: %d дн.", s.move_days);
    text(8, 178, 0.4f, GREYT, "крестовина вверх/вниз: батальон, влево/вправо: число");
    text(8, 191, 0.4f, GREYT, "B: следующий шаблон, после третьего другая страна");
}

static void pg_research(void) {
    Side *k = &side[who];
    text(8, 34, 0.5f, scol(who), "%s", SIDE_NAME[who]);
    for (int t = 0; t < NTECH; t++) {
        float y = 56 + t * 18;
        text(8, y, 0.45f, WHITE, "%s", TECH_NAME[t]);
        for (int l = 0; l < TECH_MAX[t]; l++) box(130 + l * 14, y + 3, 11, 9, l < k->tech[t] ? RGB(110,200,110) : RGB(75,80,95));
        for (int s = 0; s < NSLOT; s++) if (k->res_tech[s] == t && k->tech[t] < TECH_MAX[t]) text(230, y, 0.45f, GOLD, "изучается: %d дн.", k->res_left[s]);
    }
}

static void pg_focus(void) {
    Side *k = &side[who];
    text(8, 34, 0.45f, scol(who), "%s", SIDE_NAME[who]);
    for (int f = 0; f < NFOCUS; f++) {
        float y = 52 + f * 15;
        bool done = k->focus_done >> f & 1, now = k->focus == f;
        u32 c = now ? GOLD : done ? RGB(110,200,110) : GREYT;
        text(8, y, 0.4f, c, "%s %s", done ? "[+]" : now ? "[>]" : "[ ]", focus_name(who, f));
        text(225, y, 0.36f, c, "%s", focus_effect(who, f));
        if (now) text(352, y, 0.36f, GOLD, "%d дн.", k->focus_left);
    }
}

static void pg_air(void) {
    Side *a = &side[0], *b = &side[1];
    text(180, 34, 0.45f, scol(0), "%s", SIDE_NAME[0]);
    text(290, 34, 0.45f, scol(1), "%s", SIDE_NAME[1]);
    row(54, "Успешных ударов", a->hits, b->hits);
    row(70, "Сбито ПВО", a->intercepted, b->intercepted);
    row(86, "Самолётов", a->planes, b->planes);
    row(102, "Потеряно самолётов", a->planes_lost, b->planes_lost);
    row(118, "Кораблей на Чёрном море", a->ships, b->ships);
    row(134, "Потоплено своих", a->ships_lost, b->ships_lost);
    row(150, "Раскрыто агентов", a->agents_lost, b->agents_lost);
    text(8, 176, 0.45f, GREYT, "Слой карты «разрушения»: кнопка SELECT");
}

static void pg_graph(void) {
    int max = 1;
    for (int i = 0; i < hist_n; i++) for (int s = 0; s < 2; s++) if (hist_str[s][i] > max) max = hist_str[s][i];
    text(8, 34, 0.4f, scol(0), "бригады Украины");
    text(120, 34, 0.4f, scol(1), "бригады России");
    text(230, 34, 0.4f, GOLD, "земля Украины, %%");
    box(8, 214, 384, 1, GREYT);
    float step = hist_n > 1 ? 384.0f / (hist_n - 1) : 1;
    for (int i = 1; i < hist_n; i++) {
        float x0 = 8 + (i - 1) * step, x1 = 8 + i * step;
        for (int s = 0; s < 2; s++)
            C2D_DrawLine(x0, 212 - hist_str[s][i - 1] * 155.0f / max, scol(s), x1, 212 - hist_str[s][i] * 155.0f / max, scol(s), 2, 0.5f);
        C2D_DrawLine(x0, 212 - hist_land[i - 1] * 1.55f, GOLD, x1, 212 - hist_land[i] * 1.55f, GOLD, 1.5f, 0.5f);
    }
}

static void pg_peace(void) {
    char d[32];
    if (!ntreaty) {
        text(8, 40, 0.5f, GREYT, war ? "Война идёт: соглашения нет." : "Сейчас войны нет.");
        text(8, 60, 0.45f, WHITE, "Желание мира: Украина %d%%, Россия %d%%", 100 - side[0].morale, 100 - side[1].morale);
        return;
    }
    text(8, 34, 0.55f, GOLD, "%s", verdict);
    for (int i = 0; i < ntreaty; i++) text(8, 58 + i * 15, 0.42f, WHITE, "- %s", treaty[i]);
    if (!war && !finished) { date_str(truce_until, d, sizeof d); text(8, 190, 0.45f, GREYT, "Перемирие хрупкое. Пересмотр: %s", d); }
}

static void pg_world(void) {
    static const char *CAMP[3] = {"за Украину", "за Россию", "посредник"};
    text(8, 34, 0.4f, GOLD, "Страна");
    text(110, 34, 0.4f, GOLD, "сторона");
    text(182, 34, 0.4f, GOLD, "помощь");
    text(236, 34, 0.4f, GOLD, "последний шаг");
    for (int i = 0; i < NWORLD; i++) {
        const Ally *a = &world[i];
        float y = 50 + i * 18;
        u32 c = a->camp == 2 ? GREYT : scol(a->camp);
        text(8, y, 0.42f, a->troops ? GOLD : WHITE, "%s%s", a->name, a->troops ? " *" : "");
        text(110, y, 0.36f, c, "%s", CAMP[a->camp]);
        if (a->camp < 2) box(182, y + 4, a->support * 0.45f, 8, c);
        text(236, y, 0.32f, GREYT, "%s", a->last);
    }
    text(8, 228, 0.34f, GOLD, "* войска в деле");
}

static void pg_wars(void) {
    static const char *R[4] = {"перемирие", "победа Украины", "победа России", "компромисс"};
    if (!nwar) { text(8, 40, 0.5f, GREYT, "Ещё ни одна война не закончилась."); return; }
    text(4, 228, 0.36f, GOLD, "Победы: Украина %d, Россия %d (на 5-й полная победа)", wins[0], wins[1]);
    for (int i = 0; i < nwar; i++) {
        const War *w = &warlog[i];
        char a[32], b[32];
        date_str(w->start, a, sizeof a); date_str(w->end, b, sizeof b);
        float y = 34 + i * 17;
        text(4, y, 0.36f, GOLD, "%s - %s", a, b);
        text(166, y, 0.36f, WHITE, "%s, %d%%", R[w->result], w->land);
        text(292, y, 0.34f, GREYT, "потери %d/%d", w->lossUA, w->lossRU);
    }
}

static void pg_ideo(void) {
    static const int WHO[] = {UKR, RUS, BLR, POL, LTU, ROU, MDA, HUN, KAZ, GEO};
    for (int i = 0; i < 10; i++) {
        int o = WHO[i];
        float y = 34 + i * 13;
        const u8 *c = ICOL[ideo[o]];
        box(4, y + 3, 9, 9, RGB(c[0], c[1], c[2]));
        text(18, y, 0.4f, o == lead_of(0) || o == lead_of(1) ? GOLD : WHITE, "%s", OWN_NAME[o]);
        text(120, y, 0.4f, WHITE, "%s", IDEO[ideo[o]].name);
        char d[32];
        date_str(ideo_since[o], d, sizeof d);
        text(250, y, 0.36f, GREYT, "с %s", d);
    }
    for (int s = 0; s < 2; s++) {
        int o = lead_of(s);
        text(4, 170 + s * 28, 0.38f, scol(s), "%s: %s", OWN_NAME[o], IDEO[ideo[o]].name);
        text(12, 182 + s * 28, 0.36f, GREYT, "%s", IDEO[ideo[o]].effect);
    }
    text(4, 228, 0.34f, GREYT, "Слой карты «идеологии»: SELECT");
}

static void draw_top(int page, int speed, int skip) {
    char d[32];
    date_str(day, d, sizeof d);
    box(0, 0, 400, 30, RGB(45,52,70));
    static const char *SP[5] = {"ПАУЗА", ">", ">>", ">>>", ">>>>"};
    text(6, 1, 0.5f, WHITE, "%s  %s", d, skip ? "промотка" : SP[speed]);
    text(180, 1, 0.5f, GOLD, "%s", PAGE[page]);
    text(6, 16, 0.34f, history_mode ? RGB(150,220,150) : RGB(255,170,120), history_mode ? "ХРОНИКА" : "СИМУЛЯЦИЯ (вымысел)");
    text(150, 16, 0.34f, GREYT, "A пуск Y скорость L/R вкладка B+A к сегодня");
    static void (*const DRAW[NPAGE])(void) = {pg_log, pg_side, pg_cmp, pg_prov, pg_design, pg_research, pg_focus, pg_air, pg_graph, pg_peace, pg_world, pg_wars, pg_ideo};
    DRAW[page]();
}

int main(void) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(8192);
    C2D_Prepare();
    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    tbuf = C2D_TextBufNew(8192);
    C3D_TexInit(&tex, 512, 512, GPU_RGB565);
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    memset(tex.data, 0, tex.size);
    game_init(osGetTime());
    load_grid();

    int page = PG_LOG, speed = 0, gear = 2, frame = 0, dirty = 1, drag = 0, skip = 0;
    unsigned seen = 0;
    touchPosition start = {0, 0}, last = {0, 0};
    static const int FRAMES[5] = {0, 45, 15, 5, 1};   /* кадров на один день */

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), held = hidKeysHeld(), up = hidKeysUp();
        if (down & KEY_START) break;
        if ((held & KEY_B) && (down & KEY_Y)) { game_init(osGetTime()); speed = skip = 0; dirty = 1; down = 0; }
        if ((held & KEY_B) && (down & KEY_A) && (history_mode || !war) && !finished) { skip = 1; down = 0; }
        if (down & KEY_A) speed = speed ? 0 : gear, skip = 0;
        if (down & KEY_Y) { gear = gear % 4 + 1; if (speed) speed = gear; }
        if (down & KEY_R) page = (page + 1) % NPAGE;
        if (down & KEY_L) page = (page + NPAGE - 1) % NPAGE;
        if (down & KEY_SELECT) { mode = (mode + 1) % 5; dirty = 1; }
        if (down & KEY_X) {
            float cx = ox + 160 / ZOOM[zoom], cy = oy + 120 / ZOOM[zoom];
            zoom = (zoom + 1) % 3;
            ox = cx - 160 / ZOOM[zoom]; oy = cy - 120 / ZOOM[zoom];
        }
        if (page == PG_DESIGN) {
            if (down & KEY_DUP) bat = (bat + NBAT - 1) % NBAT;
            if (down & KEY_DDOWN) bat = (bat + 1) % NBAT;
            if (down & KEY_DLEFT) tpl_change(who, tpl, bat, -1);
            if (down & KEY_DRIGHT) tpl_change(who, tpl, bat, 1);
            if (down & KEY_B) tpl = (tpl + 1) % NTPL;
        }
        if (page != PG_DESIGN && (down & (KEY_DRIGHT | KEY_DLEFT | KEY_DUP | KEY_DDOWN))) who = !who;
        if (page == PG_DESIGN && (down & KEY_B) && tpl == 0) who = !who;     /* после трёх шаблонов: другая страна */
        circlePosition cp;
        hidCircleRead(&cp);
        if (abs(cp.dx) > 30) ox += cp.dx / 25.0f / ZOOM[zoom];
        if (abs(cp.dy) > 30) oy -= cp.dy / 25.0f / ZOOM[zoom];
        if (held & KEY_TOUCH) {
            touchPosition t;
            hidTouchRead(&t);
            if (down & KEY_TOUCH) { start = last = t; drag = 0; }
            if (abs(t.px - start.px) + abs(t.py - start.py) > 8) drag = 1;
            if (drag) { ox -= (t.px - last.px) / ZOOM[zoom]; oy -= (t.py - last.py) / ZOOM[zoom]; }
            last = t;
        }
        clamp_view();
        if ((up & KEY_TOUCH) && !drag && finished && last.px >= 92 && last.px < 228 && last.py >= 200 && last.py < 230) {
            game_continue(); speed = gear; page = PG_LOG;
        } else if ((up & KEY_TOUCH) && !drag) {
            int x = ox + last.px / ZOOM[zoom], y = oy + last.py / ZOOM[zoom];
            int v = x >= 0 && y >= 0 && x < MAP_W && y < MAP_H ? grid[y * MAP_W + x] : 1002;
            if (v < NPROV) {
                sel = v; dirty = 1;
                if (side_of(prov[v].owner) >= 0) who = side_of(prov[v].owner);
                if (page == PG_LOG) page = PG_PROV;
            }
        }
        int ticks = 0;
        if (skip) ticks = 10;
        else if (speed && ++frame >= FRAMES[speed]) ticks = 1, frame = 0;
        for (int i = 0; i < ticks && !finished; i++) {
            bool was = history_mode;
            game_tick();
            if (was && !history_mode) { speed = skip = 0; page = PG_LOG; dirty = 1; break; }   /* пауза на «сегодня» */
            if (skip && !was && war) { skip = 0; speed = 0; break; }   /* промотали перемирие */
            if (finished) { speed = skip = 0; page = PG_PEACE; dirty = 1; }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        if (dirty || (seen != map_version && (day % 4 == 0 || speed < 3))) { paint_map(); seen = map_version; dirty = 0; }
        C2D_TextBufClear(tbuf);
        C2D_TargetClear(top, RGB(25,30,40));
        C2D_SceneBegin(top);
        draw_top(page, speed, skip);
        C2D_TargetClear(bot, RGB(35,55,80));
        C2D_SceneBegin(bot);
        draw_map();
        C3D_FrameEnd(0);
    }

    C3D_TexDelete(&tex);
    C2D_TextBufDelete(tbuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
