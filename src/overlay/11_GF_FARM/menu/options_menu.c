/* The farm's option menu: the settings (the sound, the status and the menu's own
 * pages) and the cursors that drive them. */

#include "types.h"
#include "farm_main.h"
#include "farm_state.h"
#include "main.h"
#include "menu_window.h"
#include "options_menu.h"
#include "pad.h"
#include "pad_vibration.h"
#include "screen_fade.h"
#include "sound.h"
#include "sound_request.h"
#include "status_pages.h"
#include "text.h"
#include "text_bank.h"
#include "ui_icons.h"

/* Draw one option label: dimmed unless its option is set to it. */
#define OPTION_LABEL(text, x, y, dimmed) \
    text_draw_semi(window, LOCALIZED(text), x, y, dimmed)
static void options_menu_tick(void);
static void options_main_menu_tick(void);
static void options_main_menu_prompt(s16 row, s16 choice);
static void options_settings_tick(void);
static void options_settings_prompt(s16 raw_first, s16 raw_second);

/* The settings the menu edits. They are copied from the saved options on entry and
 * back on cancel. */
static FarmSettings options_settings;

/* The menu's state: the page on screen (main menu, settings), its closing step, or
 * the opening and closing of the window. */
enum OptionsMenuState {
    OPTIONS_CLOSED = 0,
    OPTIONS_OPENING = 1,
    OPTIONS_MAIN = 0x10,
    OPTIONS_MAIN_CLOSING = 0x11,
    OPTIONS_SETTINGS = 0x20,
    OPTIONS_SETTINGS_CLOSING = 0x21,
    OPTIONS_CLOSING = 0x30
};

/* The rows of the settings menu. */
enum OptionsSettingsRow {
    OPTIONS_ROW_TYPE = 0,
    OPTIONS_ROW_VIBRATION = 1,
    OPTIONS_ROW_SOUND = 2,
    OPTIONS_ROW_STATUS_LATCH = 3,
};

/* The ot layers the window draws in: the page's cursor, text and frame, and the same three
 * for the opening page. */
enum OptionsLayer {
    OPTIONS_LAYER_CURSOR = 20,
    OPTIONS_LAYER_TEXT = 21,
    OPTIONS_LAYER_FRAME = 22,
    OPTIONS_LAYER_START_CURSOR = 23,
    OPTIONS_LAYER_START_TEXT = 24,
    OPTIONS_LAYER_START_FRAME = 25,
};

/* The first message of the main menu's descriptions (one per entry: column 0's five rows,
 * then column 1's), and the bases of the settings' type and row messages. */
#define OPTIONS_MSG_MAIN_BASE 0x367
#define OPTIONS_MSG_TYPE_BASE 0x37B
#define OPTIONS_MSG_ROW_BASE 0x37E

static enum OptionsMenuState options_menu_state = OPTIONS_CLOSED;

static s16 options_main_index = 0;

static s16 options_column = 0;

static s16 options_row = 0;

static s16 options_settings_column = 0;

static s16 options_settings_row = 0;

static void options_state_reset(void) {
    options_menu_state = OPTIONS_CLOSED;
    options_settings_row = OPTIONS_ROW_TYPE;
    options_settings_column = 0;
    options_row = 0;
    options_column = 0;
    options_main_index = 0;
}

/* Open the menu from closed: copy the saved options into options_settings and start the
 * opening page. */
void options_menu_open(void) {
    FarmSettings *destination;
    FarmState *base;

    if (options_menu_state == OPTIONS_CLOSED) {
        options_state_reset();
        options_menu_state = OPTIONS_OPENING;
        destination = &options_settings;
        base = &game_state;
        *destination = base->world.options;
        sound_play(3);
    }
}

/* Close the menu: fill the screen with a dark quad and tick the menu once more. */
void options_menu_close(void) {
    if (options_menu_state != OPTIONS_CLOSED) {
        screen_fill_quad(0xA000, 0xA000, 0xA000);
        text_set_spacing(0, 2);
        options_menu_tick();
        text_set_spacing(0, 0);
    }
}

/* The menu's page handlers, indexed by state / 16 - 1. */
static void (*options_state_handlers[2])(void) = {options_main_menu_tick, options_settings_tick};

/* Per-frame tick of the window. Start closes it from any page (and the window closes
 * once its menu is gone). On the opening page the frame and the prompt are drawn, circle
 * closes and cross opens the page under the cursor (the buttons page, or the settings).
 * Any other state runs its page's tick. */
