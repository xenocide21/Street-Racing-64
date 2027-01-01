/* What the player's own vehicle looks like: its body and what the shops bolt on come from the card (nitro/parts.bin, tools/parts.py), only what is fitted, and the colours are mixed in
   here. What goes with what is as in fit_out() of the N64 game's src/render.c, what is for sale as in its src/shop.c. Part of main.arm.c */
#include <stddef.h>
#include <stdlib.h>
#include "car_parts.h"
enum { CARBON_HOOD = 1, CARBON_TRUNK = 2, CARBON_WING = 4, CARBON_SCOOP = 8, CARBON_MIRROR = 16, CARBON_KIT = 32 };
#define DECAL_PICTURE 4
#define F(f) offsetof(ride_t, f)
/* in the save each field has just the bits it needs. Only add at the end */
static const struct { uint8_t field, bits; } PACK[] = { { F(finish), 2 }, { F(decal), 5 }, { F(decal_col), 4 }, { F(kit), 2 }, { F(wing), 4 }, { F(scoop), 1 }, { F(wide), 2 }, { F(rims), 3 }, { F(tint), 3 }, { F(neon), 3 }, { F(stereo), 2 }, { F(style), 3 }, { F(front), 4 }, { F(rear), 4 },
    { F(skirt), 4 }, { F(hood), 3 }, { F(carbon), 6 }, { F(trunk), 1 }, { F(roof), 3 }, { F(mirror), 2 }, { F(head), 3 }, { F(head_col), 3 }, { F(tail), 3 }, { F(exhaust), 3 }, { F(visor), 2 }, { F(rim), 4 }, { F(hydro), 2 } };
static void look_read(ride_t *r, const uint8_t *from) { int at = 0; for (unsigned k = 0; k < sizeof PACK / sizeof *PACK; k++) { int v = 0; for (int b = 0; b < PACK[k].bits; b++, at++) v |= (from[at >> 3] >> (at & 7) & 1) << b; ((uint8_t *)r)[PACK[k].field] = v; } }
static void look_write(const ride_t *r, uint8_t *to) { memset(to, 0, 11); int at = 0; for (unsigned k = 0; k < sizeof PACK / sizeof *PACK; k++) { const int v = ((const uint8_t *)r)[PACK[k].field]; for (int b = 0; b < PACK[k].bits; b++, at++) to[at >> 3] |= (v >> b & 1) << (at & 7); } }

typedef struct { const char *name; uint8_t c[3]; } shade_t;
static const shade_t PAINT[16] = { { "SUNSET ORANGE", { 235, 70, 20 } }, { "HARBOUR BLUE", { 30, 90, 230 } }, { "PEARL", { 225, 228, 236 } }, { "ULTRAVIOLET", { 120, 20, 190 } }, { "SIGNAL YELLOW", { 250, 200, 20 } }, { "JADE", { 20, 170, 110 } }, { "MIDNIGHT", { 28, 30, 40 } }, { "RALLY RED", { 215, 16, 24 } },
    { "ICE", { 120, 210, 245 } }, { "HOT PINK", { 245, 50, 140 } }, { "ACID GREEN", { 140, 230, 30 } }, { "GUNMETAL", { 92, 98, 112 } }, { "BURGUNDY", { 96, 10, 34 } }, { "BRONZE", { 160, 96, 44 } }, { "DEEP TEAL", { 8, 92, 104 } }, { "SAND", { 206, 180, 130 } } };
static const shade_t RIM[] = { { "SILVER", { 255, 255, 255 } }, { "BLACK", { 80, 80, 90 } }, { "GOLD", { 255, 196, 84 } }, { "RED", { 255, 70, 60 } }, { "BLUE", { 90, 150, 255 } }, { "PINK", { 255, 120, 200 } } };
static const shade_t TINT[] = { { "CLEAR", { 104, 128, 150 } }, { "SMOKE", { 40, 42, 50 } }, { "LIMO", { 3, 3, 6 } }, { "BLUE CHROME", { 24, 96, 235 } }, { "GOLD CHROME", { 226, 150, 24 } }, { "PURPLE", { 140, 30, 225 } }, { "RED CHROME", { 215, 20, 34 } }, { "GREEN CHROME", { 20, 175, 80 } } };
static const shade_t LAMP[] = { { "STANDARD", { 255, 255, 255 } }, { "ICE WHITE", { 225, 240, 255 } }, { "XENON BLUE", { 110, 160, 255 } }, { "AMBER", { 255, 176, 50 } }, { "RED", { 255, 60, 50 } }, { "GREEN", { 90, 255, 120 } }, { "PINK", { 255, 100, 200 } }, { "PURPLE", { 180, 90, 255 } } };
static const shade_t NEON[] = { { "NONE", { 0, 0, 0 } }, { "BLUE", { 40, 110, 255 } }, { "PINK", { 255, 40, 170 } }, { "GREEN", { 40, 255, 110 } }, { "PURPLE", { 160, 50, 255 } }, { "ORANGE", { 255, 130, 20 } }, { "RED", { 255, 30, 30 } }, { "WHITE", { 225, 235, 255 } } };

