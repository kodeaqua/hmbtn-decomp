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
#define LABEL_CENTERED -1       /* for x: in the middle of the screen */
#define LABEL_ENDS_AT(x) (-(x)) /* for x: the label's right edge */
/* The label in the chosen language; `glyphs` holds it when that is the game's own. */
u16 *vbtn_label_glyphs(const char *label, u16 glyphs[LABEL_GLYPHS])
{
    unsigned count = 0;

    while (*label && count < LABEL_GLYPHS - 1) {
        char c = *label++;
        glyphs[count++] = c == ' ' ? TEXT_CODE_SPACE :
                          c == '?' ? 0x62 :
                          c == ':' ? 0x66 :
                          c >= 'a' && c <= 'z' ? 0x20 + c - 'a' :
                          c >= '0' && c <= '9' ? 0x40 + c - '0' : c - 'A';
    }
    glyphs[count] = TEXT_END;
    return vbtn_text(glyphs);
}

/* Draw a label unless `ot` is NULL. Returns its width in the chosen language. */
s16 vbtn_text_label(u_long *ot, const char *label, s16 x, s16 y)
{
    u16 glyphs[LABEL_GLYPHS], *text = vbtn_label_glyphs(label, glyphs);
    s16 width = 0;

    while (text[width / 8] != TEXT_END)
        width += 8;
    if (x < 0)
        x = x == LABEL_CENTERED ? 160 - width / 2 : -x - width;
    if (ot)
        text_draw_plain(ot, text, x, y);
    return width;
}

/* The menu's window in the middle of the screen with `count` rows, and above it a box for the title.
 * Returns the first row's y. */
#define MENU_ROW_STEP 17
#define MENU_WIDE 270
#define MENU_NARROW 152
#define MENU_LEFT(w) ((320 - (w)) / 2)
static s16 vbtn_menu_window(const char *title, int count, s16 w)
{
    u_long *ot = current_frame->otTags[0];
    s16 h = 11 + MENU_ROW_STEP * count, y = (240 - h) / 2;
    s16 title_w;

    window_frame_draw_at(&ot[28], 1, MENU_LEFT(w), y, w, h);
    title_w = vbtn_text_label(&ot[OPTIONS_LAYER_TEXT], title, LABEL_CENTERED, y - 20) + 32;
    window_frame_draw_at(&ot[28], 1, MENU_LEFT(title_w), y - 24, title_w, 20);
    return y + 8;
}

/* The buttons in a box of their own at the bottom, and above it a box for `info`, if there is any. */
static void vbtn_menu_help(const char *info)
{
    static u16 cross[] = {0x006E, TEXT_END};
    static u16 circle[] = {0x006D, TEXT_END};
    u_long *frame = &current_frame->otTags[0][27], *ot = &current_frame->otTags[0][OPTIONS_LAYER_TEXT];
    s16 select = vbtn_text_label(NULL, "Select", 0, 0);
    s16 x = 160 - (select + vbtn_text_label(NULL, "Back", 0, 0) + 40) / 2;

    window_frame_draw_at(frame, 1, MENU_LEFT(MENU_NARROW), 206, MENU_NARROW, 20);
    text_draw_plain(ot, cross, x, 210);
    vbtn_text_label(ot, "Select", x + 12, 210);
    x += select + 28;
    text_draw_plain(ot, circle, x, 210);
    vbtn_text_label(ot, "Back", x + 12, 210);
    if (info) {
        s16 w = vbtn_text_label(ot, info, LABEL_CENTERED, 186) + 24;
        window_frame_draw_at(frame, 1, MENU_LEFT(w), 182, w, 20);
    }
}
extern const char *vbtn_menu_option(int option, int change);
extern void vbtn_menu_exit(void);
extern int vbtn_window_escape(void);
extern int vbtn_resume_pending(void);
extern void resume_keep(void);
#define RESUME_KEEP_FRAMES 60

enum VanillaMenuPage {
    VANILLA_CLOSED, VANILLA_PAUSE, VANILLA_CATEGORIES, VANILLA_DISPLAY,
    VANILLA_AUDIO, VANILLA_GRAPHICS, VANILLA_SAVES, VANILLA_CONTROLS,
    VANILLA_HUD, VANILLA_QUIT, VANILLA_TRAINER, VANILLA_TITLE, VANILLA_EXIT
};

static enum VanillaMenuPage page;
static int row, dialog_row, failed, escape_pressed;
static s32 dialog_frame;
static int dialog_ready, dialog_closing;
static void vbtn_farm_settings_draw(void);
extern void vbtn_status_open(void (*draw)(void));
extern void vbtn_status_close(void);
extern void vbtn_status_close_to_title(void);

/* NULL for a record without a name. */
const char *const vbtn_villager_names[CHARACTER_COUNT] = {
    [CHARACTER_JEFF] = "Jeff", [CHARACTER_SASHA] = "Sasha", [CHARACTER_KAREN] = "Karen",
    [CHARACTER_SAIBARA] = "Saibara", [CHARACTER_GRAY] = "Gray", [CHARACTER_DOUG] = "Doug",
    [CHARACTER_ANN] = "Ann", [CHARACTER_DOCTOR] = "Doctor", [CHARACTER_ELLI] = "Elli",
    [CHARACTER_PASTOR_CARTER] = "Pastor Carter", [CHARACTER_CLIFF] = "Cliff", [CHARACTER_BASIL] = "Basil",
    [CHARACTER_ANNA] = "Anna", [CHARACTER_MARY] = "Mary", [CHARACTER_BARLEY] = "Barley",
    [CHARACTER_MAY] = "May", [CHARACTER_MAYOR_THOMAS] = "Mayor Thomas", [CHARACTER_LILLIA] = "Lillia",
    [CHARACTER_RICK] = "Rick", [CHARACTER_POPURI] = "Popuri", [CHARACTER_DUKE] = "Duke",
    [CHARACTER_MANNA] = "Manna", [CHARACTER_ELLEN] = "Ellen", [CHARACTER_GOTZ] = "Gotz",
    [CHARACTER_KAI] = "Kai", [CHARACTER_HARRIS] = "Harris", [CHARACTER_KANO] = "Kano",
    [CHARACTER_GOURMET] = "Gourmet", [CHARACTER_LOUIS] = "Louis", [CHARACTER_GREG] = "Greg",
    [CHARACTER_STU] = "Stu", [CHARACTER_WON] = "Won",
};