static void options_menu_tick(void) {
    s32 result;
    u32 mode;
    s32 flags;
    u16 value;
    s32 index;
    s32 handler_index;
    void (**handler)(void);
    FarmState *base;
    if (options_menu_state == OPTIONS_CLOSING) {
        if (menu_get_phase() == TEXT_WINDOW_CLOSED) {
            base = &game_state;
            base->world.options = options_settings;
            menu_reset();
            options_menu_state = OPTIONS_CLOSED;
            farm_unpause();
            game_state.globalFlags |= GLOBAL_FLAG_TRANSITION_END;
            options_apply_settings();
        }
    } else {
        result = menu_phase_is_result();
        if ((result == 1) && (input_pad1->pressed & PAD_START)) {
            options_menu_state = OPTIONS_CLOSING;
            sound_play(3);
            menu_begin_close();
            return;
        }
        mode = options_menu_state;
        if (mode != OPTIONS_OPENING) {
            handler = options_state_handlers;
            handler_index = (mode >> 4) - 1;
            handler[handler_index]();
            return;
        }
        window_frame_draw_at(&current_frame->otTags[0][OPTIONS_LAYER_START_FRAME], 1, 100, 74, 130, 34);
        text_draw_plain(&current_frame->otTags[0][OPTIONS_LAYER_START_TEXT], LOCALIZED(text_bank.messages.how_to_operate_configuration), 112, 78);
        menu_set_sound_enabled(0);
        text_set_input(0);
        menu_request_open(3, 0x3B0);
        index = options_main_index;
        ui_draw_icon_0b_1(&current_frame->otTags[0][OPTIONS_LAYER_START_CURSOR], 108, (index * 14) + 84);
        if (result == mode) {
            flags = input_pad1->pressed;
            if (flags & PAD_CIRCLE) {
                options_menu_state = OPTIONS_CLOSING;
                sound_play(3);
                menu_begin_close();
                return;
            }
            if (flags & PAD_CROSS) {
                menu_begin_close();
                sound_play(0);
                options_menu_state = (options_main_index + 1) * 0x10;
                return;
            }
            flags = input_pad1->triggered;
            index = flags & PAD_DOWN;
            if (index) {
                sound_play(5);
                options_main_index = options_main_index + 1;
            } else if (flags & PAD_UP) {
                options_main_index = options_main_index + 1;
                sound_play(5);
            }
            value = options_main_index;
            options_main_index =
                (value - ((((s32)(((s16)value) + (((u32)(value << 16)) >> 31))) >> 1) * 2));
        }
    }
}

/* The buttons page: a two-column menu, the cursor a column (0 or 1) and a row. Column 0
 * has five rows and column 1 six. While the page is open and the phase is ready, left and
 * right swap the column, up and down step the row with wrap-around, cross closes the page
 * (state 0x11, which then returns to the opening page), and circle backs out to the
 * opening page. Then draw the frame, the text and the cursor. */
static void options_main_menu_tick(void)
{
    s32 rows;
    s32 row;
    s32 next;
    s16 *cursor;

    window_frame_draw_at(&current_frame->otTags[0][OPTIONS_LAYER_FRAME], 1, 20, 55, 280, 105);
    text_set_spacing(0, 2);
    text_draw_plain(&current_frame->otTags[0][OPTIONS_LAYER_TEXT], LOCALIZED(text_bank.messages.how_to_operate_buttons), 32, 59);
    text_set_spacing(0, 0);
    if (options_menu_state == OPTIONS_MAIN && menu_phase_is_result() == 1) {
        if (input_pad1->triggered & (PAD_RIGHT | PAD_LEFT)) {
            options_column = (options_column + 1) % 2;
            sound_play(5);
        }
        rows = 6;
        if (options_column == 0) {
            rows = 5;
            if (options_row == 5) {
                options_row--;
            }
        }
        if (input_pad1->triggered & (PAD_UP | PAD_DOWN)) {
            cursor = &options_row;
            row = *cursor;
            if (!(input_pad1->triggered & PAD_DOWN)) {
                next = row - 1;
                next += rows;
            } else {
                next = row + 1;
            }
            *cursor = next;
            sound_play(5);
        }
        options_row = options_row % rows;
        if (input_pad1->pressed & PAD_CIRCLE) {
            sound_play(1);
            menu_begin_close();
            options_menu_state = OPTIONS_OPENING;
        } else if (input_pad1->pressed & PAD_CROSS) {
            sound_play(0);
            if (options_menu_state == OPTIONS_MAIN) {
                menu_begin_close();
                options_menu_state = OPTIONS_MAIN_CLOSING;
            } else {
                options_menu_state = OPTIONS_MAIN;
            }
        }
    }
    ui_draw_icon_0b_1(&current_frame->otTags[0][OPTIONS_LAYER_CURSOR], options_column * 150 + 28,
                  (options_row + 1) * 14 + 65);
    options_main_menu_prompt(options_column, options_row);
}

/* Show the main menu's prompt for the cursor: while the page is closing, the description
 * of the entry at `column` and `row` (column 0 has five rows, so column 1 starts at +5),
 * then the page's own prompt while it is open. */
