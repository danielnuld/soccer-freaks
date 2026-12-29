/* The reader of mods against good, truncated and malicious files. Build it with the address sanitizer: whatever is in
   the file, nothing may be read outside it. The file is made here, from the format as mod.c documents it. */
#include "check.h"
#include "crc32.h"
#include "data/models.h"
#include "mod.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* stadium.c defines them in the game. */
const char *STADIUM_NAMES[STADIUMS] = {"a", "b", "c", "d"};

/* ---- the format ---- */

enum { ALIGNMENT = 64, BODY_SIZE = 131072 };
enum { SECTION_TEXT = 1, SECTION_TEAMS, SECTION_STADIUMS, SECTION_FACE, SECTION_KIT, SECTION_TROPHY = 9 };
enum { UNKNOWN_SECTION = 11 };

typedef struct {
    char magic[4];
    unsigned version, size;
    unsigned crc; /* of everything after the header */
    unsigned sections;
    unsigned bodyCrc; /* of the texture the kits were made for */
    char name[32];
    unsigned unused[2];
} Header;

typedef struct {
    unsigned kind, id, offset, size;
} Section;

typedef struct {
    unsigned name, skin, hairColor; /* name: offset in the text section; colours 0xBBGGRR */
    unsigned char number, face, hair, trait, celebration, unused, stat[STATS];
} ModPlayer;

typedef struct {
    unsigned name[LANGUAGES], code, home[6], away[6];
    unsigned char pattern, awayPattern, unused[2];
    ModPlayer players[SQUAD_SIZE];
} ModTeam;

typedef unsigned char Byte;

/* ---- the good file ---- */

enum { MAX_FILE = 256 << 10, MAX_TEXT = 16 << 10 };
static Byte good[MAX_FILE] __attribute__((aligned(ALIGNMENT)));
static unsigned goodSize;
static char textBlock[MAX_TEXT];
static unsigned textSize;

static unsigned add_text(const char *format, const char *name)
{
    unsigned offset = textSize;
    textSize += snprintf(textBlock + offset, MAX_TEXT - offset, format, name) + 1;
    return offset;
}

static void fill_team(ModTeam *mod, const TeamInfo *team, const Kit *away)
{
    for (int i = 0; i < LANGUAGES; i++)
        mod->name[i] = add_text("Mod %s", team->name[i]);
    mod->code = add_text("M%.2s", team->code);
    memcpy(mod->home, &team->shirt, sizeof mod->home);
    memcpy(mod->away, &away->shirt, sizeof mod->away);
    mod->pattern     = team->pattern;
    mod->awayPattern = away->pattern;
    for (int i = 0; i < SQUAD_SIZE; i++) {
        const PlayerInfo *player = &team->players[i];
        ModPlayer *other         = &mod->players[i];
        other->name              = add_text("Mod %s", player->name);
        other->skin              = 0x5c8ac9;
        other->hairColor         = 0x40112a;
        other->number            = 90 - i;
        other->face              = player->face;
        other->hair              = player->hair;
        other->trait             = player->trait;
        other->celebration       = player->celebration;
        memcpy(other->stat, player->stat, STATS);
    }
}

/* data may be NULL: pixels that nobody looks at. */
static void add_section(unsigned kind, unsigned id, const void *data, unsigned size)
{
    Header *header    = (Header *)good;
    Section *section  = (Section *)(header + 1) + header->sections++;
    *section          = (Section){kind, id, goodSize, size};
    unsigned required = goodSize + ((size + ALIGNMENT - 1) & ~(ALIGNMENT - 1));
    if (required > MAX_FILE) exit(2);
    if (data) memcpy(good + goodSize, data, size);
    goodSize = required;
}

