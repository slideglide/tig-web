#include "game.h"

enum Page {
    PAGE_MAIN,
    PAGE_LEVELS,
    PAGE_HOW_TO_PLAY,
    PAGE_MEDALS,
    PAGE_STATS
};

#define HOW_TO_PLAY_PAGES 7
#define MEDAL_PAGES 6
#define STATS_PAGES 6

#define LEVEL_BUTTON_SPACING 204
#define LEVEL_BUTTON_Y 150
#define SCROLL_START 177
#define SCROLL_MAX 200
#define SCROLL_MIN -630

static int page;
static int subpage;
static float scrollX, momentum;
static float previousScrollX;

static void open_page(int newPage)
{
    page = newPage;
    subpage = 1;
    pointer.released = 0;

    if (newPage == PAGE_LEVELS)
        scrollX = SCROLL_START, momentum = 0;
}

void menu_open_main(void)
{
    screen = SCREEN_MENU;
    page = PAGE_MAIN;
    fade_from_black();
    play_music(MUSIC_MENU, 1);
}

int menu_on_main_page(void)
{
    return screen == SCREEN_MENU && page == PAGE_MAIN;
}

static void scroll_level_list(void)
{
    static int stillFrames;
    if (pointer.isDown) {
        float moved = pointer.x - pointer.lastX;

        momentum += moved * 0.125f;
        stillFrames = moved ? 0 : stillFrames + 1;

        if (stillFrames > 2)
            momentum = 0;

        scrollX += moved;
    } else {
        scrollX += momentum;
        momentum *= 0.9f;
    }

    pointer.lastX = pointer.x;

    if (scrollX > SCROLL_MAX)
        scrollX = SCROLL_MAX, momentum = 0;

    if (scrollX < SCROLL_MIN)
        scrollX = SCROLL_MIN, momentum = 0;

    if (fabsf(momentum) < 0.1f)
        momentum = 0;
}

void menu_snapshot(void)
{
    previousScrollX = scrollX;
}

void menu_update(void)
{
    if (page == PAGE_LEVELS)
        scroll_level_list();
}

static void back_to_main_button(float x, float y)
{
    if (boop_button("menumenubutton", "menumenubuttonpressed", x, y))
        open_page(PAGE_MAIN);
}

static void previous_page_button(float x, float y, int pageCount)
{
    if (boop_button("statsbackbutton", "statsbackbuttonpressed", x, y))
        subpage = subpage > 1 ? subpage - 1 : pageCount;
}

static void next_page_button(float x, float y, int pageCount)
{
    if (boop_button("howtoplaynextbutton", "howtoplaynextbuttonpressed", x, y))
        subpage = subpage % pageCount + 1;
}

static void draw_level_list(void)
{
    static const struct {
        const char *image, *pressed;
    } buttons[SLOT_COUNT] = {
        [SLOT_LEVEL1] = {"menustartlevel1button", "menustartlevel1buttonpressed"},
        [SLOT_XBOX] = {"menustartxboxbutton", "menustartxboxbuttonpressed"},
        [SLOT_LEVEL2] = {"menustartlevel2button", "menustartlevel2buttonpressed"},
        [SLOT_LEVEL3] = {"menustartlevel3button", "menustartlevel3buttonpressed"},
        [SLOT_LEVEL4] = {"menustartlevel4button", "menustartlevel4buttonpressed"},
    };

    int xboxUnlocked =
        saved.practiceProgress[SLOT_LEVEL1] == 100 || saved.normalProgress[SLOT_LEVEL1] == 100;

    float drawnX = scrollX + (previousScrollX - scrollX) * renderBehind;

    for (int slot = 0; slot < SLOT_COUNT; slot++) {
        float x = drawnX + LEVEL_BUTTON_SPACING * slot;
        int swiping = fabsf(pointer.x - pointer.startX) > 12;
        int locked = slot == SLOT_XBOX && !xboxUnlocked;
        int touched =
            touch_is_inside(buttons[slot].image, x, LEVEL_BUTTON_Y) && !swiping && !locked;

        sprite(pointer.isDown && touched ? buttons[slot].pressed : buttons[slot].image, x,
               LEVEL_BUTTON_Y, OPAQUE);

        if (pointer.released && touched && !fadeDirection) {
            pointer.released = 0;
            sound(SOUND_BOOP);
            change_screen(SCREEN_GAME);
            run.slot = slot;
        }
    }

    if (!xboxUnlocked)
        sprite("menustartxboxlocked", drawnX + 203, 151, OPAQUE);

    sprite("menustartfade", SCREEN_CENTER_X, 151, OPAQUE);
}

