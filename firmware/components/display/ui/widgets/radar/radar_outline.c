#include "radar_outline.h"
#include "radar.h"
#include "radar_grow.h"
#include "display/render_study.h"

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl_private.h"
#else
    #include "lvgl_private/lvgl_private.h"
#endif

enum {
    RING_GLYPH_COUNT = sizeof("0123456789NM ") - 1,
    ALTITUDE_GLYPH_COUNT = sizeof(U"0123456789+−–") / sizeof(U"0"[0]) - 1,
    TARGET_SYMBOL_COUNT = 7,
    OWN_SYMBOL_COUNT = 2,
    GLYPH_MASK_CAPACITY = RING_GLYPH_COUNT + ALTITUDE_GLYPH_COUNT,
    SYMBOL_MASK_CAPACITY = TARGET_SYMBOL_COUNT + OWN_SYMBOL_COUNT,
};

static struct {
    const lv_font_t * font;
    uint32_t letter;
    lv_draw_buf_t * mask;
} glyph_cache[GLYPH_MASK_CAPACITY];

static struct {
    const lv_image_dsc_t * image;
    int32_t source_radius_px;
    lv_draw_buf_t * mask;
} symbol_cache[SYMBOL_MASK_CAPACITY];

static lv_display_t * owner;

static void release_caches(lv_event_t * e)
{
    if(lv_event_get_code(e) != LV_EVENT_DELETE) {
        return;
    }
    for(size_t i = 0; i < GLYPH_MASK_CAPACITY; i++) {
        if(glyph_cache[i].mask) {
            lv_image_cache_drop(glyph_cache[i].mask);
            lv_draw_buf_destroy(glyph_cache[i].mask);
        }
    }
    for(size_t i = 0; i < SYMBOL_MASK_CAPACITY; i++) {
        if(symbol_cache[i].mask) {
            lv_image_cache_drop(symbol_cache[i].mask);
            lv_draw_buf_destroy(symbol_cache[i].mask);
        }
    }
    lv_memset(glyph_cache, 0, sizeof(glyph_cache));
    lv_memset(symbol_cache, 0, sizeof(symbol_cache));
    owner = NULL;
}

static void attach_display(void)
{
    if(owner) {
        return;
    }
    lv_display_t * display = lv_refr_get_disp_refreshing();
    if(!display) {
        display = lv_display_get_default();
    }
    if(display && lv_display_add_event_cb(display, release_caches, LV_EVENT_DELETE, NULL)) {
        owner = display;
    }
}

enum {
    HEADING_MASK_CAPACITY = 32,
    HEADING_STUDY = RENDER_STUDY_DRAW | RENDER_STUDY_DRAW_FINE | RENDER_STUDY_DRAW_EXTREME,
    FINE_STEP_TENTHS = 50,
    COARSE_STEP_TENTHS = 150,
};

typedef struct {
    const void * source;
    int32_t angle;
    int32_t scale;
    lv_area_t bounds;
    lv_draw_buf_t * mask;
    bool in_use;
} heading_mask_t;

static heading_mask_t headings[HEADING_MASK_CAPACITY];
static size_t next_heading;
static lv_display_t * heading_display;

static void free_heading(heading_mask_t * entry)
{
    lv_image_cache_drop(entry->mask);
    lv_draw_buf_destroy(entry->mask);
    entry->mask = NULL;
}

static void heading_display_event(lv_event_t * e)
{
    lv_event_code_t event = lv_event_get_code(e);
    if(event != LV_EVENT_RENDER_START && event != LV_EVENT_DELETE) {
        return;
    }
    unsigned flags = airgrep_render_study_flags & HEADING_STUDY;
    for(size_t i = 0; i < HEADING_MASK_CAPACITY; i++) {
        headings[i].in_use = false;
        if(headings[i].mask && (event == LV_EVENT_DELETE || !flags)) {
            free_heading(&headings[i]);
        }
    }
    if(event == LV_EVENT_DELETE) {
        heading_display = NULL;
    }
}

