/* The saved game on a fake memory card: power cuts at every byte, damaged files, cards that are missing, full, not
   formatted, for the first PlayStation, pulled out or mute. Only uses save.h and the format of the files, which has to
   stay as it is: there are cards with it out there. */
#include "check.h"
#include "crc32.h"
#include "save.h"
#include <libmc.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* ---- the files ---- */

enum { FORMAT_VERSION = 3, VERSION_WITHOUT_TROPHIES = 2 };
static const char FOLDER[]        = "/SOCCERFREAKS";
static const char *const COPIES[] = {"copa0.bin", "copa1.bin"};

/* The data and its CRC follow. */
typedef struct {
    unsigned magic, version, size, serial;
} BlockHeader;

/* ---- the fake card ---- */

enum { MAX_FILES = 8, MAX_FILE_SIZE = 60032, NEVER = -1, NOBODY = -1 };
enum { CARD_NONE, CARD_PS1, CARD_PS2 };
enum { ANSWER_NEW_CARD = -1, ANSWER_UNFORMATTED = -2, ANSWER_FULL = -3, ANSWER_NOT_FOUND = -4 };
enum { ANSWER_UNREADABLE = -8, ANSWER_NO_CARD = -12 };
enum { OPEN_CREATE = 0x200 };

typedef struct {
    unsigned char bytes[MAX_FILE_SIZE];
    char name[32];
    int size;
} CardFile;

typedef struct {
    int kind, isFormatted, freeKb, hasFolder, fileCount, isNew;
    CardFile files[MAX_FILES];
} Card;

/* Shared by all the processes: each time the console is switched on is one. */
typedef struct {
    Card card;
    int keptOld, keptNew;
} Shared;
static Shared *shared;
static Card *card;

static int bytesLeft  = NEVER; /* that can be written until the power goes */
static int unreadable = NOBODY, isMute;
static int pendingSyncs, pendingResult;

/* Every command takes two calls to mcSync, and there can be only one at a time. */
static int answer(int result)
{
    if (pendingSyncs) abort();
    pendingSyncs  = 2;
    pendingResult = bytesLeft == 0 || !card->kind ? ANSWER_NO_CARD : result;
    return 0;
}

int mcSync(int mode, int *command, int *result)
{
    if (!pendingSyncs) return -1;
    if (isMute || --pendingSyncs) return 0;
    *result = pendingResult;
    return 1;
}

int mcInit(int type)
{
    return 0;
}

int mcGetInfo(int port, int slot, int *type, int *freeKb, int *format)
{
    int wasNew  = card->isNew;
    card->isNew = 0;
    *type       = card->kind;
    *freeKb     = card->freeKb;
    if (!wasNew) return answer(0);
    return answer(card->isFormatted ? ANSWER_NEW_CARD : ANSWER_UNFORMATTED);
}

int mcGetDir(int port, int slot, const char *pattern, unsigned mode, int count, sceMcTblGetDir *entries)
{
    if (!card->isFormatted) return answer(ANSWER_UNFORMATTED);
    if (!card->hasFolder) return answer(ANSWER_NOT_FOUND);
    for (int i = 0; i < card->fileCount; i++) {
        strcpy((char *)entries[i].EntryName, card->files[i].name);
        entries[i].FileSizeByte = card->files[i].size;
    }
    return answer(card->fileCount);
}

int mcMkDir(int port, int slot, const char *path)
{
    if (strcmp(path, FOLDER)) abort();
    if (card->hasFolder) return answer(ANSWER_NOT_FOUND);
    card->hasFolder = 1;
    card->freeKb -= 4;
    return answer(0);
}

static int find_file(const char *name)
{
    for (int i = 0; i < card->fileCount; i++) {
        if (!strcmp(card->files[i].name, name)) return i;
    }
    return NOBODY;
}

int mcOpen(int port, int slot, const char *path, int mode)
{
    size_t folder = strlen(FOLDER);
    if (strncmp(path, FOLDER, folder) || path[folder] != '/') abort(); /* other games live there */
    const char *name = path + folder + 1;
    int file         = find_file(name);
    if (file != NOBODY || bytesLeft == 0) return answer(file);
    if (!(mode & OPEN_CREATE)) return answer(ANSWER_NOT_FOUND);
    if (card->fileCount == MAX_FILES) abort();
    file = card->fileCount++;
    strcpy(card->files[file].name, name);
    card->files[file].size = 0;
    return answer(file);
}

