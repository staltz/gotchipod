#ifndef TAMA_ITEMS_GEN_H
#define TAMA_ITEMS_GEN_H

enum {
    CAT_CLOTHES = 0,
    CAT_ACC,
    CAT_ROOM,
    CAT_HUD,
    CAT_COUNT
};
enum {
    SLOT_OUTFIT = 0,
    SLOT_HAT,
    SLOT_FACE,
    SLOT_NECK,
    SLOT_WALLPAPER,
    SLOT_FLOOR,
    SLOT_RUG,
    SLOT_PLANT,
    SLOT_WALL,
    SLOT_FURN,
    SLOT_HUD,
    SLOT_COUNT
};
enum {
    IT_OUT_SWEATER = 0,
    IT_OUT_SAILOR,
    IT_OUT_RAIN,
    IT_OUT_DENIM,
    IT_NECK_SCARF,
    IT_NECK_BANDANA,
    IT_NECK_BOWTIE,
    IT_NECK_BELL,
    IT_HAT_STRAW,
    IT_HAT_BEANIE,
    IT_HAT_PARTY,
    IT_HAT_FLOWER,
    IT_HAT_BOW,
    IT_HAT_CROWN,
    IT_FACE_ROUND,
    IT_FACE_SUN,
    IT_WP_PEACH,
    IT_WP_MINT,
    IT_WP_SKY,
    IT_WP_NIGHT,
    IT_FL_OAK,
    IT_FL_TATAMI,
    IT_FL_CHECK,
    IT_RUG_CREAM,
    IT_RUG_FLOWER,
    IT_RUG_STAR,
    IT_PL_FERN,
    IT_PL_MONSTERA,
    IT_PL_CACTUS,
    IT_PL_SUNFLOWER,
    IT_WALL_CLOCK,
    IT_WALL_LIGHTS,
    IT_WALL_POSTER,
    IT_FURN_LAMP,
    IT_FURN_SHELF,
    IT_FURN_TOYS,
    IT_HUD_MOCHI,
    IT_HUD_MINT,
    IT_HUD_SAKURA,
    IT_HUD_NIGHT,
    IT_HUD_CANDY,
    IT_COUNT
};
enum {
    PAT_NONE = 0,
    PAT_STRIPES,
    PAT_SAILOR,
    PAT_BUTTONS,
    PAT_OVERALLS,
    PAT_COUNT
};
enum {
    HUDPAT_DOTS = 0,
    HUDPAT_STRIPES,
    HUDPAT_PETALS,
    HUDPAT_STARS,
    HUDPAT_CHECKS,
    HUDPAT_COUNT
};
#define SP_COUNT 8

#define DATA_GOOD 60
#define DATA_PAYOUT 100
#define DATA_BED_HOUR 21
#define DATA_WAKE_HOUR 7
#define DATA_TUCK_HOUR 19
#define HUD_FIRST IT_HUD_MOCHI
#define HUD_COUNT 5
#define MAX_COATS 3
#define MAX_NAMES 5
#define OPTIONAL_SLOT_MASK ((1u << SLOT_OUTFIT) | (1u << SLOT_HAT) | (1u << SLOT_FACE) | (1u << SLOT_NECK) | (1u << SLOT_WALL) | (1u << SLOT_FURN))

#endif

