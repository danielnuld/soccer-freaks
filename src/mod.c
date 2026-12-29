/* mod.c: reads MOD.BIN. Nothing in it is trusted: checksum, sizes, indices and numbers are checked before the game is
   touched. The file is a FileHeader, sectionCount x Section, and the data of each section aligned to 64 bytes. */
#include "mod.h"
#include "data/models.h"
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ALIGNMENT = 64, MAX_SECTIONS = 400, MAX_NAME = 40, MAX_CODE = 6, BODY_TEXTURE_SIZE = 512 * 256 };

typedef struct {
    char magic[4]; /* "SFMD" */
    unsigned version, size;
    unsigned crc; /* of everything after this header */
    unsigned sectionCount;
    unsigned bodyCrc; /* of the body texture the kits were made for: they only fit that layout */
    char name[32];
    unsigned unused[2];
} FileHeader;

typedef struct {
    unsigned kind, id, offset, size;
} Section;

enum {
    SECTION_TEXTS = 1, /* strings, each one ended by 0. The other sections refer to them by offset */
    SECTION_TEAMS,
    SECTION_STADIUMS, /* the offset of each name */
    SECTION_FACE,
    SECTION_KIT,
    SECTION_BALL,
    SECTION_PROPS,
    SECTION_GRASS,
    SECTION_TROPHY,
    SECTION_SHEET,
    SECTION_KINDS
};

typedef struct {
    unsigned name;            /* offset in the texts */
    unsigned skin, hairColor; /* 0xBBGGRR */
    unsigned char number, face, hair, trait, celebration, unused, stat[STATS];
} PlayerRecord;

typedef struct {
    unsigned name[LANGUAGES], code;        /* offsets in the texts */
    unsigned homeColors[6], awayColors[6]; /* in the order of Kit */
    unsigned char pattern, awayPattern, unused[2];
    PlayerRecord players[SQUAD_SIZE];
} TeamRecord;

/* What mod_open returns. */
enum {
    MOD_GOOD,
    MOD_NOT_A_MOD,
    MOD_OTHER_VERSION,
    MOD_BAD_HEADER,
    MOD_BAD_CRC,
    MOD_BAD_SECTION,
    MOD_BAD_SECTION_SIZE,
    MOD_BAD_TEXTS,
    MOD_BAD_TROPHY,
    MOD_BAD_TEAMS,
    MOD_BAD_STADIUMS,
    MOD_UNREADABLE = 99 /* only in the message of mod_read */
};

Mod mod;
int mod_status, mod_enabled;
char mod_name[32];

/* The mod that was opened, enabled or not. */
static Mod opened;
static const TeamRecord *teamRecords;
static const unsigned *stadiumNames;
static const char *texts;
static unsigned textsSize;

static unsigned crc32(const unsigned char *bytes, unsigned count)
{
    static unsigned table[256];
    if (!table[1]) {
        for (int i = 0; i < 256; i++) {
            unsigned value = i;
            for (int bit = 0; bit < 8; bit++)
                value = value & 1 ? value >> 1 ^ 0xedb88320u : value >> 1;
            table[i] = value;
        }
    }
    unsigned crc = ~0u;
    while (count--)
        crc = table[(crc ^ *bytes++) & 255] ^ crc >> 8;
    return ~crc;
}

/* ---- checks ---- */

/* strlen cannot run away: the last byte of the texts is 0. */
static int is_good_text(unsigned offset, unsigned maxLength)
{
    if (offset >= textsSize) return 0;
    unsigned length = strlen(texts + offset);
    return length > 0 && length <= maxLength;
}

static int is_color(unsigned color)
{
    return !(color >> 24);
}