/* A queued draw owns its source until LVGL finishes that refresh. */
static heading_mask_t * heading_mask(const lv_draw_image_dsc_t * image)
{
    lv_display_t * display = lv_refr_get_disp_refreshing();
    if(!display || (heading_display && heading_display != display)) {
        return NULL;
    }
    if(!heading_display) {
        if(!lv_display_add_event_cb(display, heading_display_event, LV_EVENT_ALL, NULL)) {
            return NULL;
        }
        heading_display = display;
    }

    heading_mask_t * available = NULL;
    for(size_t i = 0; i < HEADING_MASK_CAPACITY; i++) {
        size_t index = (next_heading + i) % HEADING_MASK_CAPACITY;
        heading_mask_t * entry = &headings[index];
        if(entry->mask && entry->source == image->src && entry->angle == image->rotation && entry->scale == image->scale_x) {
            entry->in_use = true;
            return entry;
        }
        if(!available && !entry->in_use) {
            available = entry;
        }
    }
    if(!available) {
        return NULL;
    }
    next_heading = ((size_t)(available - headings) + 1) % HEADING_MASK_CAPACITY;
    if(available->mask) {
        free_heading(available);
    }

    const lv_image_dsc_t * src = image->src;
    lv_area_t bounds;
    int32_t src_w = (int32_t)src->header.w, src_h = (int32_t)src->header.h;
    lv_image_buf_get_transformed_area(&bounds, src_w, src_h, image->rotation,
                                      image->scale_x, image->scale_y, &image->pivot);
    uint32_t w = (uint32_t)lv_area_get_width(&bounds);
    uint32_t h = (uint32_t)lv_area_get_height(&bounds);
    lv_draw_buf_t * mask = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_A8, w);
    if(!mask) {
        return NULL;
    }
    lv_draw_sw_transform(&bounds, src->data, src_w, src_h, (int32_t)src->header.stride,
                         image, NULL, LV_COLOR_FORMAT_A8, mask->data);
    lv_draw_buf_flush_cache(mask, NULL);
    *available = (heading_mask_t){.source = image->src, .angle = image->rotation, .scale = image->scale_x,
                                  .bounds = bounds, .mask = mask, .in_use = true};
    return available;
}

void radar_draw_symbol_image(lv_layer_t * layer, lv_draw_image_dsc_t * image, const lv_area_t * area)
{
    if(airgrep_render_study_flags & (RENDER_STUDY_DRAW_TEN | RENDER_STUDY_DRAW_TEN_BOUNDED)) {
        if(radar_symbol_atlas_draw(layer, image, area)) {
            return;
        }
        lv_draw_image(layer, image, area);
        return;
    }
    unsigned flags = airgrep_render_study_flags & HEADING_STUDY;
    if(flags) {
        if(flags & (RENDER_STUDY_DRAW_FINE | RENDER_STUDY_DRAW_EXTREME)) {
            int32_t step = flags & RENDER_STUDY_DRAW_FINE ? FINE_STEP_TENTHS : COARSE_STEP_TENTHS;
            int32_t angle = (image->rotation % 3600 + 3600) % 3600;
            image->rotation = ((angle + step / 2) / step * step) % 3600;
        }
        heading_mask_t * entry = heading_mask(image);
        if(entry) {
            image->src = entry->mask;
            image->rotation = 0;
            image->scale_x = LV_SCALE_NONE;
            image->scale_y = LV_SCALE_NONE;
            image->pivot = (lv_point_t){0, 0};
            lv_area_t placed = entry->bounds;
            lv_area_move(&placed, area->x1, area->y1);
            lv_draw_image(layer, image, &placed);
            return;
        }
    }
    lv_draw_image(layer, image, area);
}