static void options_main_menu_prompt(s16 column, s16 row) {
    s32 scaled;

    if (options_menu_state == OPTIONS_MAIN_CLOSING) {
        scaled = column * 5;
        scaled += OPTIONS_MSG_MAIN_BASE;
        menu_request_open(3, row + scaled);
        if (menu_get_phase() == TEXT_WINDOW_CLOSED) {
            menu_begin_close();
            options_menu_state = OPTIONS_MAIN;
        }
    }
    if (options_menu_state == OPTIONS_MAIN) {
        menu_set_sound_enabled(0);
        text_set_input(0);
        menu_request_open(3, 0x3B2);
    }
}

/* The settings menu's handlers for row 2, by column (options_settings_tick). */
static void (*options_row2_handlers[2])(void) = {sound_set_stereo, sound_set_mono};

/* Row 3's handlers, by column: the first sets the status latch, the second resets it. */
static void (*options_row3_handlers[2])(void) = {status_latch_set, status_latch_reset};

/* The settings menu: the cursor is a row (0-3) and a column (three choices in row 0,
 * two in the others). While the menu is in state 0x20 and the phase is ready, up and down
 * step the row, left and right the column, cross applies the column to the row's option
 * (rows 2 and 3 also call that column's handler), triangle leaves the page (state 0x21,
 * which returns to the prompt) and circle backs out to the opening page. Then draw the
 * cursor and the nine labels. */
static void options_settings_tick(void)
{
    s32 ready;
    s32 count;
    s32 columns;
    s32 column;
    s32 flags;
    u_long *window;
    s16 *rowCursor;
    s32 row;
    s16 *columnCursor;
    s32 col;
    s32 next;

    window_frame_draw_at(&current_frame->otTags[0][OPTIONS_LAYER_FRAME], 1, 58, 30, 202, 132);
    text_set_spacing(0, 2);
    text_draw_plain(&current_frame->otTags[0][OPTIONS_LAYER_TEXT], LOCALIZED(text_bank.messages.configuration_screen), 62, 34);
    text_set_spacing(0, 0);
    if (options_menu_state == OPTIONS_SETTINGS && (ready = menu_phase_is_result()) == 1) {
        if (input_pad1->triggered & (PAD_UP | PAD_DOWN)) {
            if (options_settings_column >= 2 && options_settings_row == OPTIONS_ROW_TYPE) {
                options_settings_column = ready;
            }
            rowCursor = &options_settings_row;
            row = *rowCursor;
            count = input_pad1->triggered & PAD_DOWN;
            if (count) {
                row += 1;
            } else {
                row += 3;
            }
            *rowCursor = row;
            sound_play(5);
        }
        options_settings_row = options_settings_row % 4;
        count = 2;
        if (options_settings_row == OPTIONS_ROW_TYPE) {
            count = 3;
        }
        flags = input_pad1->triggered;
        columns = count;
        if (flags & (PAD_LEFT | PAD_RIGHT)) {
            columnCursor = &options_settings_column;
            col = *columnCursor;
            if (!(input_pad1->triggered & PAD_RIGHT)) {
                next = col - 1;
                next += columns;
            } else {
                next = col + 1;
            }
            *columnCursor = next;
            sound_play(5);
        }
        column = options_settings_column % columns;
        options_settings_column = column;
        flags = input_pad1->pressed;
        if (flags & PAD_CIRCLE) {
            menu_begin_close();
            sound_play(1);
            options_menu_state = OPTIONS_OPENING;
        } else if (flags & PAD_CROSS) {
            switch (options_settings_row) {
            case OPTIONS_ROW_TYPE:
                options_settings.messageType = column;
                break;
            case OPTIONS_ROW_VIBRATION:
                if (column == 0 && options_settings.vibration == 0) {
                    pad_set_started(1);
                    pad_vibration_start(0, 0);
                }
                options_settings.vibration = options_settings_column != 1;
                break;
            case OPTIONS_ROW_SOUND:
                options_row2_handlers[column]();
                options_settings.stereo = options_settings_column != 1;
                break;
            case OPTIONS_ROW_STATUS_LATCH:
                options_row3_handlers[column]();
                options_settings.statusLatch = options_settings_column != 1;
                break;
            }
            sound_play(0);
        } else if (flags & PAD_TRIANGLE) {
            sound_play(0);
            if (options_menu_state == OPTIONS_SETTINGS) {
                menu_begin_close();
                options_menu_state = OPTIONS_SETTINGS_CLOSING;
            } else {
                options_menu_state = OPTIONS_SETTINGS;
            }
        }
    }
    ui_draw_icon_0b_1(&current_frame->otTags[0][OPTIONS_LAYER_CURSOR], options_settings_column * 65 + 66,
                  (options_settings_row + 1) * 28 + 40);
    window = &current_frame->otTags[0][OPTIONS_LAYER_TEXT];
    OPTION_LABEL(text_bank.messages.type_1, 70, 62, options_settings.messageType != 0);
    OPTION_LABEL(text_bank.messages.type_2, 135, 62, options_settings.messageType != 1);
    OPTION_LABEL(text_bank.messages.type_3, 200, 62, options_settings.messageType != 2);
    OPTION_LABEL(text_bank.messages.on, 70, 90, options_settings.vibration != 1);
    OPTION_LABEL(text_bank.messages.off, 135, 90, options_settings.vibration != 0);
    OPTION_LABEL(text_bank.messages.stereo, 70, 118, options_settings.stereo != 1);
    OPTION_LABEL(text_bank.messages.mono, 135, 118, options_settings.stereo != 0);
    OPTION_LABEL(text_bank.messages.yes, 70, 146, options_settings.statusLatch != 1);
    OPTION_LABEL(text_bank.messages.no, 135, 146, options_settings.statusLatch != 0);
    options_settings_prompt(options_settings_column, options_settings_row);
}