/* ---- the pieces */
#define BODY_ROOM 11000
static uint32_t body[BODY_ROOM], mirrored[BODY_ROOM], wheel_list[700], raw[PIECE_MOST / 4 + 1], parts_at[PARTS_ALL + 1]; static int body_n, body_poly; static ride_t worn; static FILE *parts_f;
static bool parts_open(void) { parts_f = fopen("nitro:/parts.bin", "rb"); if (!parts_f) return false; setvbuf(parts_f, NULL, _IONBF, 0); return fread(parts_at, sizeof parts_at, 1, parts_f) == 1; }
static bool parts_read(int id, void *to, int room)
{
    const int n = parts_at[id + 1] - parts_at[id]; if (!n || n > room) return false;
    for (int k = 0; k < 3; k++) { if (!fseek(parts_f, parts_at[id], SEEK_SET) && fread(to, n, 1, parts_f) == 1) return true; clearerr(parts_f); } return false;
}
/* a list, in colours: white times paint, and towards paint2 where the light falls. flip: the other side of its faces */
static void blend(uint32_t *to, const uint32_t *l, int n, const int *paint, const int *paint2, bool flip)
{
    for (int k = 0; k < n;) {
        uint32_t op = to[k] = l[k]; k++;
        for (int q = 0; q < 4; q++, op >>= 8) switch (op & 255) {
        case 0x29: to[k] = flip && (l[k] & (3 << 6)) == (2 << 6) ? l[k] ^ 3 << 6 : l[k]; k++; break;
        case 0x20: { const uint32_t c = l[k]; int v[3] = { c & 31, c >> 5 & 31, c >> 10 & 31 }; const int t = paint2 ? CLAMP((v[1] - 13) * 18, 0, 256) : 0; for (int i = 0; i < 3; i++) { const int p = paint2 ? paint[i] + ((paint2[i] - paint[i]) * t >> 8) : paint[i]; v[i] = v[i] * p >> 8; if (v[i] > 31) v[i] = 31; } to[k] = v[0] | v[1] << 5 | v[2] << 10; k++; break; }
        case 0x23: to[k] = l[k]; to[k + 1] = l[k + 1]; k += 2; break;
        case 0x22: case 0x2A: case 0x2B: case 0x40: case 0x25: case 0x26: case 0x27: case 0x28: to[k] = l[k]; k++;
        }
    }
}
enum { M_PAINT, M_WINDOW, M_PARTS, M_LAMPS, M_STRIPE, M_PICTURE, MATS }; enum { WITH_CARBON = 1, DECAL = 2 };
static int tone[MATS][3], paint2[3], weave[3] = { 44, 46, 56 }, weave2[3] = { 130, 136, 156 }; static bool two, striped, floor_too;
static bool bolt(int v, int piece, int how, uint32_t skip, uint32_t carbon)
{
    if (!parts_read(v * PIECES + piece, raw, sizeof raw)) return false; const uint32_t *l = raw + 1;
    for (int k = raw[0]; k--;) {
        const int mat = l[0] & 255, tag = l[0] >> 8 & 255, poly = l[0] >> 16, n = l[1]; l += 2; if (skip >> tag & 1 || body_n + n + 1 > BODY_ROOM) { l += n; continue; }
        const bool black = (how & WITH_CARBON || carbon >> tag & 1) && (mat == M_PAINT || mat == M_STRIPE); const int *a = black ? weave : mat == M_PAINT && how & DECAL ? tone[M_STRIPE] : mat == M_STRIPE && !striped ? tone[M_PAINT] : tone[mat];
        const int *b = black ? weave2 : two && a == tone[M_PAINT] ? paint2 : NULL;
        blend(body + 1 + body_n, l, n, a, b, false); if (floor_too) blend(mirrored + 1 + body_n, l, n, a, b, true); body_n += n; body_poly += poly; l += n;
    }
    return true;
}
static void tint_of(int *to, const uint8_t *c, int base) { for (int k = 0; k < 3; k++) to[k] = c[k] * 256 / base; }
static int picture_is = -1;
static void picture_load(int k)
{
    if (k == picture_is || !parts_read(PICTURES_AT + k, raw, sizeof raw)) return; picture_is = k; DC_FlushRange(raw, 8192);
    while (GFX_STATUS & (1 << 27)); swiWaitForVBlank(); vramSetBankA(VRAM_A_LCD); dmaCopy(raw, (char *)VRAM_A + ((TEX_DECAL & 0xffff) << 3), 8192); vramSetBankA(VRAM_A_TEXTURE_SLOT0);
}

