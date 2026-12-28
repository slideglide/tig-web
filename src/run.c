#include "game.h"

#define DEBRIS_COUNT 21
#define SPARKS_PER_FIREWORK 166
#define MAX_SPARKS 1500
#define DEGREES_PER_RADIAN 57.2957795f

typedef struct {
    float x, y, speedX, speedY, rotation;
    int alpha;
} Debris;

static Debris debris[DEBRIS_COUNT];
static int debrisCount;

typedef struct {
    float x, y, speedX, speedY;
    int framesLeft, lifetime, size;
    int startColor, endColor, endAlpha;
} Spark;

static Spark sparks[MAX_SPARKS];
static int nextSpark;

void debris_spawn(float x, float y)
{
    for (debrisCount = 0; debrisCount < DEBRIS_COUNT; debrisCount++) {
        float degrees = rand() % 360;
        float speed = rand() % 5 + 7;
        float radians = degrees / DEGREES_PER_RADIAN;

        debris[debrisCount] =
            (Debris){x, y, speed * cosf(radians), speed * sinf(radians), degrees + 90, OPAQUE};
    }
}

int debris_update(void)
{
    int fadedOut = 0;

    for (int i = 0; i < debrisCount; i++) {
        Debris *piece = &debris[i];

        piece->x += piece->speedX;
        piece->y -= piece->speedY;
        piece->speedX *= 0.9f;
        piece->speedY *= 0.9f;
        piece->alpha = (int)(piece->alpha * 0.95f);
        fadedOut |= !piece->alpha;
    }

    return fadedOut;
}

void debris_clear(void)
{
    debrisCount = 0;
}

void debris_draw(void)
{
    for (int i = 0; i < debrisCount; i++)
        rect(debris[i].x, debris[i].y, 2, 9, debris[i].rotation, 0xff4500, debris[i].alpha);
}

static int random_color(int channelLimit)
{
    int red = rand() % channelLimit;
    int green = rand() % channelLimit;
    int blue = rand() % channelLimit;

    return red << 16 | green << 8 | blue;
}

void fireworks_launch(void)
{
    float x = rand() % 480;
    float y = rand() % 320;

    for (int i = 0; i < SPARKS_PER_FIREWORK; i++) {
        float radians = (rand() % 6283) / 1000.f;
        float speed = (210 + rand() % 141) / 60.f;
        int lifetime = rand() % 120;

        sparks[nextSpark++ % MAX_SPARKS] = (Spark){
            .x = x,
            .y = y,
            .speedX = speed * cosf(radians),
            .speedY = speed * sinf(radians),
            .framesLeft = lifetime,
            .lifetime = lifetime,
            .size = 3 + rand() % 5,
            .startColor = random_color(256),
            .endColor = random_color(52),
            .endAlpha = rand() % 103,
        };
    }
}

void fireworks_update(void)
{
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *spark = &sparks[i];
        if (spark->framesLeft <= 0)
            continue;

        spark->x += spark->speedX;
        spark->y += spark->speedY;
        spark->framesLeft--;
    }
}

void fireworks_clear(void)
{
    memset(sparks, 0, sizeof sparks);
}

void fireworks_draw(void)
{
    for (int i = 0; i < MAX_SPARKS; i++) {
        const Spark *spark = &sparks[i];
        if (spark->framesLeft <= 0)
            continue;

        float left = (float)spark->framesLeft / spark->lifetime;
        int color = 0;

        for (int shift = 0; shift <= 16; shift += 8) {
            int start = spark->startColor >> shift & 0xff;
            int end = spark->endColor >> shift & 0xff;
            color |= (int)(end + (start - end) * left) << shift;
        }

        int alpha = spark->endAlpha + (OPAQUE - spark->endAlpha) * left;

        rect(spark->x, spark->y, spark->size, spark->size, 0, color, alpha);
    }
}

#define MAX_FLAGS 200
#define END_MESSAGE_FRAMES 300

typedef struct {
    float x, y;
    float groundY;
    int alpha;
    int alphaWhenPassed;

    World checkpoint;
} Flag;

SaveData saved;
Run run;

static Flag flags[MAX_FLAGS];
static int flagCount;

static struct {
    int fade;
    int fireworkTimer, nextFirework;
    int messageShown, messageTimer, messageAlpha;
} finale;

