// Adapted from morerokk/MHGURecomp d072853 runtime/net/hitsync.c.
// MHXX 1.5.1, opt-in on both ends, native link only. Original investigation
// references in comments are GU. Damage checks are retained, no auto-kicks.
// Multiplayer: melee and bow/bowgun hits count as the hunter who made them saw them ([Multiplayer] LagCompensation).
//
// In the original game every game checks every hunter's hits against its own copy of the monster, but only the game that
// runs the monster (its owner) applies them: a client's swing, or the arrow its copy fires on the owner's game, counts only
// if that copy also connects. Here the hunter's own game reports each weapon hit it saw, and the owner applies the report
// and ignores what its copy of that hunter does (a copy's arrows still fly and show their sparks there). Each hit is counted
// once: the owner drops its copy's hit in full, and a report travels the reliable link (ldn_send_aux). A shot that
// hits several times (Rapid's arrows, Pierce) reports each hit. Only direct weapon hits and bow / bowgun shells on large
// monsters: kinsects, phials, gunlance shells, thrown items, cannons and Palicoes stay as they are.
//
// A hit doesn't touch the monster's HP. It adds to per-update fields of the status block (*(monster + 0x1428)), all of
// them in one place:
//   +0x3a0 u16 flags         +0x444 u8 hit this update
//   +0x484 u8 reaction kind, +0x485 u8, +0x486 s16 direction, +0x4e4 u8 attacker slot, +0x4f0 vec4 where: the strongest
//                            hit of the update (by the table behind 0x267254)
//   +0x488 s16 x38           part damage (8), its per-special copies, statuses, KO (+0x4d2)
//   +0x4d8 s16 x4            more statuses, mount    +0x4e0 u32 flags    +0x4e5 u8 who mounted    +0x4e6, +0x4e7 u8
// and the monster's update (0x297ddc, a no-op unless this game runs the monster) turns them into HP, part damage, KO.
// 0x37260c clears them at the start of the next collision update. So the report is the change a hit made to these
// fields, and the owner adds it just before 0x297ddc, where the game's own code then does everything else (flinches,
// breaks, KOs). Aggro is separate: 0x29dd40 is recorded, and called on the owner. The list of attack numbers that have
// hit (+0x448: one hit per number and swing) isn't part of a report and isn't undone on the owner.
//
// The messages reach everyone in the hub, also those in another quest; an owner applies a report only from a slot
// that has a hunter in its own quest (in_quest), so another quest's hits never land on this quest's monster.
//
// Mixed versions: no change to the link protocol. A game that has this on says so (Hello, to all, every second and when
// it changes); an owner ignores its copy of a hunter, and applies that hunter's reports, only while it hears that
// hunter's Hello and has this on itself. A game without this drops the unknown messages (the F_AUX handlers check their
// magic number), and its hits work as they always did, in either role. Shots are reported as their own message
// (M_SHOT) and announced by a flag at the end of the Hello, so a build that only knows melee reports drops them and
// goes on counting its copy's shots; and an owner counts its copy's shots from a hunter whose Hello doesn't have the flag.
//
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../config.h"
#include "../hle.h"
#include "net.h"
#include <stdatomic.h>
#define FN_HIT        0x36df60u   // (hit system, attack, target, ...): one attack against one target, on every game
#define FN_EN_APPLY   0x296d08u   // (monster): this update's hits into its HP, parts, KO, on the owner
#define FN_AGGRO      0x29cb50u   // (monster, kind 0 = hunter, slot, damage, [sp] flag): the monster's aggro
#define FN_RANK       0x266178u   // (-, reaction kind): its rank: a stronger hit replaces a weaker one's reaction
#define G_SPLAYER     0x1aa6fa8u  // sPlayer *: +0x1c the 4 player slots
#define G_MEMBER      0x1aadcf8u  // +0x30: the local player's slot
#define EN_INFO       0x1428u     // monster: status block pointer
#define EN_REACT      0x142cu     // monster: f32 and bytes the hit sets, read by its update (reset after 0x297ddc)
#define EN_REACT_SIZE 8u
#define EN_RUNS       0x7420u     // monster: u8, this game runs it
#define INFO_ID       0x1b6u      // u16 network id: large monsters below 10000
#define INFO_HP       0x370u
#define ZAKO_FIRST    10000u
#define AT_TYPE       0x3au       // attack: u8. 8, 9, 0x45: shots
#define AT_OWNER      0xcu        // attack: its player (AT_VIA 0), or the object that made it (a shell)
#define AT_VIA        0x10u       // attack: u8, 0: the weapon itself; else made by something the player threw or fired
#define AT_KIND       0x6du       // attack: u8, 1: a hunter's
#define AT_NO_PLAYER  0x6eu       // attack: u8, 0: AT_SHOOTER is valid
#define AT_SHOOTER    0x70u       // attack: its player (with AT_VIA other than 0)
#define KIND_HUNTER   1u

