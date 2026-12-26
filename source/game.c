/* Логика. До TODAY_YMD идёт хроника (переход городов по датам), потом симуляция. Числа сил условные. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#define MAPDATA_TABLES
#include "game.h"

Side side[NSIDE];
Province prov[NPROV];
Division divs[MAXDIV];
int day, wars, truce_until;
bool history_mode, war, truce, finished;
bool joined[NOWN];
Ally world[NWORLD];
static const Ally WORLD0[NWORLD] = {
    {"США", 0, 10, false, "-"}, {"Евросоюз", 0, 15, false, "-"}, {"Британия", 0, 25, false, "-"}, {"Польша", 0, 25, false, "-"},
    {"Страны Балтии", 0, 25, false, "-"}, {"Турция", 2, 0, false, "посредник"}, {"Китай", 1, 15, false, "-"},
    {"Иран", 1, 10, false, "-"}, {"КНДР", 1, 5, false, "-"}, {"Беларусь", 1, 20, false, "-"}};
const char *verdict = "";
unsigned map_version;
int hist_str[NSIDE][HIST], hist_land[HIST], hist_n;
char treaty[NTREATY][120];
int ntreaty;

War warlog[NWAR];
int nwar, news_day = -999, season_now, course[NSIDE];
char news[128];
const char *SEASON[4] = {"зима", "распутица", "лето", "осень"}, *COURSE[3] = {"восстановление", "перевооружение", "реванш"};
/* атака %, защита %, доход %, люди в неделю, склонность к новой войне */
const Ideology IDEO[NIDEO] = {
    {"Демократия", "доход и защита выше, реже воюет", 3, 9, 115, 1, -10},
    {"Авторитаризм", "больше людей, чаще воюет", 0, 0, 100, 1, 10},
    {"Национализм", "сильная атака, санкции бьют по доходу", 12, 4, 85, 4, 25},
    {"Социализм", "много людей, слабая экономика", 0, 0, 90, 7, 0},
    {"Монархия", "крепкая оборона, осторожна", -4, 14, 95, 0, -15},
    {"Военная хунта", "армия сильна, народ устаёт", 9, 6, 80, 2, 20}};
unsigned char ideo[NOWN];
int ideo_since[NOWN];
int wins[NSIDE], empire = -1;
static int camp[NOWN], lead[NSIDE], target = -1, target_next;
static int start_land, war_start, base_day, l_ua, l_ru;
const char *SIDE_NAME[NSIDE] = {"Украина", "Россия"};
const char *OWN_NAME[NOWN] = {"Украина", "Россия", "ДНР", "Беларусь", "Польша", "Литва", "Латвия", "Румыния", "Молдова", "Венгрия", "Словакия", "Казахстан", "Грузия", "ЛНР", "Приднестровье", "Кубанская НР", "Белгородская НР", "Воронежская НР", "Харьковская НР", "Одесская НР", "Днепровская НР"};
const char *BAT_NAME[NBAT] = {"Пехота", "Мотопехота", "Танки", "Артиллерия", "Отряды дронов", "ПВО и РЭБ"};
const char *TPL_NAME[NTPL] = {"стрелковая", "механизированная", "штурмовая"};
const char *TECH_NAME[NTECH] = {"Дроны", "РЭБ", "Артиллерия", "Бронетехника", "ПВО", "Ракеты", "Разведка", "Медицина"};
const int TECH_MAX[NTECH] = {6, 5, 4, 3, 5, 4, 4, 3};
const char *TERRAIN_NAME[5] = {"равнина", "холмы", "лес", "болота и реки", "крупный город"};

/* атака, защита, орг, людей (тыс. ед.), снаряжение, дней на переход */
static const int BAT[NBAT][6] = {
    {2, 5, 10, 8, 2, 9}, {4, 5, 9, 7, 5, 5}, {9, 4, 5, 4, 12, 5},
    {7, 3, 3, 4, 8, 8}, {6, 6, 5, 2, 5, 6}, {1, 4, 4, 2, 6, 7}};

typedef struct { const char *name, *effect; int days, what, val; } Focus;
enum { F_MEN, F_EQUIP, F_ATK, F_DEF, F_DRONE, F_AD, F_MISSILE, F_MORALE, F_AID, F_FORT };
static const Focus FOCUS[NSIDE][NFOCUS] = {
 {{"Реформа армии", "защита +8%", 120, F_DEF, 8}, {"Добровольческие батальоны", "+60 людей", 70, F_MEN, 60},
  {"Территориальная оборона", "+90 людей", 70, F_MEN, 90}, {"Армия дронов", "дроны +2", 90, F_DRONE, 2},
  {"Коалиция поддержки", "помощь +3", 90, F_AID, 3}, {"Укрепления фронта", "крепости на фронте", 80, F_FORT, 1},
  {"Небесный щит", "ПВО +3", 100, F_AD, 3}, {"Дальние удары", "ракеты +3", 110, F_MISSILE, 3},
  {"Мобилизационная реформа", "+120 людей", 90, F_MEN, 120}, {"Своё производство", "+500 снаряжения", 100, F_EQUIP, 500}},
 {{"Перевооружение", "+500 снаряжения", 120, F_EQUIP, 500}, {"Контрактная армия", "атака +6%", 90, F_ATK, 6},
  {"Частичная мобилизация", "+200 людей, дух -5", 60, F_MEN, 200}, {"Военная экономика", "+700 снаряжения", 100, F_EQUIP, 700},
  {"Линия укреплений", "крепости на фронте", 80, F_FORT, 1}, {"Массовые дроны", "дроны +2", 90, F_DRONE, 2},
  {"Удары по энергетике", "ракеты +3", 90, F_MISSILE, 3}, {"Союзные поставки", "помощь +2", 90, F_AID, 2},
  {"Эшелоны ПВО", "ПВО +3", 100, F_AD, 3}, {"Набор за выплаты", "+150 людей", 80, F_MEN, 150}}};

/* отношение других стран: когда, кто, насколько поддерживает (0..100), что сделал */
static const struct { int ymd, who, support; const char *text; } WEV[] = {
 {20140317, W_USA, 15, "вводит санкции"}, {20140731, W_EU, 25, "вводит секторальные санкции"},
 {20180301, W_USA, 25, "поставляет «Джавелины»"}, {20220225, W_EU, 70, "вводит жёсткие санкции"},
 {20220226, W_POL, 85, "открывает коридор помощи"}, {20220301, W_BALT, 85, "передаёт оружие"},
 {20220302, W_BLR, 55, "даёт территорию и тыл России"}, {20220408, W_GBR, 80, "наращивает военную помощь"},
 {20220509, W_USA, 85, "принимает закон о ленд-лизе"}, {20220905, W_IRN, 55, "поставляет России дроны"},
 {20230125, W_EU, 75, "согласует поставки танков"}, {20230320, W_CHN, 40, "укрепляет торговлю с Россией"},
 {20240420, W_USA, 80, "одобряет пакет помощи"}, {20241101, W_PRK, 70, "солдаты КНДР в Курской области"},
 {20250303, W_USA, 30, "приостанавливает помощь"}, {20250311, W_USA, 55, "возобновляет поставки"}};