#ifdef VBTN_MOD_TRAINER
#include "clock.h"
#include "clock_events.h"
#include "event_commands.h"
#include "event_flags.h"
#include "farm_probe.h"
#include "farm_vars.h"
#include "greenhouse.h"
#include "horse.h"
#include "house.h"
#include "milestones.h"
#include "name_entry.h"
#include "picture_cells.h"
#include "scene.h"
#define VANILLA_PAUSE_ROWS 4
#define VANILLA_TRAINER_ROW 2

/* The test menu: each row changes the running game, through the game's own functions where one does
 * the job. A change of time or place waits until the menu has closed and the farm runs again. */
enum TrainerPage {
    TRAINER_PLAYER, TRAINER_ALWAYS, TRAINER_ITEM, TRAINER_PEOPLE, TRAINER_NEW_ANIMAL, TRAINER_ANIMALS,
    TRAINER_HELPERS, TRAINER_FARM, TRAINER_BUILDINGS, TRAINER_TIME, TRAINER_DATE, TRAINER_PLACE, TRAINER_TOWN,
    TRAINER_PAGES
};
enum TrainerPending { TRAINER_NONE, TRAINER_SKIP_HOUR, TRAINER_SLEEP, TRAINER_GO };
enum TrainerToggle { TRAINER_ENERGY, TRAINER_STOP_TIME, TRAINER_FAST, TRAINER_TOGGLES };