static int is_good_player(const PlayerRecord *player)
{
    if (!is_good_text(player->name, MAX_NAME)) return 0;
    if (!is_color(player->skin) || !is_color(player->hairColor)) return 0;
    if (!player->number || player->number > 99) return 0;
    if (player->face >= FACES || player->hair >= HAIRSTYLES) return 0;
    if (player->trait >= TRAITS || player->celebration >= CELEBRATIONS) return 0;
    for (int i = 0; i < STATS; i++) {
        if (!player->stat[i] || player->stat[i] > 99) return 0;
    }
    return 1;
}

static int is_good_team(const TeamRecord *team)
{
    if (!is_good_text(team->code, MAX_CODE) || team->pattern >= PATTERNS || team->awayPattern >= PATTERNS) return 0;
    for (int i = 0; i < LANGUAGES; i++) {
        if (!is_good_text(team->name[i], MAX_NAME)) return 0;
    }
    for (int i = 0; i < 6; i++) {
        if (!is_color(team->homeColors[i]) || !is_color(team->awayColors[i])) return 0;
    }
    for (int i = 0; i < SQUAD_SIZE; i++) {
        if (!is_good_player(&team->players[i])) return 0;
    }
    return 1;
}

static int are_teams_good(void)
{
    for (int i = 0; i < COUNTRIES; i++) {
        if (!is_good_team(&teamRecords[i])) return 0;
    }
    return 1;
}

static int are_stadiums_good(void)
{
    for (int i = 0; i < STADIUMS; i++) {
        if (!is_good_text(stadiumNames[i], MAX_NAME)) return 0;
    }
    return 1;
}

/* Written so that a NaN does not pass. */
static int is_within(float value, float max)
{
    return value >= 0 && value <= max;
}

static int is_good_trophy(const ModTrophy *trophy)
{
    if (trophy->n < 2 || trophy->n > MOD_TROPHY_POINTS || trophy->handles & ~1 || trophy->ball & ~1) return 0;
    for (int i = 0; i < trophy->n; i++) {
        const float *point = trophy->p[i];
        if (!is_within(point[0], .3f) || !is_within(point[1], .8f) || !is_within(point[2], 1)) return 0;
    }
    return 1;
}

static int check_header(const FileHeader *header, unsigned size)
{
    if (size < sizeof *header || memcmp(header->magic, "SFMD", 4)) return MOD_NOT_A_MOD;
    if (header->version != MOD_VERSION) return MOD_OTHER_VERSION;
    if (header->size != size || header->sectionCount > MAX_SECTIONS) return MOD_BAD_HEADER;
    if (sizeof *header + header->sectionCount * sizeof(Section) > size) return MOD_BAD_HEADER;
    const unsigned char *body = (const unsigned char *)(header + 1);
    return crc32(body, size - sizeof *header) == header->crc ? MOD_GOOD : MOD_BAD_CRC;
}

/* Two faces with one palette: the second one is shouting. */
static int is_double_face(const Section *section)
{
    return section->kind == SECTION_FACE && section->size == 2 * MOD_FACE_SIZE - MOD_FACE_PALETTE;
}

static int check_section(const FileHeader *header, const Section *section)
{
    static const struct {
        unsigned count, size; /* how many ids there are, and bytes of each. 0: any size */
    } LIMITS[SECTION_KINDS] = {
        [SECTION_TEXTS]    = {1, 0},
        [SECTION_TEAMS]    = {1, COUNTRIES * sizeof(TeamRecord)},
        [SECTION_STADIUMS] = {1, STADIUMS * sizeof(unsigned)},
        [SECTION_FACE]     = {COUNTRIES * SQUAD_SIZE, MOD_FACE_SIZE},
        [SECTION_KIT]      = {COUNTRIES * 3, MOD_KIT_SIZE},
        [SECTION_BALL]     = {1, 1024 + 8192},
        [SECTION_PROPS]    = {STADIUMS, 2048 + 65536},
        [SECTION_GRASS]    = {STADIUMS, 64},
        [SECTION_TROPHY]   = {1, sizeof(ModTrophy)},
        [SECTION_SHEET]    = {1, 1024 + 65536},
    };
    unsigned dataStart = sizeof *header + header->sectionCount * sizeof *section;
    if (!section->kind || section->kind >= SECTION_KINDS || section->id >= LIMITS[section->kind].count)
        return MOD_BAD_SECTION;
    if (section->offset % ALIGNMENT || section->offset < dataStart || section->offset > header->size)
        return MOD_BAD_SECTION;
    if (section->size > header->size - section->offset) return MOD_BAD_SECTION;
    unsigned expected = LIMITS[section->kind].size;
    if (expected && section->size != expected && !is_double_face(section)) return MOD_BAD_SECTION_SIZE;
    return MOD_GOOD;
}

