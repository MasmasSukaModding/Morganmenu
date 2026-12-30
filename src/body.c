// Menu "Body Arthur": ukuran badan (eksperimen)
#include <stdio.h>
#include "natives.h"
#include "offsets.h"
#include "ui.h"

#define HASH_SET_CHAR_EXPRESSION 0x5653AB26C82938CFULL
#define HASH_UPDATE_PED_VARIATION 0xCC8CA3E88256E58FULL
#define HASH_SET_PED_SCALE 0x25ACFC650B65C538ULL

#ifndef BODY_HOST_TEST
extern int32_t kQueryProt(void *addr, void **start, void **end, int *prot)
    __asm__("sceKernelQueryMemoryProtection");
#endif

// cari "mov rcx,hash" lalu "lea rdx,[rip+disp]" (cara yang sama dengan offsets.h)
static uint64_t scan_handler(const uint8_t *p, const uint8_t *end, uint64_t hash) {
    for (; p + 32 <= end; p++) {
        if (p[0] != 0x48 || p[1] != 0xB9 || memcmp(p + 2, &hash, 8)) continue;
        for (const uint8_t *q = p + 10; q < p + 24; q++) {
            if (q[0] == 0x48 && q[1] == 0x8D && q[2] == 0x15) {
                int32_t d;
                memcpy(&d, q + 3, 4);
                return (uint64_t)(uintptr_t)(q + 7 + d);
            }
        }
    }
    return 0;
}

static uint64_t s_expr, s_update, s_scale;   // offset relatif terhadap g_base

static uint64_t find_native(uint64_t hash) {
    void *start = 0, *end = 0;
    int prot = 0;
    if (kQueryProt((void *)(uintptr_t)(g_base + OFF_PLAYER_PED_ID), &start, &end, &prot) != 0) return 0;
    if (!(prot & 1)) return 0;   // memori kode tidak bisa dibaca
    uint64_t h = scan_handler(start, end, hash);
    if (h < (uint64_t)(uintptr_t)start || h >= (uint64_t)(uintptr_t)end) return 0;
    return h - g_base;
}

static const char *const NAMES[] = {"Leher", "Bahu", "Dada", "Lengan atas", "Lengan bawah",
                                    "Pinggang", "Pinggul", "Paha", "Betis"};
static const int IDS[] = {36277, 50039, 27779, 46032, 8420, 50460, 49787, 64834, 42067};
#define PARTS 9
static int s_val[PARTS];          // -20..30 berarti -2.0..3.0
static int s_height = 100;        // persen

static uint64_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

static void apply(void) {
    if (!s_expr) s_expr = find_native(HASH_SET_CHAR_EXPRESSION);
    if (!s_update) s_update = find_native(HASH_UPDATE_PED_VARIATION);
    if (!s_scale) s_scale = find_native(HASH_SET_PED_SCALE);
    uint64_t ped = nat_call(g_base, OFF_PLAYER_PED_ID, 0, 0);
    if (s_scale) {
        uint64_t a[2] = {ped, fbits(s_height / 100.0f)};
        nat_call(g_base, s_scale, a, 2);
    }
    if (!s_expr || !s_update) { ui_notify("Native expression tidak ketemu"); return; }
    for (int i = 0; i < PARTS; i++) {
        uint64_t a[3] = {ped, (uint64_t)IDS[i], fbits(s_val[i] / 10.0f)};
        nat_call(g_base, s_expr, a, 3);
    }
    uint64_t u[6] = {ped, 0, 1, 1, 1, 0};
    nat_call(g_base, s_update, u, 6);
    ui_notify("Ukuran badan diterapkan");
}

static void reset(void) {
    for (int i = 0; i < PARTS; i++) s_val[i] = 0;
    s_height = 100;
    apply();
}

void body_page(void) {
    ui_title("Body Arthur");
    for (int i = 0; i < PARTS; i++) ui_scroll_int(NAMES[i], &s_val[i], -20, 30, 5);
    ui_scroll_int("Seluruh badan %", &s_height, 50, 200, 10);
    ui_action("Terapkan", apply);
    ui_action("Reset", reset);
}

// ---- menu Animasi ----
#define HASH_START_SCENARIO 0x524B54361229154FULL
#define HASH_CLEAR_TASKS    0xE1EF3C1216AFF2CDULL
static uint64_t s_start, s_clear;

static uint32_t joaat(const char *t) {
    uint32_t h = 0;
    for (; *t; t++) {
        char c = (*t >= 'A' && *t <= 'Z') ? *t + 32 : *t;
        h += (uint8_t)c; h += h << 10; h ^= h >> 6;
    }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}