typedef struct { int ymd; const char *text; } Event;
static const Event EVENTS[] = {
 {20140222, "Янукович покинул Киев после протестов на Майдане"}, {20140318, "Россия объявила о присоединении Крыма"},
 {20140407, "Начало вооружённого конфликта на Донбассе"}, {20140525, "Порошенко избран президентом Украины"},
 {20140717, "Над Донбассом сбит рейс MH17"}, {20140905, "Подписан первый Минский протокол"},
 {20150212, "Подписаны вторые Минские соглашения"}, {20160901, "Линия фронта на Донбассе почти не меняется"},
 {20181125, "Инцидент в Керченском проливе"}, {20190421, "Зеленский избран президентом Украины"},
 {20210401, "Россия стягивает войска к границам Украины"}, {20220224, "Россия начала полномасштабное вторжение"},
 {20220402, "Российские войска ушли из-под Киева"}, {20220414, "Потоплен крейсер «Москва»"},
 {20220520, "Мариуполь пал после обороны «Азовстали»"}, {20220722, "Заключена зерновая сделка"},
 {20220910, "Украинское контрнаступление под Харьковом"}, {20220921, "В России объявлена частичная мобилизация"},
 {20220930, "Россия объявила об аннексии четырёх областей"}, {20221111, "Украина вернула Херсон"},
 {20230520, "Российские силы взяли Бахмут"}, {20230606, "Разрушена Каховская ГЭС"},
 {20230608, "Украинское контрнаступление на юге"}, {20240217, "Украина оставила Авдеевку"},
 {20240420, "США одобрили новый пакет помощи"}, {20240806, "Украинские войска вошли в Курскую область"},
 {20250228, "Ссора Зеленского и Трампа в Белом доме"}, {20250313, "Россия вернула Суджу"},
 {20250516, "Первые с 2022 года прямые переговоры в Стамбуле"}, {20250815, "Встреча Трампа и Путина на Аляске"},
 {20251123, "Переговоры о плане мира в Женеве"}, {20251201, "Россия заявила о взятии Покровска"},
 {20260123, "Трёхсторонние переговоры в Абу-Даби"}, {20261111, "Новый раунд переговоров в Абу-Даби"},
 {20261224, "Рождественское перемирие на 48 часов"}, {20261226, "Перемирие истекло, удары возобновились"}};
#define NEVENT (int)(sizeof EVENTS / sizeof *EVENTS)

/* число бригад сторон по этапам хроники */
static const struct { int ymd, ua, ru; } FORCE[] = {
 {20140101, 14, 0}, {20140227, 16, 8}, {20140501, 24, 14}, {20150101, 34, 18}, {20190101, 38, 20},
 {20210401, 42, 40}, {20220224, 60, 95}, {20220601, 95, 90}, {20221001, 120, 100}, {20230601, 140, 125},
 {20240601, 140, 145}, {20250601, 138, 160}, {20261001, 145, 160}};

static unsigned rs;
static int offensive[NSIDE];
static int rnd(int n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs % n; }

static int  lday[NLOG], lhead, lcount;
static char ltext[NLOG][128];
static bool foreign(int o) { return o >= BLR && o < KNR && o != LNR; }
static void addlog(const char *fmt, ...);
static void headline(const char *fmt, ...);
int lead_of(int s) { return lead[s]; }
static void set_ideo(int o, int i, const char *how) {
    if (ideo[o] == i) return;
    ideo[o] = i; ideo_since[o] = day;
    headline("%s: %s, теперь %s", OWN_NAME[o], how, IDEO[i].name);
}
static int other_ideo(int o) { return (ideo[o] + 1 + rnd(NIDEO - 1)) % NIDEO; }
static void addlog(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    lhead = (lhead + 1) % NLOG;
    vsnprintf(ltext[lhead], sizeof ltext[0], fmt, ap);
    va_end(ap);
    lday[lhead] = day;
    if (lcount < NLOG) lcount++;
}
static void headline(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(news, sizeof news, fmt, ap); va_end(ap);
    news_day = day; addlog("%s", news);
}
const char *log_line(int back, int *when) {
    if (back >= lcount) return NULL;
    int i = (lhead - back + NLOG) % NLOG;
    *when = lday[i];
    return ltext[i];
}

static const int MDAYS[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
static int mlen(int y, int m) { return MDAYS[m] + (m == 1 && y % 4 == 0); }
int day_of(int ymd) {
    int y = ymd / 10000, m = ymd / 100 % 100, d = ymd % 100, n = 0;
    for (int i = 2014; i < y; i++) n += 365 + (i % 4 == 0);
    for (int i = 0; i < m - 1; i++) n += mlen(y, i);
    return n + d - 1;
}
void date_str(int d, char *out, int n) {
    static const char *M[12] = {"янв","фев","мар","апр","мая","июн","июл","авг","сен","окт","ноя","дек"};
    int y = 2014, m = 0;
    while (d >= 365 + (y % 4 == 0)) d -= 365 + (y % 4 == 0), y++;
    while (d >= mlen(y, m)) d -= mlen(y, m), m++;
    snprintf(out, n, "%d %s %d", d + 1, M[m], y);
}

int side_of(int o) { return camp[o]; }

/* соседство */
static short adj[NPROV][12];
static int nadj[NPROV];
void edge_get(int i, int *a, int *b) { *a = EDGEDEF[i][0]; *b = EDGEDEF[i][1]; }
const unsigned short (*map_rle(void))[2] { return MAPRLE; }

static bool is_front(int p) {
    int s = side_of(prov[p].owner);
    if (s < 0) return false;
    for (int i = 0; i < nadj[p]; i++) {
        int t = side_of(prov[adj[p][i]].owner);
        if (t >= 0 && t != s) return true;
    }
    return false;
}

Stats tpl_stats(int s, int t) {
    Stats r = {0};
    int n = 0, days = 0;
    for (int b = 0; b < NBAT; b++) {
        int c = side[s].tpl[t][b];
        int a = BAT[b][0] * 100, d = BAT[b][1] * 100;
        if (b == 4) { a += a * side[s].tech[0] / 4; d += d * side[s].tech[0] / 4; }
        if (b == 3) a += a * side[s].tech[2] / 5;
        if (b == 2 || b == 1) a += a * side[s].tech[3] / 6;
        if (b == 5) d += d * side[s].tech[1] / 5;
        r.attack += c * a / 100; r.defense += c * d / 100; r.org += c * BAT[b][2];
        r.men += c * BAT[b][3] / 4; r.cost += c * BAT[b][4]; days += c * BAT[b][5]; n += c;
    }
    r.org = n ? r.org / n * 8 : 0;
    r.move_days = n ? days / n : 9;
    return r;
}
void tpl_change(int s, int t, int b, int delta) {
    int total = 0;
    for (int i = 0; i < NBAT; i++) total += side[s].tpl[t][i];
    int v = side[s].tpl[t][b] + delta;
    if (v < 0 || v > 9 || total + delta < 2 || total + delta > 14) return;
    side[s].tpl[t][b] = v;
}

int side_divs(int s) {
    int n = 0;
    for (int i = 0; i < MAXDIV; i++) n += divs[i].used && divs[i].side == s;
    return n;
}
int side_industry(int s) {
    int n = 0;
    for (int p = 0; p < NPROV; p++)
        if (side_of(prov[p].owner) == s) n += prov[p].industry * (100 - prov[p].damage) / (prov[p].owner != prov[p].home ? 300 : 100);
    return n;
}
static int area[NPROV];
int ua_land(void) {                      /* по площади */
    int all = 0, have = 0;
    for (int p = 0; p < NPROV; p++) if (prov[p].nat == 0) { all += area[p]; if (prov[p].owner == UKR) have += area[p]; }
    return have * 100 / all;
}

/* где ставить новую бригаду: чаще у фронта или у границы с противником */
static int spawn_place(int s) {
    static short list[NPROV];
    int n = 0, want_front = rnd(3) != 0;
    for (int p = 0; p < NPROV; p++) {
        if (side_of(prov[p].owner) != s || (foreign(prov[p].owner) && prov[p].owner != lead[s])) continue;
        bool ok = want_front ? is_front(p) : prov[p].industry >= 2;
        if (want_front && !ok && history_mode && !war)        /* мир: вдоль общей границы */
            for (int i = 0; i < nadj[p]; i++) ok |= prov[adj[p][i]].nat != prov[p].nat;
        if (ok) list[n++] = p;
    }
    if (!n) for (int p = 0; p < NPROV; p++) if (side_of(prov[p].owner) == s) list[n++] = p;
    return n ? list[rnd(n)] : -1;
}
static bool add_div(int s, int t, int p) {
    if (p < 0) return false;
    for (int i = 0; i < MAXDIV; i++) if (!divs[i].used) {
        Stats st = tpl_stats(s, t);
        divs[i] = (Division){true, true, s, t, p, -1, 0, 0, 100, st.org, 0};
        side[s].raised++;
        return true;
    }
    return false;
}

static void set_owner(int p, int o) {
    int old = side_of(prov[p].owner), now = side_of(o);
    prov[p].owner = o; prov[p].fort = 0; map_version++;
    if (old >= 0 && now >= 0 && old != now) {
        side[now].taken++; side[old].lost_prov++;
        side[old].morale -= prov[p].industry > 3 ? 3 : 0;
        if (prov[p].industry >= 3) { if (prov[p].industry >= 4) headline("%s берёт город %s", SIDE_NAME[now], prov[p].name);
          else addlog("Фронт: %s берёт город %s", SIDE_NAME[now], prov[p].name); }
    }
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used || d->prov != p || d->side == now) continue;
        int to = -1;
        for (int k = 0; k < nadj[p]; k++)
            if (side_of(prov[adj[p][k]].owner) == d->side) to = adj[p][k];
        if (to >= 0) { d->prov = to; d->target = -1; d->org /= 2; d->dug = 0; }
        else d->used = false;
    }
}