// Vtables of the bow and bowgun shells (uShellPlw10_*, uShellPlw04_*; w04 serves both bowguns). The game's other shells
// (gunlance, kinsect, phials, ...) have their own classes and stay as they are.
static const uint32_t SHOT_VT[] = {0x1983740u, 0x19838d8u, 0x19826f0u, 0x1982888u, 0x1982a20u};

#define P_FIRST       0x484u      // the per-update fields: +0x484 .. +0x4ff
#define P_SIZE        0x7cu
#define P(o)          ((o) - P_FIRST)
#define P_PARTS       0x488u      // s16 x38
#define N_PARTS       38
#define P_MORE        0x4d8u      // s16 x4
#define N_MORE        4
#define P_FLAGS       0x4e0u
#define P_KIND        0x484u
#define P_DIR         0x486u
#define P_SLOT        0x4e4u
#define P_MOUNT       0x4e5u
#define P_F6          0x4e6u
#define P_F7          0x4e7u
#define P_POS         0x4f0u
#define I_FLAGS       0x3a0u
#define I_HIT         0x444u

#define MAGIC         DUO_HIT_MAGIC        // aux message (emsync.c's claims are 0xE5, hpscale.c's settings 0xE6)
enum { M_HELLO, M_REPORT, M_SHOT };
#define HELLO_NS      1000000000ull
#define HELLO_STALE   3500000000ull
#define HELLO_SHOTS   1u          // Hello's caps: this hunter reports its shots
#define QUEUE         128
#define QUEUE_STALE   3000000000ull
#define MAX_ADD       16000       // a part's damage or the like from one hit: more is a damaged or hostile message


typedef struct {
    uint8_t magic, kind, slot, on, caps, reserved[3];
    uint32_t quest;
} Hello;
_Static_assert(sizeof(Hello) == DUO_HIT_HELLO_SIZE, "unexpected hello size");
static _Atomic uint32_t current_quest;
static _Atomic int our_slot = -1;

typedef struct {
    uint8_t magic, kind, slot, has_kind;
    uint16_t id, seq;
    int16_t parts[N_PARTS], more[N_MORE];
    uint32_t flags, react_f;
    uint16_t info_flags;
    uint8_t react_kind, react_b, mount, f6, f7, react_b0;
    int16_t dir;
    uint8_t react_b1, att;
    int32_t aggro, aggro_flag;
    float pos[4];
    uint32_t quest;
} Report;

static _Atomic uint64_t g_hello[4];
static _Atomic uint8_t g_caps[4];
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { Report r; uint64_t at; } g_q[QUEUE];
static volatile int g_nq;
static uint16_t g_seq;

// What the hit being run does with aggro: 1 add it up for the report, 2 drop it (the owner's copy of a reporting hunter).
static __thread int t_aggro;
static __thread int t_aggro_sum, t_aggro_flag;

static struct { uint32_t sent, sent_dmg, applied, applied_dmg, copy, copy_dmg; } g_st[4];
static bool g_log;

static bool sane(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }
static bool installed;
static bool active(void) { return installed && (ldn_net_up() && !ldn_crossplay()); }
static void hs_send(const void *m, uint32_t len) { ldn_send_aux(m, len); }