static void play(const char *name) {
    if (!s_start) s_start = find_native(HASH_START_SCENARIO);
    if (!s_start) { ui_notify("Native animasi tidak ketemu"); return; }
    uint64_t a[7] = {nat_call(g_base, OFF_PLAYER_PED_ID, 0, 0), joaat(name),
                     (uint32_t)-1, 1, 0, fbits(-1.0f), 0};
    nat_call(g_base, s_start, a, 7);
}

static void stop(void) {
    if (!s_clear) s_clear = find_native(HASH_CLEAR_TASKS);
    if (!s_clear) { ui_notify("Native stop tidak ketemu"); return; }
    uint64_t a[1] = {nat_call(g_base, OFF_PLAYER_PED_ID, 0, 0)};
    nat_call(g_base, s_clear, a, 1);
}

#define ANIM(fn, name) static void fn(void) { play(name); }
ANIM(a1, "WORLD_HUMAN_SMOKE")
ANIM(a2, "WORLD_HUMAN_SMOKE_CIGAR")
ANIM(a3, "WORLD_HUMAN_DRINKING")
ANIM(a4, "WORLD_HUMAN_LEAN_BACK_WALL")
ANIM(a5, "WORLD_HUMAN_SIT_GROUND")
ANIM(a6, "WORLD_HUMAN_SLEEP_GROUND_ARM")
ANIM(a7, "WORLD_HUMAN_WRITE_NOTEBOOK")

void anim_page(void) {
    ui_title("Animasi");
    ui_action("Stop animasi", stop);
    ui_action("Merokok", a1);
    ui_action("Cerutu", a2);
    ui_action("Minum", a3);
    ui_action("Sandar tembok", a4);
    ui_action("Duduk di tanah", a5);
    ui_action("Tidur di tanah", a6);
    ui_action("Menulis jurnal", a7);
}

// ---- Satchel Editor (WIP, belum dites) ----
#define HASH_INV_GET_GUID 0x886DFD3E185C8A89ULL
#define HASH_INV_ADD      0xCB5D11F9508A928DULL
#define SLOT_NONE         0xA1212100u
#define SLOT_SATCHEL      1084182731u
#define REASON_DEFAULT    0x2CD419DCu
static uint64_t s_guid, s_add;
static int s_qty = 1;

static void give_item(const char *name) {
    if (!s_guid) s_guid = find_native(HASH_INV_GET_GUID);
    if (!s_add) s_add = find_native(HASH_INV_ADD);
    if (!s_guid || !s_add) { ui_notify("Native inventory tidak ketemu"); return; }
    uint64_t empty[4] = {0}, chr[4] = {0}, out[4] = {0};
    uint64_t g[5] = {1, (uint64_t)(uintptr_t)empty, joaat("CHARACTER"), SLOT_NONE,
                     (uint64_t)(uintptr_t)chr};
    nat_call(g_base, s_guid, g, 5);
    uint64_t a[7] = {1, (uint64_t)(uintptr_t)out, (uint64_t)(uintptr_t)chr, joaat(name),
                     SLOT_SATCHEL, (uint64_t)s_qty, REASON_DEFAULT};
    ui_notify((nat_call(g_base, s_add, a, 7) & 0xFF) ? "Item ditambahkan" : "Gagal menambah item");
}

#define ITEM(fn, id) static void fn(void) { give_item("CONSUMABLE_HERB_" id); }
ITEM(h1, "COMMON_BULRUSH")
ITEM(h2, "OLEANDER_SAGE")
ITEM(h3, "DESERT_SAGE")
ITEM(h4, "RED_SAGE")
ITEM(h5, "GINSENG")
ITEM(h6, "YARROW")
ITEM(h7, "OREGANO")
ITEM(h8, "WILD_MINT")
ITEM(h9, "CREEPING_THYME")
ITEM(h10, "ENGLISH_MACE")
ITEM(h11, "PRAIRIE_POPPY")

void satchel_page(void) {
    ui_title("Satchel Editor (WIP)");
    ui_scroll_int("Jumlah", &s_qty, 1, 10, 1);
    ui_action("Common Bulrush", h1);
    ui_action("Oleander Sage", h2);
    ui_action("Desert Sage", h3);
    ui_action("Red Sage", h4);
    ui_action("Ginseng", h5);
    ui_action("Yarrow", h6);
    ui_action("Oregano", h7);
    ui_action("Wild Mint", h8);
    ui_action("Creeping Thyme", h9);
    ui_action("English Mace", h10);
    ui_action("Prairie Poppy", h11);
}
