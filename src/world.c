#include "game.h"
#include "levels.h"

#define SPAWN_MIN_X 493
#define SPAWN_MAX_X 500
#define REMOVE_X -20
#define PIT_TILE_WIDTH 40
#define PIT_GROUND 100
#define LEVEL_SCALE 0.75f

#define JUMP_VELOCITY -10
#define GRAVITY 0.9f
#define MAX_FALL_SPEED 20
#define SPIN_PER_FRAME 7.5f
#define CAMERA_CEILING 250
#define CEILING_PLAYER_Y 200
#define CEILING_FLOOR_Y 215
#define BLOCK_STAND_OFFSET 29

World world;
float playerDrawY;

static ObjectList *const LISTS[] = {&world.blocks, &world.spikes, &world.pits};
#define LIST_COUNT 3

void world_reset(void)
{
    memset(&world, 0, sizeof world);
    world.floorY = FLOOR_Y;
    world.playerY = playerDrawY = PLAYER_GROUND;
    world.background = "background";
    world.fadingBackground = NULL;
    world.firstSpikePending = world.firstBlockPending = 1;
}

static int level3_between(int from, int to)
{
    return run.slot == SLOT_LEVEL3 && world.distance > from && world.distance <= to;
}

static int level3_is_sinking(void)
{
    return level3_between(10500, 20249);
}

static int level3_is_rising(void)
{
    return level3_between(20250, 30399);
}

static int is_first_level(void)
{
    return run.slot == SLOT_LEVEL1 || run.slot == SLOT_XBOX;
}

static Object *add_object(ObjectList *list, float x, float y, float groundY)
{
    static Object overflow;
    Object *object = list->count < MAX_OBJECTS ? &list->items[list->count++] : &overflow;

    *object = (Object){.x = x, .y = y, .groundY = groundY};

    return object;
}

static int reached_spawn_window(float levelX, float *screenX)
{
    *screenX = roundf(levelX - world.distance);

    return *screenX < SPAWN_MAX_X && *screenX > SPAWN_MIN_X;
}

static void spawn_blocks_and_spikes(void)
{
    const Item *level = LEVELS[run.slot];
    int sunken = level3_is_rising();

    for (; level[world.nextItem].type != ITEM_END; world.nextItem++) {
        const Item *item = &level[world.nextItem];
        if (item->type == ITEM_PIT)
            continue;

        float x;
        if (!reached_spawn_window(item->x * LEVEL_SCALE, &x))
            break;

        float groundY = item->y * LEVEL_SCALE + PLAYER_GROUND;
        float y = groundY - FLOOR_Y + world.floorY;
        if (sunken)
            y -= 400;

        if (world.antiGravity)
            y -= 30;

        int isBlock = item->type == ITEM_BLOCK;
        Object *object = add_object(isBlock ? &world.blocks : &world.spikes, x, y, groundY);
        char *firstPending = isBlock ? &world.firstBlockPending : &world.firstSpikePending;

        object->isFirst = *firstPending;
        *firstPending = 0;

        if (!isBlock)
            object->upsideDown = world.antiGravity;
    }
}

static void spawn_pits(void)
{
    int sunken = level3_is_rising();
    int firstTileOfPit = 0;

    for (const Item *item = LEVELS[run.slot]; item->type != ITEM_END; item++) {
        if (item->type != ITEM_PIT)
            continue;

        float start = item->x, end = item->y;
        int tileCount = end >= (int)start ? (int)(end - (int)start) / PIT_TILE_WIDTH + 1 : 0;

        for (int tile = world.nextPitTile - firstTileOfPit; tile >= 0 && tile < tileCount; tile++) {
            float x;
            float levelX = ((int)start + PIT_TILE_WIDTH * tile) * LEVEL_SCALE;
            if (!reached_spawn_window(levelX, &x))
                return;

            float y = PIT_GROUND - FLOOR_Y + world.floorY;
            if (sunken)
                y -= 400;

            if (world.antiGravity)
                y += 14;

            add_object(&world.pits, x, y, PIT_GROUND)->upsideDown = world.antiGravity;
            world.nextPitTile++;
        }

        firstTileOfPit += tileCount;
    }
}

