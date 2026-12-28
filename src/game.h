#ifndef GAME_H
#define GAME_H

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FROM_JS(name) __attribute__((import_name(#name))) name
#define TO_JS(name) __attribute__((export_name(#name))) name

enum Sound {
    SOUND_BOOP,
    SOUND_EXPLOSION,
    SOUND_FIREWORKS,
    SOUND_MEDAL
};

enum Music {
    MUSIC_STOP = -1,
    MUSIC_MENU,
    MUSIC_LEVEL1,
    MUSIC_LEVEL2,
    MUSIC_LEVEL3,
    MUSIC_LEVEL4,
    MUSIC_PRACTICE
};

void FROM_JS(draw)(const char *image, float x, float y, int alpha, float degrees, float scaleX,
                   float scaleY);
float FROM_JS(image_width)(const char *image);
float FROM_JS(image_height)(const char *image);
void FROM_JS(rect)(float x, float y, float halfWidth, float halfHeight, float degrees, int rgb,
                   int alpha);
void FROM_JS(text)(const char *format, int value, float x, float y, int size);
void FROM_JS(sound)(int sound);
void FROM_JS(music)(int track, int loop);
void FROM_JS(music_pause)(int paused);
void FROM_JS(music_volume)(float volume);
void FROM_JS(save)(void);

#define SCREEN_CENTER_X 240
#define SCREEN_CENTER_Y 160
#define OPAQUE 255

extern float viewMarginX, viewMarginY;
extern float renderBehind;
#define MENU_BUTTON_X (38 - viewMarginX)
#define MENU_BUTTON_Y (295 + viewMarginY)
#define FLAG_BUTTON_X 210
#define DELETE_FLAG_BUTTON_X 309
#define FLAG_BUTTONS_Y (44 - viewMarginY)

enum LevelSlot {
    SLOT_LEVEL1,
    SLOT_XBOX,
    SLOT_LEVEL2,
    SLOT_LEVEL3,
    SLOT_LEVEL4,
    SLOT_COUNT
};

enum ItemType {
    ITEM_END,
    ITEM_BLOCK,
    ITEM_SPIKE,
    ITEM_PIT
};

typedef struct {
    int type;
    float x, y;
} Item;

#define PLAYER_X 130
#define PLAYER_GROUND 122
#define FLOOR_Y 107
#define SCROLL_SPEED 6

typedef struct {
    float x, y;
    float groundY;
    int alpha;
    char carriesPlayer;
    char isFirst;
    char upsideDown;
} Object;

#define MAX_OBJECTS 256

typedef struct {
    int count;
    Object items[MAX_OBJECTS];
} ObjectList;

typedef struct {
    ObjectList blocks, spikes, pits;
    float floorY;
    float playerY, velocity, rotation;
    int jumping;
    int cameraRaised;
    int antiGravity;
    int distance;
    int nextItem;
    int nextPitTile;
    const char *background, *fadingBackground;
    int fadingAlpha;
    char firstSpikePending, firstBlockPending;
} World;

extern World world;
extern float playerDrawY;

void world_reset(void);
int world_advance(int wantsToJump);

typedef struct {
    int practiceProgress[SLOT_COUNT];
    int normalProgress[SLOT_COUNT];
    int medals[13];
    int totalJumps, totalAttempts;
    int shownSpikeHint, shownBlockHint;
    int firstSpikeHits, firstBlockHits;
    int unlockedFps;
} SaveData;

extern SaveData saved;

typedef struct {
    int slot;
    int attempt;
    int practice, paused, exploding, finished;
} Run;

extern Run run;

void leave_practice(void);
void draw_hud(void);
void draw_pause_menu(void);
void run_start(int slot);
void run_update(void);
void run_snapshot(void);
void run_draw(void);
void run_set_paused(int paused);
void run_place_flag(void);
void run_delete_flag(void);
void run_level_music(void);

void flags_shift(int dy);
void flags_to_ground(void);
void flags_scroll(void);

void show_hint(const char *image);
int hint_is_visible(void);
void unlock_medal(int number);
void popups_update(void);
void medal_popup_draw(void);
void hint_draw(void);
void popups_reset(void);

void debris_spawn(float x, float y);
int debris_update(void);
void debris_clear(void);
void debris_draw(void);
void fireworks_launch(void);
void fireworks_update(void);
void fireworks_clear(void);
void fireworks_draw(void);

enum Screen {
    SCREEN_SPLASH,
    SCREEN_MENU,
    SCREEN_GAME
};

extern int screen;
extern int fadeDirection;

typedef struct {
    float x, y;
    float startX, startY;
    float lastX;
    int isDown;
    int released;
} Pointer;

extern Pointer pointer;

extern float musicVolume;

extern int jumpRequested;
void input_hold_jump(int held);
void input_interrupt_jump(void);
void input_update(void);
void input_reset_interrupt(void);

void change_screen(int to);
void fade_from_black(void);
void sprite(const char *image, float x, float y, int alpha);
int point_inside(const char *image, float x, float y, float pointX, float pointY);
int touch_is_inside(const char *image, float x, float y);
int button(const char *image, const char *pressedImage, float x, float y);

int boop_button(const char *image, const char *pressedImage, float x, float y);
void play_music(int track, int loop);

void menu_open_main(void);
void menu_update(void);
void menu_snapshot(void);
void menu_draw(void);
int menu_on_main_page(void);

#endif