static void dress(int v, const ride_t *l, const uint8_t *paint, bool floor)
{
    worn = *l; floor_too = floor; body_n = body_poly = 0; const int kit = l->kit % 3, c = l->carbon, back = CAR_OPEN[v].back, all = c & CARBON_KIT ? WITH_CARBON : 0, rear_lid = back == 0;
    tint_of(tone[M_PAINT], paint, 230); tint_of(tone[M_STRIPE], PAINT[l->decal_col & 15].c, 230); memcpy(tone[M_PICTURE], tone[M_STRIPE], sizeof tone[0]); for (int k = 0; k < 3; k++) { tone[M_PARTS][k] = 256; tone[M_WINDOW][k] = TINT[l->tint & 7].c[k] * 256 / TINT[0].c[k]; tone[M_LAMPS][k] = LAMP[l->head_col & 7].c[k] * 256 / 255; }
    two = l->finish == 1 || l->finish == 2; const int r = paint[0], g = paint[1], b = paint[2], p2[2][3] = { { 255 - (255 - r) * 2 / 5, 255 - (255 - g) * 2 / 5, 255 - (255 - b) / 3 }, { (b * 3 + 160) / 4, (r * 3 + 60) / 4, (g * 3 + 200) / 4 } }; if (two) for (int k = 0; k < 3; k++) paint2[k] = p2[l->finish - 1][k] * 256 / 230; striped = l->decal == 1;
    #define FITS(what) (CAR_FITS[v] >> FIT_##what & 1)
    const int style = kit ? (kit - 1) * 5 + l->style % 5 : -1, front = l->front ? l->front - 2 : style, rear = l->rear ? l->rear - 2 : style, skirt = l->skirt ? l->skirt - 2 : style; uint32_t skip = 0, carbon = 0;
    if (rear >= 0) skip |= BIT(TAG_EXHAUST);
    if (kit == 2 && FITS(FLARE)) skip |= BIT(TAG_UNDER);
    if (l->wing) skip |= BIT(TAG_WING);
    const bool hood = l->hood && FITS(HOOD), fenders = kit == 2 && !(c & CARBON_KIT); if (hood) skip |= BIT(TAG_HOOD); if (l->mirror) skip |= BIT(TAG_MIRROR); if (l->head || l->head_col) skip |= BIT(TAG_HEAD); if (l->tail) skip |= BIT(TAG_TAIL); if (l->exhaust) skip |= BIT(TAG_EXHAUST);
    if (c & CARBON_HOOD && !hood) carbon |= BIT(TAG_HOOD);
    if (c & CARBON_TRUNK && rear_lid) carbon |= BIT(TAG_TRUNK);
    bolt(v, PIECE_NEAR, 0, skip, carbon);
    if (front >= 0) bolt(v, PIECE_FRONT + front, all, 0, 0);
    if (rear >= 0) bolt(v, PIECE_REAR + rear, all, 0, 0);
    if (skirt >= 0) bolt(v, PIECE_SKIRT + skirt, all, 0, 0);
    if (kit == 2) bolt(v, PIECE_FLARE + l->style % 5, all, 0, 0);
    if (l->wing) bolt(v, PIECE_WING + l->wing - 1, c & CARBON_WING ? WITH_CARBON : 0, 0, 0);
    if (hood) bolt(v, PIECE_HOOD + l->hood, c & CARBON_HOOD ? WITH_CARBON : 0, 0, 0);
    if (l->scoop) bolt(v, PIECE_SCOOP, c & CARBON_SCOOP ? WITH_CARBON : 0, 0, 0);
    if ((l->trunk || (c & CARBON_TRUNK && back == 1)) && back) bolt(v, PIECE_TRUNK, c & CARBON_TRUNK ? WITH_CARBON : 0, 0, 0);
    if (l->head || l->head_col) bolt(v, PIECE_HEAD + (l->head ? l->head - 1 : 0), 0, 0, 0);
    if (l->roof) bolt(v, PIECE_ROOF + l->roof - 1, c & CARBON_SCOOP ? WITH_CARBON : 0, 0, 0);
    if (l->mirror) bolt(v, PIECE_MIRROR + l->mirror - 1, c & CARBON_MIRROR ? WITH_CARBON : 0, 0, 0);
    for (int k = 0; k < 3; k++) tone[M_LAMPS][k] = 256;
    if (l->tail) bolt(v, PIECE_TAIL + l->tail - 1, 0, 0, 0);
    if (l->exhaust || rear >= 0) bolt(v, PIECE_EXHAUST + l->exhaust, 0, 0, 0);
    if (l->visor) bolt(v, PIECE_VISOR + l->visor - 1, 0, 0, 0);
    /* carbon fibre stays to be seen: no decal goes over it */
    const uint32_t bare = (c & CARBON_HOOD || hood ? BIT(TAG_HOOD) : 0) | (c & CARBON_TRUNK ? BIT(TAG_TRUNK) : 0);
    if (l->decal >= DECAL_PICTURE) {
        picture_load((l->decal - DECAL_PICTURE) % (PARTS_ALL - PICTURES_AT)); bolt(v, PIECE_GRAPHIC, DECAL, bare | (kit == 2 ? BIT(TAG_UNDER) : 0), 0); if (fenders) bolt(v, PIECE_GRAPHIC + 1 + l->style % 5, DECAL, 0, 0); if (hood && !(c & CARBON_HOOD)) bolt(v, PIECE_GRAPHIC + 5 + l->hood, DECAL, 0, 0);
    } else if (l->decal) { bolt(v, PIECE_DECAL + l->decal - 1, DECAL, bare, 0); if (l->decal > 1 && fenders) bolt(v, PIECE_DECAL + 3 + l->style % 5 * 2 + l->decal - 2, DECAL, 0, 0); }
    body[0] = body_n; DC_FlushRange(body, (body_n + 1) * 4); if (floor) { mirrored[0] = body_n; DC_FlushRange(mirrored, (body_n + 1) * 4); }
    /* a wheel, of which there are four */
    wheel_list[0] = 0; if (parts_read(RIMS_AT + (l->rim ? (l->rim - 1) & 7 : 8), raw, sizeof raw) && raw[0] == 1 && raw[2] + 1 < 700) { int t[3]; tint_of(t, RIM[l->rims % 6].c, 255); blend(wheel_list + 1, raw + 3, raw[2], t, NULL, false); wheel_list[0] = raw[2]; DC_FlushRange(wheel_list, sizeof wheel_list); }
}

