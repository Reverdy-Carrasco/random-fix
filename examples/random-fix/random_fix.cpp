// random fix: SHIFT + DROP on a dbox drum sound randomises its 24 sounds.
//
// The firmware's random job (0x8d4e9724) draws eight engine values into the sound's `knobs`. A synth sound keeps
// its engine there, but a dbox sound keeps one row of eight values per key in `dbox_data`: what the job draws is
// dropped, and only the envelope, the effect and the LFO change.
//
// The job looks up `lfo_active` once in every run, after it has read the sound and seeded its generator. The pack
// takes that one call: on a dbox sound it fills the 24 rows with the firmware's own random engine value, within
// the firmware's own limits for dbox, then answers the lookup. The rest of the job checks, applies and saves the
// sound as it always does. Any other sound goes straight through. Background worker's thread.

struct Json;                                                              // a value of the firmware's JSON library
typedef Json* (*LookupFn)(Json* object, const char* name);
typedef Json* (*ElementFn)(Json* array, int index);
typedef const char* (*TextFn)(Json* value);
typedef void (*FromIntFn)(void* value, int number);
typedef void* (*AssignFn)(Json* to, void* from);
typedef void (*DropFn)(void* value);
typedef int (*RandomFn)(int engine, int knob, int bias);

#define JSON_LOOKUP   ((LookupFn)0x8c085e84u)
#define JSON_ELEMENT  ((ElementFn)0x8c085c54u)
#define JSON_TEXT     ((TextFn)0x8c084748u)
#define JSON_FROM_INT ((FromIntFn)0x8c083b1cu)
#define JSON_ASSIGN   ((AssignFn)0x8c0845b8u)
#define JSON_DROP     ((DropFn)0x8c0844e0u)
#define RANDOM_ENGINE ((RandomFn)0x8d5122c4u)

enum { DBOX = 10, KEYS = 24, VALUES = 8 };

static bool is_dbox(const char* type) {
    return type && type[0] == 'd' && type[1] == 'b' && type[2] == 'o' && type[3] == 'x' && type[4] == 0;
}

extern "C" Json* random_fix_lookup(Json* sound, const char* name) asm("random_fix_lookup");

Json* random_fix_lookup(Json* sound, const char* name) {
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
