#include "game.h"

void sprite(const char *image, float x, float y, int alpha)
{
    draw(image, x, y, alpha, 0, 1, 1);
}

int point_inside(const char *image, float x, float y, float pointX, float pointY)
{
    return fabsf(pointX - x) < image_width(image) / 4 &&
           fabsf(pointY - y) < image_height(image) / 4;
}

int touch_is_inside(const char *image, float x, float y)
{
    return point_inside(image, x, y, pointer.startX, pointer.startY) &&
           point_inside(image, x, y, pointer.x, pointer.y);
}

int button(const char *image, const char *pressedImage, float x, float y)
{
    int touched = touch_is_inside(image, x, y) && !fadeDirection;

    sprite(pointer.isDown && touched ? pressedImage : image, x, y, OPAQUE);

    if (!pointer.released || !touched)
        return 0;

    pointer.released = 0;

    return 1;
}

#define POPUP_FADE_STEP 15

typedef struct {
    int timer, alpha;
} Popup;

static Popup medalPopup, hint;
static const char *hintImage;

void unlock_medal(int number)
{
    if (saved.medals[number])
        return;

    saved.medals[number] = 1;
    sound(SOUND_MEDAL);
    medalPopup = (Popup){1, 0};
    save();
}

void show_hint(const char *image)
{
    hintImage = image;
    hint = (Popup){1, 0};
}

int hint_is_visible(void)
{
    return hint.timer != 0;
}

static void animate(Popup *popup, int holdFrames)
{
    if (!popup->timer)
        return;

    if (++popup->timer < holdFrames)
        popup->alpha += popup->alpha < OPAQUE ? POPUP_FADE_STEP : 0;
    else if ((popup->alpha -= POPUP_FADE_STEP) <= 0)
        *popup = (Popup){0, 0};
}

void popups_update(void)
{
    animate(&medalPopup, 120);

    if (!run.paused)
        animate(&hint, 200);
}

void popups_reset(void)
{
    medalPopup.timer = hint.timer = 0;
}

void hint_draw(void)
{
    if (hint.timer)
        sprite(hintImage, SCREEN_CENTER_X, 197, hint.alpha);
}

void medal_popup_draw(void)
{
    if (medalPopup.timer)
        sprite("medalunlocked", SCREEN_CENTER_X, 197, medalPopup.alpha);
}

int boop_button(const char *image, const char *pressedImage, float x, float y)
{
    if (!button(image, pressedImage, x, y))
        return 0;

    sound(SOUND_BOOP);

    return 1;
}

void draw_hud(void)
{
    text("Attempt %d", run.attempt, SCREEN_CENTER_X, 270 + viewMarginY, 26);

    if (run.practice)
        sprite("practicemodeheader", SCREEN_CENTER_X, 305 + viewMarginY, OPAQUE);

    hint_draw();

    if (run.paused || run.finished)
        sprite("menubutton", MENU_BUTTON_X, MENU_BUTTON_Y, OPAQUE);
    else if (button("menubutton", "menubuttonpressed", MENU_BUTTON_X, MENU_BUTTON_Y))
        run_set_paused(1);

    if (!run.paused) {
        if (button("flagbutton", "flagbuttonpressed", FLAG_BUTTON_X, FLAG_BUTTONS_Y))
            run_place_flag();

        if (button("deleteflagbutton", "deleteflagbuttonpressed", DELETE_FLAG_BUTTON_X,
                   FLAG_BUTTONS_Y))
            run_delete_flag();
    }
}

void draw_pause_menu(void)
{
    sprite("blackrect", SCREEN_CENTER_X, SCREEN_CENTER_Y, 230);
    sprite("pausedheader", SCREEN_CENTER_X, 278, OPAQUE);

    if (button("pausedresumebutton", "pausedresumebuttonpressed", SCREEN_CENTER_X, 192))
        run_set_paused(0);

    if (!run.practice) {
        sprite("pausedexitpracticemodebutton", 145, 95, 70);
    } else if (boop_button("pausedexitpracticemodebutton", "pausedexitpracticemodebuttonpressed",
                           145, 95)) {
        leave_practice();
    }

    if (boop_button("pausedmenubutton", "pausedmenubuttonpressed", 335, 95))
        change_screen(SCREEN_MENU);
}