/* ---- opening ---- */

static int take_section(const Section *section, const unsigned char *data, int kitsFit)
{
    switch (section->kind) {
    case SECTION_TEXTS:
        if (!section->size || data[section->size - 1]) return MOD_BAD_TEXTS;
        texts     = (const char *)data;
        textsSize = section->size;
        break;
    case SECTION_TEAMS:
        teamRecords = (const TeamRecord *)data;
        break;
    case SECTION_STADIUMS:
        stadiumNames = (const unsigned *)data;
        break;
    case SECTION_FACE:
        opened.faces[section->id] = data;
        opened.happy[section->id] = is_double_face(section);
        break;
    case SECTION_KIT:
        if (kitsFit) opened.kits[section->id] = data;
        break;
    case SECTION_BALL:
        opened.ball = data;
        break;
    case SECTION_PROPS:
        opened.props[section->id] = data;
        break;
    case SECTION_GRASS:
        opened.grass[section->id] = data;
        break;
    case SECTION_TROPHY:
        opened.trophy = (const ModTrophy *)data;
        if (!is_good_trophy(opened.trophy)) return MOD_BAD_TROPHY;
        break;
    case SECTION_SHEET:
        opened.sheet = data;
        break;
    }
    return MOD_GOOD;
}

static void forget_opened(void)
{
    memset(&opened, 0, sizeof opened);
    teamRecords  = 0;
    stadiumNames = 0;
    texts        = 0;
    textsSize    = 0;
    mod_status   = -1;
}

int mod_open(void *data, unsigned size)
{
    const unsigned char *bytes = data;
    const FileHeader *header   = data;
    const Section *sections    = (const Section *)(bytes + sizeof *header);
    forget_opened();
    int error = check_header(header, size);
    if (error) return error;

    int kitsFit = header->bodyCrc == crc32(T_BODY0, BODY_TEXTURE_SIZE);
    for (unsigned i = 0; i < header->sectionCount; i++) {
        error = check_section(header, &sections[i]);
        if (!error) error = take_section(&sections[i], bytes + sections[i].offset, kitsFit);
        if (error) return error;
    }
    /* The texts may come after what refers to them, so these wait until the end. */
    if (teamRecords && !are_teams_good()) return MOD_BAD_TEAMS;
    if (stadiumNames && !are_stadiums_good()) return MOD_BAD_STADIUMS;

    memcpy(mod_name, header->name, sizeof mod_name - 1);
    mod_name[sizeof mod_name - 1] = 0;
    if (!mod_name[0]) strcpy(mod_name, "MOD");
    if (!kitsFit) printf("mod: the kits are for another version of the game and are not used\n");
    mod_status = 1;
    return MOD_GOOD;
}

/* ---- enabling ---- */

/* The tables of the game are overwritten by the mod: the first call keeps a copy, and every call starts from it. */
static void restore_game_tables(void)
{
    static int isSaved;
    static TeamInfo teams[TEAMS_COUNT];
    static Kit awayKits[TEAMS_COUNT];
    static const char *stadiums[STADIUMS];
    if (!isSaved) {
        isSaved = 1;
        memcpy(teams, TEAMS, sizeof teams);
        memcpy(awayKits, AWAY_KITS, sizeof awayKits);
        memcpy(stadiums, STADIUM_NAMES, sizeof stadiums);
    }
    memcpy(TEAMS, teams, sizeof teams);
    memcpy(AWAY_KITS, awayKits, sizeof awayKits);
    memcpy(STADIUM_NAMES, stadiums, sizeof stadiums);
}