static void start_war(void) {
    war = true; truce = false; finished = false; ntreaty = 0; wars++;
    start_land = ua_land(); war_start = base_day = day; l_ua = side[SU].losses; l_ru = side[SR].losses;
}
static void join(int o) {
    joined[o] = true; camp[o] = o == BLR || o == PMR ? SR : SU; map_version++;
}

void game_init(unsigned seed) {
    rs = seed | 1;
    day = day_of(20140220);
    history_mode = true; war = false; truce = false; finished = false;
    memset(joined, 0, sizeof joined); memcpy(world, WORLD0, sizeof world);
    for (int o = 0; o < NOWN; o++) camp[o] = -1;
    camp[UKR] = SU; camp[RUS] = camp[DNR] = camp[LNR] = SR;
    for (int o = 0; o < NOWN; o++) ideo[o] = I_DEM, ideo_since[o] = day;
    ideo[RUS] = ideo[BLR] = ideo[KAZ] = ideo[DNR] = ideo[LNR] = ideo[PMR] = I_AUT;
    lead[SU] = UKR; lead[SR] = RUS; empire = target = -1; target_next = 0; wins[0] = wins[1] = 0;
    SIDE_NAME[SU] = "Украина"; SIDE_NAME[SR] = "Россия";
    nwar = 0; news_day = -999; course[0] = course[1] = 0; wars = 0; offensive[0] = offensive[1] = 0; lcount = 0; hist_n = 0; ntreaty = 0; verdict = "";
    memset(side, 0, sizeof side);
    memset(divs, 0, sizeof divs);
    for (int p = 0; p < NPROV; p++) {
        int n = PROVDEF[p].nat, o = n == 0 ? UKR : n == 1 ? RUS : n == 3 ? BLR : n;
        prov[p] = (Province){PROVDEF[p].name, PROVDEF[p].x, PROVDEF[p].y, o, o, PROVDEF[p].nat, PROVDEF[p].industry, PROVDEF[p].terrain, PROVDEF[p].bank, 0, 0};
    }
    for (int p = 0; p < NPROV; p++)
        if (!strcmp(prov[p].name, "Тирасполь") || !strcmp(prov[p].name, "Рыбница")) prov[p].owner = prov[p].home = PMR;
    memset(area, 0, sizeof area);
    for (int i = 0, k = 0; k < MAP_W * MAP_H; i++) { if (MAPRLE[i][1] < NPROV) area[MAPRLE[i][1]] += MAPRLE[i][0]; k += MAPRLE[i][0]; }
    memset(nadj, 0, sizeof nadj);
    for (int i = 0; i < NEDGE; i++) {
        int a = EDGEDEF[i][0], b = EDGEDEF[i][1];
        if (nadj[a] < 12) adj[a][nadj[a]++] = b;
        if (nadj[b] < 12) adj[b][nadj[b]++] = a;
    }
    static const unsigned char TPL[NSIDE][NTPL][NBAT] = {
        {{6, 1, 0, 1, 0, 0}, {1, 5, 2, 2, 0, 1}, {2, 3, 2, 2, 1, 0}},
        {{5, 2, 0, 2, 0, 0}, {0, 5, 3, 2, 0, 1}, {3, 2, 3, 3, 0, 0}}};
    memcpy(side[SU].tpl, TPL[SU], sizeof TPL[SU]);
    memcpy(side[SR].tpl, TPL[SR], sizeof TPL[SR]);
    for (int s = 0; s < NSIDE; s++) {
        Side *k = &side[s];
        k->men = s ? 900 : 350; k->economy = 100; k->equip = s ? 2500 : 900; k->morale = s ? 75 : 70;
        k->drones = 1; k->missiles = s ? 4 : 1; k->airdef = s ? 6 : 3;
        k->planes = s ? 900 : 200; k->ships = s ? 45 : 12; k->aid = s ? 0 : 1;
        k->focus = 0; k->focus_left = FOCUS[s][0].days;
        for (int i = 0; i < NSLOT; i++) { k->res_tech[i] = i * 2; k->res_left[i] = 300 + i * 90; }
    }
    for (int i = 0; i < FORCE[0].ua; i++) add_div(SU, 0, spawn_place(SU));
    addlog("Хроника начинается: февраль 2014 года");
}

/* ---------- снабжение, исследования, фокусы, доход ---------- */
static void supply(void) {
    static unsigned char reach[NPROV];
    static short q[NPROV];
    memset(reach, 0, sizeof reach);
    for (int s = 0; s < NSIDE; s++) {
        int h = 0, t = 0;
        for (int p = 0; p < NPROV; p++)       /* источники: крупные города своей земли */
            if (side_of(prov[p].owner) == s && prov[p].home == prov[p].owner && prov[p].industry >= (prov[p].owner >= BLR ? 1 : 3)) reach[p] |= 1 << s, q[t++] = p;
        while (h < t) {
            int p = q[h++];
            for (int i = 0; i < nadj[p]; i++) {
                int n = adj[p][i];
                if (!(reach[n] >> s & 1) && side_of(prov[n].owner) == s) reach[n] |= 1 << s, q[t++] = n;
            }
        }
    }
    for (int i = 0; i < MAXDIV; i++)
        if (divs[i].used) divs[i].supplied = reach[divs[i].prov] >> divs[i].side & 1;
}