/* ---- what is for sale */
typedef struct { const char *name; uint8_t v; int price; short rep; } opt_t;       /* v: what goes into the save */
enum { SEE_ALL, SEE_FRONT, SEE_REAR, SEE_SIDE, SEE_WHEEL, SEE_HOOD, SEE_ROOF, SEE_HEAD, SEE_TAIL, SEE_GLASS, SEE_NEON, SEE_MIRROR, SEE_WING, SEE_EXHAUST, SEE_DECAL };
typedef struct { const char *name, *line; uint8_t field, see; const opt_t *opt; const shade_t *shade; int n, price, rep; uint8_t bit, fit; } row_t;        /* named choices, or colours, which all cost the same but the first. bit: one bit of the field. fit: for vehicles that have this FIT_..., plus 1 */
#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
#define OPT(o) .opt = o, .n = COUNT(o)
#define SHADES(o, p, r) .shade = o, .n = COUNT(o), .price = p, .rep = r
/* The kits: the tier and the style in one number, tier * 8 + style. The first of either tier is the one there always was */
static const opt_t KITS[] = { { "STOCK", 0, 0, 0 }, { "STREET 1: APEX", 8, 1400, 0 }, { "STREET 2: NOMAD", 9, 1500, 0 }, { "STREET 3: CLUBMAN", 10, 1700, 10 }, { "STREET 4: RAZOR", 11, 2000, 25 }, { "STREET 5: VAPOR", 12, 2300, 45 },
    { "WIDE 1: TITAN", 16, 5200, 80 }, { "WIDE 2: SHOGUN", 17, 5600, 100 }, { "WIDE 3: LEVIATHAN", 18, 6200, 130 }, { "WIDE 4: HYDRA", 19, 6900, 170 }, { "WIDE 5: OVERLORD", 20, 7800, 220 } };