/* colorSlot: the place this player has after the common skin and hair colours. */
static void apply_player(PlayerInfo *player, const PlayerRecord *record, int colorSlot)
{
    player->name        = texts + record->name;
    player->number      = record->number;
    player->face        = record->face;
    player->hair        = record->hair;
    player->trait       = record->trait;
    player->celebration = record->celebration;
    memcpy(player->stat, record->stat, STATS);
    player->skin                        = SKIN_TONES + colorSlot;
    player->hairColor                   = HAIR_DYES + colorSlot;
    SKIN_COLORS[SKIN_TONES + colorSlot] = record->skin;
    HAIR_COLORS[HAIR_DYES + colorSlot]  = record->hairColor;
}

static void apply_team(int team, const TeamRecord *record)
{
    TeamInfo *info = &TEAMS[team];
    Kit *away      = &AWAY_KITS[team];
    for (int i = 0; i < LANGUAGES; i++)
        info->name[i] = texts + record->name[i];
    info->code = texts + record->code;
    /* shirt to keeper are six colours in a row, in both structures */
    memcpy(&info->shirt, record->homeColors, sizeof record->homeColors);
    memcpy(&away->shirt, record->awayColors, sizeof record->awayColors);
    info->pattern = record->pattern;
    away->pattern = record->awayPattern;
    for (int i = 0; i < SQUAD_SIZE; i++)
        apply_player(&info->players[i], &record->players[i], team * SQUAD_SIZE + i);
}

void mod_enable(int enable)
{
    restore_game_tables();
    memset(&mod, 0, sizeof mod);
    mod_enabled = enable && mod_status > 0;
    if (!mod_enabled) return;
    mod = opened;
    for (int i = 0; stadiumNames && i < STADIUMS; i++)
        STADIUM_NAMES[i] = texts + stadiumNames[i];
    for (int i = 0; teamRecords && i < COUNTRIES; i++)
        apply_team(i, &teamRecords[i]);
}

/* A goalkeeper who had to change colour goes without the kit of the mod. */
void mod_dress(Look *look, int team, int player, const Kit *kit)
{
    enum { KEEPER_KIT = 2 };
    look->faces = 0;
    look->kits  = 0;
    if (team >= COUNTRIES) return;
    int isKeeper = !player;
    int which    = isKeeper ? KEEPER_KIT : kit->alt & KIT_AWAY;
    look->faces  = 1 + team * SQUAD_SIZE + player;
    if (!isKeeper || !(kit->alt & KIT_KEEPER_CHANGED)) look->kits = 1 + team * 3 + which;
}

/* ---- the disc ---- */

#ifdef _EE
#include <freak/system.h>
#include <libcdvd.h>

enum { SECTOR = 2048, SECTORS_PER_READ = 128 };
#define RETRY_DELAY (FK_CYCLES_PER_SECOND / 10)
#define READ_LIMIT  (FK_CYCLES_PER_SECOND * 4)

/* READ_BUSY: it never ended. The drive may still write to the destination, so it can no longer be used nor freed. */
typedef enum { READ_BUSY = -1, READ_FAILED, READ_DONE } ReadResult;

/* Straight from the drive and with a time limit: if the disc does not answer, the game goes on without a mod. open()
   will not do, because it waits on the same lock as printf and cannot be given up. */