static void develop(int s) {
    Side *k = &side[s];
    for (int i = 0; i < NSLOT; i++) {
        if (--k->res_left[i] > 0) continue;
        int t = k->res_tech[i];
        if (k->tech[t] < TECH_MAX[t]) {
            k->tech[t]++;
            if (t == 0) k->drones++;
            if (t == 4) k->airdef++;
            if (t == 5) k->missiles++;
            if (war || !history_mode) addlog("%s: изучено «%s» %d", SIDE_NAME[s], TECH_NAME[t], k->tech[t]);
        }
        int next = -1;
        for (int n = 0; n < 40 && next < 0; n++) {
            int c = rnd(NTECH);
            if (k->tech[c] < TECH_MAX[c] && c != k->res_tech[!i]) next = c;
        }
        if (next < 0) next = t;
        k->res_tech[i] = next;
        k->res_left[i] = 220 + 80 * k->tech[next] - (history_mode && day < day_of(20220224) ? -150 : 40);
    }
    if (k->focus >= 0 && --k->focus_left <= 0) {
        const Focus *f = &FOCUS[s][k->focus];
        switch (f->what) {
        case F_MEN: k->men += f->val; if (s == SR && k->focus == 2) k->morale -= 5; break;
        case F_EQUIP: k->equip += f->val; break;
        case F_ATK: k->atk += f->val; break;
        case F_DEF: k->def += f->val; break;
        case F_DRONE: k->drones += f->val; break;
        case F_AD: k->airdef += f->val; break;
        case F_MISSILE: k->missiles += f->val; break;
        case F_MORALE: k->morale += f->val; break;
        case F_AID: k->aid += f->val; break;
        case F_FORT: for (int p = 0; p < NPROV; p++) if (side_of(prov[p].owner) == s && is_front(p) && prov[p].fort < 3) prov[p].fort++; break;
        }
        k->focus_done |= 1u << k->focus;
        addlog("%s: выполнен фокус «%s»", SIDE_NAME[s], f->name);
        k->focus = -1;
        for (int n = 0; n < NFOCUS; n++) if (!(k->focus_done >> n & 1)) { k->focus = n; k->focus_left = FOCUS[s][n].days; break; }
    }
    if (k->focus < 0 && !history_mode) { k->focus_done = 0; k->focus = rnd(NFOCUS); k->focus_left = FOCUS[s][k->focus].days * 2; }
}
const char *focus_name(int s, int f) { return FOCUS[s][f].name; }
const char *focus_effect(int s, int f) { return FOCUS[s][f].effect; }

static void weekly(void) {
    for (int s = 0; s < NSIDE; s++) {
        Side *k = &side[s];
        int ind = side_industry(s);
        int income = (ind / 3 + (s ? 8 : 6)) * k->economy / 100 * IDEO[ideo[lead[s]]].econ / 100 + k->aid * 14;
        if (war && !history_mode && rnd(5) == 0 && k->economy > 40) k->economy--;
        if (!war && k->economy < 115) k->economy += course[s] == 0 ? 2 : 1;
        k->equip += war ? income : income / (course[s] ? 2 : 4);
        k->men += war ? (s ? 13 : 16) + (k->morale > 50 ? 3 : 0) + IDEO[ideo[lead[s]]].men : 2;
        if (war && !history_mode && ideo[lead[s]] == I_MIL && rnd(12) == 0) k->morale--;
        if (k->equip > 6000) k->equip = 6000;
        if (k->men > 1500) k->men = 1500;
        if (!war && k->morale < 75) k->morale++;
        if (war && !history_mode && rnd(10) == 0) k->morale--;
        if (war && !history_mode) k->atk += rnd(5) - 2;           /* у каждой партии свой ход */
        if (k->atk > 30) k->atk = 30;
        if (k->atk < -15) k->atk = -15;
        if (k->morale > 100) k->morale = 100;
        if (k->morale < 0) k->morale = 0;
    }
    for (int p = 0; p < NPROV; p++) if (prov[p].damage) prov[p].damage -= prov[p].damage > 3 ? 3 : prov[p].damage;
    if (hist_n == HIST) {
        memmove(hist_str[0], hist_str[0] + 1, sizeof(int) * (HIST - 1));
        memmove(hist_str[1], hist_str[1] + 1, sizeof(int) * (HIST - 1));
        memmove(hist_land, hist_land + 1, sizeof(int) * (HIST - 1));
        hist_n--;
    }
    for (int s = 0; s < NSIDE; s++) {
        hist_str[s][hist_n] = 0;
        for (int i = 0; i < MAXDIV; i++) if (divs[i].used && divs[i].side == s) hist_str[s][hist_n] += divs[i].str;
        hist_str[s][hist_n] /= 100;
    }
    hist_land[hist_n++] = ua_land();
}

/* удары дронами и ракетами, воздух и море */
static void strikes(void) {
    if (!war) return;
    for (int s = 0; s < NSIDE; s++) {
        Side *k = &side[s], *e = &side[!s];
        if (rnd(100) >= (k->missiles + k->drones) * 4) continue;
        int p = spawn_place(!s);
        for (int n = 0; n < 6 && p >= 0 && prov[p].industry < 2; n++) p = spawn_place(!s);
        if (p < 0) continue;
        if (rnd(k->missiles + k->drones + e->airdef + 2) < e->airdef) { e->intercepted++; continue; }
        k->hits++;
        prov[p].damage += 8 + rnd(15);
        if (prov[p].damage > 80) prov[p].damage = 80;
        if (rnd(14) == 0) addlog("%s наносит удар: %s", SIDE_NAME[s], prov[p].name);
    }
    if (rnd(12) == 0) {
        int s = rnd(2);
        if (side[s].planes > 20 && rnd(12) < side[!s].airdef) side[s].planes -= 1 + rnd(3), side[s].planes_lost += 1;
    }
    if (rnd(70) == 0 && side[SR].ships > 8 && rnd(8) < side[SU].missiles + side[SU].drones) {
        side[SR].ships--; side[SR].ships_lost++;
        addlog("Чёрное море: потоплен российский корабль");
    }
}

/* ---------- бои и движение ---------- */
static int strength_at(int p, int s, bool defence) {
    int total = 0;
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used || d->prov != p || d->side != s) continue;
        Stats st = tpl_stats(s, d->tpl);
        int v = (defence ? st.defense : st.attack) * d->str / 100 * (40 + d->org * 60 / (st.org + 1)) / 100;
        if (!d->supplied) v /= 2;
        if (defence) v += v * d->dug / 60;
        total += v;
    }
    return total;
}
static void hurt(int i, int org, int str) {
    Division *d = &divs[i];
    Side *k = &side[d->side];
    str -= str * k->tech[7] / 8;
    d->org = d->org > org ? d->org - org : 0;
    int lost = str < d->str ? str : d->str;
    d->str -= lost; k->losses += lost * 22;
    if (d->str < 12 || (!d->supplied && d->org == 0 && rnd(4) == 0)) {
        d->used = false; k->destroyed++; k->losses += 900;
    }
}

static void battle(int from, int to, int s) {
    int a = strength_at(from, s, false), b = strength_at(to, !s, true);
    Province *t = &prov[to];
    static const int TER[5] = {100, 120, 125, 135, 165};
    Side *k = &side[s], *e = &side[!s];
    a = a * (100 + k->atk + k->intel + (k->drones - e->drones) * 3) / 100;
    if (k->planes > e->planes * 2 && e->airdef < 6) a = a * 110 / 100;
    if (offensive[s]) a = a * 3 / 2;
    if (prov[from].bank != t->bank) a /= 2;
    b = b * TER[t->terrain] / 100 * (125 + e->def + t->fort * 18) / 100;
    if (t->home == lead[!s]) b += b / 5;       /* защищают свою землю */
        if (season_now == 0) a = a * 85 / 100;
    else if (season_now == 1) a = a * 65 / 100;
    else if (season_now == 2) a = a * 110 / 100;
    a = a * (100 + IDEO[ideo[lead[s]]].atk) / 100;
    b = b * (100 + IDEO[ideo[lead[!s]]].def) / 100;
    if (a < 1) return;
    int hit_d = a * 5 / (b + a + 1), hit_a = 1 + b * 5 / (b + a + 1);
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used) continue;
        if (d->prov == to && d->side != s) hurt(i, hit_d * 2 + rnd(3), rnd(hit_d + 1) / 2);
        else if (d->prov == from && d->side == s && d->target == to) hurt(i, hit_a * 2 + rnd(3), rnd(hit_a + 1) / 2 + (rnd(3) == 0));
    }
}