static const struct {
    const char *title;
    const char *rows[5];
} trainer_pages[TRAINER_PAGES] = {
    {"Trainer: Player", {"Add 10000 G", "Full energy", "Max tools", "Full friendship", "Largest energy"}},
    {"Trainer: Always on", {"Full energy", "Stop time", "Walk faster"}},
    {"Trainer: Give item", {"Item", "Amount", "Give"}},
    {"Trainer: People", {"Person", "Friendship", "Hearts"}},
    {"Trainer: New animal", {"Cow", "Sheep", "Chicken", "Pony", "Horse"}},
    {"Trainer: Animals", {"Make all young", "Make all adult", "Full hearts", "Heal and feed", "Birth tomorrow"}},
    {"Trainer: Helpers", {"Full sprite hearts", "Best dog"}},
    {"Trainer: Farm", {"Water all", "Grow one day", "Ripen crops", "Fill stocks"}},
    {"Trainer: Buildings", {"Build the next", "Build all", "Coop and barn makers", "Larger rucksack", "Kitchen tools"}},
    {"Trainer: Time", {"Skip one hour", "Tomorrow", "Go to sleep"}},
    {"Trainer: Date", {"Season", "Day", "Sleep until then"}},
    {"Trainer: Go to", {"House", "Town square", "Mountain", "Beach", "Mine"}},
    {"Trainer: Go to town", {"Supermarket", "Clinic", "Inn", "Church", "Yodel Ranch"}},
};
static const s16 trainer_kinds[] = {ITEM_COW, ITEM_SHEEP, ITEM_CHICKEN, ITEM_PONY, ITEM_HORSE};
/* What the rucksack takes. The rest is furniture, animals, field objects and event items. */
static const struct {
    s16 id;
    const char *name;
} trainer_items[] = {
    {ITEM_SICKLE, "Sickle"},
    {ITEM_COPPER_SICKLE, "Copper Sickle"},
    {ITEM_SILVER_SICKLE, "Silver Sickle"},
    {ITEM_GOLD_SICKLE, "Gold Sickle"},
    {ITEM_MYSTRILE_SICKLE, "Mystrile Sickle"},
    {ITEM_HOE, "Hoe"},
    {ITEM_COPPER_HOE, "Copper Hoe"},
    {ITEM_SILVER_HOE, "Silver Hoe"},
    {ITEM_GOLD_HOE, "Gold Hoe"},
    {ITEM_MYSTRILE_HOE, "Mystrile Hoe"},
    {ITEM_AX, "Ax"},
    {ITEM_COPPER_AX, "Copper Ax"},
    {ITEM_SILVER_AX, "Silver Ax"},
    {ITEM_GOLD_AX, "Gold Ax"},
    {ITEM_MYSTRILE_AX, "Mystrile Ax"},
    {ITEM_HAMMER, "Hammer"},
    {ITEM_COPPER_HAMMER, "Copper Hammer"},
    {ITEM_SILVER_HAMMER, "Silver Hammer"},
    {ITEM_GOLD_HAMMER, "Gold Hammer"},
    {ITEM_MYSTRILE_HAMMER, "Mystrile Hammer"},
    {ITEM_WATERING_CAN, "Watering Can"},
    {ITEM_COPPER_WATERING_CAN, "Copper Watering Can"},
    {ITEM_SILVER_WATERING_CAN, "Silver Watering Can"},
    {ITEM_GOLD_WATERING_CAN, "Gold Watering Can"},
    {ITEM_MYSTRILE_WATERING_CAN, "Mystrile Watering Can"},
    {ITEM_MILKER, "Milker"},
    {ITEM_CLIPPERS, "Clippers"},
    {ITEM_BRUSH, "Brush"},
    {ITEM_BELL, "Bell"},
    {ITEM_ANIMAL_MEDICINE, "Animal Medicine"},
    {ITEM_COW_MIRACLE_POTION, "Cow Miracle Potion"},
    {ITEM_SHEEP_MIRACLE_POTION, "Sheep Miracle Potion"},
    {ITEM_BLUE_FEATHER, "Blue Feather"},
    {ITEM_TURNIP_SEEDS, "Turnip Seeds"},
    {ITEM_POTATO_SEEDS, "Potato Seeds"},
    {ITEM_CUCUMBER_SEEDS, "Cucumber Seeds"},
    {ITEM_STRAWBERRY_SEEDS, "Strawberry Seeds"},
    {ITEM_CABBAGE_SEEDS, "Cabbage Seeds"},
    {ITEM_TOMATO_SEEDS, "Tomato Seeds"},
    {ITEM_CORN_SEEDS, "Corn Seeds"},
    {ITEM_ONION_SEEDS, "Onion Seeds"},
    {ITEM_PUMPKIN_SEEDS, "Pumpkin Seeds"},
    {ITEM_PINEAPPLE_SEEDS, "Pineapple Seeds"},
    {ITEM_EGGPLANT_SEEDS, "Eggplant Seeds"},
    {ITEM_CARROT_SEEDS, "Carrot Seeds"},
    {ITEM_SWEET_POTATO_SEEDS, "Sweet Potato Seeds"},
    {ITEM_SPINACH_SEEDS, "Spinach Seeds"},
    {ITEM_GREEN_PEPPER_SEEDS, "Green Pepper Seeds"},
    {ITEM_MOONDROP_SEEDS, "Moondrop Seeds"},
    {ITEM_PINK_CAT_SEEDS, "Pink Cat Seeds"},
    {ITEM_MAGIC_RED_SEEDS, "Magic Red Seeds"},
    {ITEM_TOY_FLOWER_SEEDS, "Toy Flower Seeds"},
    {ITEM_ORANGE_CUP_SEEDS, "Orange Cup Seeds"},
    {ITEM_GRASS_SEEDS, "Grass Seeds"},
    {ITEM_FISHING_ROD, "Fishing Rod"},
    {ITEM_FISHING_POLE, "Fishing Pole"},
    {ITEM_TURNIP, "Turnip"},
    {ITEM_POTATO, "Potato"},
    {ITEM_CUCUMBER, "Cucumber"},
    {ITEM_STRAWBERRY, "Strawberry"},
    {ITEM_CABBAGE, "Cabbage"},
    {ITEM_TOMATO, "Tomato"},
    {ITEM_CORN, "Corn"},
    {ITEM_ONION, "Onion"},
    {ITEM_PUMPKIN, "Pumpkin"},
    {ITEM_PINEAPPLE, "Pineapple"},
    {ITEM_EGGPLANT, "Eggplant"},
    {ITEM_CARROT, "Carrot"},
    {ITEM_SWEET_POTATO, "Sweet Potato"},
    {ITEM_SPINACH, "Spinach"},
    {ITEM_GREEN_PEPPER, "Green Pepper"},
    {ITEM_MOON_DROP_FLOWER, "Moon Drop Flower"},
    {ITEM_PINK_CAT_FLOWER, "Pink Cat Flower"},
    {ITEM_BLUE_MAGIC_RED_FLOWER, "Blue Magic Red Flower"},
    {ITEM_RED_MAGIC_RED_FLOWER, "Red Magic Red Flower"},
    {ITEM_TOY_FLOWER, "Toy Flower"},
    {ITEM_APPLE, "Apple"},
    {ITEM_BAMBOO_SHOOT, "Bamboo Shoot"},
    {ITEM_WILD_GRAPE, "Wild Grape"},
    {ITEM_MUSHROOM, "Mushroom"},
    {ITEM_POISONOUS_MUSHROOM, "Poisonous Mushroom"},
    {ITEM_TRUFFLE, "Truffle"},
    {ITEM_BLUE_GRASS, "Blue Grass"},
    {ITEM_RED_GRASS, "Red Grass"},
    {ITEM_GREEN_GRASS, "Green Grass"},
    {ITEM_MYSTRILE, "Mystrile"},
    {ITEM_ORICHALCUM, "Orichalcum"},
    {ITEM_ADAMANTITE, "Adamantite"},
    {ITEM_GOLD_ORE, "Gold Ore"},
    {ITEM_SILVER_ORE, "Silver Ore"},
    {ITEM_COPPER_ORE, "Copper Ore"},
    {ITEM_ORANGE_CUP_FRUIT_EDIBLE, "Orange Cup Fruit"},
    {ITEM_EGG, "Egg"},
    {ITEM_SPA_BOILED_EGG, "Spa Boiled Egg"},
    {ITEM_MAYONNAISE_S, "Small Mayonnaise"},
    {ITEM_MAYONNAISE_M, "Medium Mayonnaise"},
    {ITEM_MAYONNAISE_L, "Large Mayonnaise"},
    {ITEM_MILK_S, "Small Milk"},
    {ITEM_MILK_M, "Medium Milk"},
    {ITEM_MILK_L, "Large Milk"},
    {ITEM_CHEESE_S, "Small Cheese"},
    {ITEM_CHEESE_M, "Medium Cheese"},
    {ITEM_CHEESE_L, "Large Cheese"},
    {ITEM_WOOL_S, "Small Wool"},
    {ITEM_WOOL_M, "Medium Wool"},
    {ITEM_WOOL_L, "Large Wool"},
    {ITEM_YARN_BALL_S, "Small Yarn Ball"},
    {ITEM_YARN_BALL_M, "Medium Yarn Ball"},
    {ITEM_YARN_BALL_L, "Large Yarn Ball"},
    {ITEM_HONEY, "Honey"},
    {ITEM_SUGDW_APPLE, "Sugdw Apple"},
    {ITEM_RICE_BALL, "Rice Ball"},
    {ITEM_BREAD, "Bread"},
    {ITEM_BODIGIZER, "Bodigizer"},
    {ITEM_BODIGIZER_XL, "Bodigizer XL"},
    {ITEM_TURBOJOLT, "Turbojolt"},
    {ITEM_TURBOJOLT_XL, "Turbojolt XL"},
    {ITEM_WINE, "Wine"},
    {ITEM_GRAPE_JUICE, "Grape Juice"},
    {ITEM_LARGE_FISH, "Large Fish"},
    {ITEM_MEDIUM_FISH, "Medium Fish"},
    {ITEM_SMALL_FISH, "Small Fish"},
    {ITEM_OIL, "Oil"},
    {ITEM_FLOUR, "Flour"},
    {ITEM_CURRY_POWDER, "Curry Powder"},
    {ITEM_VEGGIE_PANCAKE, "Veggie Pancake"},
    {ITEM_FRIED_RICE, "Fried Rice"},
    {ITEM_STIR_FRY, "Stir Fry"},
    {ITEM_MISO_SOUP, "Miso Soup"},
    {ITEM_STEW, "Stew"},
    {ITEM_CURRY, "Curry"},
    {ITEM_SALAD, "Salad"},
    {ITEM_FRUIT_JUICE, "Fruit Juice"},
    {ITEM_VEGETABLE_JUICE, "Vegetable Juice"},
    {ITEM_MIXED_JUICE, "Mixed Juice"},
    {ITEM_SANDWICH, "Sandwich"},
    {ITEM_PICKLED_TURNIPS, "Pickled Turnips"},
    {ITEM_FRIES, "Fries"},
    {ITEM_PICKLES, "Pickles"},
    {ITEM_STRAWBERRY_JAM, "Strawberry Jam"},
    {ITEM_STRAWBERRY_MILK, "Strawberry Milk"},
    {ITEM_TOMATO_JUICE, "Tomato Juice"},
    {ITEM_POPCORN, "Popcorn"},
    {ITEM_PUMPKIN_PUDDING, "Pumpkin Pudding"},
    {ITEM_HAPPY_EGGPLANT, "Happy Eggplant"},
    {ITEM_SWEET_POTATO_DISH, "Sweet Potato Dish"},
    {ITEM_ROASTED_POTATOES, "Roasted Potatoes"},
    {ITEM_GREENS, "Greens"},
    {ITEM_SCRAMBLED_EGGS, "Scrambled Eggs"},
    {ITEM_OMELET, "Omelet"},
    {ITEM_BOILED_EGG, "Boiled Egg"},
    {ITEM_HOT_MILK, "Hot Milk"},
    {ITEM_BUTTER, "Butter"},
    {ITEM_CHEESECAKE, "Cheesecake"},
    {ITEM_CHEESE_FONDUE, "Cheese Fondue"},
    {ITEM_APPLE_JAM, "Apple Jam"},
    {ITEM_APPLE_PIE, "Apple Pie"},
    {ITEM_BAMBOO_RICE, "Bamboo Rice"},
    {ITEM_MUSHROOM_RICE, "Mushroom Rice"},
    {ITEM_TRUFFLE_RICE, "Truffle Rice"},
    {ITEM_GRAPE_JAM, "Grape Jam"},
    {ITEM_SUSHI, "Sushi"},
    {ITEM_CHIRASHI_SUSHI, "Chirashi Sushi"},
    {ITEM_JAM_BUN, "Jam Bun"},
    {ITEM_RAISIN_BREAD, "Raisin Bread"},
    {ITEM_DINNER_ROLL, "Dinner Roll"},
    {ITEM_SASHIMI, "Sashimi"},
    {ITEM_GRILLED_FISH, "Grilled Fish"},
    {ITEM_PIZZA, "Pizza"},
    {ITEM_PASTA, "Pasta"},
    {ITEM_NOODLES, "Noodles"},
    {ITEM_CURRY_NOODLES, "Curry Noodles"},
    {ITEM_TEMPURA_NOODLES, "Tempura Noodles"},
    {ITEM_FRIED_NOODLES, "Fried Noodles"},
    {ITEM_TEMPURA, "Tempura"},
    {ITEM_COOKIE, "Cookie"},
    {ITEM_ICE_CREAM, "Ice Cream"},
    {ITEM_CAKE, "Cake"},
    {ITEM_FOOD_FIASCO, "Food Fiasco"},
    {ITEM_MILK_G, "Golden Milk"},
    {ITEM_CHEESE_G, "Golden Cheese"},
    {ITEM_MAYONNAISE_G, "Golden Mayonnaise"},
    {ITEM_YARN_G, "Golden Yarn"},
    {ITEM_WOOL_G, "Golden Wool"},
    {ITEM_GOLDEN_EGG, "Golden Egg"},
    {ITEM_CHOCOLATE, "Chocolate"},
    {ITEM_CHOCOLATE_COOKIES, "Chocolate Cookies"},
    {ITEM_CHOCOLATE_CAKE, "Chocolate Cake"},
    {ITEM_BRACELET, "Bracelet"},
    {ITEM_NECKLACE, "Necklace"},
    {ITEM_EARRINGS, "Earrings"},
    {ITEM_RELAXATION_TEA_LEAVES, "Relaxation Tea Leaves"},
    {ITEM_RELAXATION_TEA, "Relaxation Tea"},
    {ITEM_FRUIT_LATTE, "Fruit Latte"},
    {ITEM_VEGGIE_LATTE, "Veggie Latte"},
    {ITEM_MIXED_LATTE, "Mixed Latte"},
    {ITEM_PERFUME, "Perfume"},
    {ITEM_SPRING_SEEDS, "Spring Seeds"},
    {ITEM_SUMMER_SEEDS, "Summer Seeds"},
    {ITEM_KETCHUP, "Ketchup"},
    {ITEM_RICE_OMELET, "Rice Omelet"},
};
#define TRAINER_ITEMS ((int)(sizeof(trainer_items) / sizeof(trainer_items[0])))
/* The affection from which heart.c shows each heart level. */
static const u16 trainer_hearts[] = {0, 5000, 20000, 30000, 40000, 50000, 60000};
static int trainer_page, trainer_pending, trainer_naming;
static int trainer_on[TRAINER_TOGGLES];
static int trainer_item, trainer_amount = 1, trainer_person = CHARACTER_KAREN, trainer_season, trainer_day;
static int trainer_jump;         /* the days to jump over once the night runs */
static int trainer_horse_sprite; /* the horse's kind changed: load its sprite once the menu has closed */
static FarmZone trainer_zone;
static u16 trainer_name[NAME_LENGTH];
static const char *trainer_message;