int mcClose(int handle)
{
    return answer(0);
}

int mcRead(int handle, void *buffer, int size)
{
    const CardFile *file = &card->files[handle];
    if (unreadable == handle) return answer(ANSWER_UNREADABLE);
    if (size > file->size) size = file->size;
    memcpy(buffer, file->bytes, size);
    return answer(size);
}

static int kilobytes(int size)
{
    return (size + 1023) / 1024;
}

int mcWrite(int handle, const void *buffer, int size)
{
    CardFile *file = &card->files[handle];
    int written    = bytesLeft >= 0 && bytesLeft < size ? bytesLeft : size;
    if (bytesLeft >= 0) bytesLeft -= written;
    if (written > MAX_FILE_SIZE) abort();
    memcpy(file->bytes, buffer, written);
    if (written > file->size) {
        card->freeKb -= kilobytes(written) - kilobytes(file->size);
        file->size = written;
    }
    return answer(card->freeKb < 0 ? ANSWER_FULL : size);
}

/* ---- the console ---- */

/* The game keeps what it knows in memory, so switching the console on is a new process:
   if (power_on()) { ...; power_off(); } */
static int power_on(void)
{
    fflush(stdout);
    pid_t console = fork();
    if (console < 0) exit(2);
    if (!console) {
        failures    = 0;
        card->isNew = 1;
        save_init();
        return 1;
    }
    int status;
    waitpid(console, &status, 0);
    if (WIFEXITED(status))
        failures += WEXITSTATUS(status);
    else
        CHECK(0, "the game crashed (status %x)", status);
    return 0;
}

static void power_off(void)
{
    fflush(stdout);
    _exit(failures < 100 ? failures : 100);
}

static int run(void)
{
    for (int i = 0; i < 300 && fk_save_is_busy(); i++)
        save_update(1 / 60.f);
    return save_update(0);
}

static int load(void)
{
    fk_save_load();
    return run();
}

static int store(const SaveData *data, int overwrite)
{
    return save_store(data, overwrite) ? run() : -1;
}

static int is_same(const SaveData *a, const SaveData *b)
{
    return !memcmp(a, b, sizeof *a);
}

static int is_same_cup(const Cup *a, const Cup *b)
{
    return !memcmp(a, b, sizeof *a);
}

/* Switches on and expects to find exactly that. */
static void expect_saved(const SaveData *data, const char *when)
{
    if (!power_on()) return;
    int state = load();
    CHECK(state == FK_SAVE_LOADED && is_same(save_data(), data), "%s: state %d, or other data", when, state);
    power_off();
}

static void store_and_check(const SaveData *data, int overwrite, const char *when)
{
    if (power_on()) {
        load();
        int state = store(data, overwrite);
        CHECK(state == FK_SAVE_STORED, "%s: storing gives %d", when, state);
        power_off();
    }
    expect_saved(data, when);
}

static void expect_state(int expected, const char *when)
{
    if (!power_on()) return;
    int state = load();
    CHECK(state == expected, "%s: %d instead of %d", when, state, expected);
    power_off();
}

/* ---- the games to save ---- */

static SaveData new_game(int team, unsigned seed)
{
    SaveData data;
    memset(&data, 0, sizeof data);
    data.options = (Options){2, LANG_PT, 5, 4, 3, 0, 0};
    data.flags   = 1;
    cup_start(&data.cup, team, seed);
    return data;
}

/* The same cup, one round later. */
static SaveData next_round(SaveData data)
{
    cup_report(&data.cup, 2, 1, 0, 0);
    return data;
}

static void insert_empty_card(void)
{
    memset(card, 0, sizeof *card);
    card->kind        = CARD_PS2;
    card->isFormatted = 1;
    card->freeKb      = 8000;
}

static CardFile *copy_file(const Card *from, int copy)
{
    int file = find_file(COPIES[copy]);
    if (file == NOBODY) exit(2);
    return (CardFile *)&from->files[file];
}

