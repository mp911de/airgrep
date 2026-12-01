#include "keyboard_private_gen.h"
#include "airgrep_ui.h"

#define TOP P24
#define KEY_HEIGHT P72
#define GAP P8
#define ROWS 4

#define PAD_ROOM P16
#define PAD_COLUMNS 3
#define HINT_INSET P8
#define HINT_TOP (P4 + TEXT_LINE_TOP)

#define ROW_SIDE P14
#define ROW_KEYS 10

#define COLOR_ON_TINT lv_color_hex(0xffffff)

typedef struct {
    int32_t key_width, block_width, digits_x, letters_x;
} pad_t;

static pad_t pad_of(lv_obj_t * keyboard);
static void build_pad(lv_obj_t * keyboard, bool letters);
static void show_hint(lv_obj_t * keyboard);
static void build_rows(lv_obj_t * keyboard, const char * const * rows);
static lv_obj_t * create_key(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width, lv_subject_t * fill);
static void create_character(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width, char character);
static void create_delete(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width);
static void create_save(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width);
static void key_clicked(lv_event_t * e);

static const char * const english_rows[ROWS] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
static const char * const german_rows[ROWS] = {"1234567890", "QWERTZUIOP", "ASDFGHJKL", "YXCVBNM"};

void keyboard_constructor_hook(lv_obj_t * obj)
{
    LV_UNUSED(obj);
}

void keyboard_destructor_hook(lv_obj_t * obj)
{
    LV_UNUSED(obj);
}

void keyboard_event_hook(lv_event_t * e)
{
    LV_UNUSED(e);
}

void keyboard_set_layout(lv_obj_t * keyboard, const char * layout)
{
    lv_obj_clean(keyboard);
    ((keyboard_t *)keyboard)->save = NULL;
    ((keyboard_t *)keyboard)->hint_line = NULL;
    if(lv_streq(layout, "hex") || lv_streq(layout, "digits")) {
        build_pad(keyboard, lv_streq(layout, "hex"));
    }
    else {
        build_rows(keyboard, lv_streq(layout, "de") ? german_rows : english_rows);
    }
    show_hint(keyboard);
}

void keyboard_set_hint(lv_obj_t * keyboard, const char * hint)
{
    ((keyboard_t *)keyboard)->hint = hint;
    show_hint(keyboard);
}

void keyboard_set_cb(lv_obj_t * keyboard, keyboard_cb_t cb)
{
    ((keyboard_t *)keyboard)->on_key = cb;
}

void keyboard_set_save_active(lv_obj_t * keyboard, bool active)
{
    lv_obj_t * save = ((keyboard_t *)keyboard)->save;
    if(!save) {
        return;
    }
    lv_obj_set_state(save, LV_STATE_DISABLED, !active);
    lv_obj_t * icon = lv_obj_get_child(save, 0);
    if(icon) {
        lv_obj_set_state(icon, LV_STATE_DISABLED, !active);
    }
}

void keyboard_set_keys_active(lv_obj_t * keyboard, bool active)
{
    for(uint32_t i = 0; i < lv_obj_get_child_count(keyboard); i++) {
        lv_obj_t * key = lv_obj_get_child(keyboard, (int32_t)i);
        intptr_t typed = (intptr_t)lv_obj_get_user_data(key);
        if(typed == 0 || typed == KEYBOARD_KEY_SAVE) {
            continue;
        }
        lv_obj_set_state(key, LV_STATE_DISABLED, !active);
        lv_obj_set_state(lv_obj_get_child(key, 0), LV_STATE_DISABLED, !active);
    }
}

void keyboard_set_save_off_color(lv_obj_t * keyboard, lv_subject_t * color)
{
    lv_obj_t * save = ((keyboard_t *)keyboard)->save;
    lv_obj_t * icon = save ? lv_obj_get_child(save, 0) : NULL;
    if(!icon) {
        return;
    }
    lv_obj_remove_from_subject(icon, color_label_2);
    lv_obj_bind_style_prop(icon, LV_STYLE_IMAGE_RECOLOR, LV_STATE_DISABLED, color);
}

void keyboard_place_beside(lv_obj_t * keyboard, lv_obj_t * content)
{
    pad_t pad = pad_of(keyboard);
    lv_obj_set_pos(content, lv_obj_get_x(keyboard) + pad.letters_x, lv_obj_get_y(keyboard) + TOP);
    lv_obj_set_size(content, pad.block_width, (ROWS - 1) * KEY_HEIGHT + (ROWS - 2) * GAP);
}

static pad_t pad_of(lv_obj_t * keyboard)
{
    lv_obj_update_layout(keyboard);
    int32_t width = lv_obj_get_width(keyboard);
    pad_t pad;
    pad.key_width = (width - 3 * PAD_ROOM - 2 * (PAD_COLUMNS - 1) * GAP) / (2 * PAD_COLUMNS);
    pad.block_width = PAD_COLUMNS * pad.key_width + (PAD_COLUMNS - 1) * GAP;
    pad.digits_x = width / 2 - (2 * pad.block_width + PAD_ROOM) / 2;
    pad.letters_x = pad.digits_x + pad.block_width + PAD_ROOM;
    return pad;
}

static void build_pad(lv_obj_t * keyboard, bool letters)
{
    pad_t pad = pad_of(keyboard);
    int32_t pitch = pad.key_width + GAP;
    const char * digits = "123456789";
    for(int32_t i = 0; digits[i]; i++) {
        create_character(keyboard, pad.digits_x + i % PAD_COLUMNS * pitch, i / PAD_COLUMNS, pad.key_width, digits[i]);
    }
    create_character(keyboard, pad.digits_x + pitch, 3, pad.key_width, '0');
    create_delete(keyboard, pad.digits_x + 2 * pitch, 3, pad.key_width);

    const char * hex = letters ? "ABCDEF" : "";
    for(int32_t i = 0; hex[i]; i++) {
        create_character(keyboard, pad.letters_x + i % PAD_COLUMNS * pitch, i / PAD_COLUMNS, pad.key_width, hex[i]);
    }
    create_save(keyboard, pad.letters_x, 3, pad.block_width);
}

