/*
 * editor.c — level editor mode.
 *
 * The editor is only a UI: every modification is performed through the
 * region editing API (world/region_edit.h) or the command language
 * (world/edit_cmd.h) — the same tools a narrative director can call.
 *
 * Panel widgets use a tiny immediate-mode pattern: a mouse click in the panel
 * is stored as "pending" and claimed by whichever button is drawn under it.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/noise.h"
#include "../core/props.h"
#include "../core/util.h"
#include "../render/map_view.h"
#include "../world/ecology.h"
#include "../cmd/edit_cmd.h"
#include "../world/region_doc.h"
#include "../world/region_edit.h"
#include "../world/registry.h"
#include "app.h"

/* ---- layout (logical pixels) ------------------------------------------ */
#define MAP_PX 16 /* editor shows the whole 50x50 region at 16px */
#define PANEL_X 800
#define PANEL_W (GFX_W - PANEL_X)
#define PX0 (PANEL_X + 14) /* panel content left edge */
/* palette geometry: normal, or compact while a side panel (noise / tools) is open */
static int PAL_ICON = 32, PAL_STEP = 34, PAL_COLS = 13;
#define TOOLS_Y 64
#define PAL_TOP 104
#define SECTION_HEAD 20

enum { SEC_BASE, SEC_COVER, SEC_FEATURE, SEC_ENTITY, SEC_COUNT };
typedef struct { const char *title; int first, count, y; } Section;
static Section g_sections[SEC_COUNT];


static MapView editor_view(const App *a)
{
    MapView v = { 0 };
    v.view_w = REGION_W;
    v.view_h = REGION_H;
    v.tile_px = MAP_PX;
    v.ascii = a->ascii;
    v.layers = a->editor.layers;
    v.show_spawn = (a->editor.layers & SHOW_ENTITIES) != 0;
    v.grid = a->editor.show_grid;
    v.player_x = v.player_y = -1;
    return v;
}

void app_set_status(App *a, bool error, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(a->editor.status, sizeof a->editor.status, fmt, ap);
    va_end(ap);
    a->editor.status_is_error = error;
}

/* ---- immediate-mode widgets -------------------------------------------- */
static bool in_rect(int px, int py, int x, int y, int w, int h)
{
    return px >= x && py >= y && px < x + w && py < y + h;
}

bool editor_ui_button(App *a, int x, int y, int w, int h, const char *label, bool active)
{
    Editor *e = &a->editor;
    Gfx *g = &a->gfx;
    bool hover = in_rect(e->mouse_x, e->mouse_y, x, y, w, h);
    gfx_fill(g, x, y, w, h, active ? (SDL_Color){ 110, 84, 40, 255 } : (SDL_Color){ 58, 44, 54, 255 });
    gfx_outline(g, x, y, w, h, hover ? COL_TEXT : active ? COL_ACCENT : COL_DIM);
    int tw = (int)strlen(label) * FONT_W;
    gfx_text(g, x + (w - tw) / 2, y + (h - FONT_H) / 2, label, active ? COL_ACCENT : COL_TEXT);
    if (e->click_pending && in_rect(e->click_x, e->click_y, x, y, w, h)) {
        e->click_pending = false;
        return true;
    }
    return false;
}

/* ---- palette ------------------------------------------------------------ */
static int palette_rows(int count) { return (count + PAL_COLS - 1) / PAL_COLS; }

static void layout_palette(bool compact)
{
    PAL_ICON = compact ? 22 : 32;
    PAL_STEP = compact ? 24 : 34;
    PAL_COLS = compact ? 18 : 13;
    static const char *titles[SEC_COUNT] = { "BASE  (ground)", "COVER  (lies on the base)",
                                             "FEATURES  (stand on the surface)", "ENTITIES  (glyph = class)" };
    int counts[SEC_COUNT] = { TER_BASE_END, TER_COVER_END - TER_BASE_END, TER_COUNT - TER_COVER_END, ENT_COUNT };
    int y = PAL_TOP, first = 2; /* palette[0] eraser, palette[1] select (tools row) */
    for (int s = 0; s < SEC_COUNT; s++) {
        g_sections[s] = (Section){ titles[s], first, counts[s], y + SECTION_HEAD };
        first += counts[s];
        y += SECTION_HEAD + palette_rows(counts[s]) * PAL_STEP + 4;
    }
}

static int palette_bottom(void)
{
    const Section *s = &g_sections[SEC_COUNT - 1];
    return s->y + palette_rows(s->count) * PAL_STEP;
}

static void palette_rect(int i, int *x, int *y)
{
    if (i == 0) { *x = PX0; *y = TOOLS_Y; return; }      /* eraser */
    if (i == 1) { *x = PX0 + 36; *y = TOOLS_Y; return; } /* select */
    for (int s = 0; s < SEC_COUNT; s++) {
        const Section *sec = &g_sections[s];
        if (i >= sec->first && i < sec->first + sec->count) {
            int local = i - sec->first;
            *x = PX0 + (local % PAL_COLS) * PAL_STEP;
            *y = sec->y + (local / PAL_COLS) * PAL_STEP;
            return;
        }
    }
    *x = *y = -1000;
}

/* While the Tools panel is open the entity section is hidden (room for
 * parameters) unless a parameter is waiting for an entity pick. */
