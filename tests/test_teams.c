/* The tables of teams, kits and texts, and the cup that is simulated around the player. */
#include "check.h"
#include "teams.h"
#include <string.h>

enum { CUP_TEAMS = 16, CHAMPION = 30 };

static unsigned randomState = 77;

static int random_below(int n)
{
    randomState = randomState * 1103515245u + 12345;
    return (randomState >> 16) % n;
}

/* ---- texts ---- */

static int seen[0x100]; /* characters used: the font has to have them */

/* Letters of a UTF-8 text, or -1 if one is outside Latin-1, which is all the font has. */
static int count_letters(const char *utf8)
{
    int count                 = 0;
    const unsigned char *byte = (const unsigned char *)utf8;
    while (*byte) {
        int code = *byte++;
        if (code >= 0x80) {
            if ((code != 0xc2 && code != 0xc3) || (*byte & 0xc0) != 0x80) return -1;
            code = (code & 3) << 6 | (*byte++ & 63);
        }
        seen[code]++;
        count++;
    }
    return count;
}

static void test_texts(void)
{
    int longest = 0, longestId = 0;
    for (int i = 0; i < TEXTS_COUNT; i++) {
        for (language = 0; language < LANGUAGES; language++) {
            int letters = count_letters(text(i));
            CHECK(strcmp(text(i), "?"), "text %d is missing in language %d", i, language);
            CHECK(letters > 0, "text %d, language %d: empty or outside Latin-1", i, language);
            if (letters <= longest) continue;
            longest   = letters;
            longestId = i;
        }
    }
    language = LANG_ES;
    CHECK(!strcmp(text(-1), "?") && !strcmp(text(TEXTS_COUNT), "?"), "an identifier out of range must give \"?\"");
    CHECK(!strcmp(text(TXT_ROUND + 3), "Gran final"), "the texts of the rounds are out of order");
    CHECK(!strcmp(text(TXT_VIDEO_MODE + 2), text(TXT_720P)), "the texts of the video modes are out of order");
    CHECK(!strcmp(text(TXT_KICK + 5), "Tres dedos"), "the texts of the kicks are out of order");
    printf("%d texts, the longest has %d letters (%d: %s)\n", TEXTS_COUNT, longest, longestId, text(longestId));
}

static void print_accented_letters(void)
{
    printf("letters outside ASCII:");
    for (int code = 128; code < 256; code++) {
        if (seen[code]) printf(" %c%c", 0xc0 | code >> 6, 0x80 | (code & 63));
    }
    putchar('\n');
}

/* ---- teams ---- */

static void check_player(const PlayerInfo *player, int isKeeper)
{
    int letters = count_letters(player->name);
    CHECK(letters > 0 && letters <= 18, "%s: length of the name", player->name);
    CHECK(player->face < FACES && player->skin < SKIN_TONES && player->hair < HAIRSTYLES &&
              player->hairColor < HAIR_DYES && player->trait < TRAITS && player->celebration < CELEBRATIONS,
          "%s: an index out of range", player->name);
    CHECK((player->trait == TRAIT_BRICK_WALL) == isKeeper, "%s: the brick wall is for keepers", player->name);
    for (int k = 0; k < STATS; k++)
        CHECK(player->stat[k] >= 30 && player->stat[k] <= 99, "%s: stat %d is %d", player->name, k, player->stat[k]);
}

/* Nobody plays for two countries. The special teams reuse names, but not inside the team. */
static void check_unique(int team, int index)
{
    const PlayerInfo *player = &TEAMS[team].players[index];
    int isCountry            = team < COUNTRIES;
    int first = isCountry ? 0 : team, end = isCountry ? COUNTRIES : team + 1;
    for (int t = first; t < end; t++) {
        for (int k = 0; k < SQUAD_SIZE; k++) {
            if (t == team && k == index) continue;
            const PlayerInfo *other = &TEAMS[t].players[k];
            CHECK(strcmp(player->name, other->name), "%s appears twice", player->name);
            CHECK(t != team || team == TEAM_LEGENDS || player->number != other->number, "%s: repeated number",
                  player->name);
        }
    }
}