static void options_settings_prompt(s16 column, s16 row) {
    s32 request;

    if (options_menu_state == OPTIONS_SETTINGS_CLOSING) {
        if (row == 0) {
            request = column + OPTIONS_MSG_TYPE_BASE;
        } else {
            request = row + OPTIONS_MSG_ROW_BASE;
        }
        menu_request_open(3, request);
        if (menu_get_phase() == TEXT_WINDOW_CLOSED) {
            menu_begin_close();
            options_menu_state = OPTIONS_SETTINGS;
        }
    }
    if (options_menu_state == OPTIONS_SETTINGS) {
        menu_set_sound_enabled(0);
        text_set_input(0);
        menu_request_open(3, 0x3B3);
    }
}

/* Apply the saved options: vibration, stereo or mono sound and the status latch. */
void options_apply_settings(void) {
    if (game_state.world.options.vibration != 0) {
        pad_set_started(1);
    } else {
        pad_set_started(0);
    }
    if (game_state.world.options.stereo != 0) {
        sound_set_stereo();
    } else {
        sound_set_mono();
    }
    if (game_state.world.options.statusLatch != 0) {
        status_latch_set();
    } else {
        status_latch_reset();
    }
}
#if defined(VBTN_NATIVE) && VBTN_ENHANCE
#include "player.h"
#include <string.h>
/* Encode labels for the existing game font, as text_char_code does. */
static void vbtn_text_label(u_long *ot, const char *label, s16 x, s16 y)
{
    u16 glyphs[32];
    unsigned count = 0;

    while (*label && count < sizeof(glyphs) / sizeof(*glyphs) - 1) {
        char c = *label++;
        glyphs[count++] = c == ' ' ? TEXT_CODE_SPACE :
                          c == '?' ? 0x62 :
                          c == ':' ? 0x66 :
                          c >= 'a' && c <= 'z' ? 0x20 + c - 'a' :
                          c >= '0' && c <= '9' ? 0x40 + c - '0' : c - 'A';
    }
    glyphs[count] = TEXT_END;
    text_draw_plain(ot, glyphs, x, y);
}
extern const char *vbtn_menu_option(int option, int change);
extern void vbtn_menu_exit(void);
extern int vbtn_window_escape(void);

enum VanillaMenuPage {
    VANILLA_CLOSED, VANILLA_PAUSE, VANILLA_CATEGORIES, VANILLA_DISPLAY,
    VANILLA_AUDIO, VANILLA_GRAPHICS, VANILLA_TRAINER, VANILLA_TITLE, VANILLA_EXIT
};

static enum VanillaMenuPage page;
static int row, dialog_row, failed, escape_pressed;
static s32 dialog_frame;
static int dialog_ready, dialog_closing;
static void vbtn_farm_settings_draw(void);
extern void vbtn_status_open(void (*draw)(void));
extern void vbtn_status_close(void);
extern void vbtn_status_close_to_title(void);

#ifdef VBTN_MOD_TRAINER
#include "event_flags.h"
#include "greenhouse.h"
#include "name_entry.h"
#define VANILLA_PAUSE_ROWS 5

/* The test menu: each row changes the running game, through the game's own functions where one does
 * the job. The rows of the time page wait until the menu has closed and the farm runs again. */
enum TrainerPage { TRAINER_PLAYER, TRAINER_NEW_ANIMAL, TRAINER_ANIMALS, TRAINER_FARM, TRAINER_TIME, TRAINER_PAGES };
enum TrainerPending { TRAINER_NONE, TRAINER_SKIP_HOUR, TRAINER_SLEEP };

static const struct {
    const char *title;
    const char *rows[5];
} trainer_pages[TRAINER_PAGES] = {
    {"Trainer: Player", {"Add 10000 G", "Full energy", "Max tools", "Full friendship"}},
    {"Trainer: New animal", {"Cow", "Sheep", "Chicken"}},
    {"Trainer: Animals", {"Make all young", "Make all adult", "Full hearts", "Heal and feed", "Birth tomorrow"}},
    {"Trainer: Farm", {"Water all", "Grow one day", "Ripen crops", "Fill stocks"}},
    {"Trainer: Time", {"Skip one hour", "Tomorrow", "Go to sleep"}},
};
static const s16 trainer_kinds[] = {ITEM_COW, ITEM_SHEEP, ITEM_CHICKEN};
static int trainer_page, trainer_pending, trainer_naming;
static u16 trainer_name[NAME_LENGTH];
static const char *trainer_message;