static ReadResult read_sectors(unsigned first, int count, void *destination)
{
    sceCdRMode mode = {.trycount = 16, .spindlctrl = SCECdSpinNom, .datapattern = SCECdSecS2048};
    for (int attempt = 0; attempt < 3; attempt++) {
        u32 start = fk_system_cycles();
        if (!sceCdRead(first, count, destination, &mode)) {
            while (fk_system_cycles() - start < RETRY_DELAY)
                ;
            continue;
        }
        int isBusy = sceCdSync(1);
        while (isBusy && fk_system_cycles() - start < READ_LIMIT)
            isBusy = sceCdSync(1);
        if (isBusy) return READ_BUSY;
        if (sceCdGetError() == SCECdErNO) return READ_DONE;
    }
    return READ_FAILED;
}

static unsigned little_endian(const unsigned char *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24;
}

/* Looks for the file in the first sector of the root folder. ISO 9660: the volume descriptor is in sector 16 and has
   the record of the root folder at byte 156. In a record, byte 0 is its length, 2 the first sector of the file, 10 its
   size in bytes, 32 the length of its name, and the name starts at 33. Returns 0 when the disc does not answer; when
   there is no such file, *sector is 0. */
static int find_on_disc(const char *name, unsigned *sector, unsigned *size)
{
    enum { DESCRIPTOR_SECTOR = 16, ROOT_RECORD = 156, NAME_AT = 33 };
    static unsigned char buffer[SECTOR] __attribute__((aligned(64)));
    int nameLength = strlen(name);
    *sector        = 0;
    *size          = 0;
    if (read_sectors(DESCRIPTOR_SECTOR, 1, buffer) != READ_DONE || memcmp(buffer + 1, "CD001", 5)) return 0;
    if (read_sectors(little_endian(buffer + ROOT_RECORD + 2), 1, buffer) != READ_DONE) return 0;
    for (int at = 0; at + NAME_AT < SECTOR; at += buffer[at]) {
        const unsigned char *record = buffer + at;
        int length                  = record[0];
        if (length <= NAME_AT || at + length > SECTOR) break;
        if (record[32] != nameLength || length < NAME_AT + nameLength) continue;
        if (memcmp(record + NAME_AT, name, nameLength)) continue;
        *sector = little_endian(record + 2);
        *size   = little_endian(record + 10);
    }
    return 1;
}

static ReadResult read_file(unsigned first, unsigned sectors, unsigned char *destination, void (*progress)(float))
{
    for (unsigned done = 0; done < sectors; done += SECTORS_PER_READ) {
        unsigned count    = sectors - done > SECTORS_PER_READ ? SECTORS_PER_READ : sectors - done;
        ReadResult result = read_sectors(first + done, count, destination + done * SECTOR);
        if (result != READ_DONE) return result;
        if (progress) progress((float)(done + count) / sectors);
    }
    return READ_DONE;
}

void mod_read(void (*progress)(float))
{
    unsigned first, size;
    sceCdInit(SCECdINoD);
    sceCdMmode(SCECdMmodeDvd);
    if (!find_on_disc("MOD.BIN;1", &first, &size)) {
        printf("mod: the disc does not answer, going on without a mod\n");
        return;
    }
    if (!first) {
        printf("mod: none\n");
        return;
    }
    mod_status = -1;
    if (size < sizeof(FileHeader) || size > MOD_MAX_SIZE) {
        printf("mod: odd size, %u bytes\n", size);
        return;
    }
    unsigned sectors    = (size + SECTOR - 1) / SECTOR;
    unsigned char *data = memalign(ALIGNMENT, sectors * SECTOR);
    if (!data) {
        printf("mod: does not fit in memory\n");
        return;
    }
    ReadResult result = read_file(first, sectors, data, progress);
    int error         = result == READ_DONE ? mod_open(data, size) : MOD_UNREADABLE;
    if (error) {
        if (result != READ_BUSY) free(data);
        mod_status = -1;
    } else {
        mod_enable(1);
    }
    printf("mod: %u KB, result %d\n", size / 1024, error);
}
#endif