static _Atomic uint8_t g_distrust[4];  // Excess damage: this quest, that hunter's reports aren't used
static bool reports(int slot, uint64_t now) { return g_hello[slot] && now - g_hello[slot] < HELLO_STALE && !g_distrust[slot]; }
static bool reports_shots(int slot, uint64_t now) { return reports(slot, now) && (g_caps[slot] & HELLO_SHOTS); }

// A bow or bowgun shell's attack, from a hunter: fills *player with that hunter.
static bool shot_of(uint32_t at, uint32_t *player) {
    if (LD8(at + AT_NO_PLAYER)) return false;
    uint32_t shell = LD32(at + AT_OWNER);
    if (!sane(shell)) return false;
    uint32_t vt = LD32(shell);
    for (unsigned i = 0; i < sizeof SHOT_VT / sizeof SHOT_VT[0]; i++)
        if (vt == SHOT_VT[i]) { *player = LD32(at + AT_SHOOTER); return true; }
    return false;
}

static int local_slot(void) {
    uint32_t mem = LD32(G_MEMBER);
    int s = sane(mem) ? (int)LD32(mem + 0x30) : -1;
    return s >= 0 && s < 4 ? s : -1;
}

// That slot has a hunter in this game's quest. The messages go to the whole hub and a hunter keeps its hub slot in
// any quest, so a report can come from a hunter in another quest, about that quest's monster with the same network id
// (0 for the first large one of any quest): sPlayer's slots hold only this quest's hunters.
static bool in_quest(int slot) {
    uint32_t sp = LD32(G_SPLAYER);
    return sane(sp) && slot >= 0 && slot < 4 && sane(LD32(sp + 0x1c + 4u * (uint32_t)slot));
}

static int slot_of(uint32_t player) {
    uint32_t sp = LD32(G_SPLAYER);
    if (!sane(sp) || !sane(player)) return -1;
    for (int i = 0; i < 4; i++)
        if (LD32(sp + 0x1c + 4u * (uint32_t)i) == player) return i;
    return -1;
}

static bool large(uint32_t en, uint32_t *info) {
    if (!sane(en)) return false;
    uint32_t in = LD32(en + EN_INFO);
    if (!sane(in)) return false;
    *info = in;
    return LD16(in + INFO_ID) < ZAKO_FIRST;
}
#define PAIR_NS       1500000000ull
#define PAIR_MIN      20
#define PAIR_RATIO_X10 13         // 1.3
#define PAIR_HIGH_X4  3           // 3/4
typedef struct { uint64_t at; uint16_t id; int part, dmg; } PHit;
#define PQ 24
static struct { PHit rep[PQ], copy[PQ]; int nrep, ncopy, pairs, high; int64_t rep_dmg, copy_dmg; } g_pair[4];
#define G_SQUEST 0x1aac1c0u
static uint32_t quest_no(void) {
    uint32_t q = LD32(G_SQUEST);
    if (!sane(q)) return 0;
    uint32_t qd = LD32(q + 0xa4);
    return sane(qd) ? LD32(qd + 8) : 0;
}

static uint32_t g_slot_pl[4];
static void trust_sync(int slot, uint32_t pl) {
    static uint32_t quest;
    uint32_t current = quest_no();
    if (current != quest) {
        memset(g_pair, 0, sizeof g_pair);
        memset(g_slot_pl, 0, sizeof g_slot_pl);
        for (int i = 0; i < 4; ++i) g_distrust[i] = 0;
        quest = current;
    }
    if (slot >= 0 && slot < 4 && g_slot_pl[slot] != pl) {
        g_slot_pl[slot] = pl;
        g_distrust[slot] = 0;
        memset(&g_pair[slot], 0, sizeof g_pair[slot]);
    }
}
// -- damage: a report against its copy's hit
static void pair_drop_old(PHit *q, int *n, uint64_t now) {
    int k = 0;
    for (int i = 0; i < *n; i++)
        if (now - q[i].at <= PAIR_NS) q[k++] = q[i];
    *n = k;
}