#define TEN_STYLES(p) { "AS THE KIT", 0, 0, 0 }, { "FACTORY", 1, 0, 0 }, { "APEX", 2, p, 0 }, { "NOMAD", 3, p, 0 }, { "CLUBMAN", 4, p, 10 }, { "RAZOR", 5, (p) * 5 / 4, 25 }, { "VAPOR", 6, (p) * 5 / 4, 45 }, { "TITAN", 7, (p) * 2, 80 }, { "SHOGUN", 8, (p) * 2, 100 }, { "LEVIATHAN", 9, (p) * 9 / 4, 130 }, { "HYDRA", 10, (p) * 5 / 2, 170 }, { "OVERLORD", 11, (p) * 11 / 4, 220 }
static const opt_t BUMPERS[] = { TEN_STYLES(600) }, SKIRTS[] = { TEN_STYLES(400) };
static const opt_t WINGS[] = { { "NONE", 0, 0, 0 }, { "LIP", 1, 500, 0 }, { "DUCKTAIL", 3, 650, 0 }, { "ROOF SPOILER", 8, 700, 0 }, { "STREET WING", 4, 950, 10 }, { "SHARK FINS", 9, 1200, 25 }, { "GT WING", 2, 1800, 40 }, { "DRAG WING", 5, 2200, 70 }, { "DOUBLE DECK", 6, 2900, 110 }, { "GT PRO", 7, 3800, 180 } };
static const opt_t TYRES[] = { { "STOCK", 0, 0, 0 }, { "WIDE", 1, 900, 0 }, { "SUPER WIDE", 2, 2600, 60 } };
static const opt_t EFFECTS[] = { { "GLOSS", 0, 0, 0 }, { "PEARL", 1, 1600, 30 }, { "COLOUR SHIFT", 2, 4200, 100 } }, DECALS[] = { { "NONE", 0, 0, 0 }, { "RACING STRIPES", 1, 400, 0 }, { "SIDE FLASH", 2, 700, 10 }, { "TWO TONE", 3, 900, 20 },
    /* pictures, in the order of DECAL_FILE in src/render.c */
    { "SCALLOPS", 19, 900, 0 }, { "HOT ROD FLAMES", 4, 1200, 0 }, { "GHOST FLAMES", 5, 1300, 15 }, { "LIGHTNING", 6, 1200, 0 }, { "THUNDERSTORM", 7, 1400, 20 }, { "TRIBAL", 8, 1200, 0 }, { "TRIBAL BLADES", 9, 1400, 25 }, { "CLAW MARKS", 10, 1100, 10 },
    { "TIGER", 11, 1300, 30 }, { "SPLATTER", 12, 1000, 0 }, { "CHECKERED FLAG", 13, 1200, 15 }, { "SHATTERED", 14, 1500, 40 }, { "CAMO", 15, 1300, 30 }, { "CIRCUIT BOARD", 16, 1600, 50 }, { "STARS", 17, 1000, 0 }, { "BREAKERS", 18, 1500, 40 }, { "HALFTONE", 20, 1400, 35 } };