static void apply_jumping(int wantsToJump)
{
    if (wantsToJump && !world.jumping) {
        saved.totalJumps++;
        world.jumping = 1;
        world.velocity = JUMP_VELOCITY;
    }

    if (!world.jumping)
        return;

    world.playerY += world.antiGravity ? world.velocity : -world.velocity;

    if (world.velocity < MAX_FALL_SPEED)
        world.velocity += GRAVITY;

    world.rotation += SPIN_PER_FRAME;

    int landed = world.antiGravity ? world.playerY > CEILING_PLAYER_Y
                                   : world.playerY < PLAYER_GROUND && !world.cameraRaised;
    if (landed) {
        world.jumping = 0;
        world.playerY = world.antiGravity ? CEILING_PLAYER_Y : PLAYER_GROUND;
        world.rotation = 0;
    }
}

static void shift_vertically(int dy)
{
    for (int list = 0; list < LIST_COUNT; list++)
        for (int i = 0; i < LISTS[list]->count; i++)
            LISTS[list]->items[i].y += dy;

    if (run.practice)
        flags_shift(dy);

    world.floorY += dy;
}

static void return_camera_to_ground(void)
{
    world.playerY = PLAYER_GROUND;
    world.floorY = FLOOR_Y;
    world.cameraRaised = 0;

    for (int list = 0; list < LIST_COUNT; list++)
        for (int i = 0; i < LISTS[list]->count; i++)
            LISTS[list]->items[i].y = LISTS[list]->items[i].groundY;

    if (run.practice)
        flags_to_ground();
}

static void follow_with_camera(void)
{
    if (world.antiGravity)
        return;

    if (world.playerY > CAMERA_CEILING) {
        world.cameraRaised = 1;
        shift_vertically(-(int)(world.playerY - CAMERA_CEILING));
        world.playerY = CAMERA_CEILING;
    } else if (world.playerY < PLAYER_GROUND) {
        shift_vertically((int)(PLAYER_GROUND - world.playerY));
        world.playerY = PLAYER_GROUND;
    }

    if (world.cameraRaised && world.floorY > FLOOR_Y)
        return_camera_to_ground();
}

typedef struct {
    float left, bottom, width, height;
} Box;

static int overlap(Box a, Box b)
{
    return a.left < b.left + b.width && b.left < a.left + a.width &&
           a.bottom < b.bottom + b.height && b.bottom < a.bottom + a.height;
}

static Box box_around(const Object *object, float halfWidth, float halfHeight)
{
    return (Box){object->x - halfWidth, object->y - halfHeight, 2 * halfWidth, 2 * halfHeight};
}

static Box player_box(void)
{
    return (Box){PLAYER_X - 15, playerDrawY - 15, 30, 30};
}

static Box player_deadly_half(void)
{
    float bottom = world.antiGravity ? playerDrawY - 15 : playerDrawY;

    return (Box){PLAYER_X - 15, bottom, 30, 15};
}

static int move_object(Object *object, float floorMargin)
{
    if (object->alpha && object->x < 100)
        object->alpha -= 17;
    else if (object->alpha != OPAQUE && object->x < 480)
        object->alpha += 17;

    if (object->alpha < 0)
        object->alpha = 0;

    if (object->alpha > OPAQUE)
        object->alpha = OPAQUE;

    object->x -= SCROLL_SPEED;

    if (object->x >= REMOVE_X && object->x < 80 && level3_is_sinking())
        object->y -= 6;

    if (object->x < 440 && object->y - world.floorY + floorMargin < object->groundY &&
        level3_is_rising())
        object->y += 20;

    return object->x < 180 && object->x > 80;
}

static void land_on(Object *block)
{
    if (abs((int)(playerDrawY - block->y)) > 1 && world.velocity < 0)
        input_interrupt_jump();

    world.jumping = 0;
    world.playerY = block->y + (world.antiGravity ? -BLOCK_STAND_OFFSET : BLOCK_STAND_OFFSET);
    world.rotation = 0;
    block->carriesPlayer = 1;
}

static void tutorial_hint(int isFirst, int *hits, int *alreadyShown, const char *hintImage)
{
    if (!isFirst) {
        *alreadyShown = 1;
    } else if (++*hits > 1 && !*alreadyShown && !hint_is_visible()) {
        show_hint(hintImage);
        *alreadyShown = 1;
    }
}

static int collide_blocks(void)
{
    int died = 0;
    Box body = player_box(), deadly = player_deadly_half();

    for (int i = 0; i < world.blocks.count; i++) {
        Object *block = &world.blocks.items[i];
        if (!move_object(block, FLOOR_Y))
            continue;

        Box solid = box_around(block, 15, 15);
        if (overlap(deadly, solid)) {
            if (is_first_level()) {
                tutorial_hint(block->isFirst, &saved.firstBlockHits, &saved.shownBlockHint,
                              "hintblocks");
            }

            died = 1;
        } else if (overlap(body, solid)) {
            land_on(block);
        } else if (block->carriesPlayer && !world.jumping) {
            world.jumping = 1;
            world.velocity = 0;
            block->carriesPlayer = 0;
        }
    }

    return died;
}