// (parts: the damage to each of the monster's 8 parts; a hit does it to one)
static void pair_add(int slot, bool report, uint16_t id, const int16_t *parts) {
    int dmg = 0, part = 0;
    for (int i = 0; i < 8; i++) {
        dmg += parts[i];
        if (parts[i] > parts[part]) part = i;
    }
    if (slot < 0 || slot > 3 || g_distrust[slot]) return;
    uint64_t now = plat_now_ns();
    typeof(g_pair[0]) *p = &g_pair[slot];
    pair_drop_old(p->rep, &p->nrep, now), pair_drop_old(p->copy, &p->ncopy, now);
    PHit *other = report ? p->copy : p->rep, *mine = report ? p->rep : p->copy;
    int *nother = report ? &p->ncopy : &p->nrep, *nmine = report ? &p->nrep : &p->ncopy;
    for (int i = 0; i < *nother; i++) {
        if (other[i].id != id) continue;
        int r = report ? dmg : other[i].dmg, cp = report ? other[i].dmg : dmg, opart = other[i].part;
        memmove(&other[i], &other[i + 1], sizeof *other * (size_t)(*nother - i - 1));
        (*nother)--;
        if (part != opart) {
            if (g_log) LOG("[hitsync] slot %d: report %d paired with its copy's %d, on another part (%d, %d): not compared\n", slot, r, cp,
                           report ? part : opart, report ? opart : part);
            return;
        }
        p->pairs++, p->rep_dmg += r, p->copy_dmg += cp;
        p->high += r * 10 > cp * PAIR_RATIO_X10;
        if (g_log) LOG("[hitsync] slot %d: report %d paired with its copy's %d, part %d (%d pairs: %lld against %lld, %d too high)\n", slot, r,
                       cp, part, p->pairs, (long long)p->rep_dmg, (long long)p->copy_dmg, p->high);
        if (p->pairs >= PAIR_MIN && p->rep_dmg * 10 > p->copy_dmg * PAIR_RATIO_X10 && p->high * 4 >= p->pairs * PAIR_HIGH_X4)
            g_distrust[slot] = 1;
        return;
    }
    if (*nmine == PQ) memmove(mine, mine + 1, sizeof *mine * (PQ - 1)), (*nmine)--;
    mine[(*nmine)++] = (PHit){now, id, part, dmg};
}

typedef struct { uint8_t p[P_SIZE], react[EN_REACT_SIZE], hit; uint16_t info_flags; } Snap;

static void snap_take(Snap *s, uint32_t en, uint32_t info) {
    memcpy(s->p, G2H(info + P_FIRST), P_SIZE);
    memcpy(s->react, G2H(en + EN_REACT), EN_REACT_SIZE);
    s->hit = LD8(info + I_HIT);
    s->info_flags = LD16(info + I_FLAGS);
}

static void snap_restore(const Snap *s, uint32_t en, uint32_t info) {
    memcpy(G2H(info + P_FIRST), s->p, P_SIZE);
    memcpy(G2H(en + EN_REACT), s->react, EN_REACT_SIZE);
    ST8(info + I_HIT, s->hit);
    ST16(info + I_FLAGS, s->info_flags);
}

static int16_t at16(const uint8_t *p, uint32_t o) { int16_t v; memcpy(&v, p + P(o), 2); return v; }