static const opt_t STEREOS[] = { { "NONE", 0, 0, 0 }, { "SPEAKERS", 1, 600, 0 }, { "SUBWOOFER", 2, 1700, 20 }, { "SHOW SYSTEM", 3, 4500, 90 } }, VISORS[] = { { "NONE", 0, 0, 0 }, { "DARK", 1, 180, 0 }, { "SMOKED", 2, 180, 0 } };
static const opt_t SUNROOFS[] = { { "NONE", 0, 0, 0 }, { "SUNROOF", 4, 800, 0 }, { "PANORAMA", 5, 1700, 30 }, { "OPEN TOP", 6, 1300, 15 } }, ROOF_SCOOPS[] = { { "NONE", 0, 0, 0 }, { "RALLY", 1, 650, 0 }, { "LOW", 2, 650, 0 }, { "TWIN", 3, 1100, 40 } };
static const opt_t HOODS[] = { { "FACTORY", 0, 0, 0 }, { "VENTED", 1, 700, 0 }, { "COWL", 2, 900, 0 }, { "POWER BULGE", 3, 950, 10 }, { "RAM AIR", 4, 1300, 25 }, { "EXTRACTOR", 5, 1700, 50 }, { "SHAKER", 6, 2400, 90 } };
static const opt_t ONOFF_[] = { { "NONE", 0, 0, 0 }, { "FITTED", 1, 700, 0 } }, MIRRORS[] = { { "FACTORY", 0, 0, 0 }, { "SPORT", 1, 250, 0 }, { "RACING", 2, 350, 0 }, { "CAMERA", 3, 900, 50 } };
#define CARBON(name, p, r) static const opt_t name[] = { { "PAINTED", 0, 0, 0 }, { "CARBON FIBRE", 1, p, r } }
CARBON(C_HOOD, 1200, 20); CARBON(C_TRUNK, 1000, 20); CARBON(C_WING, 900, 30); CARBON(C_SMALL, 400, 10); CARBON(C_KIT, 4800, 150);
static const opt_t RIMS[] = { { "FACTORY", 0, 0, 0 }, { "MONSOON", 1, 700, 0 }, { "TURBINE", 2, 750, 0 }, { "HALO", 3, 850, 5 }, { "CLEAVER", 4, 950, 15 }, { "LATTICE", 5, 1200, 30 }, { "SOLID DISH", 6, 1400, 50 }, { "RAZORWIRE", 7, 1900, 80 }, { "MONARCH", 8, 2600, 130 } };
static const opt_t PIPES[] = { { "FACTORY", 0, 0, 0 }, { "BIG BORE", 1, 300, 0 }, { "TWIN", 2, 400, 0 }, { "TRIPLE", 3, 650, 15 }, { "CENTRE", 4, 700, 25 }, { "SIDE PIPES", 5, 1100, 50 } };
static const opt_t HEADS[] = { { "FACTORY", 0, 0, 0 }, { "TWIN ROUND", 1, 450, 0 }, { "PROJECTOR", 2, 700, 10 }, { "BLADE", 3, 950, 30 }, { "HALO RINGS", 4, 1500, 70 } }, TAILS[] = { { "FACTORY", 0, 0, 0 }, { "ROUND", 1, 400, 0 }, { "CLEAR", 2, 550, 10 }, { "LED BAR", 3, 900, 30 }, { "SEGMENTS", 4, 1300, 70 } };
static const opt_t HYDROS[] = { { "NONE", 0, 0, 0 }, { "BASIC", 1, 2500, 40 }, { "INTERMEDIATE", 2, 6500, 160 }, { "ADVANCED", 3, 14000, 400 } };
#define FOR(what) .fit = FIT_##what + 1
static const row_t BODY[] = {
    { "BODY KIT", "THE WHOLE LOOK IN ONE GO", F(kit), SEE_ALL, OPT(KITS) },
    { "FRONT BUMPER", "OR MIX STYLES AS YOU LIKE", F(front), SEE_FRONT, OPT(BUMPERS) },
    { "REAR BUMPER", "OR MIX STYLES AS YOU LIKE", F(rear), SEE_REAR, OPT(BUMPERS) },
    { "SIDE SKIRTS", "OR MIX STYLES AS YOU LIKE", F(skirt), SEE_SIDE, OPT(SKIRTS) },
    { "SPOILER", "FOR THE LOOK OF IT", F(wing), SEE_WING, OPT(WINGS) },
    { "TYRE WIDTH", "WIDER GRIPS A LITTLE MORE", F(wide), SEE_WHEEL, OPT(TYRES) },
}, CHROMA[] = {
    { "PAINT", "SIXTEEN COLOURS", F(paint), SEE_ALL, SHADES(PAINT, 250, 0) },
    { "EFFECT", "PAINT THAT CATCHES LIGHT", F(finish), SEE_ALL, OPT(EFFECTS) },
    { "DECAL", "CUT TO FIT YOUR VEHICLE", F(decal), SEE_DECAL, OPT(DECALS) },
    { "DECAL COLOUR", "", F(decal_col), SEE_DECAL, SHADES(PAINT, 100, 0) },
    { "RIM COLOUR", "WHEELS IN ANOTHER COLOUR", F(rims), SEE_WHEEL, SHADES(RIM, 450, 0) },
}, AUDIO[] = {
    { "WINDOW TINT", "GLASS IN ANOTHER COLOUR", F(tint), SEE_GLASS, SHADES(TINT, 350, 0) },
    { "WINDOW VISORS", "KEEP THE WIND AND RAIN OUT", F(visor), SEE_GLASS, OPT(VISORS) },
    { "SUNROOF", "INSTEAD OF A ROOF SCOOP", F(roof), SEE_ROOF, OPT(SUNROOFS) },
    { "NEON", "LIGHTS THE ROAD UNDER YOU", F(neon), SEE_NEON, SHADES(NEON, 1500, 25) },
    { "STEREO", "D-PAD UP: ON AND OFF", F(stereo), SEE_ALL, OPT(STEREOS) },
}, WEAVES[] = {
    { "HOOD", "VENTS, BULGES AND SCOOPS", F(hood), SEE_HOOD, OPT(HOODS), FOR(HOOD) },
    { "BOLT-ON SCOOP", "BIG AIR FOR A BIG ENGINE", F(scoop), SEE_HOOD, OPT(ONOFF_) },
    { "ROOF SCOOP", "INSTEAD OF A SUNROOF", F(roof), SEE_ROOF, OPT(ROOF_SCOOPS) },
    { "SIDE MIRRORS", "OBJECTS ARE FURTHER BEHIND", F(mirror), SEE_MIRROR, OPT(MIRRORS) },
    { "HOOD SKIN", "LIGHT, AND IT LOOKS IT", F(carbon), SEE_HOOD, OPT(C_HOOD), .bit = CARBON_HOOD, FOR(HOOD) },
    { "TRUNK SKIN", "A PICKUP GETS A BED COVER", F(carbon), SEE_TAIL, OPT(C_TRUNK), .bit = CARBON_TRUNK, FOR(TRUNK) },
    { "SPOILER SKIN", "FOR THE ONE YOU HAVE FITTED", F(carbon), SEE_WING, OPT(C_WING), .bit = CARBON_WING },
    { "SCOOP SKIN", "FOR THOSE ON HOOD AND ROOF", F(carbon), SEE_ROOF, OPT(C_SMALL), .bit = CARBON_SCOOP },
    { "MIRROR SKIN", "FOR THE ONES YOU HAVE FITTED", F(carbon), SEE_MIRROR, OPT(C_SMALL), .bit = CARBON_MIRROR },
    { "KIT SKIN", "BUMPERS, SKIRTS AND FLARES", F(carbon), SEE_ALL, OPT(C_KIT), .bit = CARBON_KIT },
}, WHEELS[] = {
    { "RIMS", "EIGHT DESIGNS", F(rim), SEE_WHEEL, OPT(RIMS) },
    { "RIM COLOUR", "WHEELS IN ANOTHER COLOUR", F(rims), SEE_WHEEL, SHADES(RIM, 450, 0) },
    { "TYRE WIDTH", "WIDER GRIPS A LITTLE MORE", F(wide), SEE_WHEEL, OPT(TYRES) },
    { "EXHAUST TIPS", "LOUD TO LOOK AT", F(exhaust), SEE_EXHAUST, OPT(PIPES) },
}, LIGHTS[] = {
    { "HEADLIGHTS", "FOUR DESIGNS", F(head), SEE_HEAD, OPT(HEADS) },
    { "HEADLIGHT COLOUR", "COLOURS THE ROAD AHEAD", F(head_col), SEE_HEAD, SHADES(LAMP, 500, 0) },
    { "TAIL LIGHTS", "THE PART RIVALS SEE MOST", F(tail), SEE_TAIL, OPT(TAILS) },
}, HYDRO[] = {
    { "HYDRAULICS", "PARKED: HOLD R, D-PAD, L HOPS", F(hydro), SEE_ALL, OPT(HYDROS) },
};
static const struct { const row_t *r; int n; } ROWS[SHOPS] = { [PAINT_SHOP] = { CHROMA, COUNT(CHROMA) }, [WIDEBODY] = { BODY, COUNT(BODY) }, [BASSLINE] = { AUDIO, COUNT(AUDIO) }, [BLACKWEAVE] = { WEAVES, COUNT(WEAVES) }, [DEEP_DISH] = { WHEELS, COUNT(WHEELS) }, [HIGH_BEAM] = { LIGHTS, COUNT(LIGHTS) }, [LOW_SOCIETY] = { HYDRO, 1 } };
static int price_of(const row_t *w, int o) { return w->shade ? o ? w->price : 0 : w->opt[o].price; }
static int rep_of(const row_t *w, int o) { return w->shade ? o ? w->rep : 0 : w->opt[o].rep; }
static const char *name_of(const row_t *w, int o) { return w->shade ? w->shade[o].name : w->opt[o].name; }
static bool fits(const row_t *w, int v) { return !w->fit || CAR_FITS[v] >> (w->fit - 1) & 1; }
static int have(const ride_t *r, const row_t *w)
{
    const uint8_t f = ((const uint8_t *)r)[w->field]; const int v = w->bit ? (f & w->bit) != 0 : w->field == F(kit) ? f % 3 * 8 + (f ? r->style % 5 : 0) : f;
    if (w->shade) return v % w->n;
    for (int o = 0; o < w->n; o++) if (w->opt[o].v == v) return o;
    return 0;
}
static void fit(ride_t *r, int veh, const row_t *w, int o)
{
    uint8_t *f = (uint8_t *)r + w->field; const int v = w->shade ? o : w->opt[o].v;
    if (w->bit) { *f = v ? *f | w->bit : *f & ~w->bit; if (w->bit == CARBON_TRUNK && CAR_OPEN[veh].back == 2) r->trunk = v; }
    else if (w->field == F(kit)) { r->kit = v >> 3; r->style = v & 7; }
    else *f = v;
}
typedef struct { float turn, dist, up, at[3]; } sight_t;     /* round the vehicle from its nose, how far from what it looks at, how much higher; that, in halves and lengths of the vehicle: left, up in metres, forward */
static const sight_t SIGHT[] = {
    [SEE_DECAL] = { .85f, 7.4f, 2.1f, { 0, .62f, .12f } }, [SEE_ALL] = { .55f, 8.2f, 1.9f, { 0, .72f, 0 } }, [SEE_FRONT] = { .5f, 4.6f, .7f, { 0, .42f, .95f } }, [SEE_REAR] = { 2.65f, 4.8f, .75f, { 0, .48f, -.95f } }, [SEE_SIDE] = { 1.2f, 7.4f, .9f, { .6f, .45f, 0 } },
    [SEE_WHEEL] = { 1.05f, 3.2f, .30f, { 1, .34f, .62f } }, [SEE_HOOD] = { .4f, 4.4f, 1.8f, { 0, .85f, .55f } }, [SEE_ROOF] = { .6f, 5.0f, 2.2f, { 0, 1.25f, 0 } }, [SEE_HEAD] = { .42f, 3.2f, .35f, { .25f, .55f, .97f } },
    [SEE_TAIL] = { 2.75f, 3.5f, .75f, { 0, .75f, -.95f } }, [SEE_GLASS] = { 1.0f, 5.6f, .7f, { .5f, .95f, -.05f } }, [SEE_NEON] = { .9f, 8.0f, 1.6f, { 0, .25f, 0 } }, [SEE_MIRROR] = { .75f, 2.8f, .45f, { .9f, 1.0f, .3f } },
    [SEE_WING] = { 2.45f, 5.2f, 1.15f, { 0, 1.0f, -.85f } }, [SEE_EXHAUST] = { 2.75f, 3.3f, .35f, { 0, .28f, -.97f } } };