/* Turn a farm tool into its kind's best one (items.h numbers them), charged to its full level. */
static void trainer_best_tool(FarmStoredItem *tool)
{
    s16 old = tool->id;

    if (old < ITEM_SICKLE || old > ITEM_MYSTRILE_WATERING_CAN)
        return;
    tool->id = old + 4 - (old - 1) % 5;
    tool->modifier = 4;
    if (tool->id == ITEM_MYSTRILE_WATERING_CAN)
        tool->count = 100;
    picture_match_carried(old);
    picture_match_carried(tool->id);
}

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
        trainer_best_tool(&player->held[HELD_TOOL]);
        for (int i = 0; i < PLAYER_BAG_SLOTS; ++i)
            trainer_best_tool(&player->tools[i]);
        for (int i = 0; i < ITEM_STORE_SLOTS; ++i)
            trainer_best_tool(&game_state.progress.estate.toolboxItems[i]);
        break;
    case 3:
        for (int i = 0; i < CHARACTER_COUNT; ++i) {
            game_state.villagers[i].friendship = FRIENDSHIP_MAX;
            game_state.villagers[i].affection = 0xFFFF;
        }
        break;
    case 4:
        player->stamina = player->maxStamina = 255;
        break;
    }
    return "Done";
}

static const char *trainer_give(int action)
{
    FarmPlayer *player = &game_state.player;
    s16 id = trainer_items[trainer_item].id;
    /* as event_item_store: a farm tool's modifier is its level, and seeds go with the tools */
    int tool = id <= ITEM_MYSTRILE_WATERING_CAN;
    FarmStoredItem *table = item_picture_row(id) == PICTURE_ROW_TOOL ? player->tools : player->items;
    FarmStoredItem item;

    (void)action;
    stored_item_set(&item, id, tool ? (id - 1) % 5 : 0, stored_item_stackable(id) ? trainer_amount : 1);
    if (tool && id >= ITEM_WATERING_CAN)
        item.count = 100;
    if (!stored_item_table_fits(table, player->itemSlots, &item))
        return "No room left";
    stored_item_table_put(table, player->itemSlots, &item, STORED_ITEM_STACK_MAX + 1);
    picture_match_carried(id);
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
    FarmActor *horse = &game_state.animals.horse.actor;
    if (horse->kind != ITEM_NOTHING && action < 3 && !(horse->flags & (ACTOR_FLAG_HELD | ACTOR_FLAG_IN_EVENT)) &&
        !(game_state.player.stateFlags & PLAYER_FLAG_RIDING)) {
        ++changed;
        if (action == 2) {
            horse->affection = 255;
        } else { /* as horse_set_flags; a pony grows up a year after its date */
            const u32 adult = ACTOR_FLAG_ADULT | ACTOR_FLAG_ADULT_SPRITE;

            horse->kind = action ? ITEM_HORSE : ITEM_PONY;
            horse->flags = action ? horse->flags | adult : horse->flags & ~adult;
            if (!action)
                horse->date = game_state.progress.clock.date;
            trainer_horse_sprite = 1;
        }
    }
    return changed ? "Done" : action == 4 ? "No pregnant animal" : "No animal to change";
}