static bool show_entities(const Editor *e) { return (!e->tools_open && !e->noise_open) || tools_picking_entity(e); }
static int palette_visible(const Editor *e) { return show_entities(e) ? e->n_palette : g_sections[SEC_ENTITY].first; }
static int palette_bottom_for(const Editor *e)
{
    const Section *s = &g_sections[show_entities(e) ? SEC_ENTITY : SEC_FEATURE];
    return s->y + palette_rows(s->count) * PAL_STEP;
}

static void relayout(Editor *e) { layout_palette(e->noise_open || e->tools_open); }

static int palette_hit(const Editor *e, int mx, int my)
{
    for (int i = 0; i < palette_visible(e); i++) {
        int x, y;
        palette_rect(i, &x, &y);
        if (in_rect(mx, my, x, y, PAL_ICON, PAL_ICON)) return i;
    }
    return -1;
}

static void erase_mask_str(unsigned m, char *out, size_t cap)
{
    snprintf(out, cap, "%s%s%s", (m & ERASE_COVER) ? "cover " : "", (m & ERASE_FEATURE) ? "feature " : "",
             (m & ERASE_ENTITY) ? "entity" : "");
}

static void palette_label(const Editor *e, const PaletteEntry *p, char *out, size_t cap)
{
    switch (p->kind) {
    case PAL_TERRAIN: {
        const TerrainDef *t = &TERRAIN_DEFS[p->id];
        snprintf(out, cap, "'%c' %s (%s)", t->glyph, t->name, terrain_layer_name(t->layer));
        break;
    }
    case PAL_ENTITY: {
        const EntityDef *d = &ENTITY_DEFS[p->id];
        if (p->id == ENT_PLAYER) snprintf(out, cap, "'@' Player spawn point");
        else snprintf(out, cap, "'%c' %s (%s: %s)", d->glyph, d->name, entity_class_name(d->cls), d->id);
        break;
    }
    case PAL_ERASER: {
        char m[64];
        erase_mask_str(e->erase_mask, m, sizeof m);
        snprintf(out, cap, "Eraser (clears: %s)", m);
        break;
    }
    case PAL_SELECT: snprintf(out, cap, "Rectangle select"); break;
    }
}

static const char *palette_desc(const PaletteEntry *p)
{
    switch (p->kind) {
    case PAL_TERRAIN: return TERRAIN_DEFS[p->id].desc;
    case PAL_ENTITY: return p->id == ENT_PLAYER ? "Where the player starts. One per region." : ENTITY_DEFS[p->id].desc;
    case PAL_ERASER: return "Clears the layers toggled next to it. The base can't be erased: paint another base.";
    case PAL_SELECT: return "Drag a rectangle, pick a brush, then Apply to swap 'from' for it inside. R-click a palette tile to set 'from'.";
    }
    return "";
}

/* Which layer(s) a palette entry paints (SHOW_* bits). */
static int palette_layer(const Editor *e, const PaletteEntry *p)
{
    if (p->kind == PAL_TERRAIN) return show_bit_for_layer(terrain_layer(p->id));
    if (p->kind == PAL_ENTITY) return SHOW_ENTITIES;
    if (p->kind == PAL_SELECT) return 0;
    return ((e->erase_mask & ERASE_COVER) ? SHOW_COVER : 0) | ((e->erase_mask & ERASE_FEATURE) ? SHOW_FEATURES : 0) |
           ((e->erase_mask & ERASE_ENTITY) ? SHOW_ENTITIES : 0);
}

void editor_draw_palette_icon(App *a, const PaletteEntry *p, int x, int y, int size)
{
    Gfx *g = &a->gfx;
    gfx_fill(g, x, y, size, size, COL_BG);
    if (p->kind == PAL_TERRAIN) {
        const TerrainDef *t = &TERRAIN_DEFS[p->id];
        if (a->ascii) {
            SDL_Color c = t->layer != LAYER_FEATURE || t->spr.sheet < 0
                              ? (SDL_Color){ (Uint8)SDL_min(255, t->bg.r + 60), (Uint8)SDL_min(255, t->bg.g + 60),
                                             (Uint8)SDL_min(255, t->bg.b + 60), 255 }
                              : gfx_sprite_color(g, t->spr);
            gfx_glyph(g, t->glyph, x + size / 5, y, size * 5 / 8, size, c);
            return;
        }
        if (t->layer != LAYER_BASE) gfx_sprite(g, TERRAIN_DEFS[TER_DIRT].spr, x, y, size, 255); /* show on dirt */
        Spr sp = t->spr;
        if (t->flags & T_DENSE) sp.col = (short)(sp.col + 3); /* full density in the icon */
        gfx_sprite(g, sp, x, y, size, 255);
    } else if (p->kind == PAL_ENTITY) {
        const EntityDef *d = &ENTITY_DEFS[p->id];
        if (a->ascii) gfx_glyph(g, d->glyph, x + size / 5, y, size * 5 / 8, size, gfx_sprite_color(g, d->spr));
        else gfx_sprite(g, d->spr, x, y, size, 255);
    } else if (p->kind == PAL_SELECT) {
        SDL_Color c = COL_ACCENT; /* dashed rectangle icon */
        for (int i = 4; i < size - 4; i += 4) {
            gfx_fill(g, x + i, y + 6, 2, 2, c);
            gfx_fill(g, x + i, y + size - 8, 2, 2, c);
        }
        for (int j = 6; j < size - 6; j += 4) {
            gfx_fill(g, x + 4, y + j, 2, 2, c);
            gfx_fill(g, x + size - 6, y + j, 2, 2, c);
        }
    } else {
        gfx_sprite(g, (Spr)SPR(0, 39, 13), x, y, size, 255); /* "X" box icon */
    }
}