static void test_teams(void)
{
    int lowest = 99, highest = 0, traits[TRAITS] = {0}, celebrations[CELEBRATIONS] = {0};
    for (int t = 0; t < TEAMS_COUNT; t++) {
        const TeamInfo *team = &TEAMS[t];
        int rating           = team_rating(t);
        lowest               = rating < lowest ? rating : lowest;
        highest              = rating > highest ? rating : highest;
        CHECK(strlen(team->code) == 3 && team->flag == t && team->pattern < 5, "team %d: code, flag or pattern", t);
        for (int i = 0; i < LANGUAGES; i++)
            CHECK(count_letters(team->name[i]) > 0, "team %d: name in language %d", t, i);
        printf("%s %2d |", team->code, rating);
        for (int i = 0; i < SQUAD_SIZE; i++) {
            const PlayerInfo *player = &team->players[i];
            printf(" %s %d,", player->name, player_rating(player, !i));
            traits[player->trait]++;
            celebrations[player->celebration]++;
            check_player(player, !i);
            check_unique(t, i);
        }
        putchar('\n');
    }
    printf("ratings %d..%d | traits", lowest, highest);
    for (int i = 0; i < TRAITS; i++)
        printf(" %d", traits[i]);
    printf(" | celebrations");
    for (int i = 0; i < CELEBRATIONS; i++)
        printf(" %d", celebrations[i]);
    putchar('\n');
    CHECK(highest - lowest >= 8, "all the teams are equally good");
}

/* ---- kits ---- */

static void test_kits(void)
{
    int changes[4] = {0}; /* by what kits_choose returns */
    for (int a = 0; a < TEAMS_COUNT; a++) {
        for (int b = 0; b < TEAMS_COUNT; b++) {
            const char *codeA = TEAMS[a].code, *codeB = TEAMS[b].code;
            Kit kits[2];
            int changed = kits_choose(a, b, kits);
            if (a != b) changes[changed]++;
            CHECK(kits[0].shirt != kits[1].shirt || kits[0].pattern != kits[1].pattern, "%s-%s dress the same", codeA,
                  codeB);
            CHECK(kits[0].keeper != kits[1].keeper && kits[0].keeper != kits[0].shirt &&
                      kits[1].keeper != kits[1].shirt,
                  "%s-%s: a keeper dresses like somebody else", codeA, codeB);
        }
    }
    printf("pairings: nobody changes %d, the first %d, the second %d, both %d\n", changes[0], changes[1], changes[2],
           changes[3]);
}

/* ---- cup ---- */

static int squad_strength(int team)
{
    int sum = 0;
    for (int i = 0; i < TEAM_SIZE; i++)
        sum += player_rating(&TEAMS[team].players[i], !i);
    return sum;
}

typedef struct {
    int titles[COUNTRIES];
    int matches, goals, shootouts, longShootouts; /* simulated ones, but for the shoot-outs */
    int decided, favourites;                      /* matches between unequal teams; those the better one won */
} CupTotals;

static void check_draw(const Cup *cup, int teams, int seed)
{
    int drawn[TEAMS_COUNT] = {0};
    for (int i = 0; i < CUP_TEAMS; i++) {
        int team = cup->teams[i];
        CHECK(team >= 0 && team < teams && !drawn[team], "cup %d: wrong draw", seed);
        drawn[team] = 1;
    }
}

/* A special team takes the place of a country, and never meets the other one. */
static void test_special_team_cup(int seed)
{
    int mine = COUNTRIES + seed % 2, other = COUNTRIES + !(seed % 2);
    int a, b, matches = 0, isIn = 0;
    Cup cup;
    cup_start(&cup, mine, seed);
    check_draw(&cup, TEAMS_COUNT, seed);
    for (int i = 0; i < CUP_TEAMS; i++) {
        isIn += cup.teams[i] == mine;
        CHECK(cup.teams[i] != other, "cup %d: the other special team is in", seed);
    }
    CHECK(isIn == 1, "cup %d: my team is not in", seed);
    while (cup_next_match(&cup, &a, &b)) {
        CHECK(a == mine && b < COUNTRIES && ++matches <= CUP_ROUNDS, "cup %d: wrong rival", seed);
        cup_report(&cup, 2, 1, 0, 0);
    }
    CHECK(matches == CUP_ROUNDS, "cup %d: %d rounds", seed, matches);
}

static void play_my_match(Cup *cup)
{
    int mine = random_below(4), theirs = random_below(4), myPenalties = 0, theirPenalties = 0;
    if (mine == theirs && random_below(4)) {
        myPenalties    = 3 + random_below(2);
        theirPenalties = 7 - myPenalties;
    }
    int round = cup->round;
    cup_report(cup, mine, theirs, myPenalties, theirPenalties);
    if (mine != theirs || myPenalties != theirPenalties) {
        int won = mine > theirs || (mine == theirs && myPenalties > theirPenalties);
        CHECK(cup->alive == won, "the result was not noted");
    }
    if (cup->alive)
        CHECK(cup->round == round + 1 && cup->mine[1] == round + 1, "the winner does not go on");
    else
        CHECK(cup->round == CUP_ROUNDS && cup->mine[1] == round, "the loser goes on");
}