static BlockHeader *header_of(CardFile *file)
{
    return (BlockHeader *)file->bytes;
}

/* ---- tests ---- */

static void test_first_save(const SaveData *game)
{
    insert_empty_card();
    expect_state(FK_SAVE_EMPTY, "empty card");
    CHECK(!card->hasFolder && !card->fileCount, "loading wrote something");
    store_and_check(game, 0, "first save");
    CHECK(card->fileCount == 4, "%d files: there should be the icon, its description and two copies", card->fileCount);
}

/* From 200 draws, every round. */
static void test_whole_cups(void)
{
    for (int seed = 1; seed <= 200; seed++) {
        SaveData data = new_game(seed % TEAMS_COUNT, seed);
        while (data.cup.round < 3) {
            cup_report(&data.cup, 3, 0, 0, 0);
            store_and_check(&data, 1, "whole cup");
        }
    }
}

/* The power goes at every byte while `next` replaces `saved`: one of the two is there afterwards, whole. */
static void test_power_cuts(const Card *before, const SaveData *saved, const SaveData *next)
{
    *card         = *before;
    int blockSize = copy_file(card, 0)->size;
    for (int cut = 0; cut <= blockSize; cut++) {
        *card = *before;
        if (power_on()) {
            load();
            bytesLeft = cut;
            store(next, 0);
            power_off();
        }
        if (power_on()) {
            int state = load();
            int isOld = is_same(save_data(), saved), isNew = is_same(save_data(), next);
            CHECK(state == FK_SAVE_LOADED && (isOld || isNew), "power cut at byte %d: state %d", cut, state);
            shared->keptOld += isOld;
            shared->keptNew += isNew;
            CHECK(store(next, 0) == FK_SAVE_STORED, "power cut at byte %d: it cannot be saved any more", cut);
            power_off();
        }
        expect_saved(next, "saving after a power cut");
    }
    printf("power cuts: %d keep the old game, %d the new one\n", shared->keptOld, shared->keptNew);
}

/* During the very first save there is nothing to go back to, but no rubbish is loaded and the next try works. */
static void test_power_cuts_in_first_save(const SaveData *game)
{
    for (int cut = 0; cut < 60000; cut += 499) {
        insert_empty_card();
        if (power_on()) {
            load();
            bytesLeft = cut;
            store(game, 0);
            power_off();
        }
        if (power_on()) {
            int state   = load();
            int isWhole = state == FK_SAVE_LOADED && is_same(save_data(), game);
            CHECK(state == FK_SAVE_EMPTY || state == FK_SAVE_DAMAGED || isWhole, "first save cut at byte %d: state %d",
                  cut, state);
            power_off();
        }
        store_and_check(game, 0, "second try of the first save");
    }
}

/* A copy with any wrong bit is not used; the other one is. Only when both are bad is the game lost. */
static void test_damage(const Card *before, const SaveData *older)
{
    *card      = *before;
    int newest = header_of(copy_file(card, 1))->serial > header_of(copy_file(card, 0))->serial;
    int bits   = (sizeof(BlockHeader) + header_of(copy_file(card, 0))->size) * 8;
    for (int bit = 0; bit < bits; bit++) {
        *card = *before;
        copy_file(card, newest)->bytes[bit / 8] ^= 1 << bit % 8;
        expect_saved(older, "one wrong bit");
    }

    *card = *before;
    if (power_on()) {
        unreadable = find_file(COPIES[newest]);
        CHECK(load() == FK_SAVE_LOADED && is_same(save_data(), older), "a copy that cannot be read");
        power_off();
    }

    static const int SHORT_SIZES[] = {100, 0};
    for (int i = 0; i < 2; i++) {
        *card                    = *before;
        copy_file(card, 0)->size = copy_file(card, 1)->size = SHORT_SIZES[i];
        expect_state(FK_SAVE_DAMAGED, "short files");
    }

    *card = *before;
    copy_file(card, 0)->bytes[30] ^= 1;
    copy_file(card, 1)->bytes[40] ^= 1;
    expect_state(FK_SAVE_DAMAGED, "two bad copies");
    store_and_check(older, 0, "saving over two bad copies");
}