/* ---- undo --------------------------------------------------------------- */

void editor_undo_push(App *a)
{
    Editor *e = &a->editor;
    int slot = e->undo_top;
    if (!e->undo[slot]) e->undo[slot] = malloc(sizeof(Region));
    if (!e->undo[slot]) return;
    memcpy(e->undo[slot], a->region, sizeof(Region));
    e->undo_top = (e->undo_top + 1) % UNDO_MAX;
    if (e->undo_count < UNDO_MAX) e->undo_count++;
}

static void undo_pop(App *a)
{
    Editor *e = &a->editor;
    if (e->undo_count == 0) { app_set_status(a, false, "Nothing to undo."); return; }
    e->undo_top = (e->undo_top + UNDO_MAX - 1) % UNDO_MAX;
    e->undo_count--;
    memcpy(a->region, e->undo[e->undo_top], sizeof(Region));
    e->dirty = true;
    e->noise_snapshotted = false;
    app_set_status(a, false, "Undo (%d more available).", e->undo_count);
}

/* ---- painting ----------------------------------------------------------- */
static void apply_tool(App *a, int x0, int y0, int x1, int y1, bool flood)
{
    Editor *e = &a->editor;
    const PaletteEntry *p = &e->palette[e->selected];
    EditResult r = EDIT_OK;
    switch (p->kind) {
    case PAL_TERRAIN:
        r = flood ? edit_flood_fill(a->region, x1, y1, p->id)
                  : edit_brush_line(a->region, x0, y0, x1, y1, e->brush_radius, p->id);
        break;
    case PAL_ENTITY:
        if (e->last_x < 0) r = edit_place_entity(a->region, p->id, x1, y1, NULL); /* click only, no drag trail */
        break;
    case PAL_ERASER: {
        /* erase along the drag path so fast strokes leave no gaps */
        int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
        for (;;) {
            edit_erase(a->region, x0, y0, e->brush_radius, e->erase_mask);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
        break;
    }
    case PAL_SELECT: break; /* handled by the mouse code */
    }
    if (r == EDIT_ERR_CONSTRAINT) {
        char on[160];
        terrain_allowed_str(p->id, on, sizeof on);
        app_set_status(a, true, "%s can only be placed on: %s", TERRAIN_DEFS[p->id].name, on);
    } else if (r != EDIT_OK) {
        app_set_status(a, true, "Edit failed: %s", edit_result_str(r));
    }
    e->dirty = true;
}

static void select_entry(Editor *e, PaletteKind kind, int id)
{
    for (int i = 0; i < e->n_palette; i++)
        if (e->palette[i].kind == kind && e->palette[i].id == id) { e->selected = i; return; }
}

/* Right click: pick the top-most VISIBLE thing under the cursor. */
static void eyedrop(App *a, int x, int y)
{
    Editor *e = &a->editor;
    const Region *r = a->region;
    if (e->layers & SHOW_ENTITIES) {
        if (x == r->spawn_x && y == r->spawn_y) { select_entry(e, PAL_ENTITY, ENT_PLAYER); return; }
        int ent = region_entity_at(r, x, y);
        if (ent >= 0) { select_entry(e, PAL_ENTITY, r->entities[ent].type); return; }
    }
    if ((e->layers & SHOW_FEATURES) && terrain_is_feature(r->feature[y][x])) { select_entry(e, PAL_TERRAIN, r->feature[y][x]); return; }
    if ((e->layers & SHOW_COVER) && terrain_is_cover(r->cover[y][x])) { select_entry(e, PAL_TERRAIN, r->cover[y][x]); return; }
    select_entry(e, PAL_TERRAIN, r->base[y][x]);
}

static bool save_region(App *a)
{
    char err[256];
    if (!region_doc_save(a->region, a->region_path, err, sizeof err)) {
        app_set_status(a, true, "Save failed: %s", err);
        return false;
    }
    a->editor.dirty = false;
    app_set_status(a, false, "Saved %s", a->region_path);
    return true;
}

/* ---- rectangle selection ---------------------------------------------- */
static void sel_rect(const Editor *e, int *x0, int *y0, int *x1, int *y1)
{
    *x0 = SDL_min(e->sel_x0, e->sel_x1); *x1 = SDL_max(e->sel_x0, e->sel_x1);
    *y0 = SDL_min(e->sel_y0, e->sel_y1); *y1 = SDL_max(e->sel_y0, e->sel_y1);
}

static const char *from_name(int from)
{
    return from == TERRAIN_ANY ? "any" : from == TERRAIN_NONE ? "none" : TERRAIN_DEFS[from].id;
}

/* ERASE_* mask of the layers that have something in the rectangle. */
static unsigned rect_contents(const Region *r, int x0, int y0, int x1, int y1)
{
    unsigned m = 0;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            if (r->cover[y][x] != TERRAIN_NONE) m |= ERASE_COVER;
            if (r->feature[y][x] != TERRAIN_NONE) m |= ERASE_FEATURE;
            if (region_entity_at(r, x, y) >= 0) m |= ERASE_ENTITY;
        }
    return m;
}

