#include "game.h"

#define SPLASH_FRAMES 60
#define FADE_STEP 5
#define JUMP_INTERRUPT_FRAMES 12

int screen = SCREEN_SPLASH;
int fadeDirection;
static int fadeAlpha;
static int fadeTarget;
static int levelMusicPending;

Pointer pointer;
float viewMarginX, viewMarginY;
float renderBehind;
int jumpRequested;
float musicVolume;
static int jumpHeld;
static int interruptTimer;

void input_hold_jump(int held)
{
    jumpHeld = jumpRequested = held;
}

void input_interrupt_jump(void)
{
    interruptTimer++;
    jumpRequested = 0;
}

void input_reset_interrupt(void)
{
    interruptTimer = 0;
}

void input_update(void)
{
    if (interruptTimer > 0 && ++interruptTimer > JUMP_INTERRUPT_FRAMES) {
        if (jumpHeld)
            jumpRequested = 1;

        interruptTimer = 0;
    }
}

void play_music(int track, int loop)
{
    music(track, loop);
    music_volume(musicVolume = 1);
}

void change_screen(int to)
{
    fadeTarget = to;
    fadeDirection = 1;
    fadeAlpha = 0;
}

void fade_from_black(void)
{
    fadeAlpha = OPAQUE;
    fadeDirection = -1;
}

static void arrive_at_target(void)
{
    run.paused = 0;

    if (fadeTarget == SCREEN_GAME) {
        screen = SCREEN_GAME;
        run_start(run.slot);
        levelMusicPending = 1;
        music(MUSIC_STOP, 0);
    } else {
        menu_open_main();
    }
}

static void update_fade(void)
{
    if (fadeDirection < 0) {
        if ((fadeAlpha -= FADE_STEP) <= 0)
            fadeAlpha = fadeDirection = 0;

        return;
    }

    if (fadeTarget == SCREEN_GAME && screen == SCREEN_MENU && musicVolume > 0) {
        musicVolume = musicVolume > 0.025f ? musicVolume - 0.025f : 0;
        music_volume(musicVolume);
    }

    if ((fadeAlpha += FADE_STEP) >= OPAQUE) {
        fadeAlpha = OPAQUE;
        fadeDirection = -1;
        arrive_at_target();
    }
}

static int splashFrames;

void TO_JS(update)(void)
{
    run_snapshot();
    menu_snapshot();

    if (screen == SCREEN_SPLASH && !fadeDirection)
        splashFrames++;

    popups_update();
    input_update();

    if (screen == SCREEN_MENU)
        menu_update();

    fireworks_update();

    if (fadeDirection) {
        update_fade();
    } else if (screen == SCREEN_GAME && !run.paused) {
        if (levelMusicPending)
            levelMusicPending = 0, run_level_music();

        run_update();
    }
}

static void splash_draw(void)
{
    draw("Default", SCREEN_CENTER_X, SCREEN_CENTER_Y, OPAQUE, -90, 1, 1);

    if (!fadeDirection && (splashFrames >= SPLASH_FRAMES || pointer.released))
        change_screen(SCREEN_MENU);
}

static void draw_screen(void)
{
    switch (screen) {
    case SCREEN_SPLASH:
        splash_draw();
        break;
    case SCREEN_MENU:
        menu_draw();
        break;
    case SCREEN_GAME:
        run_draw();
        break;
    }

    medal_popup_draw();

    if (fadeDirection)
        sprite("blackrect", SCREEN_CENTER_X, SCREEN_CENTER_Y, fadeAlpha);
}

void TO_JS(init)(unsigned seed)
{
    srand(seed);
    musicVolume = 1;
}

void TO_JS(render)(float behind)
{
    renderBehind = behind;
    draw_screen();
    pointer.released = 0;
}

int TO_JS(unlocked_fps)(void)
{
    return saved.unlockedFps;
}

int TO_JS(link_alpha)(void)
{
    if (!menu_on_main_page())
        return 0;

    return fadeDirection ? OPAQUE - fadeAlpha : OPAQUE;
}

void TO_JS(set_view)(float marginX, float marginY)
{
    viewMarginX = marginX;
    viewMarginY = marginY;
}

void *TO_JS(save_ptr)(void)
{
    return &saved;
}

int TO_JS(save_len)(void)
{
    return sizeof saved / sizeof(int);
}

int TO_JS(touch_down)(float x, float y)
{
    pointer.x = pointer.startX = pointer.lastX = x;
    pointer.y = pointer.startY = y;
    pointer.isDown = 1;

    if (screen != SCREEN_GAME)
        return 1;

    return !(run.paused || point_inside("menubutton", MENU_BUTTON_X, MENU_BUTTON_Y, x, y) ||
             point_inside("flagbutton", FLAG_BUTTON_X, FLAG_BUTTONS_Y, x, y) ||
             point_inside("deleteflagbutton", DELETE_FLAG_BUTTON_X, FLAG_BUTTONS_Y, x, y));
}

void TO_JS(touch_move)(float x, float y)
{
    pointer.x = x;
    pointer.y = y;
}

void TO_JS(touch_up)(void)
{
    pointer.isDown = 0;
    pointer.released = 1;
}

void TO_JS(press)(int held)
{
    input_hold_jump(held);
}

enum Key {
    KEY_PAUSE,
    KEY_PLACE_FLAG,
    KEY_DELETE_FLAG
};

void TO_JS(key)(int key)
{
    if (screen != SCREEN_GAME || fadeDirection)
        return;

    if (key == KEY_PAUSE && !run.finished)
        run_set_paused(!run.paused);

    if (key == KEY_PLACE_FLAG)
        run_place_flag();

    if (key == KEY_DELETE_FLAG)
        run_delete_flag();
}

void TO_JS(blur)(void)
{
    if (screen == SCREEN_GAME && !fadeDirection && !run.finished)
        run_set_paused(1);
}