static void check_node(const Cup *cup, int node, int mine, CupTotals *totals)
{
    int feeder = CUP_FEEDERS(node), a = cup->teams[feeder], b = cup->teams[feeder + 1];
    int goalsA = cup->goals[node][0], goalsB = cup->goals[node][1];
    int penaltiesA = cup->penalties[node][0], penaltiesB = cup->penalties[node][1];
    int isDraw    = goalsA == goalsB;
    int firstWins = isDraw ? penaltiesA > penaltiesB : goalsA > goalsB;
    CHECK(cup->teams[node] == (firstWins ? a : b) && goalsA >= 0 && goalsB >= 0, "node %d: wrong winner", node);
    if (isDraw) {
        CHECK(penaltiesA != penaltiesB && penaltiesA >= 0 && penaltiesB >= 0, "node %d: undecided", node);
        totals->shootouts++;
        totals->longShootouts += penaltiesA > 12 || penaltiesB > 12;
    } else {
        CHECK(penaltiesA == -1 && penaltiesB == -1, "node %d: penalties without a draw", node);
    }
    if (a == mine || b == mine) return;
    totals->matches++;
    totals->goals += goalsA + goalsB;
    int advantage = squad_strength(a) - squad_strength(b);
    if (!advantage) return;
    totals->decided++;
    totals->favourites += (advantage > 0) == firstWins;
}

static void play_cup(int seed, CupTotals *totals)
{
    Cup cup;
    int mine = random_below(COUNTRIES), a, b, matches = 0;
    cup_start(&cup, mine, seed);
    check_draw(&cup, COUNTRIES, seed);
    while (cup_next_match(&cup, &a, &b)) {
        CHECK(a == mine && b != mine && b >= 0 && b < COUNTRIES, "cup %d: wrong rival", seed);
        CHECK(++matches <= CUP_ROUNDS, "cup %d does not end", seed);
        play_my_match(&cup);
    }
    int champion = cup.teams[CHAMPION];
    CHECK(cup.round == CUP_ROUNDS && champion >= 0, "cup %d has no champion", seed);
    CHECK((champion == mine) == (cup.alive && cup.mine[1] == CUP_ROUNDS), "cup %d: am I the champion?", seed);
    if (champion >= 0) totals->titles[champion]++;
    for (int node = CUP_TEAMS; node <= CHAMPION; node++)
        check_node(&cup, node, mine, totals);
}

/* Good teams win more, without always winning. */
static void test_cups(void)
{
    enum { CUPS = 2000, MATCHES = CUPS * (CUP_TEAMS - 1) };
    CupTotals totals = {0};
    for (int seed = 0; seed < CUPS; seed++)
        play_cup(seed, &totals);
    int best4 = 0, best8 = 0, worst4 = 0;
    for (int t = 0; t < COUNTRIES; t++) {
        int better = 0;
        for (int other = 0; other < COUNTRIES; other++)
            better += squad_strength(other) > squad_strength(t);
        if (better < 4) best4 += totals.titles[t];
        if (better < 8) best8 += totals.titles[t];
        if (better >= 12) worst4 += totals.titles[t];
        printf("%s %.1f%% ", TEAMS[t].code, totals.titles[t] * 100.f / CUPS);
    }
    float favourites = 100.f * totals.favourites / totals.decided;
    printf("\n%d cups: the favourite wins %.1f%%, goals per match %.2f, shoot-outs %.1f%%, of more than 12 rounds: "
           "%d\ntitles: best 4 teams %d, best 8 %d, worst 4 %d\n",
           CUPS, favourites, (float)totals.goals / totals.matches, 100.f * totals.shootouts / MATCHES,
           totals.longShootouts, best4, best8, worst4);
    CHECK(best4 > 2 * worst4 && favourites > 55, "good teams do not win more");
}

int main(void)
{
    test_texts();
    test_teams();
    print_accented_letters();
    test_kits();
    for (int seed = 0; seed < 400; seed++)
        test_special_team_cup(seed);
    test_cups();
    return finish_checks("teams");
}