/* Apply the current brush (or the eraser) to the selection, as an edit command. */
static void sel_apply(App *a, bool erase)
{
    Editor *e = &a->editor;
    if (!e->has_sel) return;
    int x0, y0, x1, y1;
    sel_rect(e, &x0, &y0, &x1, &y1);
    char cmd[256];
    if (erase) {
        unsigned found = rect_contents(a->region, x0, y0, x1, y1);
        if (!(found & e->erase_mask)) { /* nothing on the chosen layers: say which one to turn on */
            const char *layer = (found & ERASE_ENTITY) ? "entity" : (found & ERASE_FEATURE) ? "feature" : "cover";
            if (found) app_set_status(a, true, "Nothing erased. Turn on '%s' in the x: row to erase what is here.", layer);
            else app_set_status(a, true, "Nothing to erase in the selection.");
            return;
        }
        char m[64] = "";
        if (e->erase_mask & ERASE_COVER) strcat(m, "cover,");
        if (e->erase_mask & ERASE_FEATURE) strcat(m, "feature,");
        if (e->erase_mask & ERASE_ENTITY) strcat(m, "entity,");
        if (*m) m[strlen(m) - 1] = '\0';
        snprintf(cmd, sizeof cmd, "clear %d %d %d %d %s", x0, y0, x1, y1, m);
    } else if (e->palette[e->selected].kind == PAL_ENTITY && e->palette[e->selected].id != ENT_PLAYER) {
        /* an entity brush fills the selection (e.g. a 1-tile-wide line of lamps, a row of statues) */
        snprintf(cmd, sizeof cmd, "scatter %s 1 in=rect:%d,%d,%d,%d", ENTITY_DEFS[e->palette[e->selected].id].id, x0, y0, x1, y1);
    } else {
        const PaletteEntry *p = &e->palette[e->last_brush];
        if (p->kind != PAL_TERRAIN) { app_set_status(a, true, "Pick a terrain brush first (it becomes 'to')."); return; }
        snprintf(cmd, sizeof cmd, "replace %d %d %d %d %s %s", x0, y0, x1, y1, from_name(e->sel_from), TERRAIN_DEFS[p->id].id);
    }
    editor_undo_push(a);
    e->noise_snapshotted = false;
    char err[256];
    if (!edit_cmd_exec(a->region, cmd, err, sizeof err)) { undo_pop(a); app_set_status(a, true, "%s", err); return; }
    e->dirty = true;
    app_set_status(a, false, "> %s", cmd);
}

void editor_init(App *a)
{
    Editor *e = &a->editor;
    memset(e, 0, sizeof *e);
    e->palette[e->n_palette++] = (PaletteEntry){ PAL_ERASER, 0 };
    e->palette[e->n_palette++] = (PaletteEntry){ PAL_SELECT, 0 };
    for (int i = 0; i < TER_COUNT; i++) e->palette[e->n_palette++] = (PaletteEntry){ PAL_TERRAIN, i };
    for (int i = 0; i < ENT_COUNT; i++) e->palette[e->n_palette++] = (PaletteEntry){ PAL_ENTITY, i };
    SDL_assert(e->n_palette <= PALETTE_MAX);
    layout_palette(false);
    tools_init(e);
    select_entry(e, PAL_TERRAIN, TER_TREE);
    e->last_brush = e->selected;
    e->sel_from = TERRAIN_ANY;
    e->layers = SHOW_ALL;
    e->erase_mask = ERASE_FEATURE;
    e->hover_palette = -1;
    e->hover_x = e->hover_y = -1;
    e->last_x = e->last_y = -1;
    for (int l = 0; l < LAYER_TERRAIN_COUNT; l++) editor_noise_init(&e->noise_ui[l], (TerrainLayer)l);
    populate_params_default(&e->pop);
    e->pop.seed = 3 + (SDL_GetTicks() % 99991u);
    app_set_status(a, false, "Pick a tile on the right, paint on the map. N opens the noise tools.");
}

void editor_free(App *a)
{
    for (int i = 0; i < UNDO_MAX; i++) free(a->editor.undo[i]);
    memset(a->editor.undo, 0, sizeof a->editor.undo);
}

/* ---- input -------------------------------------------------------------- */
static void console_submit(App *a)
{
    Editor *e = &a->editor;
    char *cmd = str_trim(e->console);
    if (*cmd) {
        editor_undo_push(a);
        char err[256] = "";
        if (edit_cmd_exec(a->region, cmd, err, sizeof err)) {
            e->dirty = true;
            if (err[0]) app_set_status(a, false, "%s", err); /* e.g. the output of `help` */
            else app_set_status(a, false, "> %s", cmd);
        } else {
            undo_pop(a);
            app_set_status(a, true, "%s", err);
        }
    }
    e->console[0] = '\0';
    e->console_open = false;
    SDL_StopTextInput();
}

static void handle_console_key(App *a, const SDL_KeyboardEvent *k)
{
    Editor *e = &a->editor;
    switch (k->keysym.sym) {
    case SDLK_ESCAPE: e->console_open = false; e->console[0] = '\0'; SDL_StopTextInput(); break;
    case SDLK_RETURN: case SDLK_KP_ENTER: console_submit(a); break;
    case SDLK_BACKSPACE: {
        size_t n = strlen(e->console);
        if (n) e->console[n - 1] = '\0';
        break;
    }
    default: break;
    }
}

static void toggle_layer(App *a, int bit, const char *name)
{
    Editor *e = &a->editor;
    e->layers ^= bit;
    if ((e->layers & (SHOW_BASE | SHOW_COVER | SHOW_FEATURES)) == 0) e->layers |= SHOW_BASE; /* keep some terrain */
    app_set_status(a, false, "%s layer %s.", name, (e->layers & bit) ? "shown" : "hidden");
}