/* ---- hydraulics, as in src/lowride.c: front left, front right, rear left, rear right, in metres above the usual height */
static float hyd[4], hyd_v[4], hyd_air, hyd_fall;
static const float HIGH[4] = { 0, .17f, .23f, .33f }, LOW_[4] = { 0, -.08f, -.10f, -.12f }, QUICK[4] = { 8, 5, 8, 12 };
static void hydro(int level, bool on, float x, float y, bool hop, float dt)
{
    float want[4] = { 0 }; if (on && level) {
        for (int i = 0; i < 4; i++) { const float t = level == 1 ? y : (i < 2 ? y : -y) + (i & 1 ? x : -x); want[i] = t > 0 ? fminf(t, level == 3 ? 1.15f : 1) * HIGH[level] : -fmaxf(t, -1) * LOW_[level]; }
        if (hop && level < 3) for (int i = 0; i < 4; i++) want[i] = HIGH[level]; else if (hop && hyd_air <= 0) { hyd_fall = 1.9f; hyd_air = .001f; for (int i = 0; i < 4; i++) hyd_v[i] += 1.4f; }
    }
    const float w = QUICK[level], bounce = level == 3 ? .45f : level == 2 ? .7f : 1; const int n = dt / .012f + 1; const float h = dt / n;
    for (int k = 0; k < n; k++) { for (int i = 0; i < 4; i++) { hyd_v[i] += ((want[i] - hyd[i]) * w * w - 2 * bounce * w * hyd_v[i]) * h; hyd[i] += hyd_v[i] * h; } if (hyd_air > 0 || hyd_fall > 0) { hyd_fall -= 9.8f * h; hyd_air += hyd_fall * h; if (hyd_air <= 0) { hyd_air = hyd_fall = 0; for (int i = 0; i < 4; i++) hyd_v[i] -= 1.1f; } } }
}
static void hydro_show(int level, float time, float dt)
{
    const float t = fmodf(time, 8); float x = 0, y = 0; bool hop = false;
    if (level == 1) y = sinf(time * 1.6f) > 0 ? 1 : -1; else if (t < 1.5f) y = 1; else if (t < 3) y = -1; else if (t < 4.2f) x = 1; else if (t < 5.4f) x = -1; else if (level == 3) { if (t < 6.4f) x = y = .7f; else hop = true; } else hop = t < 7;
    hydro(level, level > 0, x, y, hop, dt);
}
#define HYD_LIFT ((hyd[0] + hyd[1] + hyd[2] + hyd[3]) * .25f)
#define HYD_PITCH (-(hyd[0] + hyd[1] - hyd[2] - hyd[3]) * .5f / 2.6f)
#define HYD_ROLL ((hyd[0] + hyd[2] - hyd[1] - hyd[3]) * .5f / 1.6f)
