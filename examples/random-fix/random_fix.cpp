// random fix: SHIFT + DROP on a dbox drum sound randomises its 24 sounds, and on any sound it draws among the effects
// of the installed packs too.
//
// 1. The dbox sounds.
//
// The firmware's random job (0x8d4e9724) draws eight engine values into the sound's `knobs`. A synth sound keeps
// its engine there, but a dbox sound keeps one row of eight values per key in `dbox_data`: what the job draws is
// dropped, and only the envelope, the effect and the LFO change.
//
// The job looks up `lfo_active` once in every run, after it has read the sound and seeded its generator. The pack
// takes that one call: on a dbox sound it fills the 24 rows with the firmware's own random engine value, within
// the firmware's own limits for dbox, then answers the lookup. The rest of the job checks, applies and saves the
// sound as it always does. Any other sound goes straight through. Background worker's thread.

// The job seeds the firmware's generator from a table whose seeds follow one another in the generator's own sequence.
// Two randoms in a row could so reach the same numbers, and give the same values again. In the same call, on every
// sound, the pack mixes the seed's number into the generator. A step back still gives the sound of before.
//
// 2. The effects of the packs.
//
// The job draws one of the unit's own effects only. Once the sound is on its slot's record, the job flags the slot and
// the key thread applies the sound. The pack takes the two calls that flag (a synth sound, a drum sound): there it
// draws among the unit's effects and the packs', each with the same chance, and the values with the firmware's own
// random. It takes the two calls that end an apply too: there, on the key thread, it picks the drawn effect as the
// unit's own list does, so that the base starts it, shows its page and saves it with the sound.
//
// A layer (an effect that lies over the sound's own) is never drawn, and a sound that wears one keeps it. Without
// effects of packs, nothing of this part acts.

#include "build_r6e_card.h"

struct Json;                                                              // a value of the firmware's JSON library
typedef Json* (*LookupFn)(Json* object, const char* name);
typedef Json* (*ElementFn)(Json* array, int index);
typedef const char* (*TextFn)(Json* value);
typedef void (*FromIntFn)(void* value, int number);
typedef void* (*AssignFn)(Json* to, void* from);
typedef void (*DropFn)(void* value);
typedef int (*IntFn)(Json* value);
typedef void (*FlagFn)(unsigned slot);
typedef void (*EndFn)();
typedef void (*PickFn)(unsigned record, unsigned id);
typedef void (*WordsFn)(unsigned record, const unsigned* words);
typedef void (*OnFn)(unsigned target, unsigned on);
typedef int (*RandomFn)(int engine, int knob, int bias);

#define JSON_LOOKUP   ((LookupFn)0x8c085e84u)
#define JSON_ELEMENT  ((ElementFn)0x8c085c54u)
#define JSON_TEXT     ((TextFn)0x8c084748u)
#define JSON_FROM_INT ((FromIntFn)0x8c083b1cu)
#define JSON_ASSIGN   ((AssignFn)0x8c0845b8u)
#define JSON_DROP     ((DropFn)0x8c0844e0u)
#define RANDOM_ENGINE ((RandomFn)0x8d5122c4u)

#define JSON_INT      ((IntFn)0x8c084840u)
#define JSON_BOOL     ((IntFn)0x8c084b94u)
#define RANDOM_EFFECT ((RandomFn)0x8d51233cu)
#define FLAG_DRUM     ((FlagFn)0x8c0b1e30u)
#define FLAG_SYNTH    ((FlagFn)0x8c0b1e4cu)
#define APPLY_END     ((EndFn)0x8d504134u)
#define PICK_EFFECT   ((PickFn)0x8d4f398cu)                                // the base stands at its entry
#define RECORD_WORDS  ((WordsFn)0x8d4f3b9cu)
#define RECORD_ON     ((OnFn)0x8d4f3c24u)
#define SYNTH_ON      ((OnFn)0x8d504320u)
#define DRUM_ON       ((OnFn)0x8d5042f0u)
#define WORD(address) (*(volatile unsigned*)(address))

