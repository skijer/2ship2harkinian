#include "rayman_hud_label.h"

#include <stdio.h>

#include <libultraship/bridge/resourcebridge.h>

#define LABEL_WIDTH 48
#define LABEL_HEIGHT 16
#define LABEL_BYTES (LABEL_WIDTH * LABEL_HEIGHT / 2)
#define GLYPH_GAP 1
#define SPACE_WIDTH 2
#define MAX_GLYPHS 12
#define PATH_SIZE 96
#define IA4_WHITE 0xF
#define IA4_OUTLINE 0x1
// Majora's Mask has English labels only.
#define VANILLA_LABEL(name) "__OTR__do_action_static/gDoAction" name "ENGTex"

// A glyph is a column range of one of the game's do-action labels (the letter's white pixels; the outline is
// redrawn), plus pixels of our own for the few letters no label holds. MM's English labels are OoT's, texel for texel.
typedef struct Glyph {
    const char* text;
    const char* sourceLabel;
    uint8_t x;
    uint8_t width;
    const char* const* overlay;
} Glyph;

typedef enum ComposeState {
    COMPOSE_PENDING,
    COMPOSE_READY,
    COMPOSE_FAILED,
} ComposeState;

// No label holds these: L is the E of "Enter" without its arms, g the bowl of "Decide"'s d.
static const char* const kCapitalL[LABEL_HEIGHT] = {
    "", "", "", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "####", "####", "", "", "",
};
static const char* const kSmallG[LABEL_HEIGHT] = {
    "", "", "", "", "", ".###", "##.#", "#..#", "#..#", "#..#", "####", ".###", "...#", "###.", "", "",
};

static const Glyph kGlyphs[] = {
    { " ", NULL, 0, SPACE_WIDTH, NULL }, { "E", "Enter", 13, 4, NULL },  { "F", "Faster", 11, 4, NULL },
    { "G", "Grab", 15, 5, NULL },        { "L", NULL, 0, 4, kCapitalL }, { "N", "Next", 14, 5, NULL },
    { "P", "PutAway", 7, 4, NULL },      { "R", "Return", 10, 5, NULL }, { "a", "Attack", 23, 4, NULL },
    { "b", "Climb", 30, 4, NULL },       { "c", "Check", 27, 4, NULL },  { "d", "Decide", 29, 4, NULL },
    { "e", "Check", 22, 4, NULL },       { "g", NULL, 0, 4, kSmallG },   { "h", "Check", 17, 4, NULL },
    { "i", "Climb", 22, 1, NULL },       { "l", "Climb", 19, 2, NULL },  { "m", "Climb", 24, 5, NULL },
    { "n", "Down", 31, 5, NULL },        { "o", "Down", 20, 4, NULL },   { "p", "Drop", 29, 4, NULL },
    { "r", "Return", 30, 3, NULL },      { "s", "Faster", 21, 4, NULL }, { "t", "Return", 21, 3, NULL },
    { "u", "Jump", 19, 4, NULL },        { "v", "Dive", 24, 4, NULL },   { "w", "Down", 25, 5, NULL },
    { "y", "PutAway", 38, 4, NULL },
};

// Kept to letters the game's labels hold.
static const char* const kWords[RAYMAN_ACTION_COUNT] = {
    [RAYMAN_ACTION_GLIDE] = "Glide",
    [RAYMAN_ACTION_FLY] = "Fly",
    [RAYMAN_ACTION_LET_GO] = "Let go",
};

static const char* const kVanillaLabels[RAYMAN_ACTION_COUNT] = {
    [RAYMAN_ACTION_JUMP] = VANILLA_LABEL("Jump"),       [RAYMAN_ACTION_DROP] = VANILLA_LABEL("Drop"),
    [RAYMAN_ACTION_THROW] = VANILLA_LABEL("Throw"),     [RAYMAN_ACTION_CLIMB] = VANILLA_LABEL("Climb"),
    [RAYMAN_ACTION_SWIM_UP] = VANILLA_LABEL("Surface"),
};

static uint8_t sTextures[RAYMAN_ACTION_COUNT][LABEL_BYTES];
static ComposeState sStates[RAYMAN_ACTION_COUNT];

static const Glyph* FindGlyph(const char* text) {
    for (size_t index = 0; index < ARRAY_COUNT(kGlyphs); index++) {
        if (strncmp(text, kGlyphs[index].text, strlen(kGlyphs[index].text)) == 0) {
            return &kGlyphs[index];
        }
    }
    return NULL;
}

static int32_t SpellWord(const char* word, const Glyph** glyphs) {
    int32_t count = 0;

    while (*word != '\0' && count < MAX_GLYPHS) {
        const Glyph* glyph = FindGlyph(word);

        if (glyph == NULL) {
            return 0;
        }
        glyphs[count++] = glyph;
        word += strlen(glyph->text);
    }
    return (*word == '\0') ? count : 0;
}