static int damage_of(const int16_t *parts) {
    int d = 0;
    for (int i = 0; i < 8; i++) d += parts[i];
    return d;
}
// The change this hit made (s: the fields before it), to the other games.
static void report_send(const Snap *s, uint32_t en, uint32_t info, int slot, bool shot) {
    const uint8_t *now = G2H(info + P_FIRST);
    Report r;
    memset(&r, 0, sizeof r);
    r.magic = MAGIC, r.kind = shot ? M_SHOT : M_REPORT, r.slot = (uint8_t)slot;
    r.quest = current_quest;
    if (!r.quest) return;
    r.id = LD16(info + INFO_ID), r.seq = ++g_seq;
    bool any = t_aggro_sum != 0;
    for (int i = 0; i < N_PARTS; i++) {
        r.parts[i] = (int16_t)(at16(now, P_PARTS + 2u * (uint32_t)i) - at16(s->p, P_PARTS + 2u * (uint32_t)i));
        any |= r.parts[i] != 0;
    }
    for (int i = 0; i < N_MORE; i++) {
        r.more[i] = (int16_t)(at16(now, P_MORE + 2u * (uint32_t)i) - at16(s->p, P_MORE + 2u * (uint32_t)i));
        any |= r.more[i] != 0;
    }
    uint32_t f0, f1;
    memcpy(&f0, s->p + P(P_FLAGS), 4), memcpy(&f1, now + P(P_FLAGS), 4);
    r.flags = f1 & ~f0;
    r.info_flags = LD16(info + I_FLAGS) & (uint16_t)~s->info_flags;
    r.mount = now[P(P_MOUNT)] != s->p[P(P_MOUNT)] ? now[P(P_MOUNT)] : 0xff;
    r.f6 = now[P(P_F6)] & (uint8_t)~s->p[P(P_F6)];
    r.f7 = now[P(P_F7)] & (uint8_t)~s->p[P(P_F7)];
    any |= r.flags || r.info_flags || r.mount != 0xff || r.f6 || r.f7;
    if (memcmp(now, s->p, 4) || memcmp(now + P(P_POS), s->p + P(P_POS), 16) || now[P(P_SLOT)] != s->p[P(P_SLOT)]) {  // (this hit's reaction won)
        r.has_kind = 1;
        r.react_kind = now[P(P_KIND)], r.react_b = now[P(P_KIND) + 1];
        memcpy(&r.dir, now + P(P_DIR), 2);
        r.att = now[P(P_SLOT)];
        memcpy(r.pos, now + P(P_POS), 16);
        any = true;
    }
    if (memcmp(G2H(en + EN_REACT), s->react, EN_REACT_SIZE)) {
        r.has_kind |= 2;
        memcpy(&r.react_f, G2H(en + EN_REACT), 4);
        r.react_b0 = LD8(en + EN_REACT + 4), r.react_b1 = LD8(en + EN_REACT + 5);
    }
    r.aggro = t_aggro_sum, r.aggro_flag = t_aggro_flag;
    if (!any) return;
    hs_send(&r, sizeof r);
    int d = damage_of(r.parts);
    __atomic_add_fetch(&g_st[slot].sent, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_st[slot].sent_dmg, (uint32_t)d, __ATOMIC_RELAXED);
    if (g_log) LOG("[hitsync] %s %u sent: monster %u, damage %d, KO %d, aggro %d\n", shot ? "shot" : "report", r.seq, r.id, d, r.parts[(0x4d2 - P_PARTS) / 2], r.aggro);
}
static void hit(Cpu *c) {
    if (!active()) { fnhook_call_original(c, FN_HIT); return; }
    uint32_t at = c->r[1], en = c->r[2], info, player;
    if (LD8(at + AT_KIND) != KIND_HUNTER || !large(en, &info)) { fnhook_call_original(c, FN_HIT); return; }
    bool shot = LD8(at + AT_VIA) != 0;
    if (shot) {
        if (!shot_of(at, &player)) { fnhook_call_original(c, FN_HIT); return; }
    } else {
        uint8_t type = LD8(at + AT_TYPE);
        if (type == 8 || type == 9 || type == 0x45) { fnhook_call_original(c, FN_HIT); return; }
        player = LD32(at + AT_OWNER);
    }
    int slot = slot_of(player), me = local_slot();
    bool owner = LD8(en + EN_RUNS) != 0;
    if (slot < 0 || me < 0) { fnhook_call_original(c, FN_HIT); return; }
    Snap s;
    uint64_t now = plat_now_ns();
    if (owner && slot != me) trust_sync(slot, player);
    if (owner && slot != me && (shot ? reports_shots(slot, now) : reports(slot, now))) {  // our copy of a hunter who reports: its hit doesn't count
        snap_take(&s, en, info);
        t_aggro = 2;
        fnhook_call_original(c, FN_HIT);
        t_aggro = 0;
        int16_t parts[8];
        const uint8_t *now = G2H(info + P_FIRST);
        for (int i = 0; i < 8; i++) parts[i] = (int16_t)(at16(now, P_PARTS + 2u * (uint32_t)i) - at16(s.p, P_PARTS + 2u * (uint32_t)i));
        snap_restore(&s, en, info);
        int d = damage_of(parts);
        __atomic_add_fetch(&g_st[slot].copy, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_st[slot].copy_dmg, (uint32_t)d, __ATOMIC_RELAXED);
        if (g_log) LOG("[hitsync] slot %d's copy %s monster %u: damage %d, ignored\n", slot, shot ? "shot" : "hit", LD16(info + INFO_ID), d);
        pair_add(slot, false, LD16(info + INFO_ID), parts);
        return;
    }
    if (!owner && slot == me) {  // our hunter's hit on a monster someone else runs: to the owner
        snap_take(&s, en, info);
        t_aggro = 1, t_aggro_sum = 0, t_aggro_flag = 0;
        fnhook_call_original(c, FN_HIT);
        t_aggro = 0;
        report_send(&s, en, info, slot, shot);
        return;
    }
    fnhook_call_original(c, FN_HIT);
}