static void orders(int s) {
    static short friends[NPROV], foes[NPROV];
    memset(friends, 0, sizeof friends);
    memset(foes, 0, sizeof foes);
    for (int i = 0; i < MAXDIV; i++) if (divs[i].used) { if (divs[i].side == s) friends[divs[i].prov]++; else foes[divs[i].prov]++; }
    /* расстояние до фронта по своей земле */
    static short dist[NPROV], q[NPROV];
    int h = 0, t = 0;
    for (int p = 0; p < NPROV; p++) { dist[p] = 999; if (side_of(prov[p].owner) == s && is_front(p)) dist[p] = 0, q[t++] = p; }
    while (h < t) {
        int p = q[h++];
        for (int i = 0; i < nadj[p]; i++) {
            int n = adj[p][i];
            if (dist[n] == 999 && side_of(prov[n].owner) == s) dist[n] = dist[p] + 1, q[t++] = n;
        }
    }
    Side *k = &side[s];
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used || d->side != s || d->target >= 0) continue;
        int p = d->prov;
        Stats st = tpl_stats(s, d->tpl);
        if (dist[p] == 0) {
            if (history_mode || d->org < st.org * 3 / 4 || d->str < 50 || rnd(100) > (offensive[s] ? 16 : 3 + (k->atk > 8 ? 2 : 0))) continue;
            int best = -1, score = 0;
            for (int n = 0; n < nadj[p]; n++) {
                int v = adj[p][n];
                if (side_of(prov[v].owner) < 0 || side_of(prov[v].owner) == s) continue;
                int sc = (friends[p] * 10 + 12) * (8 + prov[v].industry * 2) / (foes[v] * 10 + 6 + prov[v].terrain * 3) + rnd(8);
                if (prov[v].home == lead[s]) sc += 8;           /* вернуть своё */
                else if (s == SR && prov[v].nat == 0) sc += prov[v].x > MAP_W / 2 ? 6 : 0;
                if (sc > score) score = sc, best = v;
            }
            if (best >= 0 && score > (offensive[s] ? 2 : 9 + (k->morale < 40 ? 6 : 0) - (k->atk > 8 ? 4 : 0))) { d->target = best; d->days = d->total = st.move_days * 3 + prov[best].terrain * 6 + rnd(12); }
        } else if (dist[p] < 999) {
            int best = -1, score = 1 << 30;
            for (int n = 0; n < nadj[p]; n++) {
                int v = adj[p][n];
                if (dist[v] >= dist[p]) continue;
                int sc = dist[v] * 100 + friends[v] * 10 + rnd(20);
                if (sc < score) score = sc, best = v;
            }
            if (best >= 0) { d->target = best; d->days = d->total = st.move_days; friends[best]++; }
        } else if (rnd(8) == 0 && nadj[p]) {
            int v = adj[p][rnd(nadj[p])];
            if (side_of(prov[v].owner) == s) d->target = v, d->days = d->total = st.move_days;
        }
    }
    /* перегруппировка: с тихих участков на опасные */
    for (int n = 0; n < 6; n++) {
        int i = rnd(MAXDIV);
        Division *d = &divs[i];
        if (!d->used || d->side != s || d->target >= 0 || dist[d->prov] || friends[d->prov] < 2) continue;
        for (int a = 0; a < nadj[d->prov]; a++) {
            int v = adj[d->prov][a];
            if (dist[v] == 0 && friends[v] * 2 < friends[d->prov]) { d->target = v; d->days = d->total = tpl_stats(s, d->tpl).move_days; friends[v]++; friends[d->prov]--; break; }
        }
    }
}

static void move_all(void) {
    static unsigned char fought[NPROV][NSIDE];
    memset(fought, 0, sizeof fought);
    for (int i = 0; i < MAXDIV; i++) {
        Division *d = &divs[i];
        if (!d->used) continue;
        Stats st = tpl_stats(d->side, d->tpl);
        int to = d->target;
        if (to < 0) {
            if (d->dug < 30) d->dug++;
            if (d->supplied) {
                d->org += 4; if (d->org > st.org) d->org = st.org;
                if (d->str < 100 && side[d->side].men > 0 && side[d->side].equip > 0 && rnd(3) == 0) {
                    d->str += 2; side[d->side].equip -= 1 + st.cost / 40; side[d->side].men -= rnd(2);
                    if (d->str > 100) d->str = 100;
                }
            } else if (d->org) { d->org--; if (rnd(6) == 0) hurt(i, 0, 2); }
            continue;
        }
        d->dug = 0;
        int ts = side_of(prov[to].owner);
        if (ts < 0 || (ts != d->side && (!war || history_mode))) { d->target = -1; continue; }
        if (ts != d->side) {
            if (!fought[to][d->side]) { fought[to][d->side] = 1; battle(d->prov, to, d->side); }
            if (!d->used) continue;
            if (d->org < 16 || d->str < 45) { d->target = -1; continue; }
            bool held = false;
            for (int j = 0; j < MAXDIV && !held; j++)
                held = divs[j].used && divs[j].side != d->side && divs[j].prov == to && divs[j].org > 6;
            if (held) continue;
        }
        if (d->days > 0) d->days--;
        if (d->days > 0) continue;
        d->prov = to; d->target = -1;
        if (ts != d->side) {
            int o = lead[d->side];
            if (side_of(prov[to].home) == d->side) o = prov[to].home;      /* возвращают хозяину */
            set_owner(to, o);
        }
    }
}

/* ---------- пополнение, дипломатия ---------- */
static void recruit(int s) {
    Side *k = &side[s];
    int n = side_divs(s), cap = s == SR ? 90 + side_industry(s) / 3 : 130 + side_industry(s) / 3;
    if (cap > 180) cap = 180;
    if (empire >= 0 && s != empire) cap = target == POL ? 55 : target == BLR ? 50 : 40;
    if (n >= cap) return;
    int t = k->equip > 1500 ? (rnd(2) ? 1 : 2) : k->equip > 700 && rnd(3) == 0 ? 1 : 0;
    Stats st = tpl_stats(s, t);
    if (k->men < st.men || k->equip < st.cost) return;
    if (add_div(s, t, spawn_place(s))) k->men -= st.men, k->equip -= st.cost;
    if (k->men > 500 && n + 1 < cap && add_div(s, 0, spawn_place(s))) k->men -= st.men;
}

static bool is_crimea(int p) {
    static const char *C[] = {"Армянск", "Джанкой", "Симферополь", "Севастополь", "Евпатория", "Феодосия", "Керчь"};
    for (int i = 0; i < 7; i++) if (!strcmp(prov[p].name, C[i])) return true;
    return false;
}
/* со 2-й по 4-ю победу победитель отделяет марионеточную республику, 5-я даёт полную победу */
static const struct { int owner; float x0, x1, y0, y1; const char *city; } PUPPET[2][3] = {
    {{KNR, 0, 0, 0, 0, "Краснодар"}, {BNR, 0, 0, 0, 0, "Белгород"}, {VNR, 0, 0, 0, 0, "Воронеж"}},
    {{HNR, 0, 0, 0, 0, "Харьков"}, {ONR, 0, 0, 0, 0, "Одесса"}, {DNPR, 0, 0, 0, 0, "Днепр"}}};