static void toggle_erase(App *a, unsigned bit)
{
    Editor *e = &a->editor;
    e->erase_mask ^= bit;
    if (!e->erase_mask) e->erase_mask = bit; /* at least one target */
    select_entry(e, PAL_ERASER, 0);
}

static void toggle_noise(Editor *e)
{
    e->noise_open = !e->noise_open;
    e->tools_open = false;
    e->noise_snapshotted = false;
    relayout(e);
}

static void toggle_tools(Editor *e)
{
    e->tools_open = !e->tools_open;
    e->noise_open = false;
    e->tool_pick = -1;
    e->g_active = false;
    e->g_n = 0;
    relayout(e);
}

void editor_run_commands(App *a, const char *const *cmds, int n)
{
    Editor *e = &a->editor;
    editor_undo_push(a);
    e->noise_snapshotted = false;
    char err[256];
    for (int i = 0; i < n; i++)
        if (!edit_cmd_exec(a->region, cmds[i], err, sizeof err)) {
            undo_pop(a);
            app_set_status(a, true, "%s", err);
            return;
        }
    e->dirty = true;
    e->layers = SHOW_ALL;
    app_set_status(a, false, "> %s%s%s", cmds[0], n > 1 ? "  ;  " : "", n > 1 ? cmds[1] : "");
}

void editor_handle_event(App *a, const SDL_Event *ev)
{
    Editor *e = &a->editor;
    MapView v = editor_view(a);
    int tx, ty;

    switch (ev->type) {
    case SDL_TEXTINPUT:
        if (e->console_open) {
            size_t n = strlen(e->console), add = strlen(ev->text.text);
            if (n == 0 && (strcmp(ev->text.text, ":") == 0 || strcmp(ev->text.text, ";") == 0)) break; /* opening key */
            if (n + add < CONSOLE_CAP) memcpy(e->console + n, ev->text.text, add + 1);
        }
        break;

    case SDL_KEYDOWN: {
        if (e->console_open) { handle_console_key(a, &ev->key); break; }
        SDL_Keycode key = ev->key.keysym.sym;
        if (tools_key(a, key)) break;
        bool ctrl = (ev->key.keysym.mod & (KMOD_CTRL | KMOD_GUI)) != 0; /* GUI = Cmd on macOS */
        if (key != SDLK_ESCAPE) e->confirm_quit = false;
        if (ctrl && key == SDLK_s) save_region(a);
        else if (ctrl && key == SDLK_z) undo_pop(a);
        else if (key == SDLK_LEFTBRACKET) { if (e->brush_radius > 0) e->brush_radius--; }
        else if (key == SDLK_RIGHTBRACKET) { if (e->brush_radius < 8) e->brush_radius++; }
        else if (key == SDLK_g) e->show_grid = !e->show_grid;
        else if (key == SDLK_b) toggle_layer(a, SHOW_BASE, "Base");
        else if (key == SDLK_c) toggle_layer(a, SHOW_COVER, "Cover");
        else if (key == SDLK_f) toggle_layer(a, SHOW_FEATURES, "Feature");
        else if (key == SDLK_e) toggle_layer(a, SHOW_ENTITIES, "Entity");
        else if (key == SDLK_x) select_entry(e, PAL_ERASER, 0);
        else if (key == SDLK_r) select_entry(e, PAL_SELECT, 0);
        else if (key == SDLK_DELETE || key == SDLK_BACKSPACE) { /* Mac delete key = Backspace */
            if (e->has_sel) sel_apply(a, true);
            else app_set_status(a, true, "Nothing selected. Press R and drag a box first.");
        }
        else if ((key == SDLK_a && !ctrl) && e->has_sel) sel_apply(a, false);
        else if (key == SDLK_n) toggle_noise(e);
        else if (key == SDLK_t) toggle_tools(e);
        else if (key == SDLK_p || key == SDLK_F5) play_start(a);
        else if (key == SDLK_SEMICOLON || key == SDLK_RETURN) {
            e->console_open = true;
            e->console[0] = '\0';
            SDL_StartTextInput();
        } else if (key == SDLK_ESCAPE) {
            if (e->has_sel) e->has_sel = false;
            else if (e->noise_open) toggle_noise(e);
            else if (e->tools_open) toggle_tools(e);
            else if (e->dirty && !e->confirm_quit) {
                e->confirm_quit = true;
                app_set_status(a, true, "Unsaved changes! Esc again to quit without saving, Ctrl+S to save.");
            } else {
                a->running = false;
            }
        }
        break;
    }

    case SDL_MOUSEMOTION:
        e->mouse_x = ev->motion.x;
        e->mouse_y = ev->motion.y;
        e->hover_palette = palette_hit(e, ev->motion.x, ev->motion.y);
        if (map_view_pick(&v, ev->motion.x, ev->motion.y, &tx, &ty)) {
            e->hover_x = tx; e->hover_y = ty;
            if (tools_map_event(a, ev, tx, ty, true)) break;
            if (e->sel_dragging) { e->sel_x1 = tx; e->sel_y1 = ty; }
            else if (e->painting && (tx != e->last_x || ty != e->last_y)) {
                apply_tool(a, e->last_x, e->last_y, tx, ty, false);
                e->last_x = tx; e->last_y = ty;
            }
        } else {
            e->hover_x = e->hover_y = -1;
        }
        break;

    case SDL_MOUSEBUTTONDOWN: {
        if (ev->button.x >= PANEL_X) {
            int hit = palette_hit(e, ev->button.x, ev->button.y);
            if (hit >= 0 && ev->button.button == SDL_BUTTON_RIGHT) { /* set the selection's 'from' */
                if (e->palette[hit].kind == PAL_TERRAIN) {
                    e->sel_from = e->palette[hit].id;
                    app_set_status(a, false, "Selection 'from' = %s", TERRAIN_DEFS[e->sel_from].name);
                }
                break;
            }
            if (hit >= 0 && tools_palette_pick(a, &e->palette[hit])) break;
            if (hit >= 0) {
                e->selected = hit;
                if (e->palette[hit].kind == PAL_TERRAIN) e->last_brush = hit;
                break;
            }
            if (ev->button.button == SDL_BUTTON_LEFT) {
                e->click_pending = true;
                e->click_x = ev->button.x;
                e->click_y = ev->button.y;
            }
            break;
        }
        if (!map_view_pick(&v, ev->button.x, ev->button.y, &tx, &ty)) break;
        if (tools_map_event(a, ev, tx, ty, true)) break;
        if (ev->button.button == SDL_BUTTON_RIGHT) { eyedrop(a, tx, ty); break; }
        if (ev->button.button != SDL_BUTTON_LEFT) break;
        if (e->palette[e->selected].kind == PAL_SELECT) {
            e->has_sel = e->sel_dragging = true;
            e->sel_x0 = e->sel_x1 = tx;
            e->sel_y0 = e->sel_y1 = ty;
            break;
        }
        int layers = palette_layer(e, &e->palette[e->selected]);
        if ((e->layers & layers) != layers) {
            e->layers |= layers;
            app_set_status(a, false, "Showing the layer you are editing.");
        }
        editor_undo_push(a); /* one undo step per stroke */
        e->noise_snapshotted = false;
        bool flood = (SDL_GetModState() & KMOD_SHIFT) != 0 && e->palette[e->selected].kind == PAL_TERRAIN;
        e->painting = !flood;
        e->last_x = -1;
        apply_tool(a, tx, ty, tx, ty, flood);
        e->last_x = tx; e->last_y = ty;
        break;
    }

    case SDL_MOUSEBUTTONUP:
        if (tools_map_event(a, ev, e->hover_x, e->hover_y, e->hover_x >= 0)) break;
        if (ev->button.button == SDL_BUTTON_LEFT) { e->painting = e->sel_dragging = false; e->last_x = e->last_y = -1; }
        break;
    }
}