static void aggro(Cpu *c) {
    if (t_aggro && c->r[1] == 0) {
        if (t_aggro == 2) return;  // (r0 isn't read by the hit code)
        t_aggro_sum += (int32_t)c->r[3], t_aggro_flag = (int32_t)LD32(c->r[13]);
    }
    fnhook_call_original(c, FN_AGGRO);
}

static uint32_t rank_of(Cpu *c, uint32_t kind) {
    c->r[1] = kind;
    guest_call(c, FN_RANK);
    return c->r[0];
}

// a + d in an s16 field, held at its ends (up to QUEUE reports can land in one update: a sum must not wrap around)
static void add16(uint32_t a, int d) {
    int v = (int16_t)LD16(a) + d;
    ST16(a, (uint16_t)(int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v));
}

// One report into the fields (on the game's thread, just before 0x297ddc reads them).
static void report_apply(Cpu *c, const Report *r, uint32_t en, uint32_t info) {
    for (int i = 0; i < N_PARTS; i++) add16(info + P_PARTS + 2u * (uint32_t)i, r->parts[i]);
    for (int i = 0; i < N_MORE; i++) add16(info + P_MORE + 2u * (uint32_t)i, r->more[i]);
    ST32(info + P_FLAGS, LD32(info + P_FLAGS) | r->flags);
    ST16(info + I_FLAGS, LD16(info + I_FLAGS) | r->info_flags);
    ST8(info + I_HIT, 1);
    if (r->mount != 0xff && LD8(info + P_MOUNT) == 0xff) ST8(info + P_MOUNT, r->mount);
    ST8(info + P_F6, LD8(info + P_F6) | r->f6);
    ST8(info + P_F7, LD8(info + P_F7) | r->f7);
    if (r->has_kind & 1) {
        uint32_t new_rank = rank_of(c, r->react_kind), cur_rank = rank_of(c, LD8(info + P_KIND));
        if (new_rank >= cur_rank) {
            ST8(info + P_KIND, r->react_kind), ST8(info + P_KIND + 1, r->react_b);
            ST16(info + P_DIR, (uint16_t)r->dir);
            ST8(info + P_SLOT, r->att);
            memcpy(G2H(info + P_POS), r->pos, 16);
        }
    }
    if (r->has_kind & 2) {
        ST32(en + EN_REACT, r->react_f);
        ST8(en + EN_REACT + 4, r->react_b0), ST8(en + EN_REACT + 5, r->react_b1);
    }
    if (r->aggro) {
        uint32_t sp = c->r[13];
        c->r[13] = sp - 8;
        ST32(c->r[13], (uint32_t)r->aggro_flag);
        c->r[0] = en, c->r[1] = 0, c->r[2] = r->slot, c->r[3] = (uint32_t)r->aggro;
        guest_call(c, FN_AGGRO);
        c->r[13] = sp;
    }
}