static void build_good_file(void)
{
    enum { SECTIONS = 6 };
    static ModTeam teams[COUNTRIES];
    static const ModTrophy TROPHY = {
        .n = 3, .handles = 1, .ball = 1, .p = {{.1f, 0, 0}, {.05f, .1f, 1}, {.12f, .4f, 1}}};
    unsigned stadiums[STADIUMS];
    for (int i = 0; i < COUNTRIES; i++)
        fill_team(&teams[i], &TEAMS[i], &AWAY_KITS[i]);
    for (int i = 0; i < STADIUMS; i++)
        stadiums[i] = add_text("Stadium %s", STADIUM_NAMES[i]);

    Header *header = (Header *)good;
    goodSize       = (sizeof(Header) + SECTIONS * sizeof(Section) + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
    memcpy(header->magic, "SFMD", 4);
    strcpy(header->name, "Test mod");
    header->version = MOD_VERSION;
    header->bodyCrc = crc32(T_BODY0, BODY_SIZE);
    add_section(SECTION_TEXT, 0, textBlock, textSize);
    add_section(SECTION_TEAMS, 0, teams, sizeof teams);
    add_section(SECTION_STADIUMS, 0, stadiums, sizeof stadiums);
    add_section(SECTION_FACE, 0, NULL, MOD_FACE_SIZE);
    add_section(SECTION_KIT, 0, NULL, MOD_KIT_SIZE);
    add_section(SECTION_TROPHY, 0, &TROPHY, sizeof TROPHY);
    header->size = goodSize;
    header->crc  = crc32(good + sizeof(Header), goodSize - sizeof(Header));
}

/* ---- trying files ---- */

static Header *header_of(Byte *file)
{
    return (Header *)file;
}

static Section *section_of(Byte *file, unsigned kind)
{
    Section *section = (Section *)(header_of(good) + 1);
    int i            = 0;
    while (section[i].kind != kind)
        i++;
    return (Section *)(header_of(file) + 1) + i;
}

static void *content_of(Byte *file, unsigned kind)
{
    return file + section_of(good, kind)->offset;
}

/* Exactly as long as asked, so that the sanitizer sees any reading past the end. */
static Byte *copy_good(unsigned size)
{
    void *copy;
    if (posix_memalign(&copy, ALIGNMENT, size ? size : 1)) exit(2);
    memcpy(copy, good, size);
    return copy;
}

static void fix_crc(Byte *file, unsigned size)
{
    header_of(file)->crc = crc32(file + sizeof(Header), size - sizeof(Header));
}

/* Opens the file and says whether it was accepted. A rejected one cannot be enabled. */
static int is_accepted(Byte *file, unsigned size)
{
    int accepted = !mod_open(file, size);
    CHECK(accepted == (mod_status == 1), "accepted %d, but the status is %d", accepted, mod_status);
    if (accepted) return 1;
    mod_enable(1);
    CHECK(!mod_enabled && !mod.trophy && !mod.faces[0], "a rejected mod was enabled");
    return 0;
}

static int rejected;

static void expect_rejected(Byte *file, unsigned size, const char *what)
{
    CHECK(!is_accepted(file, size), "accepted: %s", what);
    free(file);
    rejected++;
}

/* Changes one thing in a copy called `file`, with its CRC right. */
#define REJECTS(change)                                                                                                \
    do {                                                                                                               \
        Byte *file = copy_good(goodSize);                                                                              \
        change;                                                                                                        \
        fix_crc(file, goodSize);                                                                                       \
        expect_rejected(file, goodSize, #change);                                                                      \
    } while (0)

static TeamInfo originalTeams[TEAMS_COUNT];
static Kit originalKits[TEAMS_COUNT];

static void check_dressing(void)
{
    for (int a = 0; a < COUNTRIES; a++) {
        for (int b = 0; b < COUNTRIES; b++) {
            Kit kits[2];
            int teams[2] = {a, b};
            kits_choose(a, b, kits);
            for (int side = 0; side < 2; side++) {
                int team  = teams[side];
                Look look = {0};
                mod_dress(&look, team, 0, &kits[side]);
                CHECK(look.kits >= 0 && look.kits <= COUNTRIES * 3, "keeper of %d: kit %d", team, look.kits);
                mod_dress(&look, team, 4, &kits[side]);
                CHECK(look.kits == team * 3 + (kits[side].alt & 1) + 1 && look.faces == team * SQUAD_SIZE + 5,
                      "player 4 of %d: kit %d, face %d", team, look.kits, look.faces);
            }
        }
    }
}

static void test_good_file(void)
{
    CHECK(is_accepted(good, goodSize), "the good file is rejected");
    mod_enable(1);
    const PlayerInfo *player = &TEAMS[0].players[4];
    printf("%s: %s, %s %d\n", mod_name, TEAMS[0].name[0], player->name, player->number);
    CHECK(mod_enabled && !strcmp(mod_name, "Test mod"), "the mod is not enabled");
    CHECK(!strncmp(TEAMS[0].name[0], "Mod ", 4) && !strncmp(player->name, "Mod ", 4) && player->number == 86,
          "the teams are not those of the mod");
    CHECK(!strcmp(STADIUM_NAMES[0], "Stadium a"), "the stadiums are not those of the mod");
    CHECK(mod.trophy && mod.faces[0] && mod.kits[0], "something of the mod is missing");
    for (int t = 0; t < COUNTRIES; t++) {
        for (int i = 0; i < SQUAD_SIZE; i++)
            CHECK(TEAMS[t].players[i].skin < SKIN_TONES + COUNTRIES * SQUAD_SIZE &&
                      TEAMS[t].players[i].hairColor < HAIR_DYES + COUNTRIES * SQUAD_SIZE,
                  "colour of player %d of %d", i, t);
    }
    check_dressing();
    mod_enable(0);
    CHECK(!memcmp(originalTeams, TEAMS, sizeof originalTeams) && !memcmp(originalKits, AWAY_KITS, sizeof originalKits),
          "disabling the mod does not bring back the teams");
    CHECK(!mod.trophy && !strcmp(STADIUM_NAMES[0], "a"), "disabling the mod leaves something behind");
}

/* As they are, and with the header corrected for the new size. */
static void test_truncated_files(void)
{
    for (unsigned size = 0; size < goodSize; size += size < 2048 ? 1 : goodSize / 97 + 1) {
        expect_rejected(copy_good(size), size, "a truncated file");
        if (size < sizeof(Header)) continue;
        Byte *file            = copy_good(size);
        header_of(file)->size = size;
        fix_crc(file, size);
        expect_rejected(file, size, "a truncated file with the right header");
    }
}

static void test_damaged_file(void)
{
    Byte *file = copy_good(goodSize);
    file[goodSize / 2] ^= 1;
    expect_rejected(file, goodSize, "one wrong bit");
}

static void test_malicious_files(void)
{
#define SECTION(kind) section_of(file, kind)
#define TEAM(i)       ((ModTeam *)content_of(file, SECTION_TEAMS))[i]
#define TROPHY_SHAPE  ((ModTrophy *)content_of(file, SECTION_TROPHY))
    REJECTS(file[0] = 'X');
    REJECTS(header_of(file)->version = MOD_VERSION - 1);
    REJECTS(header_of(file)->sections = 0x10000001);
    REJECTS(header_of(file)->sections = 401);

    REJECTS(SECTION(SECTION_FACE)->id = COUNTRIES * SQUAD_SIZE);
    REJECTS(SECTION(SECTION_FACE)->size -= 64);
    REJECTS(SECTION(SECTION_KIT)->id = COUNTRIES * 3);
    REJECTS(SECTION(SECTION_KIT)->kind = UNKNOWN_SECTION);
    REJECTS(SECTION(SECTION_KIT)->kind = 0);
    REJECTS(SECTION(SECTION_KIT)->offset += 4);
    REJECTS(SECTION(SECTION_KIT)->offset = 0xffffffc0);
    REJECTS(SECTION(SECTION_KIT)->offset = 0);
    REJECTS(SECTION(SECTION_KIT)->size = 0xfffffff0);
    REJECTS(SECTION(SECTION_TEXT)->size = 0);
    REJECTS(file[SECTION(SECTION_TEXT)->offset + SECTION(SECTION_TEXT)->size - 1] = 'a');

    REJECTS(TEAM(5).name[1] = 0x7fffffff);
    REJECTS(TEAM(15).players[4].name = SECTION(SECTION_TEXT)->size);
    REJECTS(TEAM(2).pattern = 5);
    REJECTS(TEAM(2).players[1].face = FACES);
    REJECTS(TEAM(2).players[1].hair = HAIRSTYLES);
    REJECTS(TEAM(2).players[1].trait = TRAITS);
    REJECTS(TEAM(2).players[1].celebration = CELEBRATIONS);
    REJECTS(TEAM(2).players[1].stat[3] = 0);
    REJECTS(TEAM(2).players[1].stat[3] = 100);
    REJECTS(TEAM(2).players[1].number = 0);
    REJECTS(TEAM(2).players[1].skin = 0x1000000);

    REJECTS(TROPHY_SHAPE->n = MOD_TROPHY_POINTS + 1);
    REJECTS(TROPHY_SHAPE->n = -1);
    REJECTS(TROPHY_SHAPE->p[1][0] = NAN);
    REJECTS(TROPHY_SHAPE->p[1][1] = 1e9f);
    REJECTS(((unsigned *)content_of(file, SECTION_STADIUMS))[2] = 0xffffff);
#undef SECTION
#undef TEAM
#undef TROPHY_SHAPE
}

/* A few random bytes in the parts that matter, with the CRC right. Accepted or not, using it must be safe. */
static void test_random_files(void)
{
    const Section *teams  = section_of(good, SECTION_TEAMS);
    const Section *trophy = section_of(good, SECTION_TROPHY);
    unsigned indexSize    = sizeof(Header) + header_of(good)->sections * sizeof(Section);
    unsigned random       = 1;
    int accepted          = 0;
    for (int k = 0; k < 300; k++) {
        Byte *file = copy_good(goodSize);
        for (int i = 0; i < 3; i++) {
            random                           = random * 1103515245 + 12345;
            unsigned where                   = random >> 10;
            unsigned targets[]               = {8 + where % (indexSize - 8), teams->offset + where % teams->size,
                                                trophy->offset + where % trophy->size};
            file[targets[(random >> 8) % 3]] = random >> 21;
        }
        if (k % 16) {
            header_of(file)->size    = goodSize;
            header_of(file)->version = MOD_VERSION;
        }
        fix_crc(file, goodSize);
        if (is_accepted(file, goodSize)) {
            accepted++;
            mod_enable(1);
            for (int t = 0; t < COUNTRIES; t++) {
                team_rating(t);
                CHECK(strlen(TEAMS[t].name[2]) <= 40, "team %d has a name that is too long", t);
            }
            mod_enable(0);
        }
        free(file);
    }
    printf("%d of 300 random files accepted, and harmless\n", accepted);
}

/* Kits painted for another version of the body are left out; the rest is used. */
static void test_other_body(void)
{
    Byte *file = copy_good(goodSize);
    header_of(file)->bodyCrc ^= 1;
    CHECK(is_accepted(file, goodSize), "a mod for another body is rejected");
    mod_enable(1);
    for (int i = 0; i < COUNTRIES * 3; i++)
        CHECK(!mod.kits[i], "kit %d is for another body", i);
    CHECK(mod.trophy, "the trophy is for any body");
    mod_enable(0);
    free(file);
}

int main(void)
{
    memcpy(originalTeams, TEAMS, sizeof originalTeams);
    memcpy(originalKits, AWAY_KITS, sizeof originalKits);
    build_good_file();
    test_good_file();
    test_truncated_files();
    test_damaged_file();
    test_malicious_files();
    test_random_files();
    test_other_body();
    CHECK(!memcmp(originalTeams, TEAMS, sizeof originalTeams), "the teams changed for good");
    printf("%d bad files rejected\n", rejected);
    return finish_checks("mod");
}