static const char *trainer_player(int action)
{
    FarmPlayer *player = &game_state.player;

    switch (action) {
    case 0:
        estate_gold_change(10000, 0);
        break;
    case 1:
        player->stamina = player->maxStamina;
        player->fatigue = 0;
        break;
    case 2:
        for (int i = 0; i < PLAYER_TOOL_KINDS; ++i)
            player->toolExp[i] = 0xFFFF;
        break;
    case 3:
        for (int i = 0; i < CHARACTER_COUNT; ++i) {
            game_state.villagers[i].friendship = FRIENDSHIP_MAX;
            game_state.villagers[i].affection = 0xFFFF;
        }
        break;
    }
    return "Done";
}

/* `days` is the record's age: cows and sheep count it in growthDays, chickens in pregnancy. */
static int trainer_animal(FarmActor *actor, int action, u16 *sick, u16 *days, int young, int adult)
{
    if (actor->flags & (ACTOR_FLAG_HELD | ACTOR_FLAG_IN_EVENT))
        return 0;
    switch (action) {
    case 0:
        *days = young;
        break;
    case 1:
        *days = adult;
        break;
    case 2:
        actor->affection = 255;
        return 1;
    case 3:
        *sick = 0;
        actor->flags |= ACTOR_FLAG_FED_TODAY;
        break;
    }
    actor->sprite.source = 0; /* the next tick loads the sprite of the new age or health */
    return 1;
}

static const char *trainer_animals(int action)
{
    int changed = 0;

    for (int i = 0; i < MAX_LIVESTOCK; ++i) {
        FarmLivestock *animal = &game_state.animals.livestock[i];
        int sheep = animal->actor.kind == ITEM_LAMB || animal->actor.kind == ITEM_SHEEP;

        if (animal->actor.kind == ITEM_NOTHING || (action == 0 && animal->pregnancy != 0))
            continue;
        if (action == 4) {
            if (animal->pregnancy != 0) {
                animal->pregnancy = LIVESTOCK_GESTATION_DAYS - 1;
                ++changed;
            }
        } else if (trainer_animal(&animal->actor, action, &animal->daysSick, &animal->growthDays, 0, 28)) {
            ++changed;
            if (action < 2)
                animal->actor.kind = sheep ? (action ? ITEM_SHEEP : ITEM_LAMB) : (action ? ITEM_COW : ITEM_CALF);
        }
    }
    for (int i = 0; i < MAX_CHICKENS && action < 4; ++i) {
        FarmChicken *animal = &game_state.animals.chickens[i];

        if ((animal->actor.kind == ITEM_CHICKEN || animal->actor.kind == ITEM_CHICK) &&
            !(animal->actor.flags & ACTOR_FLAG_CLAIMED) &&
            trainer_animal(&animal->actor, action, &animal->daysSick, &animal->pregnancy, 3, 10)) {
            ++changed;
            if (action < 2)
                animal->actor.kind = action ? ITEM_CHICKEN : ITEM_CHICK;
        }
    }
    return changed ? "Done" : action == 4 ? "No pregnant animal" : "No animal to change";
}

static const char *trainer_farm(int action)
{
    if (action == 3) {
        FarmEstate *estate = &game_state.progress.estate;
        estate->lumber = estate->fodder = estate->fishFood = estate->chickenFeed = ESTATE_STOCK_MAX;
        return "Done";
    }
    for (int which = 0; which < 2; ++which) {
        int rows = which ? GREENHOUSE_SIZE : FIELD_ROWS, cols = which ? GREENHOUSE_SIZE : FIELD_COLS;

        if (which && game_state.progress.estate.greenhouseLevel == 0)
            break;
        for (int i = 0; i < rows * cols; ++i) {
            FarmFieldTile *tile = field_tile_at(which, i % cols, i / cols);

            if (action < 2) {
                if (tile->ground == ITEM_TILLED_SOIL)
                    tile->ground = ITEM_WATERED_SOIL;
                else if (tile->ground == ITEM_SOWN_SOIL)
                    tile->ground = ITEM_WATERED_SOWN_SOIL;
            } else if (tile->value != FIELD_TILE_GROWN && item_is_seed(tile->value)) {
                tile->kind = game_state.cropTable[game_state.itemInfo[tile->value].crop].grownStage;
                tile->unused5 = 0; /* the days watered at this stage */
            }
        }
    }
    if (action == 1)
        field_daily_tick();
    /* Elsewhere the soil's pictures are made when the area loads. */
    if (farm_area.mode.place.location == PLACE_FARM)
        picture_cells_tick();
    else if (farm_area.mode.place.location == PLACE_GREENHOUSE)
        greenhouse_update_cells();
    return "Done";
}