static const char *trainer_helpers(int action)
{
    FarmPet *dog = &game_state.animals.dog;

    if (action == 0) {
        for (int i = 0; i < HELPER_COUNT; ++i)
            game_state.helpers[i].actor.affection = 255;
    } else {
        if (dog->actor.kind == ITEM_NOTHING)
            return "No dog yet";
        dog->actor.affection = dog->training = 255;
    }
    return "Done";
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
    if (action == 0 && game_state.progress.clock.time.hm.hour == 5)
        return "Not before 6:00"; /* the new day starts there, and only sleep runs the night */
    if (action == 2 && (game_state.player.stateFlags & PLAYER_FLAG_RIDING))
        return "Not on the horse";
    trainer_pending = action ? TRAINER_SLEEP : TRAINER_SKIP_HOUR;
    page = VANILLA_CLOSED;
    vbtn_status_close();
    return NULL;
}

/* The night runs on from the day before the chosen one, so that morning comes as any other. */
static const char *trainer_date(int action)
{
    FarmDate *date = &game_state.progress.clock.date;
    int days = trainer_season * DAYS_PER_SEASON + trainer_day - date->season * DAYS_PER_SEASON - date->day;

    (void)action;
    if (game_state.progress.clock.time.hm.hour == 5)
        return "Not before 6:00";
    const char *refused = trainer_time(2);
    if (!refused)
        trainer_jump = (days > 0 ? days : days + SEASONS_PER_YEAR * DAYS_PER_SEASON) - 1;
    return refused;
}

/* Called on a black screen, before the sleeping clock reaches the morning. */
static void trainer_jump_days(void)
{
    FarmDate *date = &game_state.progress.clock.date;
    int season = date->season, day = date->season * DAYS_PER_SEASON + date->day + trainer_jump;

    date->weekday = (date->weekday + trainer_jump) % DAYS_PER_WEEK;
    trainer_jump = 0;
    for (int crossed = day / DAYS_PER_SEASON - season; crossed > 0; --crossed)
        estate_ledger_roll();
    if (day >= SEASONS_PER_YEAR * DAYS_PER_SEASON) {
        day -= SEASONS_PER_YEAR * DAYS_PER_SEASON;
        date->year += date->year < MAX_YEAR;
        event_flag_set(EVENT_FLAG_FIRST_YEAR, 0);
    }
    date->season = day / DAYS_PER_SEASON;
    date->day = day % DAYS_PER_SEASON;
    if (date->season != season) {
        farm_actions_clear(1);
        estate_season_refresh();
    }
    game_state.world.weatherTomorrow = 0; /* the weather rolled for the old season may not exist in this one */
}

/* Each place, and where the game's own way into it puts the player. The farm is the last. */
enum { TRAINER_GO_MINE = 4, TRAINER_GO_TOWN = 5, TRAINER_GO_FARM = 10 };
static const char *trainer_go(int action)
{
    static const struct {
        u16 scene;
        ZonePoint entry;
    } places[] = {
        {HOUSE_SCENE_BASE, {1377, 0, -842}}, {0x34, {2749, 0, -4400}}, {0x48, {-3299, -349, 10280}},
        {BEACH_SCENE_BASE, {-7486, 0, 786}}, {0xF5, {1862, 0, -13}},
        {0x28, {-2324, 0, 210}}, {0x28, {2410, 0, 353}}, {0x30, {-630, 0, -78}},
        {0x2C, {1303, 0, -1826}}, {0x1C, {-3200, 0, -456}}, {0, {0, 0, 0}}
    };
    static const ZonePoint larger_houses[] = {{3035, 0, -842}, {2855, 0, 850}};
    s16 map = farm_area.mode.place.value, level = game_state.progress.estate.houseLevel;

    if (game_state.player.stateFlags & PLAYER_FLAG_RIDING)
        return "Not on the horse";
    if (map == PLACE_MINE || map == PLACE_MINE_43)
        return "Leave the mine first"; /* scene_resolve_selection keeps its own way out */
    if (event_flag_get(EVENT_FLAG_WEATHER_STORM) == 1 || event_flag_get(EVENT_FLAG_WEATHER_BLIZZARD) == 1)
        return "Not in a storm"; /* as every door */
    memset(&trainer_zone, 0, sizeof(trainer_zone));
    trainer_zone.id = places[action].scene;
    if (action > 0 && action != TRAINER_GO_MINE && action != TRAINER_GO_FARM)
        trainer_zone.id += game_state.progress.clock.date.season;
    trainer_zone.facing = 999;
    trainer_zone.event = ZONE_EVENT_NONE;
    trainer_zone.entry = action == 0 && level > 0 ? larger_houses[level > 1] : places[action].entry;
    trainer_pending = TRAINER_GO;
    page = VANILLA_CLOSED;
    vbtn_status_close();
    return NULL;
}

static const char *trainer_go_town(int action)
{
    return trainer_go(action + TRAINER_GO_TOWN);
}

/* The farm has a picture only for the buildings in the carpenter's order, so they come in that
 * order, by what the game itself runs on the morning they are ready. */