enum : unsigned {
    SEED = 0x11b01ee0u,                                                   // the firmware's random generator
    SEED_NUMBER = 0x8401e558u,                                            // the job's seed in its table, 0 to 199
    SYNTH_RECORDS = 0x080235dcu, DRUM_RECORDS = 0x0802377cu, RECORD_BYTES = 52,
    SYNTH_WORDS = 0x119036e0u, DRUM_WORDS = 0x119039e0u,                  // a slot's eight effect values, 32 bytes a slot
    SYNTH_TYPES = 0x11904794u, DRUM_TYPES = 0x119047b4u,                  // a slot's effect
};

enum { DBOX = 10, KEYS = 24, VALUES = 8 };

static bool is_dbox(const char* type) {
    return type && type[0] == 'd' && type[1] == 'b' && type[2] == 'o' && type[3] == 'x' && type[4] == 0;
}

extern "C" Json* random_fix_lookup(Json* sound, const char* name) asm("random_fix_lookup");

Json* random_fix_lookup(Json* sound, const char* name) {
    unsigned mixed = WORD(SEED) ^ (WORD(SEED_NUMBER) + 1u) * 0x9e3779b1u;
    mixed ^= mixed >> 16;
    mixed *= 0x045d9f3bu;
    WORD(SEED) = mixed ^ mixed >> 16;
    if (is_dbox(JSON_TEXT(JSON_LOOKUP(sound, "type")))) {
        Json* rows = JSON_LOOKUP(sound, "dbox_data");
        for (int key = 0; key < KEYS; ++key) {
            Json* row = JSON_ELEMENT(rows, key);
            for (int i = 0; i < VALUES; ++i) {
                int drawn[8];                                             // room for one JSON value
                JSON_FROM_INT(drawn, (short)RANDOM_ENGINE(DBOX, i, 0));
                JSON_ASSIGN(JSON_ELEMENT(row, i), drawn);
                JSON_DROP(drawn);
            }
        }
    }
    return JSON_LOOKUP(sound, name);
}

// ---------------------------------------------------------------- the effects of the packs

extern "C" const Op1fCard op1f_card_random_fix OP1F_NAMED("op1f_card_random_fix");

// The unit's own effects the job draws from, and their numbers in the unit's list, by the firmware's type.
enum { STOCK_DRAWN = 10, STOCK_TYPES = 11, KNOBS = 4, WORDS = 8, SLOTS = 8 };
static const unsigned char STOCK_ID[STOCK_TYPES] = {5, 3, 4, 7, 8, 11, 10, 9, 12, 13, 14};

static const Op1fRackEntry* rack;                                         // the packs' effects, read once by the frame function
static volatile unsigned rack_count;

// What a random drew, from the worker's thread to the key thread's.
static struct {
    volatile unsigned armed;                                              // written last
    unsigned place;                                                       // 0 to 7 a synth sound, 8 to 15 a drum sound
    unsigned id;                                                          // the pack's effect, 0 for the unit's own
    unsigned on;
    unsigned count;
    unsigned value[KNOBS];                                                // the pack's effect's values, as the unit keeps a knob
    unsigned short drawn[KNOBS];                                          // the job's own values: they tell its sound from any other
} hand;

static inline int is_layer(const Op1fRackEntry* e) { return (e->effect->head.flags & OP1F_EFFECT_LAYER) != 0; }

extern "C" void random_fix_frame(const Op1fFrame* now) OP1F_NAMED("random_fix_frame");
extern "C" void random_fix_frame(const Op1fFrame*) {
    if (rack) return;
    unsigned n = 0;
    const Op1fRackEntry* list = op1f_rack_list(&op1f_card_random_fix, &n);
    if (list == 0) return;
    rack = list;
    rack_count = n;
}

// The next number of the firmware's generator, 0 to below - 1.
static unsigned draw(unsigned below) {
    unsigned next = WORD(SEED) * 0x0019660du + 0x3c6ef35fu;
    WORD(SEED) = next;
    return ((next >> 16) * below) >> 16;
}

