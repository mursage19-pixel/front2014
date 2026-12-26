#pragma once
#include <stdbool.h>
#include "mapdata.h"

enum { UKR, RUS, DNR, BLR, POL, LTU, LVA, ROU, MDA, HUN, SVK, KAZ, GEO, LNR, PMR, KNR, BNR, VNR, HNR, ONR, DNPR, NOWN };  /* порядок как в mkmap.py */
enum { W_USA, W_EU, W_GBR, W_POL, W_BALT, W_TUR, W_CHN, W_IRN, W_PRK, W_BLR, NWORLD };
typedef struct { const char *name; int camp, support; bool troops; const char *last; } Ally;
enum { SU, SR, NSIDE };                 /* стороны: Украина и Россия с союзниками */
#define MAXDIV 420
#define NBAT 6
#define NTPL 3
#define NTECH 8
#define NSLOT 2
#define NFOCUS 10
#define HIST 300
#define NLOG 60
#define TODAY_YMD 20261226

typedef struct { int attack, defense, org, men, cost, move_days; } Stats;
typedef struct {
    int men, equip, morale, money;
    int economy, prisoners;
    int tech[NTECH], res_tech[NSLOT], res_left[NSLOT];
    int focus, focus_left; unsigned focus_done;
    int losses, destroyed, raised, taken, lost_prov;
    int drones, missiles, airdef, planes, ships;
    int hits, intercepted, ships_lost, planes_lost;
    int intel, spy_ok, agents_lost, aid;
    int atk, def;
    unsigned char tpl[NTPL][NBAT];
} Side;
typedef struct { const char *name; short x, y; unsigned char owner, home, nat, industry, terrain, bank, damage, fort; } Province;
typedef struct { bool used, supplied; unsigned char side, tpl; short prov, target, days, total, str, org, dug; } Division;

extern Side side[NSIDE];
extern Province prov[NPROV];
extern Division divs[MAXDIV];
extern int day;                 /* дней с 1 января 2014 */
extern bool history_mode;       /* true: события идут по датам; false: решает ИИ */
extern bool war, truce, finished;
extern bool joined[NOWN];
extern Ally world[NWORLD];
extern int wars, truce_until;
extern const char *verdict;
#define NWAR 12
typedef struct { int start, end, result, land, lossUA, lossRU; } War;
extern War warlog[NWAR];
extern int nwar, news_day, season_now;
extern char news[128];
extern const char *SEASON[4], *COURSE[3];
extern int course[NSIDE];
enum { I_DEM, I_AUT, I_NAT, I_SOC, I_MON, I_MIL, NIDEO };
typedef struct { const char *name, *effect; int atk, def, econ, men, war; } Ideology;
extern const Ideology IDEO[NIDEO];
extern unsigned char ideo[NOWN];
extern int ideo_since[NOWN];
int  lead_of(int s);
extern int wins[NSIDE], empire;      /* empire: -1 или сторона, ставшая гегемоном */
extern unsigned map_version;
extern int hist_str[NSIDE][HIST], hist_land[HIST], hist_n;
extern const char *SIDE_NAME[NSIDE], *OWN_NAME[NOWN], *BAT_NAME[NBAT], *TPL_NAME[NTPL], *TECH_NAME[NTECH], *TERRAIN_NAME[5];
extern const int TECH_MAX[NTECH];
#define NTREATY 8
extern char treaty[NTREATY][120];
extern int ntreaty;

void game_init(unsigned seed);
void game_tick(void);           /* один день */
void game_continue(void);       /* после мира: наблюдать дальше */
int  side_of(int owner);        /* -1: вне войны */
Stats tpl_stats(int s, int t);
void tpl_change(int s, int t, int bat, int delta);
const char *focus_name(int s, int f);
const char *focus_effect(int s, int f);
void date_str(int d, char *out, int n);
int  day_of(int ymd);
const char *log_line(int back, int *when);
int  side_divs(int s);
int  side_industry(int s);
int  ua_land(void);             /* % украинской земли под контролем Украины */
void edge_get(int i, int *a, int *b);
const unsigned short (*map_rle(void))[2];