static const char *trainer_build(int all)
{
    FarmEstate *estate = &game_state.progress.estate;
    const char *refused;
    VECTOR door;

    if (event_flag_get(EVENT_FLAG_GREENHOUSE_LEVEL_1) == 1)
        return "All are built";
    refused = trainer_go(TRAINER_GO_FARM);
    if (refused)
        return refused;
    do {
        /* the other orders' days, which the morning counts down too */
        estate->orderTimer += estate->orderTimer != 0;
        estate->rucksackTimer += estate->rucksackTimer != 0;
        estate->stampTimer = 0;
        event_flag_set(EVENT_FLAG_BUILD_IN_PROGRESS, 1);
        milestone_tick();
    } while (all && event_flag_get(EVENT_FLAG_GREENHOUSE_LEVEL_1) != 1);
    milestone_refresh();
    house_door_position(&door);
    trainer_zone.entry.x = door.vx;
    trainer_zone.entry.z = door.vz;
    return NULL;
}

static const char *trainer_buildings(int action)
{
    FarmEstate *estate = &game_state.progress.estate;
    FarmPlayer *player = &game_state.player;
    s16 order = estate->carpenterOrder;

    switch (action) {
    case 0:
    case 1:
        return trainer_build(action);
    case 2: /* the orders for the mayonnaise, cheese and yarn makers, as when they are ready */
        if (estate->coopLevel == 0)
            return "No large coop yet";
        for (int i = 0; i < (estate->barnLevel ? 3 : 1); ++i) {
            estate->carpenterOrder = ITEM_MAYONNAISE_MAKER + i;
            milestone_status_query(ORDER_STATUS_APPLY);
        }
        estate->carpenterOrder = order;
        break;
    case 3:
        if (player->rucksackLevel >= 2)
            return "It is the largest";
        player->itemSlots = 2 << ++player->rucksackLevel;
        milestone_refresh();
        break;
    case 4:
        estate->utensils = 0xFF;
        for (int i = EVENT_FLAG_UTENSIL_DUE_KNIFE; i <= EVENT_FLAG_UTENSIL_DUE_SEASONING_SET; ++i)
            event_flag_set(i, 0);
        break;
    }
    return "Done";
}

static void trainer_run_pending(void)
{
    if (trainer_horse_sprite) {
        trainer_horse_sprite = 0;
        horse_load_sprite();
    }
    if (trainer_pending == TRAINER_SKIP_HOUR) {
        clock_fast_forward_unflagged(60);
    } else if (trainer_pending == TRAINER_GO) { /* what player_zone_action does at an exit */
        current_zone = &trainer_zone;
        farm_area.mode.eventMode = FARM_MODE_EXIT_LOAD;
        game_state.player.stateFlags |= PLAYER_FLAG_SCENE_CHANGE;
        player_reset_pose();
    } else if (trainer_pending == TRAINER_SLEEP) { /* what the bed does when the player lies down */
        farm_area.mode.eventMode = FARM_MODE_SLEEP;
        fade_start_out(30, 0, 2);
        sound_fade_out(30);
        game_state.player.stateFlags |= PLAYER_FLAG_SCENE_CHANGE;
        event_flag_set(EVENT_FLAG_OVERNIGHT, 1);
    }
    trainer_pending = TRAINER_NONE;
}

/* What stays on, each frame of the farm. */
static void trainer_tick(void)
{
    FarmPlayer *player = &game_state.player;

    if (trainer_jump && clock_is_pending())
        trainer_jump_days();
    if (trainer_on[TRAINER_ENERGY]) {
        player->stamina = player->maxStamina;
        player->fatigue = 0;
    }
    if (trainer_on[TRAINER_STOP_TIME] && !clock_is_pending())
        game_state.system.clockFrames = 0;
}

/* The player's step of the frame, and the same again to walk faster, so that each half stops at
 * walls and exits. */
void vbtn_trainer_walk(void)
{
    FarmPlayer *player = &game_state.player;
    s32 x = player->velocity[0], z = player->velocity[2];

    player_update_position();
    if (trainer_on[TRAINER_FAST] && (x || z) &&
        !(player->stateFlags & (PLAYER_FLAG_AIRBORNE | PLAYER_FLAG_AUTO_WALK | PLAYER_FLAG_NO_INPUT |
                                PLAYER_FLAG_SCRIPTED | PLAYER_FLAG_RIDING | PLAYER_FLAG_SCENE_CHANGE)) &&
        !farm_zone_find(&farm_area.mode.script, &player->position, 0)) {
        player->velocity[0] = x;
        player->velocity[2] = z;
        player_update_position();
    }
}

static const char *trainer_new_animal(int action)
{
    if (action > 2 ? game_state.animals.horse.actor.kind != ITEM_NOTHING
                   : action == 2 ? !farm_chicken_find_free() : !livestock_find_free())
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
        trainer_horse_sprite |= row > 2;
        trainer_message = animal ? "Done" : "No room left";
    }
}

static const char *trainer_number(int number)
{
    static char text[8];
    char *at = text + sizeof(text) - 1;

    do
        *--at = '0' + number % 10;
    while (number /= 10);
    return at;
}

static int trainer_turn(int value, int count, int step)
{
    return ((value + step) % count + count) % count;
}

static int trainer_heart_level(u16 affection)
{
    int level = 6;

    while (affection < trainer_hearts[level])
        --level;
    return level;
}