static void drawn(unsigned place, Json* sound) {
    hand.armed = 0;
    unsigned n = rack_count, packs = 0;
    for (unsigned i = 0; i < n; ++i)
        if (!is_layer(&rack[i])) ++packs;
    if (packs == 0) return;
    hand.place = place;
    hand.id = 0;
    hand.on = JSON_BOOL(JSON_LOOKUP(sound, "fx_active")) != 0;
    Json* values = JSON_LOOKUP(sound, "fx_params");
    for (int i = 0; i < KNOBS; ++i) hand.drawn[i] = (unsigned short)JSON_INT(JSON_ELEMENT(values, i));
    unsigned at = draw(packs + STOCK_DRAWN);
    for (unsigned i = 0; i < n && at < packs; ++i) {
        const Op1fRackEntry* e = &rack[i];
        if (is_layer(e)) continue;
        if (at-- != 0) continue;
        hand.id = e->id;
        hand.count = e->effect->count;
        for (unsigned k = 0; k < hand.count && k < (unsigned)KNOBS; ++k)
            hand.value[k] = (unsigned)RANDOM_EFFECT((int)e->rides, (int)k, 0) << 16;
        break;
    }
    hand.armed = 1;
}

// In the place of the job's two calls that flag its slot, from the stubs (random_fix.s): the slot, the job's sound.
extern "C" void random_fix_synth_do(unsigned slot, Json* sound) OP1F_NAMED("random_fix_synth_do");
extern "C" void random_fix_synth_do(unsigned slot, Json* sound) {
    if (slot < (unsigned)SLOTS) drawn(slot, sound);
    FLAG_SYNTH(slot);
}

extern "C" void random_fix_drum_do(unsigned slot, Json* sound) OP1F_NAMED("random_fix_drum_do");
extern "C" void random_fix_drum_do(unsigned slot, Json* sound) {
    if (slot < (unsigned)SLOTS) drawn((unsigned)SLOTS + slot, sound);
    FLAG_DRUM(slot);
}

// The key thread, once a sound was applied on the slot of the synth (host 0) or the drum (host 1).
static void applied(unsigned host) {
    if (!hand.armed || hand.place >> 3 != host) return;
    unsigned slot = hand.place & 7u;
    unsigned live = (host ? DRUM_WORDS : SYNTH_WORDS) + 32u * slot;
    for (int i = 0; i < KNOBS; ++i)
        if ((unsigned short)(WORD(live + 4u * i) >> 16) != hand.drawn[i]) return;   // another sound than the job's
    hand.armed = 0;
    unsigned id = hand.id, rides = op1f_rack_at(&op1f_card_random_fix, hand.place);
    for (unsigned i = 0; i < rack_count; ++i)
        if (rack[i].id == rides && is_layer(&rack[i])) return;                      // the sound wears a layer: left as it is
    if (id == 0) {
        if (rides == 0) return;                                                     // one of the unit's own, as the job left it
        unsigned type = WORD((host ? DRUM_TYPES : SYNTH_TYPES) + 4u * slot);
        if (type >= (unsigned)STOCK_TYPES) return;
        id = STOCK_ID[type];                                                        // picked, so that the pack's effect goes
    }
    unsigned words[WORDS];
    for (int i = 0; i < WORDS; ++i) words[i] = WORD(live + 4u * i);
    unsigned record = (host ? DRUM_RECORDS : SYNTH_RECORDS) + (unsigned)RECORD_BYTES * slot;
    PICK_EFFECT(record, id);
    if (hand.id != 0) {
        for (int i = 0; i < WORDS; ++i) words[i] = WORD(live + 4u * i);
        for (unsigned i = 0; i < hand.count && i < (unsigned)KNOBS; ++i) words[i] = hand.value[i];
    }
    for (int i = 0; i < WORDS; ++i) WORD(live + 4u * i) = words[i];
    RECORD_WORDS(record, words);
    RECORD_ON(record, hand.on);                                                     // the base writes 0 for a pack's effect
    (host ? DRUM_ON : SYNTH_ON)(slot, hand.on);
}

extern "C" void random_fix_synth_applied() OP1F_NAMED("random_fix_synth_applied");
extern "C" void random_fix_synth_applied() {
    APPLY_END();
    applied(0);
}

extern "C" void random_fix_drum_applied() OP1F_NAMED("random_fix_drum_applied");
extern "C" void random_fix_drum_applied() {
    APPLY_END();
    applied(1);
}