void run_level_music(void)
{
    static const int tracks[SLOT_COUNT] = {MUSIC_LEVEL1, MUSIC_LEVEL1, MUSIC_LEVEL2, MUSIC_LEVEL3,
                                           MUSIC_LEVEL4};
    play_music(tracks[run.slot], 0);
}

void run_start(int slot)
{
    run = (Run){.slot = slot, .attempt = 1};
    flagCount = 0;
    debris_clear();
    fireworks_clear();
    popups_reset();
    memset(&finale, 0, sizeof finale);
    world_reset();
    input_reset_interrupt();
}

void flags_shift(int dy)
{
    for (int i = 0; i < flagCount; i++)
        flags[i].y += dy;
}

void flags_to_ground(void)
{
    for (int i = 0; i < flagCount; i++)
        flags[i].y = flags[i].groundY;
}

void flags_scroll(void)
{
    for (int i = 0; i < flagCount; i++) {
        flags[i].x -= SCROLL_SPEED;

        if (flags[i].alpha && flags[i].x < 100)
            flags[i].alpha -= 17;
    }
}

static void add_flag(void)
{
    if (flagCount == MAX_FLAGS)
        return;

    for (int i = 0; i < flagCount; i++)
        flags[i].alphaWhenPassed = flags[i].alpha;

    Flag *flag = &flags[flagCount++];

    flag->x = PLAYER_X;
    flag->y = playerDrawY + 15;
    flag->groundY = flag->y - (world.floorY - FLOOR_Y);
    flag->alpha = flag->alphaWhenPassed = OPAQUE;
    flag->checkpoint = world;
}

static void return_to_last_flag(void)
{
    world = flags[flagCount - 1].checkpoint;

    for (int i = 0; i < flagCount; i++) {
        Flag *flag = &flags[i];

        flag->x = PLAYER_X + flag->checkpoint.distance - world.distance;
        flag->y = flag->groundY - FLOOR_Y + world.floorY;
        flag->alpha = flag->alphaWhenPassed;
    }

    playerDrawY = world.playerY;
}

static void next_attempt(void)
{
    if (run.practice && flagCount) {
        return_to_last_flag();
    } else {
        world_reset();
        input_reset_interrupt();
        run_level_music();
    }
}

void run_place_flag(void)
{
    if (run.exploding || run.paused || run.finished)
        return;

    if (!run.practice) {
        run.practice = 1;
        play_music(MUSIC_PRACTICE, 1);
    }

    add_flag();
}

void run_delete_flag(void)
{
    if (run.paused || flagCount < 2)
        return;

    flagCount--;
    flags[flagCount - 1].alphaWhenPassed = flags[flagCount - 1].alpha = OPAQUE;
}

void leave_practice(void)
{
    run.practice = run.paused = run.exploding = 0;
    flagCount = 0;
    debris_clear();
    next_attempt();
}

void run_set_paused(int paused)
{
    if (run.paused == paused)
        return;

    run.paused = paused;
    sound(SOUND_BOOP);

    if (paused) {
        music_pause(1);
        save();
    } else if (!run.exploding || run.practice) {
        music_pause(0);
    }
}

static int *progress_record(void)
{
    return run.practice ? &saved.practiceProgress[run.slot] : &saved.normalProgress[run.slot];
}

static void die(void)
{
    int percent = world.distance / (run.slot == SLOT_LEVEL4 ? 295 : 311);
    if (percent > *progress_record())
        *progress_record() = percent;

    if (!run.practice)
        music(MUSIC_STOP, 0);

    run.exploding = 1;
    sound(SOUND_EXPLOSION);
    debris_spawn(PLAYER_X, playerDrawY);
    save();
}

static void explode(void)
{
    if (!debris_update())
        return;

    debris_clear();
    run.attempt++;
    saved.totalAttempts++;
    run.exploding = 0;
    next_attempt();
}

static int has_reached_the_end(void)
{
    return (run.slot == SLOT_LEVEL4 && world.distance > 29500) || world.distance > 31100;
}

static int completion_medal(void)
{
    static const int practiceMedals[SLOT_COUNT] = {1, 5, 7, 9, 11};
    static const int normalMedals[SLOT_COUNT] = {4, 6, 8, 10, 12};

    return run.practice ? practiceMedals[run.slot] : normalMedals[run.slot];
}