static void en_apply(Cpu *c) {
    uint32_t en = c->r[0], info;
    if (__atomic_load_n(&g_nq, __ATOMIC_ACQUIRE) && large(en, &info)) {
        uint32_t saved[16];
        memcpy(saved, c->r, sizeof saved);
        float s0 = c->v.f[0];
        uint16_t id = LD16(info + INFO_ID);
        bool owner = LD8(en + EN_RUNS) != 0 && active();
        uint64_t now = plat_now_ns();
        trust_sync(-1, 0);
        static Report take[QUEUE];  // (one game thread runs the monsters)
        int n = 0;
        pthread_mutex_lock(&g_lock);
        int k = 0;
        for (int i = 0; i < g_nq; i++) {
            if (now - g_q[i].at > QUEUE_STALE) continue;  // (its monster never came: another zone, or gone)
            if (g_q[i].r.id == id) {
                if (g_q[i].r.quest != quest_no() || !in_quest(g_q[i].r.slot)) {  // (another quest's hunter: dropped)
                    if (g_log) LOG("[hitsync] report %u from slot %d dropped: not in this quest\n", g_q[i].r.seq, g_q[i].r.slot);
                    continue;
                }
                if (owner && (g_q[i].r.kind == M_SHOT ? reports_shots(g_q[i].r.slot, now) : reports(g_q[i].r.slot, now))) take[n++] = g_q[i].r;
                continue;
            }
            if (k != i) g_q[k] = g_q[i];
            k++;
        }
        __atomic_store_n(&g_nq, k, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_lock);
        for (int i = 0; i < n; i++) {
            report_apply(c, &take[i], en, info);
            int d = damage_of(take[i].parts), s = take[i].slot;
            __atomic_add_fetch(&g_st[s].applied, 1, __ATOMIC_RELAXED);
            __atomic_add_fetch(&g_st[s].applied_dmg, (uint32_t)d, __ATOMIC_RELAXED);
            if (g_log) LOG("[hitsync] report %u from slot %d applied: monster %u, damage %d, HP now %d\n", take[i].seq, s, id, d, (int)LD32(info + INFO_HP));
            pair_add(s, true, id, take[i].parts);
        }
        memcpy(c->r, saved, sizeof saved);
        c->v.f[0] = s0;
    }
    fnhook_call_original(c, FN_EN_APPLY);
}

static void hello_send(int me, bool on) {
    Hello m = {MAGIC, M_HELLO, (uint8_t)me, on, HELLO_SHOTS, {0}, current_quest};
    hs_send(&m, sizeof m);
}

// From the game's input polling (each frame).
void hitsync_tick(void) {
    static uint64_t last;
    if (!installed) return;
    static bool was;
    uint64_t now = plat_now_ns();
    bool on = active();
    int me = (ldn_net_up() && !ldn_crossplay()) ? local_slot() : -1;
    uint32_t quest = me >= 0 ? quest_no() : 0;
    if (quest != current_quest || me != our_slot) {
        pthread_mutex_lock(&g_lock);
        current_quest = quest;
        our_slot = me;
        for (int i = 0; i < 4; ++i) g_hello[i] = 0;
        __atomic_store_n(&g_nq, 0, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_lock);
        was = false;
    }
    if (!quest) return;
    if (me >= 0 && (on != was || (on && now - last >= HELLO_NS))) {
        if (on != was) LOG("[hitsync] lag compensation %s\n", on ? "on" : "off");
        hello_send(me, on);
        last = now, was = on;
    }
}

