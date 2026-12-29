/* The sound bank matches the list in sound.h: as many sounds, in the same order (the loops say which is which), whole,
   and small enough for the console. */
#include "assets.h"
#include "check.h"
#include "sound.h"

enum { BLOCK_SIZE = 16, MEMORY = 2 << 20 }; /* of ADPCM; bytes of sound memory */
enum { FLAG_LAST = 1, FLAG_REPEAT = 2 };    /* second byte of a block; a sound that stops has a 4 too */

typedef struct {
    unsigned offset, size, milliseconds, unused;
} BankEntry;

typedef struct {
    unsigned count, unused[3];
    BankEntry entries[];
} Bank;

static int is_loop(int sound)
{
    return sound >= SND_CROWD && sound <= SND_CHAMPION_B;
}

static void check_sound(int sound, const BankEntry *entry, unsigned bankSize)
{
    CHECK(entry->size && entry->size % BLOCK_SIZE == 0, "sound %d: %u bytes", sound, entry->size);
    CHECK(entry->offset >= sizeof(Bank) + SOUNDS * sizeof(BankEntry) && entry->offset + entry->size <= bankSize,
          "sound %d is outside the bank", sound);
    CHECK(entry->milliseconds > 0, "sound %d lasts nothing", sound);
    if (failures) return;

    const unsigned char *block = asset_sounds + entry->offset, *end = block + entry->size;
    while (block < end && !(block[1] & FLAG_LAST))
        block += BLOCK_SIZE;
    CHECK(block < end, "sound %d has no end", sound);
    if (failures) return;
    CHECK((block[1] == (FLAG_LAST | FLAG_REPEAT)) == is_loop(sound), "sound %d %s", sound,
          is_loop(sound) ? "should repeat" : "should not repeat");
}

int main(void)
{
    const Bank *bank  = (const Bank *)asset_sounds;
    unsigned bankSize = asset_sounds_end - asset_sounds, used = 0;
    CHECK(bank->count == SOUNDS, "%u sounds in the bank, %d in sound.h", bank->count, SOUNDS);
    for (unsigned i = 0; !failures && i < bank->count; i++) {
        check_sound(i, &bank->entries[i], bankSize);
        used += bank->entries[i].size;
        printf("%u:%u ", i, bank->entries[i].milliseconds);
    }
    printf("\n%u sounds, %u KB of %d\n", bank->count, used >> 10, MEMORY >> 10);
    CHECK(used <= MEMORY, "the sounds do not fit in the console");
    return finish_checks("sound");
}