/* The value a row of this page shows, changed by `step` first; NULL when the row is an action. */
static const char *trainer_value(int which, int step)
{
    static const char *const weather[] = {"Sunny", "Rain", "Snow", "Storm", "Blizzard"};
    static const char *const seasons[] = {"Spring", "Summer", "Fall", "Winter"};
    FarmVillager *person = &game_state.villagers[trainer_person];
    int level, girl;

    switch (trainer_page * 8 + which) {
    case TRAINER_ALWAYS * 8 + TRAINER_ENERGY:
    case TRAINER_ALWAYS * 8 + TRAINER_STOP_TIME:
    case TRAINER_ALWAYS * 8 + TRAINER_FAST:
        trainer_on[which] ^= step != 0;
        return trainer_on[which] ? "On" : "Off";
    case TRAINER_ITEM * 8:
        trainer_item = trainer_turn(trainer_item, TRAINER_ITEMS, step);
        return trainer_items[trainer_item].name;
    case TRAINER_ITEM * 8 + 1:
        trainer_amount = trainer_turn(trainer_amount - 1, STORED_ITEM_STACK_MAX, step) + 1;
        return trainer_number(trainer_amount);
    case TRAINER_PEOPLE * 8:
        for (; step; step += step > 0 ? -1 : 1)
            do
                trainer_person = trainer_turn(trainer_person, CHARACTER_COUNT, step > 0 ? 1 : -1);
            while (!vbtn_villager_names[trainer_person]);
        return vbtn_villager_names[trainer_person];
    case TRAINER_PEOPLE * 8 + 1:
        level = person->friendship + step * 5;
        person->friendship = level < 0 ? 0 : level > FRIENDSHIP_MAX ? FRIENDSHIP_MAX : level;
        return trainer_number(person->friendship);
    case TRAINER_PEOPLE * 8 + 2:
        girl = trainer_person == CHARACTER_KAREN || trainer_person == CHARACTER_ANN ||
               trainer_person == CHARACTER_ELLI || trainer_person == CHARACTER_MARY ||
               trainer_person == CHARACTER_POPURI;
        if (!girl)
            return "None";
        level = trainer_heart_level(person->affection) + step;
        if (step)
            person->affection = trainer_hearts[level < 0 ? 0 : level > 6 ? 6 : level];
        return trainer_number(trainer_heart_level(person->affection));
    case TRAINER_TIME * 8 + 1:
        game_state.world.weatherTomorrow = trainer_turn(game_state.world.weatherTomorrow, 5, step);
        return weather[game_state.world.weatherTomorrow];
    case TRAINER_DATE * 8:
        trainer_season = trainer_turn(trainer_season, SEASONS_PER_YEAR, step);
        return seasons[trainer_season];
    case TRAINER_DATE * 8 + 1:
        trainer_day = trainer_turn(trainer_day, DAYS_PER_SEASON, step);
        return trainer_number(trainer_day + 1);
    }
    return NULL;
}

static void trainer_draw(int esc)
{
    static const char *(*const actions[])(int) = {
        trainer_player, NULL, trainer_give, NULL, trainer_new_animal, trainer_animals,
        trainer_helpers, trainer_farm, trainer_buildings, trainer_time, trainer_date, trainer_go, trainer_go_town
    };
    u32 pressed = input_pad1->pressed, triggered = input_pad1->triggered;
    u_long *ot = current_frame->otTags[0];
    int count = 0, step = 0;

    if (trainer_naming) {
        trainer_name_step();
        return;
    }
    while (count < 5 && trainer_pages[trainer_page].rows[count])
        ++count;
    if (esc || (pressed & PAD_CIRCLE)) {
        sound_play(1);
        page = VANILLA_PAUSE;
        row = VANILLA_TRAINER_ROW;
        trainer_message = NULL;
        return;
    }
    int value = trainer_value(row, 0) != NULL;
    if (triggered & (PAD_L1 | PAD_R1 | (value ? 0 : PAD_LEFT | PAD_RIGHT))) {
        trainer_page = trainer_turn(trainer_page, TRAINER_PAGES, (triggered & (PAD_RIGHT | PAD_R1)) ? 1 : -1);
        row = 0;
        trainer_message = NULL;
        if (trainer_page == TRAINER_DATE) {
            trainer_season = game_state.progress.clock.date.season;
            trainer_day = game_state.progress.clock.date.day;
        }
        sound_play(SOUND_MENU_CURSOR);
        return;
    }
    if (triggered & (PAD_UP | PAD_DOWN)) {
        row = (row + count + ((triggered & PAD_DOWN) ? 1 : -1)) % count;
        trainer_message = NULL;
        sound_play(SOUND_MENU_CURSOR);
    } else if (value) {
        step = (triggered & PAD_LEFT) ? -1 : (triggered & PAD_L2) ? -10 : (triggered & PAD_R2) ? 10 :
               (triggered & PAD_RIGHT) || (pressed & PAD_CROSS) ? 1 : 0;
        if (step) {
            trainer_value(row, step);
            trainer_message = NULL;
            sound_play(SOUND_MENU_CURSOR);
        }
    } else if (pressed & PAD_CROSS) {
        sound_play(SOUND_MENU_CONFIRM);
        trainer_message = actions[trainer_page](row);
        if (page == VANILLA_CLOSED || trainer_naming)
            return;
    }

    s16 top = vbtn_menu_window(trainer_pages[trainer_page].title, count, MENU_WIDE);
    ot += OPTIONS_LAYER_TEXT;
    for (int i = 0; i < count; ++i) {
        const char *text = trainer_value(i, 0);

        vbtn_text_label(ot, trainer_pages[trainer_page].rows[i], 55, top + MENU_ROW_STEP * i);
        if (text)
            vbtn_text_label(ot, text, LABEL_ENDS_AT(281), top + MENU_ROW_STEP * i);
    }
    vbtn_menu_help(trainer_message ? trainer_message : "L1 R1: Change Page");
    ui_draw_icon_0b_1(&current_frame->otTags[0][OPTIONS_LAYER_CURSOR], 41, top + MENU_ROW_STEP * row);
}
#else
#define VANILLA_PAUSE_ROWS 3
#endif