void hitsync_aux_received(const void *data, uint32_t len) {
    const uint8_t *m = data;
    if (!active() || len < 2 || m[0] != MAGIC) return;
    if (m[1] == M_HELLO && len == sizeof(Hello)) {
        Hello h = {0};
        memcpy(&h, data, len < sizeof h ? len : sizeof h);
        pthread_mutex_lock(&g_lock);
        if (h.quest && h.quest == current_quest && h.on <= 1 && h.slot < 4 && (int)h.slot != our_slot) {
            if (g_log && h.on && !g_hello[h.slot]) LOG("[hitsync] slot %u reports its hits (%s)\n", h.slot, "link");
            g_caps[h.slot] = h.caps, g_hello[h.slot] = h.on ? plat_now_ns() : 0;
        }
        pthread_mutex_unlock(&g_lock);
        return;
    }
    if ((m[1] != M_REPORT && m[1] != M_SHOT) || len != sizeof(Report)) return;
    Report r;
    memcpy(&r, data, sizeof r);
    if (r.has_kind > 3 || r.slot > 3 || r.id >= ZAKO_FIRST || (int)r.slot == our_slot) return;
    for (int i = 0; i < N_PARTS; i++) if (r.parts[i] > MAX_ADD || r.parts[i] < -MAX_ADD) return;
    for (int i = 0; i < N_MORE; i++) if (r.more[i] > MAX_ADD || r.more[i] < -MAX_ADD) return;
    if (r.aggro < 0 || r.aggro > MAX_ADD) return;
    // Who mounted (0x29dbf8, 0x29dc98): the hunter whose hit it was, else 0xff. The game indexes its four player slots
    // with it and calls through what it finds there (0x476748 from 0x2c7318), so no other value may reach it.
    if (r.mount != 0xff && r.mount != r.slot) {
        static int said;
        if (!said++) LOG("[hitsync] slot %u reported a mount by slot %u: dropped (logged once)\n", r.slot, r.mount);
        return;
    }
    // The rest within what the game's own hits write: a reaction kind its rank table has (0x267254: 0..0x4b), the
    // attacker its own hunter (or none), f7 a flag the hit code only ever sets to 1, and finite floats (where the
    // monster turns or is thrown to).
    float react;
    memcpy(&react, &r.react_f, 4);
    bool bad = ((r.has_kind & 1) && (r.react_kind > 0x4b || (r.att != r.slot && r.att != 0xff))) || r.f7 > 1 ||
               ((r.has_kind & 2) && !isfinite(react));
    for (int i = 0; i < 4 && !bad; i++) bad = (r.has_kind & 1) && !isfinite(r.pos[i]);
    if (bad) {
        static int said;
        if (!said++) LOG("[hitsync] slot %u sent a report with values no hit makes: dropped (logged once)\n", r.slot);
        return;
    }
    pthread_mutex_lock(&g_lock);
    if (!r.quest || r.quest != current_quest || !reports(r.slot, plat_now_ns())) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    for (int i = 0; i < g_nq; ++i) {
        if (g_q[i].r.slot == r.slot && g_q[i].r.seq == r.seq) {
            pthread_mutex_unlock(&g_lock);
            return;
        }
    }
    if (g_nq < QUEUE) {
        g_q[g_nq].r = r, g_q[g_nq].at = plat_now_ns();
        __atomic_store_n(&g_nq, g_nq + 1, __ATOMIC_RELEASE);
    } else if (g_log) {
        LOG("[hitsync] queue full: report %u dropped\n", r.seq);
    }
    pthread_mutex_unlock(&g_lock);
}



void hitsync_init(void) {
    if (!g_config.lag_compensation) return;
    if (LD32(FN_HIT) != 0xe92d41f0 || LD32(FN_EN_APPLY) != 0xe92d4ff0 ||
        LD32(FN_AGGRO) != 0xe92d47f0 || LD32(FN_RANK + 4) != 0xe351004b ||
        LD32(0x296d1c) != 0xe3010428 || LD32(0x296d3c) != 0xe3070420 ||
        LD32(0x297098) != 0xe3001488 || LD32(0x297dac) != 0xe5d10444 ||
        LD32(0x36dfc0) != 0xe5d6006d || !dispatch_lookup(FN_RANK)) {
        LOG("[hitsync] incompatible MHXX layout, disabled\n");
        return;
    }
    static const struct { uint32_t fn; HostFn to; const char *name; } hooks[] = {
        {FN_HIT, hit, "hitsync:hit"}, {FN_AGGRO, aggro, "hitsync:aggro"},
        {FN_EN_APPLY, en_apply, "hitsync:apply"},
    };
    for (int i = 0; i < 3; ++i)
        if (!dispatch_lookup(hooks[i].fn) || fnhook_get(hooks[i].fn)) return;
    for (int i = 0; i < 3; ++i)
        if (!fnhook_set(hooks[i].fn, hle_register(hooks[i].name, hooks[i].to))) {
            while (i) fnhook_set(hooks[--i].fn, 0);
            return;
        }
    g_log = getenv("MHGU_LOG_HITSYNC") && atoi(getenv("MHGU_LOG_HITSYNC"));
    installed = true;
}