static lv_draw_buf_t * grow(const uint8_t * mask, uint32_t width, uint32_t height,
                            uint32_t stride, uint32_t radius)
{
    attach_display();
    lv_draw_buf_t * grown =
        lv_draw_buf_create(width + 2 * radius, height + 2 * radius, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
    if(grown) {
        radar_grow(mask, width, height, stride, grown->data, grown->header.stride, radius);
        lv_draw_buf_flush_cache(grown, NULL);
    }
    return grown;
}

static lv_draw_buf_t * grown_glyph(const lv_font_t * font, uint32_t letter, lv_font_glyph_dsc_t * glyph)
{
    size_t slot = 0;
    while(slot < GLYPH_MASK_CAPACITY && glyph_cache[slot].mask) {
        if(glyph_cache[slot].font == font && glyph_cache[slot].letter == letter) {
            return glyph_cache[slot].mask;
        }
        slot++;
    }
    if(slot == GLYPH_MASK_CAPACITY) {
        return NULL;
    }
    lv_draw_buf_t * grown = NULL;

    lv_draw_buf_t * plain = lv_draw_buf_create(glyph->box_w, glyph->box_h, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
    if(plain == NULL) {
        return NULL;
    }
    glyph->req_raw_bitmap = 0;
    const lv_draw_buf_t * bitmap = lv_font_get_glyph_bitmap(glyph, plain);
    if(bitmap) {
        grown = grow(bitmap->data, glyph->box_w, glyph->box_h, bitmap->header.stride, RADAR_OUTLINE_WIDTH_PX);
    }
    if(grown) {
        glyph_cache[slot].font = font;
        glyph_cache[slot].letter = letter;
        glyph_cache[slot].mask = grown;
    }
    lv_font_glyph_release_draw_data(glyph);
    lv_draw_buf_destroy(plain);
    return grown;
}

enum { TEXT_ENTRIES = 16, TEXT_MASK_BYTES = 1536 };

typedef struct {
    const lv_draw_buf_t * masks[RADAR_LABEL_CAPACITY];
    lv_area_t areas[RADAR_LABEL_CAPACITY];
    size_t count;
} glyph_run_t;

static bool walk_glyphs(lv_layer_t * layer, const char * text, const lv_font_t * font, lv_color_t color,
                        const lv_area_t * area, glyph_run_t * collect)
{
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.recolor = color;
    image.recolor_opa = LV_OPA_COVER;

    int32_t x = area->x1;
    int32_t baseline = area->y1 + font->line_height - font->base_line;
    uint32_t at = 0;
    uint32_t letter = lv_text_encoded_next(text, &at);
    while(letter) {
        uint32_t next = lv_text_encoded_next(text, &at);
        lv_font_glyph_dsc_t glyph;
        if(lv_font_get_glyph_dsc(font, &glyph, letter, next)) {
            image.src = glyph.box_w && glyph.box_h ? grown_glyph(font, letter, &glyph) : NULL;
            if(image.src) {
                lv_area_t grown;
                grown.x1 = x + glyph.ofs_x - RADAR_OUTLINE_WIDTH_PX;
                grown.y1 = baseline - glyph.box_h - glyph.ofs_y - RADAR_OUTLINE_WIDTH_PX;
                grown.x2 = grown.x1 + glyph.box_w + 2 * RADAR_OUTLINE_WIDTH_PX - 1;
                grown.y2 = grown.y1 + glyph.box_h + 2 * RADAR_OUTLINE_WIDTH_PX - 1;
                if(collect) {
                    if(collect->count == RADAR_LABEL_CAPACITY) {
                        return false;
                    }
                    collect->masks[collect->count] = image.src;
                    collect->areas[collect->count++] = grown;
                }
                else {
                    lv_draw_image(layer, &image, &grown);
                }
            }
            else if(collect && glyph.box_w && glyph.box_h) {
                return false;
            }
            x += glyph.adv_w;
        }
        letter = next;
    }
    return true;
}

typedef struct {
    const lv_font_t * font;
    char text[RADAR_LABEL_CAPACITY];
    lv_area_t bounds;
    lv_draw_buf_t * masks[2];
    bool in_use;
} text_run_t;

static text_run_t text_runs[TEXT_ENTRIES];
static size_t next_text;
static lv_display_t * text_display;

static void release_text(text_run_t * entry)
{
    for(size_t i = 0; i < 2; i++) {
        if(entry->masks[i]) {
            lv_image_cache_drop(entry->masks[i]);
            lv_draw_buf_destroy(entry->masks[i]);
        }
    }
    *entry = (text_run_t){0};
}

static void text_display_event(lv_event_t * e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if(code != LV_EVENT_RENDER_START && code != LV_EVENT_DELETE) {
        return;
    }
    for(size_t i = 0; i < TEXT_ENTRIES; i++) {
        text_runs[i].in_use = false;
        if(text_runs[i].masks[0] && (code == LV_EVENT_DELETE || !(airgrep_render_study_flags & RENDER_STUDY_TEXT_CACHE))) {
            release_text(&text_runs[i]);
        }
    }
    if(code == LV_EVENT_DELETE) {
        text_display = NULL;
    }
}

static lv_draw_buf_t * new_text_mask(uint32_t w, uint32_t h)
{
    lv_draw_buf_t * mask = lv_draw_buf_create(w, h, LV_COLOR_FORMAT_A8, LV_STRIDE_AUTO);
    if(mask) {
        lv_draw_buf_clear(mask, NULL);
    }
    return mask;
}

/* Keeping the second coverage at overlapping pixels preserves both RGB565 rounding steps. */
static bool build_text(text_run_t * entry, const char * text, const lv_font_t * font)
{
    glyph_run_t glyphs = {0};
    const lv_area_t origin = {0};
    if(!walk_glyphs(NULL, text, font, lv_color_white(), &origin, &glyphs) || !glyphs.count) {
        return false;
    }
    lv_area_t bounds = glyphs.areas[0];
    for(size_t i = 1; i < glyphs.count; i++) {
        lv_area_join(&bounds, &bounds, &glyphs.areas[i]);
    }
    uint32_t w = (uint32_t)lv_area_get_width(&bounds), h = (uint32_t)lv_area_get_height(&bounds);
    if(h * lv_draw_buf_width_to_stride(w, LV_COLOR_FORMAT_A8) > TEXT_MASK_BYTES) {
        return false;
    }
    entry->masks[0] = new_text_mask(w, h);
    if(!entry->masks[0]) {
        return false;
    }
    for(size_t i = 0; i < glyphs.count; i++) {
        const lv_draw_buf_t * src = glyphs.masks[i];
        uint32_t ox = (uint32_t)(glyphs.areas[i].x1 - bounds.x1);
        uint32_t oy = (uint32_t)(glyphs.areas[i].y1 - bounds.y1);
        for(uint32_t y = 0; y < src->header.h; y++) {
            const uint8_t * from = src->data + (size_t)y * src->header.stride;
            uint32_t off = (oy + y) * entry->masks[0]->header.stride + ox;
            uint8_t * to = entry->masks[0]->data + off;
            for(uint32_t x = 0; x < src->header.w; x++) {
                if(!from[x]) {
                    continue;
                }
                if(!to[x]) {
                    to[x] = from[x];
                    continue;
                }
                if(!entry->masks[1]) {
                    entry->masks[1] = new_text_mask(w, h);
                    if(!entry->masks[1]) {
                        return false;
                    }
                }
                uint8_t * overlap = &entry->masks[1]->data[off + x];
                if(*overlap) {
                    return false;
                }
                *overlap = from[x];
            }
        }
    }
    lv_draw_buf_flush_cache(entry->masks[0], NULL);
    if(entry->masks[1]) {
        lv_draw_buf_flush_cache(entry->masks[1], NULL);
    }
    entry->bounds = bounds;
    entry->font = font;
    lv_strlcpy(entry->text, text, sizeof(entry->text));
    return true;
}

static text_run_t * get_text_run(const char * text, const lv_font_t * font)
{
    lv_display_t * display = lv_refr_get_disp_refreshing();
    if(!display || (text_display && text_display != display) || lv_strlen(text) >= RADAR_LABEL_CAPACITY) {
        return NULL;
    }
    if(!text_display) {
        if(!lv_display_add_event_cb(display, text_display_event, LV_EVENT_ALL, NULL)) {
            return NULL;
        }
        text_display = display;
    }
    text_run_t * slot = NULL;
    for(size_t i = 0; i < TEXT_ENTRIES; i++) {
        text_run_t * entry = &text_runs[(next_text + i) % TEXT_ENTRIES];
        if(entry->font == font && lv_strcmp(entry->text, text) == 0) {
            entry->in_use = true;
            return entry;
        }
        if(!slot && !entry->in_use) {
            slot = entry;
        }
    }
    if(!slot) {
        return NULL;
    }
    next_text = ((size_t)(slot - text_runs) + 1) % TEXT_ENTRIES;
    release_text(slot);
    if(!build_text(slot, text, font)) {
        release_text(slot);
        return NULL;
    }
    slot->in_use = true;
    return slot;
}

void radar_outline_text(lv_layer_t * layer, const char * text, const lv_font_t * font, lv_color_t color,
                        const lv_area_t * area)
{
    text_run_t * run = (airgrep_render_study_flags & RENDER_STUDY_TEXT_CACHE) ? get_text_run(text, font) : NULL;
    if(!run) {
        walk_glyphs(layer, text, font, color, area, NULL);
        return;
    }
    lv_area_t at = run->bounds;
    lv_area_move(&at, area->x1, area->y1);
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.recolor = color;
    image.recolor_opa = LV_OPA_COVER;
    for(size_t i = 0; i < 2 && run->masks[i]; i++) {
        image.src = run->masks[i];
        lv_draw_image(layer, &image, &at);
    }
}

const lv_draw_buf_t * radar_symbol_outline_mask(const lv_image_dsc_t * plain, int32_t scale)
{
    int32_t source_radius_px = (RADAR_OUTLINE_WIDTH_PX * LV_SCALE_NONE + scale / 2) / scale;
    size_t slot = 0;
    while(slot < SYMBOL_MASK_CAPACITY && symbol_cache[slot].mask) {
        if(symbol_cache[slot].image == plain && symbol_cache[slot].source_radius_px == source_radius_px) {
            break;
        }
        slot++;
    }
    if(slot == SYMBOL_MASK_CAPACITY) {
        return NULL;
    }
    lv_draw_buf_t * grown = symbol_cache[slot].mask;
    if(!grown) {
        grown = grow(plain->data, plain->header.w, plain->header.h, plain->header.stride, source_radius_px);
        if(!grown) {
            return NULL;
        }
        symbol_cache[slot].image = plain;
        symbol_cache[slot].source_radius_px = source_radius_px;
        symbol_cache[slot].mask = grown;
    }

    return grown;
}

void radar_outline_symbol(lv_layer_t * layer, const void * symbol, lv_point_t at, lv_color_t color, int32_t scale,
                          int32_t rotation_deg)
{
    const lv_draw_buf_t * grown = radar_symbol_outline_mask(symbol, scale);
    if(!grown) {
        return;
    }
    int32_t size = (int32_t)grown->header.w;
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.src = grown;
    image.recolor = color;
    image.recolor_opa = LV_OPA_COVER;
    image.scale_x = scale;
    image.scale_y = scale;
    image.rotation = rotation_deg * 10;
    image.pivot.x = size / 2;
    image.pivot.y = size / 2;
    lv_area_t area = {at.x - size / 2, at.y - size / 2, at.x + size / 2 - 1, at.y + size / 2 - 1};
    radar_draw_symbol_image(layer, &image, &area);
}