static const char *trainer_time(int action)
{
    if (action == 1) {
        game_state.world.weatherTomorrow = (game_state.world.weatherTomorrow + 1) % 5;
        return NULL;
    }
    if (action == 0 && game_state.progress.clock.time.hm.hour == 5)
        return "Not before 6:00"; /* the new day starts there, and only sleep runs the night */
    if (action == 2 && (game_state.player.stateFlags & PLAYER_FLAG_RIDING))
        return "Not on the horse";
    trainer_pending = action ? TRAINER_SLEEP : TRAINER_SKIP_HOUR;
    page = VANILLA_CLOSED;
    vbtn_status_close();
    return NULL;
}

static void trainer_run_pending(void)
{
    if (trainer_pending == TRAINER_SKIP_HOUR) {
        clock_fast_forward_unflagged(60);
    } else { /* what the bed does when the player lies down */
        farm_area.mode.eventMode = FARM_MODE_SLEEP;
        fade_start_out(30, 0, 2);
        sound_fade_out(30);
        game_state.player.stateFlags |= PLAYER_FLAG_SCENE_CHANGE;
        event_flag_set(EVENT_FLAG_OVERNIGHT, 1);
    }
    trainer_pending = TRAINER_NONE;
}

static const char *trainer_new_animal(int action)
{
    if (action == 2 ? !farm_chicken_find_free() : !livestock_find_free())
        return "No room left";
    trainer_naming = 1;
    name_entry_reset();
    name_entry_start_cancellable(trainer_name);
    return NULL;
}

/* The name screen, as the shops run it. */
static void trainer_name_step(void)
{
    s32 step = name_entry_step();

    if (step == NAME_STEP_EDITING)
        return;
    trainer_naming = 0;
    if (step == NAME_STEP_ACCEPTED) {
        FarmActor *animal = farm_action_create(trainer_kinds[row], -1);

        if (animal)
            memcpy(animal->name, trainer_name, sizeof(trainer_name));
        trainer_message = animal ? "Done" : "No room left";
    }
}

static void trainer_draw(int esc)
{
    static const char *const weather[] = {"Sunny", "Rain", "Snow", "Storm", "Blizzard"};
    static const char *(*const actions[])(int) = {
        trainer_player, trainer_new_animal, trainer_animals, trainer_farm, trainer_time
    };
    u32 pressed = input_pad1->pressed, triggered = input_pad1->triggered;
    u_long *ot = current_frame->otTags[0];
    int count = 0;

    if (trainer_naming) {
        trainer_name_step();
        return;
    }
    while (count < 5 && trainer_pages[trainer_page].rows[count])
        ++count;
    if (esc || (pressed & PAD_CIRCLE)) {
        sound_play(1);
        page = VANILLA_PAUSE;
        row = VANILLA_PAUSE_ROWS - 1;
        trainer_message = NULL;
        return;
    }
    if (triggered & (PAD_LEFT | PAD_RIGHT)) {
        trainer_page = (trainer_page + ((triggered & PAD_RIGHT) ? 1 : TRAINER_PAGES - 1)) % TRAINER_PAGES;
        row = 0;
        trainer_message = NULL;
        sound_play(SOUND_MENU_CURSOR);
        return;
    }
    if (triggered & (PAD_UP | PAD_DOWN)) {
        row = (row + count + ((triggered & PAD_DOWN) ? 1 : -1)) % count;
        trainer_message = NULL;
        sound_play(SOUND_MENU_CURSOR);
    } else if (pressed & PAD_CROSS) {
        sound_play(SOUND_MENU_CONFIRM);
        trainer_message = actions[trainer_page](row);
        if (page == VANILLA_CLOSED || trainer_naming)
            return;
    }

    const char *title = trainer_pages[trainer_page].title;
    window_frame_draw_at(&ot[28], 1, 25, 24, 270, 126);
    window_frame_draw_at(&ot[27], 1, 25, 158, 270, 66);
    ot += OPTIONS_LAYER_TEXT;
    vbtn_text_label(ot, title, 160 - (s16)strlen(title) * 4, 35);
    for (int i = 0; i < count; ++i)
        vbtn_text_label(ot, trainer_pages[trainer_page].rows[i], 55, 58 + 17 * i);
    if (trainer_page == TRAINER_TIME)
        vbtn_text_label(ot, weather[game_state.world.weatherTomorrow % 5], 174, 75);
    vbtn_text_label(ot, "Left Right: Change Page", 43, 168);
    vbtn_text_label(ot, "Cross: Select", 43, 180);
    vbtn_text_label(ot, "Circle: Go Back", 43, 192);
    if (trainer_message)
        vbtn_text_label(ot, trainer_message, 43, 205);
    ui_draw_icon_0b_1(&current_frame->otTags[0][OPTIONS_LAYER_CURSOR], 43, 58 + 17 * row);
}
#else
#define VANILLA_PAUSE_ROWS 4
#endif