/* ---- drawing ------------------------------------------------------------ */
static void draw_bars(App *a)
{
    Editor *e = &a->editor;
    Gfx *g = &a->gfx;
    int y = 32;
    gfx_text(g, PX0, y + 2, "Show:", COL_DIM);
    if (editor_ui_button(a, PX0 + 56, y, 76, 24, "Base B", (e->layers & SHOW_BASE) != 0)) toggle_layer(a, SHOW_BASE, "Base");
    if (editor_ui_button(a, PX0 + 138, y, 86, 24, "Cover C", (e->layers & SHOW_COVER) != 0)) toggle_layer(a, SHOW_COVER, "Cover");
    if (editor_ui_button(a, PX0 + 230, y, 106, 24, "Feature F", (e->layers & SHOW_FEATURES) != 0)) toggle_layer(a, SHOW_FEATURES, "Feature");
    if (editor_ui_button(a, PX0 + 342, y, 106, 24, "Entity E", (e->layers & SHOW_ENTITIES) != 0)) toggle_layer(a, SHOW_ENTITIES, "Entity");

    /* tools row: eraser (palette entry 0) + its target layers, noise toggle */
    y = TOOLS_Y;
    gfx_text(g, PX0 + 76, y + 6, "x:", COL_DIM);
    if (editor_ui_button(a, PX0 + 98, y + 4, 66, 24, "cover", (e->erase_mask & ERASE_COVER) != 0)) toggle_erase(a, ERASE_COVER);
    if (editor_ui_button(a, PX0 + 168, y + 4, 84, 24, "feature", (e->erase_mask & ERASE_FEATURE) != 0)) toggle_erase(a, ERASE_FEATURE);
    if (editor_ui_button(a, PX0 + 256, y + 4, 74, 24, "entity", (e->erase_mask & ERASE_ENTITY) != 0)) toggle_erase(a, ERASE_ENTITY);
    if (editor_ui_button(a, PX0 + 336, y + 4, 54, 24, "Noise", e->noise_open)) toggle_noise(e);
    if (editor_ui_button(a, PX0 + 394, y + 4, 58, 24, "Tools", e->tools_open)) toggle_tools(e);
}

static void draw_palette(App *a)
{
    Editor *e = &a->editor;
    for (int s = 0; s < (show_entities(e) ? SEC_COUNT : SEC_ENTITY); s++)
        gfx_text(&a->gfx, PX0, g_sections[s].y - SECTION_HEAD, g_sections[s].title, COL_DIM);
    for (int i = 0; i < palette_visible(e); i++) {
        int x, y;
        palette_rect(i, &x, &y);
        editor_draw_palette_icon(a, &e->palette[i], x, y, PAL_ICON);
        if (i == e->selected) {
            gfx_outline(&a->gfx, x - 2, y - 2, PAL_ICON + 4, PAL_ICON + 4, COL_ACCENT);
            gfx_outline(&a->gfx, x - 1, y - 1, PAL_ICON + 2, PAL_ICON + 2, COL_ACCENT);
        } else if (i == e->hover_palette) {
            gfx_outline(&a->gfx, x - 1, y - 1, PAL_ICON + 2, PAL_ICON + 2, COL_TEXT);
        }
    }
}