/* Rubbish with the right CRC in both copies. What is loaded must be a cup that can be played to the end. */
static void test_impossible_contents(const SaveData *game)
{
    int loaded = 0;
    srand(5);
    if (!power_on()) return;
    for (int i = 0; i < 20000; i++) {
        SaveData data = *game;
        for (int k = 0; k < 1 + i % 3; k++)
            ((unsigned char *)&data)[rand() % sizeof data] = rand();
        insert_empty_card();
        store(&data, 1);
        if (load() != FK_SAVE_LOADED) continue;
        loaded++;
        data = *save_data();
        if (!(data.flags & 1)) continue;
        int mine, rival;
        CHECK(cup_next_match(&data.cup, &mine, &rival) && mine >= 0 && mine < TEAMS_COUNT && rival >= 0 &&
                  rival < TEAMS_COUNT,
              "impossible rival");
        while (data.cup.alive && data.cup.round < 4)
            cup_report(&data.cup, 1, 0, 0, 0);
    }
    printf("rubbish: %d of 20000 accepted, and playable\n", loaded);
    power_off();
}

static void test_useless_cards(const SaveData *game)
{
    static const struct {
        int kind, isFormatted, state;
        const char *name;
    } CARDS[] = {{CARD_NONE, 1, FK_SAVE_NO_CARD, "no card"},
                 {CARD_PS1, 1, FK_SAVE_NO_CARD, "card of the first PlayStation"},
                 {CARD_PS2, 0, FK_SAVE_UNFORMATTED, "card without format"}};
    for (int i = 0; i < 3; i++) {
        insert_empty_card();
        card->kind        = CARDS[i].kind;
        card->isFormatted = CARDS[i].isFormatted;
        if (power_on()) {
            CHECK(load() == CARDS[i].state, "%s: loading", CARDS[i].name);
            CHECK(store(game, 0) == CARDS[i].state, "%s: storing", CARDS[i].name);
            CHECK(store(game, 0) == CARDS[i].state, "%s: storing again", CARDS[i].name);
            power_off();
        }
        CHECK(!card->hasFolder && !card->fileCount, "%s: something was written", CARDS[i].name);
    }
}

/* With too little room nothing is written; once it fits, it never needs more. */
static void test_full_card(const SaveData *game)
{
    for (int freeKb = 0; freeKb < 70; freeKb++) {
        insert_empty_card();
        card->freeKb = freeKb;
        if (power_on()) {
            load();
            int state = store(game, 0);
            CHECK(state == FK_SAVE_STORED || state == FK_SAVE_FULL, "%d KB free: state %d", freeKb, state);
            power_off();
        }
        if (!card->hasFolder) {
            CHECK(card->freeKb == freeKb, "%d KB free: a full card was written to", freeKb);
            continue;
        }
        CHECK(card->fileCount == 4 && card->freeKb >= 0, "%d KB free: half a save", freeKb);
        printf("it fits with %d KB free\n", freeKb);
        card->freeKb = 0;
        store_and_check(game, 0, "saving again without room");
        return;
    }
    CHECK(0, "it does not fit in 70 KB");
}

static void test_pulled_out(const Card *before, const SaveData *next)
{
    *card = *before;
    if (power_on()) {
        load();
        save_store(next, 0);
        for (int i = 0; i < 22; i++)
            save_update(.016f);
        card->kind = CARD_NONE;
        CHECK(run() >= FK_SAVE_NO_CARD, "pulled out while writing, and no error");
        power_off();
    }
    card->kind = CARD_PS2;
    expect_state(FK_SAVE_LOADED, "after pulling it out");
    if (power_on()) {
        isMute = 1;
        fk_save_load();
        for (int i = 0; i < 600; i++)
            save_update(.016f);
        CHECK(save_update(0) == FK_SAVE_ERROR && !save_store(next, 0), "a card that does not answer");
        power_off();
    }
}