void vbtn_farm_settings_tick(void)
{
    static int escape_held;
    int held = vbtn_window_escape();
    int esc = held && !escape_held;
    escape_held = held;
    escape_pressed = esc;

    if (page == VANILLA_CLOSED) {
#ifdef VBTN_MOD_TRAINER
        esc |= trainer_pending;
#endif
        if (!esc || farm_area.mode.view != FARM_VIEW_NORMAL ||
            farm_area.mode.eventMode != FARM_MODE_IDLE ||
            !fade_is_settled() ||
            (game_state.player.stateFlags & (PLAYER_FLAG_NO_INPUT | PLAYER_FLAG_SCRIPTED |
                                             PLAYER_FLAG_AUTO_WALK)) ||
            !current_frame->otTags[0] || current_frame->otTagCounts[0] <= OPTIONS_LAYER_FRAME ||
            (game_state.globalFlags & (GLOBAL_FLAG_PAUSED | GLOBAL_FLAG_MENU_OPEN |
                                      GLOBAL_FLAG_TRANSITION | GLOBAL_FLAG_DEMO_START |
                                      GLOBAL_FLAG_INPUT_REPLAY)))
            return;
#ifdef VBTN_MOD_TRAINER
        if (trainer_pending) {
            trainer_run_pending();
            return;
        }
#endif
        game_state.globalFlags |= GLOBAL_FLAG_PAUSED | GLOBAL_FLAG_MENU_OPEN;
        page = VANILLA_PAUSE;
        row = failed = escape_pressed = 0;
        vbtn_status_open(vbtn_farm_settings_draw);
    }
}