/* Info-panel text line: skipped if it would run into the status line. */
static void info_text(Gfx *g, int x, int y, const char *text, SDL_Color c)
{
    if (y + FONT_H <= GFX_H - 50) gfx_text(g, x, y, text, c);
}

static int draw_info(App *a, int y) /* returns the bottom of what it drew */
{
    Editor *e = &a->editor;
    Gfx *g = &a->gfx;
    char buf[512];
    const int x = PX0, w = PANEL_W - 28;

    int show = e->hover_palette >= 0 ? e->hover_palette : e->selected;
    const PaletteEntry *sp = &e->palette[show];
    palette_label(e, sp, buf, sizeof buf);
    if (e->hover_x >= 0) { /* over the map: one brush line, room for the tile readout */
        size_t n = strlen(buf);
        snprintf(buf + n, sizeof buf - n, "  %dx%d", e->brush_radius * 2 + 1, e->brush_radius * 2 + 1);
    }
    info_text(g, x, y, e->hover_palette >= 0 ? "Hover:" : "Brush:", COL_DIM);
    gfx_text(g, x + 70, y, buf, COL_ACCENT);
    y += FONT_H;
    if (e->hover_x >= 0) { y += 8; goto brush_done; }
    y += gfx_text_wrap(g, x + 70, y, w - 70, palette_desc(sp), COL_TEXT);
    if (sp->kind == PAL_TERRAIN && !terrain_is_base(sp->id)) {
        char on[160], line[200];
        terrain_allowed_str(sp->id, on, sizeof on);
        snprintf(line, sizeof line, "On: %s", on);
        y += gfx_text_wrap(g, x + 70, y, w - 70, line, COL_DIM);
    }
    snprintf(buf, sizeof buf, "Brush size: %dx%d   ([ and ] to change)", e->brush_radius * 2 + 1, e->brush_radius * 2 + 1);
    gfx_text(g, x, y + 2, buf, COL_TEXT);
    y += FONT_H + 8;
brush_done:

    if (e->has_sel) {
        int x0, y0, x1, y1;
        sel_rect(e, &x0, &y0, &x1, &y1);
        gfx_fill(g, x, y, w, 1, COL_DIM);
        y += 4;
        snprintf(buf, sizeof buf, "Selection %dx%d at (%d,%d)", x1 - x0 + 1, y1 - y0 + 1, x0, y0);
        gfx_text(g, x, y + 2, buf, COL_ACCENT);
        if (editor_ui_button(a, x + w - 90, y, 90, 22, "Deselect", false)) e->has_sel = false;
        y += 26;
        gfx_text(g, x, y + 2, "from", COL_DIM);
        if (e->sel_from >= 0 && e->sel_from != TERRAIN_NONE) {
            PaletteEntry pe = { PAL_TERRAIN, e->sel_from };
            editor_draw_palette_icon(a, &pe, x + 46, y + 1, 20);
        }
        if (editor_ui_button(a, x + 70, y, 80, 22, from_name(e->sel_from), false))
            e->sel_from = e->sel_from == TERRAIN_ANY ? TERRAIN_NONE : TERRAIN_ANY; /* click cycles any/none */
        gfx_text(g, x + 158, y + 2, "to", COL_DIM);
        const PaletteEntry *to = &e->palette[e->last_brush];
        editor_draw_palette_icon(a, to, x + 184, y + 1, 20);
        gfx_text(g, x + 210, y + 2, to->kind == PAL_TERRAIN ? TERRAIN_DEFS[to->id].id : "?", COL_TEXT);
        y += 26;
        if (editor_ui_button(a, x, y, 120, 22, "Apply (A)", false)) sel_apply(a, false);
        if (editor_ui_button(a, x + 126, y, 130, 22, "Erase (Del)", false)) sel_apply(a, true);
        y += 30;
    }

    gfx_fill(g, x, y, w, 1, COL_DIM);
    y += 6;
    const Region *r = a->region;
    if (e->hover_x >= 0) {
        int hx = e->hover_x, hy = e->hover_y;
        int b = r->base[hy][hx], c = r->cover[hy][hx], f = r->feature[hy][hx];
        snprintf(buf, sizeof buf, "(%d,%d) %s  base: %s", hx, hy, region_walkable(r, hx, hy) ? "walkable" : "blocked",
                 TERRAIN_DEFS[b].name);
        info_text(g, x, y, buf, COL_TEXT);
        y += FONT_H;
        snprintf(buf, sizeof buf, "cover: %s   feature: %s", terrain_is_cover(c) ? TERRAIN_DEFS[c].name : "-",
                 terrain_is_feature(f) ? TERRAIN_DEFS[f].name : "-");
        info_text(g, x, y, buf, COL_TEXT);
        y += FONT_H;
        if (hx == r->spawn_x && hy == r->spawn_y) { info_text(g, x, y, "Player spawn point", COL_ACCENT); y += FONT_H; }
        int ent = region_entity_at(r, hx, hy);
        if (ent >= 0) {
            const Entity *en = &r->entities[ent];
            snprintf(buf, sizeof buf, "entity: '%c' %s", ENTITY_DEFS[en->type].glyph, ENTITY_DEFS[en->type].id);
            info_text(g, x, y, buf, COL_ACCENT);
            y += FONT_H;
            if (en->props[0]) { /* one line, trimmed to the panel width */
                char pl[256];
                size_t max = (size_t)(w - 20) / FONT_W;
                snprintf(pl, sizeof pl, "%s", en->props);
                if (strlen(pl) > max && max > 3) strcpy(pl + max - 3, "...");
                info_text(g, x + 20, y, pl, COL_DIM);
            }
        }
    } else {
        snprintf(buf, sizeof buf, "Region: %s  [%s]", r->name, r->biome);
        info_text(g, x, y, buf, COL_TEXT);
        y += FONT_H;
        snprintf(buf, sizeof buf, "Entities: %d/%d   Spawn: (%d,%d)", r->n_entities, REGION_MAX_ENTITIES, r->spawn_x, r->spawn_y);
        info_text(g, x, y, buf, COL_DIM);
        y += FONT_H;
        if (!region_passable(r, r->spawn_x, r->spawn_y)) { info_text(g, x, y, "Warning: spawn is on a blocked tile!", COL_WARN); y += FONT_H; }
    }
    return y + FONT_H; /* entity props may wrap onto one more line */
}