/* A cup on the card that this game has not loaded is not lost without asking. */
static void test_other_cup(const Card *before, const SaveData *saved)
{
    SaveData withoutCup = {.options = saved->options};
    SaveData otherCup   = new_game(5, 77);

    withoutCup.options.minutes = 10;
    *card                      = *before;
    if (power_on()) {
        CHECK(store(&withoutCup, 0) == FK_SAVE_STORED, "saving without a cup");
        CHECK(save_data()->flags && save_data()->options.minutes == 10 && is_same_cup(&save_data()->cup, &saved->cup),
              "saving without a cup must keep the one on the card");
        CHECK(store(&otherCup, 0) == FK_SAVE_REFUSED, "saving another cup must warn");
        power_off();
    }
    if (power_on()) {
        CHECK(load() == FK_SAVE_LOADED && is_same_cup(&save_data()->cup, &saved->cup), "warned, but the cup is lost");
        power_off();
    }
    if (power_on()) {
        CHECK(store(&otherCup, 1) == FK_SAVE_STORED, "overwriting on purpose");
        power_off();
    }
    expect_saved(&otherCup, "overwritten on purpose");
    if (power_on()) {
        load();
        CHECK(store(&withoutCup, 0) == FK_SAVE_STORED, "saving after the cup has ended");
        power_off();
    }
    if (power_on()) {
        CHECK(load() == FK_SAVE_LOADED && !save_data()->flags, "a cup that has ended is still there");
        power_off();
    }
}

/* Version 2 was the same without the trophies at the end. */
static void downgrade(CardFile *file)
{
    enum { OLD_SIZE = offsetof(SaveData, trophies) };
    BlockHeader *header = header_of(file);
    CHECK(header->version == FORMAT_VERSION && header->size == sizeof(SaveData), "the format of the save has changed");
    header->version = VERSION_WITHOUT_TROPHIES;
    header->size    = OLD_SIZE;
    unsigned end    = sizeof *header + OLD_SIZE;
    unsigned crc    = crc32(file->bytes, end);
    memset(file->bytes + end, 0xee, file->size - end);
    memcpy(file->bytes + end, &crc, sizeof crc);
}

static void test_old_version(const SaveData *game)
{
    insert_empty_card();
    store_and_check(game, 0, "saving to downgrade");
    downgrade(copy_file(card, 0));
    downgrade(copy_file(card, 1));
    expect_saved(game, "a save of version 2");

    SaveData first = *game, second = *game;
    first.trophies.done   = 5;
    first.trophies.goals  = 9;
    second.trophies.done  = 8;
    second.trophies.goals = 2;
    store_and_check(&first, 0, "upgrading to version 3");
    if (power_on()) {
        load();
        CHECK(store(&second, 0) == FK_SAVE_STORED, "saving other trophies");
        power_off();
    }
    if (power_on()) {
        CHECK(load() == FK_SAVE_LOADED && save_data()->trophies.done == 13 && save_data()->trophies.goals == 9,
              "the trophies on the card are lost");
        power_off();
    }
}

static void test_flags(const SaveData *game)
{
    enum { FLAG_NOT_SMOOTH = 4, FLAG_CLASSIC = 8, BALL_SHIFT = 4 };
    insert_empty_card();
    for (int ball = 0; ball < BALLS_COUNT; ball++) {
        SaveData data = *game;
        data.flags |= FLAG_CLASSIC | ball << BALL_SHIFT;
        store_and_check(&data, 0, "classic mode and ball");
    }
    SaveData data = *game;
    data.flags |= FLAG_NOT_SMOOTH;
    store_and_check(&data, 0, "smoothing off");
}

int main(void)
{
    shared = mmap(NULL, sizeof *shared, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) return 2;
    card = &shared->card;

    SaveData game = new_game(3, 9), second = next_round(game), third = next_round(second);
    test_first_save(&game);
    test_whole_cups();

    static Card before; /* `second` in the newest copy and `game` in the other */
    insert_empty_card();
    store_and_check(&game, 0, "first of two saves");
    store_and_check(&second, 0, "second of two saves");
    before = *card;
    test_power_cuts(&before, &second, &third);
    test_power_cuts_in_first_save(&game);
    test_damage(&before, &game);
    test_impossible_contents(&second);
    test_useless_cards(&game);
    test_full_card(&game);
    test_pulled_out(&before, &third);
    test_other_cup(&before, &second);
    test_old_version(&game);
    test_flags(&game);
    return finish_checks("save");
}