static void show_hint(lv_obj_t * keyboard)
{
    keyboard_t * widget = (keyboard_t *)keyboard;
    if(widget->hint_line) {
        lv_obj_delete(widget->hint_line);
    }
    widget->hint_line = NULL;
    if(!widget->hint || !widget->hint[0]) {
        return;
    }

    pad_t pad = pad_of(keyboard);
    lv_obj_t * line = lv_label_create(keyboard);
    lv_obj_set_pos(line, pad.letters_x + HINT_INSET, TOP + HINT_TOP);
    lv_obj_set_width(line, pad.block_width - 2 * HINT_INSET);
    lv_label_set_translation_tag(line, widget->hint);
    lv_obj_set_style_text_font(line, font_text, 0);
    lv_obj_set_style_text_line_space(line, TEXT_LINE_SPACE, 0);
    lv_obj_bind_style_prop(line, LV_STYLE_TEXT_COLOR, 0, color_label_2);
    widget->hint_line = line;
}

static void build_rows(lv_obj_t * keyboard, const char * const * rows)
{
    lv_obj_update_layout(keyboard);
    int32_t keyboard_width = lv_obj_get_width(keyboard);
    int32_t key_width = (keyboard_width - 2 * ROW_SIDE - (ROW_KEYS - 1) * GAP) / ROW_KEYS;
    int32_t save_width = 2 * key_width + GAP;
    for(int32_t row = 0; row < ROWS; row++) {
        int32_t count = (int32_t)lv_strlen(rows[row]);
        int32_t width = count * (key_width + GAP) - GAP;
        if(row == ROWS - 1) {
            width += GAP + key_width + GAP + save_width;
        }
        int32_t x = keyboard_width / 2 - width / 2;
        for(int32_t i = 0; i < count; i++) {
            create_character(keyboard, x, row, key_width, rows[row][i]);
            x += key_width + GAP;
        }
        if(row == ROWS - 1) {
            create_delete(keyboard, x, row, key_width);
            create_save(keyboard, x + key_width + GAP, row, save_width);
        }
    }
}

static lv_obj_t * create_key(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width, lv_subject_t * fill)
{
    lv_obj_t * key = lv_obj_create(keyboard);
    lv_obj_remove_style_all(key);
    lv_obj_set_pos(key, x, TOP + row * (KEY_HEIGHT + GAP));
    lv_obj_set_size(key, width, KEY_HEIGHT);
    lv_obj_set_scrollable(key, false);
    lv_obj_set_style_radius(key, RADIUS, 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_COVER, 0);
    lv_obj_bind_style_prop(key, LV_STYLE_BG_COLOR, 0, fill);
    lv_obj_add_style(key, &style_pressed, LV_STATE_PRESSED);
    lv_obj_set_user_flag(key, TOUCH_ZONE_FLAG, true);
    lv_obj_add_event_cb(key, key_clicked, LV_EVENT_CLICKED, NULL);
    return key;
}

static void create_character(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width, char character)
{
    lv_obj_t * key = create_key(keyboard, x, row, width, color_surface);
    lv_obj_set_user_data(key, (void *)(intptr_t)character);
    lv_obj_t * label = lv_label_create(key);
    char text[2] = {character, '\0'};
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_set_style_text_font(label, font_data, 0);
    lv_obj_bind_style_prop(label, LV_STYLE_TEXT_COLOR, 0, color_label);
    lv_obj_bind_style_prop(label, LV_STYLE_TEXT_COLOR, LV_STATE_DISABLED, color_grid);
}

static void create_delete(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width)
{
    lv_obj_t * key = create_key(keyboard, x, row, width, color_control);
    lv_obj_set_user_data(key, (void *)(intptr_t)KEYBOARD_KEY_DELETE);
    lv_obj_t * icon = lv_image_create(key);
    lv_image_set_src(icon, icon_delete);
    lv_obj_center(icon);
    lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
    lv_obj_bind_style_prop(icon, LV_STYLE_IMAGE_RECOLOR, 0, color_label);
    lv_obj_bind_style_prop(icon, LV_STYLE_IMAGE_RECOLOR, LV_STATE_DISABLED, color_grid);
}

static void create_save(lv_obj_t * keyboard, int32_t x, int32_t row, int32_t width)
{
    lv_obj_t * key = create_key(keyboard, x, row, width, color_tint);
    lv_obj_set_user_data(key, (void *)(intptr_t)KEYBOARD_KEY_SAVE);
    lv_obj_bind_style_prop(key, LV_STYLE_BG_COLOR, LV_STATE_DISABLED, color_control);
    lv_obj_t * icon = lv_image_create(key);
    lv_image_set_src(icon, icon_check);
    lv_obj_center(icon);
    lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(icon, COLOR_ON_TINT, 0);
    lv_obj_bind_style_prop(icon, LV_STYLE_IMAGE_RECOLOR, LV_STATE_DISABLED, color_label_2);
    ((keyboard_t *)keyboard)->save = key;
    keyboard_set_save_active(keyboard, false);
}

static void key_clicked(lv_event_t * e)
{
    lv_obj_t * key = lv_event_get_current_target_obj(e);
    keyboard_t * keyboard = (keyboard_t *)lv_obj_get_parent(key);
    if(keyboard->on_key) {
        keyboard->on_key(&keyboard->obj, (int)(intptr_t)lv_obj_get_user_data(key));
    }
}