static void draw_help(App *a, int above) /* skipped when the info above would run into it */
{
    static const char *lines[] = {
        "Drag paint  Shift+click fill  R-click pick",
        "X eraser R select N noise T tools B/C/F/E",
        ": command  Ctrl+Z undo  Ctrl+S save  P play",
    };
    int y = GFX_H - 50 - (int)ARRAY_LEN(lines) * FONT_H;
    if (above > y) return;
    for (size_t i = 0; i < ARRAY_LEN(lines); i++, y += FONT_H) gfx_text(&a->gfx, PX0, y, lines[i], COL_DIM);
}

void editor_draw(App *a)
{
    Editor *e = &a->editor;
    Gfx *g = &a->gfx;
    MapView v = editor_view(a);
    map_view_draw(g, a->region, &v);

    /* brush footprint preview */
    if (e->hover_x >= 0 && e->palette[e->selected].kind != PAL_SELECT) {
        const PaletteEntry *p = &e->palette[e->selected];
        int r = p->kind == PAL_ENTITY ? 0 : e->brush_radius;
        int x0 = SDL_max(0, e->hover_x - r), y0 = SDL_max(0, e->hover_y - r);
        int x1 = SDL_min(REGION_W - 1, e->hover_x + r), y1 = SDL_min(REGION_H - 1, e->hover_y + r);
        gfx_outline(g, x0 * MAP_PX, y0 * MAP_PX, (x1 - x0 + 1) * MAP_PX, (y1 - y0 + 1) * MAP_PX,
                    p->kind == PAL_ERASER ? COL_WARN : COL_ACCENT);
    }

    if (e->has_sel) {
        int x0, y0, x1, y1;
        sel_rect(e, &x0, &y0, &x1, &y1);
        int sx = x0 * MAP_PX, sy = y0 * MAP_PX, sw = (x1 - x0 + 1) * MAP_PX, sh = (y1 - y0 + 1) * MAP_PX;
        gfx_fill(g, sx, sy, sw, sh, (SDL_Color){ 250, 200, 70, 40 });
        gfx_outline(g, sx, sy, sw, sh, (SDL_Color){ 0, 0, 0, 255 });
        gfx_outline(g, sx + 1, sy + 1, sw - 2, sh - 2, COL_ACCENT);
    }

    gfx_fill(g, PANEL_X, 0, PANEL_W, GFX_H, COL_PANEL);
    char title[160];
    snprintf(title, sizeof title, "LEVEL EDITOR%s  %s", e->dirty ? " *" : "", a->ascii ? "[ASCII]" : "[TILES]");
    gfx_text(g, PX0, 8, title, COL_ACCENT);
    draw_bars(a);
    draw_palette(a);
    tools_draw_overlay(a, MAP_PX);
    if (e->noise_open) {
        editor_noise_draw(a, palette_bottom_for(e) + 6);
    } else if (e->tools_open) {
        tools_draw_panel(a, palette_bottom_for(e) + 6);
    } else {
        SDL_Rect clip = { PANEL_X, 0, PANEL_W, GFX_H - 50 }; /* keep the info clear of the status line */
        SDL_RenderSetClipRect(g->renderer, &clip);
        int bottom = draw_info(a, palette_bottom() + 6);
        SDL_RenderSetClipRect(g->renderer, NULL);
        draw_help(a, bottom);
    }

    /* status / console line */
    int sy = GFX_H - 44;
    gfx_fill(g, PANEL_X, sy - 4, PANEL_W, 48, (SDL_Color){ 20, 14, 20, 255 });
    if (e->console_open) {
        char line[CONSOLE_CAP + 8];
        snprintf(line, sizeof line, ": %s_", e->console);
        size_t n = strlen(line), max = (size_t)(PANEL_W - 28) / FONT_W;
        gfx_text(g, PX0, sy + 8, n > max ? line + (n - max) : line, COL_ACCENT);
    } else {
        gfx_text_wrap(g, PX0, sy, PANEL_W - 28, e->status, e->status_is_error ? COL_WARN : COL_TEXT);
    }
    e->click_pending = false; /* unclaimed clicks are dropped */
}