void vbtn_farm_settings_tick(void)
{
    static int escape_held;
    int held = vbtn_window_escape();
    int esc = held && !escape_held;
    escape_held = held;
    escape_pressed = esc;
#ifdef VBTN_MOD_TRAINER
    trainer_tick();
#endif

    if (page == VANILLA_CLOSED) {
#ifdef VBTN_MOD_TRAINER
        esc |= trainer_pending | trainer_horse_sprite;
#endif
        if (farm_area.mode.view != FARM_VIEW_NORMAL ||
            farm_area.mode.eventMode != FARM_MODE_IDLE ||
            !fade_is_settled() ||
            (game_state.player.stateFlags & (PLAYER_FLAG_NO_INPUT | PLAYER_FLAG_SCRIPTED |
                                             PLAYER_FLAG_AUTO_WALK)) ||
            !current_frame->otTags[0] || current_frame->otTagCounts[0] <= OPTIONS_LAYER_FRAME ||
            (game_state.globalFlags & (GLOBAL_FLAG_PAUSED | GLOBAL_FLAG_MENU_OPEN |
                                      GLOBAL_FLAG_TRANSITION | GLOBAL_FLAG_DEMO_START |
                                      GLOBAL_FLAG_INPUT_REPLAY)))
            return;
        static int kept_frames;
        if (esc || ++kept_frames >= RESUME_KEEP_FRAMES) {
            kept_frames = 0;
            resume_keep();
        }
        if (!esc)
            return;
#ifdef VBTN_MOD_TRAINER
        if (trainer_pending || trainer_horse_sprite) {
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
    static const char *const labels[][6] = {
#ifdef VBTN_MOD_TRAINER
        {"Resume", "Settings", "Trainer", "Exit"},
#else
        {"Resume", "Settings", "Exit"},
#endif
        {"Display", "Audio", "Graphics", "Saves", "Controls"},
        {"Window mode", "Resolution", "FPS", "Language", "HUD"},
        {"Mute"},
        {"Smoothing", "Sprite scaling", "Renderer"},
        {"Quick save", "Quick load", "Earlier copy", "Bring it back", "Save to a file", "Load from file"},
        {NULL}, /* controls */
        {"Player condition"},
        {"Back to Title", "Exit Game"}
    };
    /* More rows than fit: the list follows the cursor. The first is for the touch screen. */
    static const char *const controls[] = {
        "Touch buttons", "Device", "Up", "Down", "Left", "Right", "Start", "Select", "Cross", "Circle", "Square",
        "Triangle", "L1", "R1", "L2", "R2", "Fast", "Defaults"
    };
    static const int rows[] = {VANILLA_PAUSE_ROWS, 5, VBTN_FIXED_DISPLAY ? 4 : 5, 1, VBTN_FIXED_DISPLAY ? 1 : 3, 6,
                               VBTN_FIXED_DISPLAY ? 18 : 17, 1, 2};
    static const char *const titles[] = {"Paused", "Settings", "Display", "Audio", "Graphics", "Saves", "Controls",
                                         "HUD", "Exit"};
    static const int settings[][6] = {
        {-1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1}, {4, 5, 0, 7, -1}, {1}, {2, 6, 3}, {14, 15, 10, 11, 12, 13},
        {-1}, {8}, {-1, -1}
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
    int first = page == VANILLA_CONTROLS ? !VBTN_FIXED_DISPLAY :
                VBTN_FIXED_DISPLAY && (page == VANILLA_DISPLAY || page == VANILLA_GRAPHICS);
    int option = page >= VANILLA_TITLE ? -1 : page == VANILLA_CONTROLS ? 19 + first + row : settings[page - 1][first + row];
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
            row = 0;
        } else if (page == VANILLA_HUD) {
            page = VANILLA_DISPLAY; /* on the row that opened it */
            row = rows[page - 1] - 1;
        } else if (page == VANILLA_QUIT) {
            page = VANILLA_PAUSE;
            row = VANILLA_PAUSE_ROWS - 1;
        } else {
            page = page == VANILLA_CATEGORIES ? VANILLA_PAUSE : VANILLA_CATEGORIES;
            row = 0;
        }
        failed = 0;
    } else if (confirm && page == VANILLA_DISPLAY && option < 0) {
        sound_play(0);
        page = VANILLA_HUD;
        row = failed = 0;
    } else if (confirm && (page == VANILLA_PAUSE || page == VANILLA_CATEGORIES || page == VANILLA_QUIT)) {
        static const enum VanillaMenuPage pause_pages[] = {
#ifdef VBTN_MOD_TRAINER
            VANILLA_CLOSED, VANILLA_CATEGORIES, VANILLA_TRAINER, VANILLA_QUIT
#else
            VANILLA_CLOSED, VANILLA_CATEGORIES, VANILLA_QUIT
#endif
        };
        sound_play(0);
        page = page == VANILLA_PAUSE ? pause_pages[row] :
               page == VANILLA_QUIT ? VANILLA_TITLE + row : VANILLA_DISPLAY + row;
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
    } else if (option >= 0 && (confirm || ((option <= 10 || option == 20) && (pressed & (PAD_LEFT | PAD_RIGHT))))) {
        failed = vbtn_menu_option(option, (pressed & PAD_LEFT) ? -1 : 1) == 0;
        sound_play(failed ? 1 : 0);
        if (option == 15 && vbtn_resume_pending()) { /* as the diary's own load */
            page = VANILLA_CLOSED;
            vbtn_status_close_to_title(); /* the menu goes at once, but not to the title */
            farm_unpause();
            farm_area.mode.eventMode = FARM_MODE_LOAD_SCREEN;
            game_state.progress.entrySubStep = 0;
            fade_start_out(10, 0, 2);
            sound_fade_out(10);
        }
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
                page = VANILLA_QUIT;
            } else {
                dialog_ready = 1;
                int exit_game = page == VANILLA_EXIT;
                const char *prompt = exit_game ? "Exit game?" : "Return to title?";
                vbtn_text_label(&ot[18], prompt, LABEL_CENTERED, 76);
                vbtn_text_label(&ot[18], "Unsaved progress", 80, 96);
                vbtn_text_label(&ot[18], "will be lost", 80, 112);
                vbtn_text_label(&ot[18], "Cancel", 96, 133);
                vbtn_text_label(&ot[18], exit_game ? "Exit Game" : "Return to Title", 96, 151);
                ui_draw_icon_0b_1(&ot[17], 84, 133 + 18 * dialog_row);
            }
        }
        return;
    }
    s16 width = page == VANILLA_PAUSE || page == VANILLA_CATEGORIES || page == VANILLA_QUIT ?
                MENU_NARROW : MENU_WIDE;
    s16 left = MENU_LEFT(width) + 30;
    count = rows[page - 1];
    first = page == VANILLA_CONTROLS ? !VBTN_FIXED_DISPLAY :
            VBTN_FIXED_DISPLAY && (page == VANILLA_DISPLAY || page == VANILLA_GRAPHICS);
    s16 top = vbtn_menu_window(titles[page - 1], count < 5 ? count : 5, width);
    int scroll = row < 5 ? 0 : row - 4;
    for (int i = 0; i < count && i < 5; ++i) {
        s16 y = top + MENU_ROW_STEP * i;
        int setting = page == VANILLA_CONTROLS ? 19 + first + scroll + i : settings[page - 1][first + scroll + i];
        vbtn_text_label(&ot[OPTIONS_LAYER_TEXT],
                        page == VANILLA_CONTROLS ? controls[first + scroll + i] : labels[page - 1][first + scroll + i], left, y);
        if (setting >= 0)
            vbtn_text_label(&ot[OPTIONS_LAYER_TEXT], vbtn_menu_option(setting, 0),
                            LABEL_ENDS_AT(MENU_LEFT(width) + width - 14), y);
    }
    ui_draw_icon_0b_1(&ot[OPTIONS_LAYER_CURSOR], left - 14, top + MENU_ROW_STEP * (row - scroll));
    vbtn_menu_help(failed ? "Change failed" :
                   page == VANILLA_GRAPHICS && row == 2 ? "Applies on restart" :
                   page == VANILLA_SAVES && (row == 3 || row == 5) ? "Then load it from the title" : NULL);
}
#endif