static void celebrate(void)
{
    if (run.practice && (musicVolume -= 0.005f) > 0)
        music_volume(musicVolume);

    if (++finale.fireworkTimer > finale.nextFirework && finale.messageAlpha == 0 &&
        finale.fade < OPAQUE) {
        finale.nextFirework = rand() % 20 + 20;
        finale.fireworkTimer = 0;
        fireworks_launch();
    }

    if (finale.fade < OPAQUE)
        finale.fade++;

    if (finale.fade > 150)
        unlock_medal(completion_medal());

    if (finale.fade == OPAQUE && !finale.messageShown) {
        finale.messageShown = 1;
        finale.messageTimer = 0;
        fireworks_clear();
    }

    if (!finale.messageShown)
        return;

    if (++finale.messageTimer < END_MESSAGE_FRAMES) {
        if (finale.messageAlpha < OPAQUE)
            finale.messageAlpha += 5;
    } else if (finale.messageTimer > END_MESSAGE_FRAMES && (finale.messageAlpha -= 5) <= 0) {
        finale.messageAlpha = 0;
        menu_open_main();
    }
}

void run_update(void)
{
    if (run.exploding) {
        explode();

        return;
    }

    if (saved.totalJumps > 998)
        unlock_medal(3);

    if (run.attempt >= 500)
        unlock_medal(2);

    if (!run.finished && has_reached_the_end()) {
        run.finished = 1;
        sound(SOUND_FIREWORKS);
        *progress_record() = 100;
        save();
    }

    if (run.finished) {
        celebrate();

        if (screen != SCREEN_GAME)
            return;
    }

    if (world_advance(jumpRequested || run.finished))
        die();
}

static struct {
    int distance, cameraRaised;
    float floorY, playerY, rotation;
} before;

void run_snapshot(void)
{
    before.distance = world.distance;
    before.cameraRaised = world.cameraRaised;
    before.floorY = world.floorY;
    before.playerY = playerDrawY;
    before.rotation = world.rotation;
}

static void draw_objects(const ObjectList *list, const char *image, float dx, float dy)
{
    for (int i = 0; i < list->count; i++) {
        const Object *object = &list->items[i];

        draw(image, object->x + dx, object->y + dy, object->alpha, 0, 1, object->upsideDown ? -1 : 1);
    }
}

static void draw_level(void)
{
    float behind = world.distance - before.distance == SCROLL_SPEED ? renderBehind : 0;
    float dx = SCROLL_SPEED * behind;
    float floorDy = (before.floorY - world.floorY) * behind;
    int cameraMoves = !world.antiGravity && (world.cameraRaised || before.cameraRaised);
    float dy = cameraMoves ? floorDy : 0;
    float playerY = playerDrawY + (before.playerY - playerDrawY) * behind;
    float rotation = world.rotation;

    if (rotation > before.rotation)
        rotation += (before.rotation - rotation) * behind;

    sprite(world.background, SCREEN_CENTER_X, SCREEN_CENTER_Y, OPAQUE);

    if (world.fadingBackground)
        sprite(world.fadingBackground, SCREEN_CENTER_X, SCREEN_CENTER_Y, world.fadingAlpha);

    sprite("floor", SCREEN_CENTER_X, world.floorY + floorDy, OPAQUE);

    if (!run.exploding)
        draw("player", PLAYER_X, playerY, OPAQUE, rotation, 1, 1);

    draw_objects(&world.blocks, "block", dx, dy);
    draw_objects(&world.spikes, "spike", dx, dy);
    draw_objects(&world.pits, "pit", dx, dy);

    for (int i = 0; i < flagCount; i++)
        sprite("flag", flags[i].x + dx, flags[i].y + dy, flags[i].alpha);

    debris_draw();
}

static void draw_finale(void)
{
    sprite("blackrect", SCREEN_CENTER_X, SCREEN_CENTER_Y, finale.fade);
    fireworks_draw();

    if (!finale.messageShown)
        return;

    if (run.practice)
        sprite("endpracticemode", SCREEN_CENTER_X, 182, finale.messageAlpha);
    else
        sprite("endnoflags", SCREEN_CENTER_X, 204, finale.messageAlpha);
}

void run_draw(void)
{
    draw_level();
    draw_hud();

    if (run.finished)
        draw_finale();

    if (run.paused)
        draw_pause_menu();
}