static void draw_main_page(void)
{
    static const struct {
        const char *image, *pressed;
        int x, y, page;
    } buttons[] = {
        {"menustartbutton", "menustartbuttonpressed", 195, 184, PAGE_LEVELS},
        {"menuhowtoplaybutton", "menuhowtoplaybuttonpressed", 345, 184, PAGE_HOW_TO_PLAY},
        {"menumedalsbutton", "menumedalsbuttonpressed", 163, 96, PAGE_MEDALS},
        {"menustatsbutton", "menustatsbuttonpressed", 312, 96, PAGE_STATS},
    };

    for (int i = 0; i < 4; i++)
        if (boop_button(buttons[i].image, buttons[i].pressed, buttons[i].x, buttons[i].y)) {
            open_page(buttons[i].page);
            break;
        }

    int unlocked = saved.unlockedFps;

    if (boop_button(unlocked ? "fpsonbutton" : "fpsoffbutton",
                    unlocked ? "fpsonbuttonpressed" : "fpsoffbuttonpressed", SCREEN_CENTER_X, 40)) {
        saved.unlockedFps = !unlocked;
        save();
    }
}

static void draw_how_to_play_page(void)
{
    static const struct {
        const char *image;
        float x;
    } pages[HOW_TO_PLAY_PAGES] = {
        {"howtoplaypage1", 241}, {"howtoplaypage2", 238}, {"howtoplaypage3", 238},
        {"howtoplaypage4", 240}, {"howtoplaypage5", 240}, {"howtoplaypage6", 240},
        {"howtoplaypage7", 240},
    };

    sprite("howtoplayheader", SCREEN_CENTER_X, 228, OPAQUE);
    sprite(pages[subpage - 1].image, pages[subpage - 1].x, 134, OPAQUE);

    if (subpage == HOW_TO_PLAY_PAGES)
        back_to_main_button(372, 95);
    else
        next_page_button(372, 95, HOW_TO_PLAY_PAGES);
}

static void draw_medals_page(void)
{
    static const struct {
        const char *image;
        float x;
    } pages[MEDAL_PAGES] = {
        {"medalspage1", 243}, {"medalspage2", 244}, {"medalspage3", 247},
        {"medalspage4", 244}, {"medalspage5", 244}, {"medalspage6", 244},
    };

    sprite("medals", SCREEN_CENTER_X, 169, OPAQUE);
    sprite(pages[subpage - 1].image, pages[subpage - 1].x, 148, OPAQUE);

    int leftMedal = subpage == 1 ? 2 : subpage == 2 ? 1 : 2 * subpage - 1;
    int rightMedal = subpage == 1 ? 3 : 2 * subpage;
    if (!saved.medals[leftMedal])
        sprite("medallock", 151, 146, OPAQUE);

    if (!saved.medals[rightMedal])
        sprite("medallock", 333, 146, OPAQUE);

    previous_page_button(162, 66, MEDAL_PAGES);
    next_page_button(318, 66, MEDAL_PAGES);
    back_to_main_button(240, 66);
}

static void draw_progress_bar(int percent, float left, float y)
{
    float fraction = percent / 100.f;

    draw("progressbar", left + 97 * fraction, y, OPAQUE, 0, fraction, 1);
}

static void draw_stats_page(void)
{
    if (subpage == 1) {
        sprite("statspage1", 215, 198, OPAQUE);
        text("%d", saved.totalJumps, 128, 138, 14);
        text("%d", saved.totalAttempts, 249, 138, 14);
    } else {
        static const char *const levelPages[SLOT_COUNT] = {"statspage2", "statspage3", "statspage4",
                                                           "statspage5", "statspage6"};
        int slot = subpage - 2;

        sprite(levelPages[slot], SCREEN_CENTER_X, 228, OPAQUE);
        sprite("statsprogressframe", 193, 153, OPAQUE);
        draw_progress_bar(saved.practiceProgress[slot], 75, 170);
        draw_progress_bar(saved.normalProgress[slot], 76, 112);
        text("%d%%", saved.practiceProgress[slot], 293, 179, 14);
        text("%d%%", saved.normalProgress[slot], 293, 120, 14);
    }

    previous_page_button(130, 75, STATS_PAGES);
    back_to_main_button(240, 75);
    next_page_button(350, 75, STATS_PAGES);
}

void menu_draw(void)
{
    if (page == PAGE_LEVELS)
        draw_level_list();

    sprite("menubackground", SCREEN_CENTER_X, 190, OPAQUE);

    switch (page) {
    case PAGE_MAIN:
        draw_main_page();
        break;
    case PAGE_LEVELS:
        back_to_main_button(240, 30);
        break;
    case PAGE_HOW_TO_PLAY:
        draw_how_to_play_page();
        break;
    case PAGE_MEDALS:
        draw_medals_page();
        break;
    case PAGE_STATS:
        draw_stats_page();
        break;
    }
}