static void victory(int w) {
    wins[w]++;
    side[w].atk += 6 * wins[w];
    if (wins[w] >= 2 && wins[w] <= 4) {
        int o = PUPPET[w][wins[w] - 2].owner, c = -1;
        for (int p = 0; p < NPROV; p++) if (!strcmp(prov[p].name, PUPPET[w][wins[w] - 2].city)) c = p;
        if (c < 0) return;
        camp[o] = w; ideo[o] = ideo[lead[w]]; ideo_since[o] = day;
        int enemy_home = w == SU ? RUS : UKR;
        for (int p = 0; p < NPROV; p++) {
            int dx = prov[p].x - prov[c].x, dy = prov[p].y - prov[c].y;
            if (prov[p].home == enemy_home && dx * dx + dy * dy < 50 * 50) set_owner(p, o);
        }
        headline("Провозглашена %s, марионетка: %s", OWN_NAME[o], SIDE_NAME[w]);
    } else if (wins[w] >= 5) {
        int l = !w, lo = lead[l];
        empire = w; course[0] = course[1] = 1; truce_until = day + 200;
        for (int o = 0; o < NOWN; o++) if (camp[o] == l) camp[o] = w;
        camp[lo] = w;
        set_ideo(lo, ideo[lead[w]], "новое правительство");
        for (int i = 0; i < MAXDIV; i++) if (divs[i].used && divs[i].side == l) divs[i].used = false;
        headline("ПОЛНАЯ ПОБЕДА: %s теперь марионетка (%s)", OWN_NAME[lo], SIDE_NAME[w]);
    }
}
/* войны гегемона с соседями */
static const int TARGETS[2][3] = {{BLR, POL, ROU}, {LTU, POL, ROU}};
static int held_of_target, own_lost;
static void empire_war(void) {
    int w = empire, l = !w;
    target = TARGETS[w][target_next % 3];
    camp[target] = l; lead[l] = target; SIDE_NAME[l] = OWN_NAME[target];
    if (target == LTU) camp[LVA] = l, SIDE_NAME[l] = "Балтия";
    for (int i = 0; i < MAXDIV; i++) if (divs[i].used && divs[i].side == l) divs[i].used = false;
    Side *k = &side[l];
    k->men = 500; k->equip = 2500; k->morale = 80; k->economy = 100; k->aid = target == BLR ? 3 : 9;
    k->atk = rnd(15) - 3; k->def = 10; k->drones = 4; k->missiles = 3; k->airdef = 6; k->planes = 200; k->ships = 8;
    side[w].morale = 75; side[w].atk = rnd(15);
    start_war(); offensive[w] = 150;
    for (int i = 0; i < (target == POL ? 42 : 32); i++) add_div(l, rnd(3), spawn_place(l));
    headline("Война №%d: %s против %s", wars, SIDE_NAME[w], SIDE_NAME[l]);
    map_version++;
}
static void empire_peace(bool won) {
    int w = empire, l = !w;
    war = false; truce = true; finished = true; ntreaty = 0; offensive[0] = offensive[1] = 0;
    verdict = won ? "Победа гегемона" : "Гегемон остановлен";
    for (int p = 0; p < NPROV; p++)         /* границы возвращаются, меняется лишь подчинение */
        if (prov[p].owner != prov[p].home && (prov[p].home >= BLR && prov[p].home < KNR && prov[p].home != LNR)) set_owner(p, prov[p].home);
        else if (prov[p].owner == target || prov[p].owner == LVA) { if (prov[p].home != prov[p].owner) set_owner(p, prov[p].home); }
    for (int i = 0; i < MAXDIV; i++) if (divs[i].used) { divs[i].target = -1; if (divs[i].side == l) divs[i].used = false; }
    if (won) set_ideo(target, ideo[lead[w]], "новое правительство");
    camp[target] = won ? w : -1; if (target == LTU) camp[LVA] = camp[LTU];
    snprintf(treaty[ntreaty++], 120, "Война №%d окончена", wars);
    snprintf(treaty[ntreaty++], 120, won ? "%s становится марионеткой" : "%s отстояла независимость", SIDE_NAME[l]);
    if (nwar == NWAR) { memmove(warlog, warlog + 1, sizeof(War) * (NWAR - 1)); nwar--; }
    warlog[nwar++] = (War){war_start, day, won ? (w == SU ? 1 : 2) : 0, ua_land(), side[SU].losses / 1000, side[SR].losses / 1000};
    if (won) target_next++;
    truce_until = day + 150 + rnd(300);
    headline("%s: %s", verdict, SIDE_NAME[l]);
}
static void empire_politics(void) {
    int w = empire, l = !w;
    if (!war) {
        if (day >= truce_until && target_next < 3) empire_war();
        return;
    }
    int all = 0, have = 0, lost = 0;
    for (int p = 0; p < NPROV; p++) {
        if (prov[p].home == target || (target == LTU && prov[p].home == LVA)) { all++; have += side_of(prov[p].owner) == w; }
        else if (side_of(prov[p].owner) == l) lost++;
    }
    held_of_target = have; own_lost = lost;
    if (day - war_start < 90) return;
    if (have * 100 >= all * 50 || side[l].morale <= 10) empire_peace(true);
    else if (lost >= 12 || side[w].morale <= 8 || day - war_start > 1200) empire_peace(false);
}
static void make_peace(int kind) {
    static const char *V[4] = {"Перемирие по линии фронта", "Победа Украины", "Победа России", "Мир с компромиссом"};
    war = false; truce = true; finished = true; verdict = V[kind]; ntreaty = 0;
    truce_until = day + 500 + rnd(900);
    for (int i = 0; i < MAXDIV; i++) if (divs[i].used) divs[i].target = -1;
        if (kind == 1) {       /* отход российских войск; судьба Крыма решается отдельно */
        bool back = rnd(3) == 0;
        for (int p = 0; p < NPROV; p++) {
            if (prov[p].nat == 1 && prov[p].owner == UKR) set_owner(p, RUS);
            else if (prov[p].nat == 0 && prov[p].owner != UKR && (back || !is_crimea(p))) set_owner(p, UKR);
        }
    }
    if (kind == 3)     /* стороны уходят с чужой земли вне спорных областей */
        for (int p = 0; p < NPROV; p++) if (prov[p].nat == 1 && prov[p].owner == UKR) set_owner(p, RUS);
    for (int p = 0; p < NPROV; p++) if (foreign(prov[p].home) && prov[p].owner != prov[p].home) set_owner(p, prov[p].home);
    for (int i = 0; i < MAXDIV; i++) if (divs[i].used && foreign(prov[divs[i].prov].owner)) divs[i].used = false;
    memset(joined, 0, sizeof joined); map_version++;
    for (int o = BLR; o < KNR; o++) if (o != LNR) camp[o] = -1;
    for (int w = 0; w < NWORLD; w++) if (world[w].troops) world[w].troops = false, world[w].last = "выводит войска";
    int crimea = 0;
    for (int p = 0; p < NPROV; p++) if (!strcmp(prov[p].name, "Севастополь")) crimea = prov[p].owner == UKR;
    snprintf(treaty[ntreaty++], 120, "Огонь прекращён, война №%d окончена", wars);
    snprintf(treaty[ntreaty++], 120, "У Украины %d%% её территории в границах 1991 года", ua_land());
    snprintf(treaty[ntreaty++], 120, "Крым под контролем: %s", crimea ? "Украины" : "России");
    if (kind == 0) snprintf(treaty[ntreaty++], 120, "Статус занятых земель не признан и отложен");
    if (kind == 1) snprintf(treaty[ntreaty++], 120, "Российские войска выведены, санкции смягчаются по этапам");
    if (kind == 2) snprintf(treaty[ntreaty++], 120, "Украина ограничивает армию и не вступает в блоки");
    if (kind == 3) snprintf(treaty[ntreaty++], 120, "Гарантии безопасности и обмен пленными");
    snprintf(treaty[ntreaty++], 120, "Потери (условные): Украина %d тыс., Россия %d тыс.", side[SU].losses / 1000, side[SR].losses / 1000);
    if (nwar == NWAR) { memmove(warlog, warlog + 1, sizeof(War) * (NWAR - 1)); nwar--; }
    warlog[nwar++] = (War){war_start, day, kind, ua_land(), (side[SU].losses - l_ua) / 1000, (side[SR].losses - l_ru) / 1000};
    truce_until = day + 120 + rnd(420);
    course[SU] = kind == 2 ? (rnd(2) ? 2 : 1) : rnd(2);
    course[SR] = kind == 1 ? (rnd(2) ? 2 : 1) : rnd(2);
    offensive[0] = offensive[1] = 0;
    headline("Война №%d: %s. Курс России: %s", wars, verdict, COURSE[course[SR]]);
    if (!history_mode && (kind == 1 || kind == 2)) {
        int w = kind == 1 ? SU : SR, lo = lead[!w];
        if (rnd(100) < 60) set_ideo(lo, other_ideo(lo), "поражение сменило власть");
        victory(w);
    }
}
void game_continue(void) { finished = false; }