#ifdef ITEMS_TABLES
const char *const CAT_ID[CAT_COUNT] = { "clothes", "acc", "room", "hud" };
const char *const CAT_LABEL[CAT_COUNT] = { "Clothes", "Accessories", "Room", "Themes" };
const char *const CAT_ICON[CAT_COUNT] = { "shirt", "hat", "lamp", "palette" };
const char *const SLOT_ID[SLOT_COUNT] = { "outfit", "hat", "face", "neck", "wallpaper", "floor", "rug", "plant", "wall", "furn", "hud" };
const char *const SLOT_LABEL[SLOT_COUNT] = { "Outfit", "Head", "Face", "Neck", "Wallpaper", "Floor", "Rug", "Plant", "Wall", "Furniture", "Theme" };
const item_t ITEMS[IT_COUNT] = {
    { "out_sweater", "Cozy Sweater", CAT_CLOTHES, SLOT_OUTFIT, 180, 0xE4572E, 0xE4572E, 0xFFF1D6, PAT_STRIPES },
    { "out_sailor", "Sailor Top", CAT_CLOTHES, SLOT_OUTFIT, 220, 0x2B4C7E, 0xFFFFFF, 0x2B4C7E, PAT_SAILOR },
    { "out_rain", "Raincoat", CAT_CLOTHES, SLOT_OUTFIT, 260, 0xFFD23F, 0xFFD23F, 0xE59500, PAT_BUTTONS },
    { "out_denim", "Denim Overalls", CAT_CLOTHES, SLOT_OUTFIT, 240, 0x4F7CAC, 0x4F7CAC, 0xF6C453, PAT_OVERALLS },
    { "neck_scarf", "Wool Scarf", CAT_CLOTHES, SLOT_NECK, 130, 0xD7263D, 0xD7263D, 0xFFF1D6, PAT_NONE },
    { "neck_bandana", "Bandana", CAT_CLOTHES, SLOT_NECK, 90, 0x2EC4B6, 0x2EC4B6, 0xFFFFFF, PAT_NONE },
    { "neck_bowtie", "Bow Tie", CAT_CLOTHES, SLOT_NECK, 110, 0x5F4BB6, 0x5F4BB6, 0xF6C453, PAT_NONE },
    { "neck_bell", "Bell Collar", CAT_CLOTHES, SLOT_NECK, 100, 0xF6C453, 0xD7263D, 0xF6C453, PAT_NONE },
    { "hat_straw", "Straw Hat", CAT_ACC, SLOT_HAT, 150, 0xF2D58A, 0xF2D58A, 0xE4572E, PAT_NONE },
    { "hat_beanie", "Pom Beanie", CAT_ACC, SLOT_HAT, 120, 0x3A86FF, 0x3A86FF, 0xFFFFFF, PAT_NONE },
    { "hat_party", "Party Hat", CAT_ACC, SLOT_HAT, 90, 0xFF70A6, 0xFF70A6, 0xFFD670, PAT_NONE },
    { "hat_flower", "Flower Clip", CAT_ACC, SLOT_HAT, 80, 0xFF99C8, 0xFF99C8, 0xFFE066, PAT_NONE },
    { "hat_bow", "Ribbon Bow", CAT_ACC, SLOT_HAT, 100, 0xEF476F, 0xEF476F, 0xC9184A, PAT_NONE },
    { "hat_crown", "Tiny Crown", CAT_ACC, SLOT_HAT, 500, 0xFFC93C, 0xFFC93C, 0xEF476F, PAT_NONE },
    { "face_round", "Round Glasses", CAT_ACC, SLOT_FACE, 140, 0xC99700, 0xC99700, -1, PAT_NONE },
    { "face_sun", "Sunglasses", CAT_ACC, SLOT_FACE, 200, 0x22223B, 0x22223B, -1, PAT_NONE },
    { "wp_peach", "Peach Stripes", CAT_ROOM, SLOT_WALLPAPER, 0, 0xFFC9A8, -1, -1, PAT_NONE },
    { "wp_mint", "Mint Dots", CAT_ROOM, SLOT_WALLPAPER, 200, 0xA8E6CF, -1, -1, PAT_NONE },
    { "wp_sky", "Cloud Sky", CAT_ROOM, SLOT_WALLPAPER, 260, 0x9AD1F5, -1, -1, PAT_NONE },
    { "wp_night", "Starry Night", CAT_ROOM, SLOT_WALLPAPER, 320, 0x3D3B8E, -1, -1, PAT_NONE },
    { "fl_oak", "Oak Boards", CAT_ROOM, SLOT_FLOOR, 0, 0xD9A066, -1, -1, PAT_NONE },
    { "fl_tatami", "Tatami", CAT_ROOM, SLOT_FLOOR, 220, 0xB9C27A, -1, -1, PAT_NONE },
    { "fl_check", "Checker Tiles", CAT_ROOM, SLOT_FLOOR, 240, 0xF4A6B8, -1, -1, PAT_NONE },
    { "rug_cream", "Cream Rug", CAT_ROOM, SLOT_RUG, 0, 0xFFF1D6, -1, -1, PAT_NONE },
    { "rug_flower", "Flower Rug", CAT_ROOM, SLOT_RUG, 160, 0xFF8FAB, -1, -1, PAT_NONE },
    { "rug_star", "Star Rug", CAT_ROOM, SLOT_RUG, 180, 0x4361EE, -1, -1, PAT_NONE },
    { "pl_fern", "Potted Fern", CAT_ROOM, SLOT_PLANT, 0, 0x52B788, -1, -1, PAT_NONE },
    { "pl_monstera", "Monstera", CAT_ROOM, SLOT_PLANT, 150, 0x2D6A4F, -1, -1, PAT_NONE },
    { "pl_cactus", "Cactus", CAT_ROOM, SLOT_PLANT, 120, 0x74C69D, -1, -1, PAT_NONE },
    { "pl_sunflower", "Sunflower", CAT_ROOM, SLOT_PLANT, 140, 0xFFC300, -1, -1, PAT_NONE },
    { "wall_clock", "Wall Clock", CAT_ROOM, SLOT_WALL, 130, 0xFFFFFF, -1, -1, PAT_NONE },
    { "wall_lights", "String Lights", CAT_ROOM, SLOT_WALL, 170, 0xFFD670, -1, -1, PAT_NONE },
    { "wall_poster", "Mountain Poster", CAT_ROOM, SLOT_WALL, 110, 0x70C1B3, -1, -1, PAT_NONE },
    { "furn_lamp", "Floor Lamp", CAT_ROOM, SLOT_FURN, 200, 0xFFB703, -1, -1, PAT_NONE },
    { "furn_shelf", "Bookshelf", CAT_ROOM, SLOT_FURN, 280, 0xA9744F, -1, -1, PAT_NONE },
    { "furn_toys", "Toy Chest", CAT_ROOM, SLOT_FURN, 190, 0xF94144, -1, -1, PAT_NONE },
    { "hud_mochi", "Mochi", CAT_HUD, SLOT_HUD, 0, 0xFF8A3D, -1, -1, PAT_NONE },
    { "hud_mint", "Mint Soda", CAT_HUD, SLOT_HUD, 150, 0x19B394, -1, -1, PAT_NONE },
    { "hud_sakura", "Sakura", CAT_HUD, SLOT_HUD, 150, 0xFF5C93, -1, -1, PAT_NONE },
    { "hud_night", "Midnight", CAT_HUD, SLOT_HUD, 200, 0x2A2D4A, -1, -1, PAT_NONE },
    { "hud_candy", "Candy Pop", CAT_HUD, SLOT_HUD, 200, 0x7B5CFF, -1, -1, PAT_NONE },
};
const s8 DEFAULT_EQUIP[SLOT_COUNT] = { -1, -1, -1, -1, 16, 20, 23, 26, -1, -1, 36 };
const u8 DEFAULT_OWNED[] = { 16, 20, 23, 26, 36 };
const hud_theme_t HUD_THEMES[HUD_COUNT] = {
    { 0xFFF7E6, 0xE7CFA6, 0x5B3A1E, 0x7E654A, 0xFF8A3D, 0xFFFFFF, 0x2FB5A0, 0xEBDCC0, 0xFFE9C4, 0xFFDFAA, HUDPAT_DOTS, 0x5B3A1E, 280 },
    { 0xF2FFFA, 0xB4E4D3, 0x1F5548, 0x4A7A6E, 0x19B394, 0xFFFFFF, 0xFF8FA3, 0xD2EFE5, 0xCBF3E6, 0xB6EBDA, HUDPAT_STRIPES, 0x1F5548, 280 },
    { 0xFFF5F8, 0xF5C2D3, 0x7A2E4C, 0x926274, 0xFF5C93, 0xFFFFFF, 0x69B58C, 0xFBDCE6, 0xFFDCE7, 0xFFCADB, HUDPAT_PETALS, 0x7A2E4C, 260 },
    { 0x2B2E4E, 0x51558A, 0xF5F2FF, 0xA9A8D6, 0xFFC857, 0x3A2A00, 0x7FD8FF, 0x3E426C, 0x23264A, 0x2C3058, HUDPAT_STARS, 0x08081A, 450 },
    { 0xFFFFFF, 0xD5CCFF, 0x3D2C8D, 0x686095, 0x7B5CFF, 0xFFFFFF, 0xFF7AC6, 0xE7E2FF, 0xE6DFFF, 0xD8CEFF, HUDPAT_CHECKS, 0x3D2C8D, 260 },
};
const species_t SPECIES[SP_COUNT] = {
    { "dog", "Dog", "puppy", 0xFFDCC4, 3, { "red", "sesame", "black" }, 5, { "Hachi", "Kinako", "Biscuit", "Momo", "Taro" } },
    { "bunny", "Bunny", "baby bunny", 0xFFD9E3, 3, { "snow", "cocoa", "ash" }, 5, { "Mochi", "Clover", "Dango", "Pip", "Cotton" } },
    { "lion", "Lion", "lion cub", 0xFFF0B8, 1, { "gold", "", "" }, 5, { "Leo", "Sunny", "Kiba", "Saffron", "Ember" } },
    { "squirrel", "Squirrel", "baby squirrel", 0xF1E2CF, 2, { "red", "grey", "" }, 5, { "Acorn", "Hazel", "Nutmeg", "Kuri", "Pip" } },
    { "capybara", "Capybara", "capybara pup", 0xD4F3EA, 1, { "brown", "", "" }, 5, { "Yuzu", "Mikan", "Onsen", "Kapi", "Pudding" } },
    { "llama", "Llama", "baby llama", 0xE3DAFF, 3, { "cream", "white", "cocoa" }, 5, { "Paco", "Quinoa", "Alpi", "Dolly", "Fluff" } },
    { "panda", "Panda", "panda cub", 0xDDF2CF, 1, { "classic", "", "" }, 5, { "Bao", "Lin Lin", "Bamboo", "Mei", "Dumpling" } },
    { "parrot", "Parrot", "parrot chick", 0xCFE9FF, 3, { "scarlet", "green", "blue" }, 5, { "Kiwi", "Mango", "Pico", "Tango", "Rio" } },
};
const char *const SPECIES_NAME[SP_COUNT] = { "Dog", "Bunny", "Lion", "Squirrel", "Capybara", "Llama", "Panda", "Parrot" };
const char *const SPECIES_BABY[SP_COUNT] = { "puppy", "baby bunny", "lion cub", "baby squirrel", "capybara pup", "baby llama", "panda cub", "parrot chick" };
const char *const NEED_LABEL[6] = { "Hunger", "Happiness", "Energy", "Cleanliness", "Health", "Spirit" };
const char *const NEED_ICON[6] = { "bowl", "smile", "bolt", "drop", "cross", "faith" };
const u32 NEED_COLOR[6] = { 0xFF9F43, 0xFF6B9A, 0xF7B801, 0x3DB8F5, 0x4CC97B, 0xA55BE0 };
const char *const STAGE_LABEL[3] = { "Baby", "Youngster", "Adult" };
const lifespan_t LIFESPANS[4] = { { "1 week", 7, 0, "1w" }, { "3 weeks", 21, 0, "3w" }, { "2 months", 60, 0, "2m" }, { "Until I say", 21, 1, "manual" } };
#endif