static int collide_spikes(void)
{
    int died = 0;
    Box deadly = player_deadly_half();

    for (int i = 0; i < world.spikes.count; i++) {
        Object *spike = &world.spikes.items[i];
        if (!move_object(spike, FLOOR_Y))
            continue;

        if (overlap(deadly, box_around(spike, 7.5f, 15)) ||
            overlap(deadly, box_around(spike, 15, 7.5f))) {
            if (is_first_level())
                tutorial_hint(spike->isFirst, &saved.firstSpikeHits, &saved.shownSpikeHint,
                              "hintspikes");

            died = 1;
        }
    }

    return died;
}

static int collide_pits(void)
{
    int died = 0;
    Box body = player_box();

    for (int i = 0; i < world.pits.count; i++) {
        Object *pit = &world.pits.items[i];
        if (!move_object(pit, 7 + FLOOR_Y))
            continue;

        Box surface = {pit->x - 15, pit->y - (world.antiGravity ? 9.5f : 7.5f), 30, 16};
        if (!overlap(body, surface))
            continue;

        if (is_first_level()) {
            if (world.distance > 2999)
                saved.shownSpikeHint = saved.shownBlockHint = 1;
            else if (++saved.firstBlockHits > 2 && !saved.shownBlockHint && !hint_is_visible()) {
                show_hint("hintblocks");
                saved.shownBlockHint = 1;
            }
        }

        died = 1;
    }

    return died;
}

static void remove_offscreen(ObjectList *list)
{
    int kept = 0;

    for (int i = 0; i < list->count; i++)
        if (list->items[i].x >= REMOVE_X)
            list->items[kept++] = list->items[i];

    list->count = kept;
}

static int just_passed(int mark)
{
    return (unsigned)(world.distance - mark) < SCROLL_SPEED;
}

static void update_gravity(void)
{
    if (run.slot != SLOT_LEVEL2)
        return;

    if (just_passed(8641) || just_passed(21441))
        world.antiGravity = 1, world.jumping = 1;

    if (just_passed(17281) || just_passed(25611))
        world.antiGravity = 0, world.jumping = 1;

    if (world.antiGravity)
        world.floorY = world.floorY >= CEILING_FLOOR_Y ? CEILING_FLOOR_Y : world.floorY + 10;
    else if (!world.cameraRaised)
        world.floorY = world.floorY <= FLOOR_Y ? FLOOR_Y : world.floorY - 10;
}

typedef struct {
    int slot, distance;
    const char *image;
} BackgroundChange;

static const BackgroundChange BACKGROUND_CHANGES[] = {
    {SLOT_LEVEL2, 8641, "background3"},  {SLOT_LEVEL2, 17281, "background4"},
    {SLOT_LEVEL2, 21441, "background2"}, {SLOT_LEVEL2, 25611, "background4"},
    {SLOT_LEVEL2, 26801, "background5"}, {SLOT_LEVEL2, 29881, "background"},
    {SLOT_LEVEL3, 9721, "blackrect"},    {SLOT_LEVEL3, 10801, "background2"},
    {SLOT_LEVEL3, 20001, "blackrect"},   {SLOT_LEVEL3, 20401, "background"},
};

static void update_background(void)
{
    for (unsigned i = 0; i < sizeof BACKGROUND_CHANGES / sizeof *BACKGROUND_CHANGES; i++) {
        const BackgroundChange *change = &BACKGROUND_CHANGES[i];
        if (change->slot != run.slot || !just_passed(change->distance))
            continue;

        world.fadingBackground = world.background;
        world.fadingAlpha = OPAQUE;
        world.background = change->image;
    }

    if (world.fadingBackground && (world.fadingAlpha -= 15) <= 0)
        world.fadingBackground = NULL;
}

int world_advance(int wantsToJump)
{
    update_gravity();
    apply_jumping(wantsToJump);
    follow_with_camera();
    playerDrawY = world.playerY;

    world.distance += SCROLL_SPEED;
    spawn_blocks_and_spikes();
    spawn_pits();

    int died = collide_blocks();

    died |= collide_spikes();
    died |= collide_pits();

    if (run.practice)
        flags_scroll();

    for (int list = 0; list < LIST_COUNT; list++)
        remove_offscreen(LISTS[list]);

    update_background();

    return died;
}