/* дипломатия после сегодняшнего дня: поддержка меняется, возможна эскалация */
static void enter(int w, const char *what) {
    world[w].troops = true; world[w].last = what;
    addlog("%s: %s", world[w].name, what);
}
static void diplomacy(void) {
    static const char *UP[3] = {"усиливает помощь Украине", "усиливает помощь России", "предлагает переговоры"};
    static const char *DOWN[3] = {"сокращает помощь Украине", "сокращает помощь России", "отходит от посредничества"};
    int w = rnd(NWORLD), delta = rnd(31) - 14;
    Ally *a = &world[w];
    a->support += delta;
    if (a->support > 100) a->support = 100;
    if (a->support < 0) a->support = 0;
    if (delta > 7 || delta < -7) { a->last = delta > 0 ? UP[a->camp] : DOWN[a->camp]; addlog("%s %s", a->name, a->last); }
    if (w == W_TUR && delta > 0) side[SU].morale -= 1, side[SR].morale -= 1;
    /* деньги и снаряжение зависят от суммарной поддержки */
    int sum[2] = {0, 0};
    for (int i = 0; i < NWORLD; i++) if (world[i].camp < 2) sum[world[i].camp] += world[i].support;
    side[SU].aid = sum[0] / 60; side[SR].aid = sum[1] / 40;
    if (day < day_of(TODAY_YMD) + 180) return;
    if (!world[W_BLR].troops && world[W_BLR].support > 30 && rnd(60) == 0) {
        join(BLR); enter(W_BLR, "вступает в войну за Россию");
        for (int i = 0; i < 10; i++) add_div(SR, 0, spawn_place(SR));
    }
    if (!world[W_PRK].troops && world[W_PRK].support > 60 && rnd(30) == 0) {
        enter(W_PRK, "присылает России новый корпус");
        for (int i = 0; i < 8; i++) add_div(SR, 0, spawn_place(SR));
    }
    /* прямой вход соседей Украины: редкое событие, сначала без наступления по их земле */
    if (!world[W_POL].troops && world[W_POL].support > 45 && ua_land() < 74 && rnd(70) == 0) {
        join(POL); enter(W_POL, "вводит войска в помощь Украине");
        for (int i = 0; i < 9; i++) add_div(SU, 1, spawn_place(SU));
    }
    if (!world[W_BALT].troops && world[W_POL].troops && rnd(10) == 0) {
        join(LTU); join(LVA); enter(W_BALT, "вступают в войну за Украину");
        for (int i = 0; i < 5; i++) add_div(SU, 0, spawn_place(SU));
    }
    if (!world[W_GBR].troops && world[W_GBR].support > 50 && ua_land() < 70 && rnd(50) == 0) {
        enter(W_GBR, "присылает контингент в тыл Украины");
        for (int i = 0; i < 5; i++) add_div(SU, 1, spawn_place(SU));
    }
}
static void interwar(void) {
    int s = rnd(2);
    switch (rnd(6)) {
    case 0: side[s].equip += 500; headline("%s наращивает военное производство", SIDE_NAME[s]); break;
    case 1: side[s].men += 150; addlog("%s проводит военные сборы", SIDE_NAME[s]); break;
    case 2: course[s] = rnd(3); headline("Новый курс (%s): %s", SIDE_NAME[s], COURSE[course[s]]); break;
    case 3: side[SU].prisoners += 100; side[SR].prisoners += 100; addlog("Стороны провели обмен пленными"); break;
    case 4: addlog("Обстрелы на линии разграничения, перемирие под угрозой"); if (truce_until > day + 90) truce_until -= 60; break;
    default: side[s].tech[rnd(NTECH)] += 0; side[s].airdef++; addlog("%s укрепляет ПВО", SIDE_NAME[s]);
    }
    for (int p = 0; p < NPROV; p++) if (prov[p].fort < 3 && rnd(12) == 0 && is_front(p)) prov[p].fort++;
}
static void new_war(void) {
    start_war();
    for (int s = 0; s < NSIDE; s++) {
        side[s].morale = 60 + rnd(15) + course[s] * 4 + 4 * wins[s] - 3 * wins[!s];
        side[s].atk = rnd(25) - 8 + (course[s] == 2 ? 8 : 0) + 7 * wins[s];
        side[s].men += 200; side[s].equip += 400;
    }
    int first = course[SU] == 2 && course[SR] != 2 ? SU : SR;
    offensive[first] = 150;
    headline("Война №%d: %s начинает наступление", wars, SIDE_NAME[first]);
    map_version++;
}
/* внутренняя политика после сегодняшнего дня (вымысел) */
static void ideology_step(void) {
    for (int s = 0; s < NSIDE; s++) {
        int o = lead[s];
        if (war && side[s].morale < 28 && day - ideo_since[o] > 500 && rnd(5) == 0) {
            set_ideo(o, rnd(2) ? I_MIL : other_ideo(o), "революция");
            side[s].morale += 20; side[s].economy -= 8;
        }
    }
    static const int WHO[] = {UKR, RUS, BLR, POL, LTU, ROU, MDA, HUN, KAZ, GEO};
    int o = WHO[rnd(10)];
    if (day - ideo_since[o] > 1400 && rnd(100) < 12) {
        if (ideo[o] == I_DEM) set_ideo(o, rnd(3) ? I_NAT : I_SOC, "выборы");
        else set_ideo(o, rnd(2) ? I_DEM : other_ideo(o), "смена власти");
    }
}
static void politics(void) {
    if (day % 90 == 45) ideology_step();
    if (empire >= 0) { empire_politics(); return; }
    int len = day % 90 == 0;
    if (war) {
        int land = ua_land();
        bool long_enough = day - base_day > 150;
        if (!long_enough) { /* война не может кончиться сразу */ }
        else if (land >= 97 && start_land < 92) make_peace(1);
        else if (land < start_land - 16 || side[SU].morale <= 5) make_peace(2);
        else if (side[SR].morale <= 8) make_peace(side[SU].morale > side[SR].morale + 8 ? 1 : 3);
        else if (land >= start_land + 7 && side[SR].morale < 40) make_peace(1);
        else if (len && day > base_day + 240 && !offensive[0] && !offensive[1] && abs(side[0].morale - side[1].morale) < 18 && rnd(100) < (100 - side[SU].morale) * (100 - side[SR].morale) / 140) make_peace(rnd(3) ? 0 : 3);
        else if (day % 180 == 0) addlog("Переговоры идут, стороны не договорились");
        if (day % 45 == 0) diplomacy();
        if (day % 95 == 0) {
            int s = rnd(2);
            switch (rnd(6)) {
            case 0: side[SU].prisoners += 150; side[SR].prisoners += 150; addlog("Обмен пленными"); break;
            case 1: side[!s].equip = side[!s].equip > 400 ? side[!s].equip - 400 : 0; side[!s].economy -= 4; headline("%s бьёт по складам и заводам противника", SIDE_NAME[s]); break;
            case 2: if (side[SR].ships > 6) { side[SR].ships -= 2; side[SR].ships_lost += 2; headline("Атака морских дронов у Крыма"); } break;
            case 3: side[s].drones++; headline("%s: прорыв в производстве дронов", SIDE_NAME[s]); break;
            case 4: side[s].economy -= 6; addlog("%s: рост цен и дефицит бюджета", SIDE_NAME[s]); break;
            default: side[s].morale += 8; headline("%s: успешный рейд поднимает дух армии", SIDE_NAME[s]);
            }
        }
        if (joined[PMR] == false && day > base_day + 200 && rnd(2500) == 0) { join(PMR); headline("Приднестровье вступает в войну за Россию"); for (int i = 0; i < 2; i++) add_div(SR, 0, spawn_place(SR)); }
        if (war && day % 110 == 0 && rnd(3) == 0) {
            int s = rnd(2);
            if (side[0].atk - side[1].atk > 8) s = 0; else if (side[1].atk - side[0].atk > 8) s = 1;
            offensive[s] = 150; side[s].equip += 600; side[!s].morale -= 6;
            addlog("%s готовит крупное наступление", SIDE_NAME[s]);
        }
        if (war && day % 75 == 0) {
            int s = rnd(2);
            switch (rnd(6)) {
            case 0: side[SU].aid++; world[W_USA].support += 8; addlog("Союзники одобрили новый пакет помощи Украине"); break;
            case 1: if (side[SU].aid > 1) side[SU].aid--, world[W_USA].support -= 15, addlog("Поставки помощи Украине задерживаются"); break;
            case 2: side[SR].equip = side[SR].equip > 300 ? side[SR].equip - 300 : 0; addlog("Новые санкции бьют по экономике России"); break;
            case 3: side[s].men += 120; side[s].morale -= 7; addlog("%s: новая волна мобилизации", SIDE_NAME[s]); break;
            case 4: side[s].morale -= 6 + rnd(4); addlog("%s: политический кризис из-за усталости от войны", SIDE_NAME[s]); break;
            default: side[s].intel = 2 + rnd(side[s].tech[6] * 2 + 3); side[s].spy_ok++; side[!s].agents_lost++;
                     addlog("Разведка (%s) вскрывает планы противника", SIDE_NAME[s]);
            }
        }
    } else if (truce) {
        if (day % 30 == 0) interwar();
        if (day >= truce_until) {
            int risk = 55 + course[SU] * 15 + course[SR] * 15 + IDEO[ideo[lead[SU]]].war + IDEO[ideo[lead[SR]]].war;
            if (rnd(100) < risk) new_war();
            else { truce_until = day + 150 + rnd(300); course[rnd(2)] = 2; headline("Перемирие продлено, но стороны вооружаются"); }
        }
    }
}
static void history_step(void) {
    int today = day;
    for (int i = 0; i < (int)(sizeof WEV / sizeof *WEV); i++)
        if (day_of(WEV[i].ymd) == today) {
            Ally *w = &world[WEV[i].who];
            w->support = WEV[i].support; w->last = WEV[i].text;
            addlog("%s %s", w->name, WEV[i].text);
        }
    for (int i = 0; i < NHIST; i++)
        if (day_of(HISTDEF[i].ymd) == today) set_owner(HISTDEF[i].prov, HISTDEF[i].owner);
    for (int i = 0; i < NEVENT; i++) if (day_of(EVENTS[i].ymd) == today) addlog("%s", EVENTS[i].text);
    if (today == day_of(20140227)) start_war();
    if (today == day_of(20220224)) { side[SU].morale = 85; side[SU].aid = 5; side[SU].drones = 2; side[SR].airdef = 6; }
    if (today == day_of(20220921)) side[SR].men += 300, side[SR].morale -= 8;
    if (today == day_of(20240101)) side[SU].drones += 2, side[SR].drones += 2;
    int ua = 0, ru = 0;
    for (int i = 0; i < (int)(sizeof FORCE / sizeof *FORCE); i++) if (day_of(FORCE[i].ymd) <= today) ua = FORCE[i].ua, ru = FORCE[i].ru;
    int have[2] = {side_divs(SU), side_divs(SR)}, want[2] = {ua, ru};
    for (int s = 0; s < 2; s++)
        for (int n = 0; n < 4 && have[s] < want[s]; n++, have[s]++) add_div(s, today < day_of(20220101) ? 0 : rnd(3), spawn_place(s));
    /* по хронике бригады на фронте не гибнут, но изнашиваются */
    if (war) {
        int heavy = today >= day_of(20220224) ? 30 : 1;
        for (int s = 0; s < 2; s++) side[s].losses += heavy * (8 + rnd(12)) * (s ? 4 : 3);
    }
    if (today >= day_of(TODAY_YMD)) {
        history_mode = false; start_land = ua_land(); base_day = day;
        side[SU].morale = 62; side[SR].morale = 60;
        side[SU].men = 420; side[SR].men = 420; side[SU].equip = 1300; side[SR].equip = 1200;
        side[SU].atk = rnd(29) - 8; side[SR].atk = rnd(29) - 12;
        side[SU].aid = 3 + rnd(6);
        if (rnd(4) == 0) { side[SR].morale = 42; side[SU].atk += 8; addlog("В России растёт усталость от войны"); }
        side[SU].drones = side[SU].drones < 6 ? 6 : side[SU].drones; side[SR].drones = side[SR].drones < 6 ? 6 : side[SR].drones;
        addlog("СЕГОДНЯ. Дальше вымышленная симуляция, решает ИИ");
    }
}

void game_tick(void) {
    if (finished) return;
    day++;
    { char d[32]; date_str(day, d, sizeof d);
      season_now = strstr(d, "дек") || strstr(d, "янв") || strstr(d, "фев") ? 0 : strstr(d, "мар") || strstr(d, "апр") || strstr(d, "ноя") ? 1 : strstr(d, "сен") || strstr(d, "окт") ? 3 : 2; }
    if (history_mode) history_step();
    else { politics(); if (war) { recruit(SU); recruit(SR); } }
    for (int s = 0; s < NSIDE; s++) { develop(s); if (offensive[s]) offensive[s]--; }
    supply();
    strikes();
    if (war) { orders(SU); orders(SR); }
    else if (history_mode) { orders(SU); orders(SR); }
    move_all();
    if (day % 7 == 0) weekly();
}