static bool IsWhite(const uint8_t* ia4, int32_t x, int32_t y) {
    const uint8_t byte = ia4[(y * LABEL_WIDTH + x) / 2];
    const uint8_t texel = (x % 2 == 0) ? (byte >> 4) : (byte & 0xF);

    return (texel & 1) && (texel >> 1) >= 4;
}

static const uint8_t* LoadSourceLabel(const Glyph* glyph) {
    char path[PATH_SIZE];

    snprintf(path, sizeof(path), "do_action_static/gDoAction%sENGTex", glyph->sourceLabel);
    if (ResourceGetTexSizeByName(path) < LABEL_BYTES) {
        return NULL;
    }
    return ResourceGetDataByName(path);
}

static bool StampGlyph(const Glyph* glyph, int32_t left, bool fill[LABEL_HEIGHT][LABEL_WIDTH]) {
    const uint8_t* source = (glyph->sourceLabel != NULL) ? LoadSourceLabel(glyph) : NULL;

    if (glyph->sourceLabel != NULL && source == NULL) {
        return false;
    }
    for (int32_t y = 0; y < LABEL_HEIGHT; y++) {
        const char* overlayRow = (glyph->overlay != NULL) ? glyph->overlay[y] : "";

        for (int32_t x = 0; x < glyph->width; x++) {
            const bool isSourceWhite = source != NULL && IsWhite(source, glyph->x + x, y);
            const bool isOverlayWhite = x < (int32_t)strlen(overlayRow) && overlayRow[x] == '#';

            fill[y][left + x] |= isSourceWhite || isOverlayWhite;
        }
    }
    return true;
}

static bool IsOutline(bool fill[LABEL_HEIGHT][LABEL_WIDTH], int32_t x, int32_t y) {
    for (int32_t dy = -1; dy <= 1; dy++) {
        for (int32_t dx = -1; dx <= 1; dx++) {
            const int32_t nx = x + dx;
            const int32_t ny = y + dy;

            if (nx >= 0 && nx < LABEL_WIDTH && ny >= 0 && ny < LABEL_HEIGHT && fill[ny][nx]) {
                return true;
            }
        }
    }
    return false;
}

static void EncodeIa4(bool fill[LABEL_HEIGHT][LABEL_WIDTH], uint8_t* ia4) {
    memset(ia4, 0, LABEL_BYTES);
    for (int32_t y = 0; y < LABEL_HEIGHT; y++) {
        for (int32_t x = 0; x < LABEL_WIDTH; x++) {
            const uint8_t texel = fill[y][x] ? IA4_WHITE : (IsOutline(fill, x, y) ? IA4_OUTLINE : 0);

            ia4[(y * LABEL_WIDTH + x) / 2] |= (x % 2 == 0) ? (texel << 4) : texel;
        }
    }
}

// Centred like the game's own labels, one outline column between letters.
static bool ComposeWord(const char* word, uint8_t* ia4) {
    const Glyph* glyphs[MAX_GLYPHS];
    const int32_t count = SpellWord(word, glyphs);
    bool fill[LABEL_HEIGHT][LABEL_WIDTH] = { 0 };
    int32_t width = (count > 0) ? -GLYPH_GAP : 0;

    for (int32_t index = 0; index < count; index++) {
        width += glyphs[index]->width + GLYPH_GAP;
    }
    if (count == 0 || width > LABEL_WIDTH - 2) {
        return false;
    }

    int32_t left = (LABEL_WIDTH - width) / 2;

    for (int32_t index = 0; index < count; index++) {
        if (!StampGlyph(glyphs[index], left, fill)) {
            return false;
        }
        left += glyphs[index]->width + GLYPH_GAP;
    }
    EncodeIa4(fill, ia4);
    return true;
}

static const char* GetComposedTexture(RaymanActionLabel label) {
    uint8_t* texture = sTextures[label];
    ComposeState* state = &sStates[label];

    if (*state == COMPOSE_PENDING) {
        *state = ComposeWord(kWords[label], texture) ? COMPOSE_READY : COMPOSE_FAILED;
    }
    return (*state == COMPOSE_READY) ? (const char*)texture : NULL;
}

const char* RaymanHudLabel_GetTexture(RaymanActionLabel label) {
    if (label <= RAYMAN_ACTION_NOTHING || label >= RAYMAN_ACTION_COUNT) {
        return NULL;
    }
    if (kVanillaLabels[label] != NULL) {
        return kVanillaLabels[label];
    }
    return GetComposedTexture(label);
}