static void vbtn_farm_settings_draw(void)
{
    static const char *const labels[][5] = {
        {"Resume", "Settings", "Back to Title", "Exit", "Trainer"},
        {"Display", "Audio", "Graphics"},
        {"Window mode", "Resolution", "FPS"},
        {"Mute"},
        {"Smoothing", "Sprite scaling", "Renderer"}
    };
    static const int rows[] = {VANILLA_PAUSE_ROWS, 3, VBTN_FIXED_DISPLAY ? 2 : 3, 1, VBTN_FIXED_DISPLAY ? 1 : 3};
    static const char *const titles[] = {"Paused", "Settings", "Display", "Audio", "Graphics"};
    static const int settings[][5] = {
        {-1, -1, -1, -1, -1}, {-1, -1, -1}, {4, 5, 0}, {1}, {2, 6, 3}
    };
    u32 pressed = input_pad1->pressed;
    int esc = escape_pressed;
    escape_pressed = 0;
#ifdef VBTN_MOD_TRAINER
    if (page == VANILLA_TRAINER) {
        trainer_draw(esc);
        input_pad1->pressed = input_pad1->triggered = 0;
        return;
    }
#endif
    int count = page >= VANILLA_TITLE ? 2 : rows[page - 1];
    int first = VBTN_FIXED_DISPLAY && (page == VANILLA_DISPLAY || page == VANILLA_GRAPHICS) ? 1 : 0;
    int option = page >= VANILLA_TITLE ? -1 : settings[page - 1][first + row];
    int confirm = pressed & PAD_CROSS;
    if (page >= VANILLA_TITLE) {
        if (dialog_ready && !dialog_closing) {
            if (esc || (pressed & PAD_CIRCLE) || confirm) {
                dialog_closing = confirm && !esc && !(pressed & PAD_CIRCLE) && dialog_row == 1 ? 2 : 1;
                dialog_frame = 0;
                sound_play(dialog_closing == 2 ? SOUND_MENU_CONFIRM : 1);
            } else if (input_pad1->triggered & (PAD_UP | PAD_DOWN)) {
                dialog_row ^= 1;
                sound_play(SOUND_MENU_CURSOR);
            }
        }
    } else if (esc || (pressed & PAD_CIRCLE) || (confirm && page == VANILLA_PAUSE && row == 0)) {
        sound_play(1);
        if (page == VANILLA_PAUSE) {
            page = VANILLA_CLOSED;
            vbtn_status_close();
        } else {
            page = page == VANILLA_CATEGORIES ? VANILLA_PAUSE : VANILLA_CATEGORIES;
        }
        row = failed = 0;
    } else if (confirm && (page == VANILLA_PAUSE || page == VANILLA_CATEGORIES)) {
        static const enum VanillaMenuPage pause_pages[] = {
            VANILLA_CLOSED, VANILLA_CATEGORIES, VANILLA_TITLE, VANILLA_EXIT, VANILLA_TRAINER
        };
        sound_play(0);
        page = page == VANILLA_PAUSE ? pause_pages[row] : VANILLA_DISPLAY + row;
        if (page >= VANILLA_TITLE) {
            dialog_row = 0;
            dialog_frame = dialog_ready = dialog_closing = 0;
        } else
            row = 0;
        failed = 0;
    } else if (input_pad1->triggered & (PAD_UP | PAD_DOWN)) {
        row = (row + count + ((input_pad1->triggered & PAD_DOWN) ? 1 : -1)) % count;
        failed = 0;
        sound_play(5);
    } else if (option >= 0 && (confirm || (pressed & (PAD_LEFT | PAD_RIGHT)))) {
        failed = vbtn_menu_option(option, (pressed & PAD_LEFT) ? -1 : 1) == 0;
        sound_play(failed ? 1 : 0);
    }

    const u32 consumed = PAD_ARROWS_MASK | PAD_CROSS | PAD_CIRCLE | PAD_START;
    input_pad1->pressed &= ~consumed;
    input_pad1->triggered &= ~consumed;
    if (page == VANILLA_CLOSED || page == VANILLA_TRAINER)
        return;
    u_long *ot = current_frame->otTags[0];
    if (page >= VANILLA_TITLE) {
        if (menu_box_animate(&ot[19], 1, 64, 65, 192, 110, &dialog_frame, 6, !dialog_closing)) {
            if (dialog_closing) {
                if (dialog_closing == 2) {
                    if (page == VANILLA_EXIT)
                        vbtn_menu_exit();
                    else {
                        page = VANILLA_CLOSED;
                        vbtn_status_close_to_title();
                        return;
                    }
                }
                page = VANILLA_PAUSE;
            } else {
                dialog_ready = 1;
                int exit_game = page == VANILLA_EXIT;
                const char *prompt = exit_game ? "Exit game?" : "Return to title?";
                vbtn_text_label(&ot[18], prompt, 160 - (s16)strlen(prompt) * 4, 76);
                vbtn_text_label(&ot[18], "Unsaved progress", 80, 96);
                vbtn_text_label(&ot[18], "will be lost", 80, 112);
                vbtn_text_label(&ot[18], "Cancel", 96, 133);
                vbtn_text_label(&ot[18], exit_game ? "Exit Game" : "Return to Title", 96, 151);
                ui_draw_icon_0b_1(&ot[17], 84, 133 + 18 * dialog_row);
            }
        }
        return;
    }
    int pause = page == VANILLA_PAUSE;
    s16 left = pause ? 109 : 55;
    s16 top = pause ? 83 : 58;
    s16 more = 17 * (VANILLA_PAUSE_ROWS - 4);
    count = rows[page - 1];
    if (pause) {
        window_frame_draw_at(&ot[28], 1, 84, 53, 152, 101 + more);
        window_frame_draw_at(&ot[27], 1, 84, 160 + more, 152, 27);
    } else {
        window_frame_draw_at(&ot[28], 1, 25, 24, 270, 126);
        window_frame_draw_at(&ot[27], 1, 25, 158, 270, 66);
    }
    const char *title = titles[page - 1];
    first = VBTN_FIXED_DISPLAY && (page == VANILLA_DISPLAY || page == VANILLA_GRAPHICS) ? 1 : 0;
    vbtn_text_label(&ot[OPTIONS_LAYER_TEXT], title,
                    160 - (s16)strlen(title) * 4, pause ? 63 : 35);
    for (int i = 0; i < count; ++i) {
        s16 y = top + 17 * i;
        vbtn_text_label(&ot[OPTIONS_LAYER_TEXT], labels[page - 1][first + i], left, y);
        int setting = settings[page - 1][first + i];
        if (setting >= 0)
            vbtn_text_label(&ot[OPTIONS_LAYER_TEXT], vbtn_menu_option(setting, 0), 174, y);
    }
    ui_draw_icon_0b_1(&ot[OPTIONS_LAYER_CURSOR], left - 12, top + 17 * row);
    static u16 cross[] = {0x006E, TEXT_END};
    static u16 circle[] = {0x006D, TEXT_END};

    /* The Rucksack hint uses the letter D and the game button glyphs. */
    u_long *help = &ot[OPTIONS_LAYER_TEXT];
    if (pause) {
        text_draw_plain(help, cross, 101, 166 + more);
        vbtn_text_label(help, "Select", 114, 166 + more);
        text_draw_plain(help, circle, 174, 166 + more);
        vbtn_text_label(help, "Back", 187, 166 + more);
        return;
    }
    if (!VBTN_FIXED_DISPLAY)
        vbtn_text_label(help, "D", 43, 168);
    text_draw_plain(help, cross, 43, 180);
    text_draw_plain(help, circle, 43, 192);
    vbtn_text_label(help, VBTN_FIXED_DISPLAY ? "Stick: Move Cursor" : "Button: Move Cursor",
                    VBTN_FIXED_DISPLAY ? 43 : 56, 168);
    vbtn_text_label(help, "Button: Select Item", 56, 180);
    vbtn_text_label(help, "Button: Go Back", 56, 192);
    if (page == VANILLA_GRAPHICS && row == 2)
        vbtn_text_label(help, failed ? "Change failed" : "Applies on restart", left, top + 36);
    else if (failed)
        vbtn_text_label(help, "Change failed", 43, 205);
}
#endif
