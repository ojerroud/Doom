#include "editor.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define X0			(MAP_W + 16)
#define ROW_H		34
#define TEX_ROW_H	54
#define BTN_H		26
#define C_PANEL		0x262A31
#define C_BUTTON	0x3A3F48
#define C_ACTIVE	0x4A7FB5
#define C_BORDER	0x5A606A
#define C_TITLE		0x8FB8E8
#define MIN_ROOM_H	0.5

static void	button(t_ed *e, int id, int x, int y, int w, const char *label,
				int active)
{
	t_button	*b;

	if (e->nbuttons >= MAX_BUTTONS)
		return ;
	b = &e->buttons[e->nbuttons++];
	b->id = id;
	b->x = x;
	b->y = y;
	b->w = w;
	b->h = BTN_H;
	b->active = active;
	snprintf(b->label, sizeof(b->label), "%s", label);
	fill_rect(e, x, y, w, BTN_H, active ? C_ACTIVE : C_BUTTON);
	rect_outline(e, x, y, w, BTN_H, C_BORDER);
	add_text(e, x + (w - (int)strlen(label) * 6) / 2, y + 17, label);
}

static void	value_row(t_ed *e, int y, const char *label, const char *value,
				int id_down)
{
	add_text_color(e, X0, y + 17, C_TITLE, label);
	add_text(e, X0 + 90, y + 17, value);
	button(e, id_down, X0 + 170, y, 40, "-", 0);
	button(e, id_down + 1, X0 + 220, y, 40, "+", 0);
}

static void	texture_row(t_ed *e, int y, const char *label, int tex, int id_prev)
{
	add_text_color(e, X0, y + 24, C_TITLE, label);
	draw_thumb(e, tex, X0 + 90, y + 4);
	button(e, id_prev, X0 + 170, y + 10, 40, "<", 0);
	button(e, id_prev + 1, X0 + 220, y + 10, 40, ">", 0);
	add_text_color(e, X0 + 90, y + THUMB + 16, 0x9AA0A8,
		tex >= 0 ? e->lvl.tex[tex].name : "plain colour");
}

static void	toggle_row(t_ed *e, int y, const char *label, const char **names,
				const int *ids_on)
{
	int	i;

	add_text_color(e, X0, y + 17, C_TITLE, label);
	i = -1;
	while (names[++i])
		button(e, ids_on[i * 2], X0 + 64 + i * 68, y, 64, names[i],
			ids_on[i * 2 + 1]);
}

/*
** Doors, lifts, keys, tags, slopes, harmful floors, secret / exit rooms.
** Doors: the ceiling height is the open height. Lifts: the floor height
** is the top position, "Low" the bottom one.
*/

static void	behaviour_rows(t_ed *e, t_sector *s, int y)
{
	static const char	*types[] = {"normal", "door", "lift"};
	static const char	*keys[ITEM_COUNT] = {"none", "", "", "red key",
		"blue key", ""};
	char				buf[32];

	add_text_color(e, X0, y + 17, C_TITLE, "Type");
	button(e, B_TYPE, X0 + 170, y, 90, types[s->type], s->type != 0);
	add_text_color(e, X0, y + ROW_H + 17, C_TITLE, "Key");
	button(e, B_KEY, X0 + 170, y + ROW_H, 90, keys[s->key], s->key != 0);
	snprintf(buf, sizeof(buf), "%d", s->tag);
	value_row(e, y + 2 * ROW_H, "Tag", buf, B_TAG_DOWN);
	snprintf(buf, sizeof(buf), "%.2f", s->alt_h);
	value_row(e, y + 3 * ROW_H, s->type == SECTOR_LIFT ? "Lift low"
		: "(lift low)", buf, B_ALT_DOWN);
	snprintf(buf, sizeof(buf), s->wait > 0 ? "%.0f s" : "stays", s->wait);
	value_row(e, y + 4 * ROW_H, "Wait", buf, B_WAIT_DOWN);
	snprintf(buf, sizeof(buf), "%.2f", s->floor_slope);
	value_row(e, y + 5 * ROW_H, "Floor slope", buf, B_FSLOPE_DOWN);
	snprintf(buf, sizeof(buf), "%.2f", s->ceil_slope);
	value_row(e, y + 6 * ROW_H, "Ceil slope", buf, B_CSLOPE_DOWN);
	snprintf(buf, sizeof(buf), "%d /s", s->damage);
	value_row(e, y + 7 * ROW_H, "Damage", buf, B_DAMAGE_DOWN);
	toggle_row(e, y + 8 * ROW_H, "Flags", (const char *[]){"secret", "exit",
		"locked", NULL}, (int[]){B_SECRET, (s->flags & SF_SECRET) != 0, B_EXIT,
		(s->flags & SF_EXIT) != 0, B_LOCKED, (s->flags & SF_LOCKED) != 0});
	snprintf(buf, sizeof(buf), "%d", trigger_tag(e, SRC_ENTER, e->selected, 0));
	value_row(e, y + 9 * ROW_H, "On enter: tag", buf, B_ENTER_DOWN);
}

static void	sector_section(t_ed *e, int y)
{
	t_sector	*s;
	char		buf[64];

	if (e->selected < 0)
	{
		add_text_color(e, X0, y, C_TITLE, "NO ROOM SELECTED");
		add_text(e, X0, y + 20, "Select tool (E): click a room");
		return ;
	}
	s = &e->lvl.sectors[e->selected];
	snprintf(buf, sizeof(buf), "ROOM %d  (%d corners)", e->selected,
		s->nverts);
	add_text_color(e, X0, y, C_TITLE, buf);
	button(e, B_TAB_LOOK, X0, y + 8, 128, "Look", e->room_tab == 0);
	button(e, B_TAB_BEHAVIOUR, X0 + 136, y + 8, 128, "Behaviour",
		e->room_tab == 1);
	y += 42;
	if (e->room_tab == 1)
	{
		behaviour_rows(e, s, y);
		return ;
	}
	snprintf(buf, sizeof(buf), "%.2f", s->floor_h);
	value_row(e, y, "Floor", buf, B_FLOOR_DOWN);
	snprintf(buf, sizeof(buf), "%.2f", s->ceil_h);
	value_row(e, y + ROW_H, "Ceiling", buf, B_CEIL_DOWN);
	snprintf(buf, sizeof(buf), "%.0f %%", s->light * 100);
	value_row(e, y + 2 * ROW_H, "Light", buf, B_LIGHT_DOWN);
	add_text_color(e, X0, y + 3 * ROW_H + 17, C_TITLE, "Sky");
	button(e, B_SKY, X0 + 170, y + 3 * ROW_H, 90, s->sky ? "open sky" : "ceiling",
		s->sky);
	y += 4 * ROW_H + 6;
	texture_row(e, y, "Floor tex", s->floor_tex, B_FTEX_PREV);
	texture_row(e, y + TEX_ROW_H + 12, "Ceiling tex", s->ceil_tex, B_CTEX_PREV);
	texture_row(e, y + 2 * (TEX_ROW_H + 12), "Wall tex", s->wall_tex,
		B_WTEX_PREV);
}

static void	things_section(t_ed *e, int y)
{
	static const char	*kinds[] = {"decoration", "obstacle", "pickup",
		"character"};
	t_spritedef			*sp;
	char				buf[64];
	int					i;
	int					cx;
	int					cy;

	add_text_color(e, X0, y, C_TITLE, "THINGS: pick one, click the map");
	i = -1;
	while (++i < e->lvl.nsprites && B_SPRITE_FIRST + i < 255)
	{
		cx = X0 + (i % 4) * 66;
		cy = y + 10 + (i / 4) * 64;
		sp = &e->lvl.sprites[i];
		if (i == e->thing_sprite)
			fill_rect(e, cx - 3, cy - 3, THUMB + 6, THUMB + 6, C_ACTIVE);
		draw_thumb(e, sp->frames[0], cx, cy);
		add_text_color(e, cx, cy + THUMB + 12, 0x9AA0A8, sp->name);
		if (e->nbuttons < MAX_BUTTONS)
			e->buttons[e->nbuttons++] = (t_button){cx, cy, THUMB, THUMB,
				B_SPRITE_FIRST + i, 0, ""};
	}
	y += 20 + ((e->lvl.nsprites + 3) / 4) * 64;
	if (e->sel_thing < 0)
		return ;
	sp = &e->lvl.sprites[e->lvl.things[e->sel_thing].sprite];
	snprintf(buf, sizeof(buf), "THING %d: %s (%s)", e->sel_thing, sp->name,
		kinds[sp->kind]);
	add_text_color(e, X0, y, C_TITLE, buf);
	if (sp->nframes == MAX_FRAMES)
		add_text(e, X0, y + 18, "Right click: face that way");
	add_text(e, X0, y + 34, "Drag it to move it");
	button(e, B_DELETE_THING, X0, y + 46, 174, "Delete thing (Del)", 0);
}

static void	decal_rows(t_ed *e, int y, t_side *sd)
{
	char	buf[32];

	snprintf(buf, sizeof(buf), "%.2f", sd->decal_u);
	value_row(e, y, "Slide", buf, B_DECAL_LEFT);
	snprintf(buf, sizeof(buf), "%.2f", sd->decal_z);
	value_row(e, y + ROW_H, "Height", buf, B_DECAL_DOWN);
	snprintf(buf, sizeof(buf), "%.2f", sd->decal_w);
	value_row(e, y + 2 * ROW_H, "Size", buf, B_DECAL_SMALLER);
}

static void	walls_section(t_ed *e, int y)
{
	t_sector	*s;
	t_side		*sd;
	char		buf[64];

	if (e->wall_sector < 0 || e->wall_sector >= e->lvl.nsectors
		|| e->wall_edge >= e->lvl.sectors[e->wall_sector].nverts)
	{
		add_text_color(e, X0, y, C_TITLE, "WALLS: click a wall");
		add_text(e, X0, y + 20, "Solid wall: poster");
		add_text(e, X0, y + 36, "Passage: see-through grate");
		return ;
	}
	s = &e->lvl.sectors[e->wall_sector];
	sd = &s->sides[e->wall_edge];
	snprintf(buf, sizeof(buf), "WALL: room %d, edge %d (%s)", e->wall_sector,
		e->wall_edge, s->neighbors[e->wall_edge] >= 0 ? "passage" : "solid");
	add_text_color(e, X0, y, C_TITLE, buf);
	button(e, B_SPLIT, X0, WIN_H - STATUS_H - 196, 264, "Split wall (add a corner)",
		0);
	if (s->neighbors[e->wall_edge] >= 0)
	{
		texture_row(e, y + 14, "See-through", sd->mask_tex, B_MASK_PREV);
		add_text(e, X0, y + 14 + TEX_ROW_H + 26, "Applies to both sides");
		return ;
	}
	texture_row(e, y + 14, "Poster", sd->decal_tex, B_DECAL_PREV);
	snprintf(buf, sizeof(buf), "%d", trigger_tag(e, SRC_USE, e->wall_sector,
		e->wall_edge));
	value_row(e, y + 14 + TEX_ROW_H + 14, "Button: tag", buf, B_BUTTON_DOWN);
	if (sd->decal_tex >= 0)
		decal_rows(e, y + 14 + TEX_ROW_H + 14 + ROW_H, sd);
}

void		draw_panel(t_ed *e)
{
	char	buf[32];
	int		y;

	fill_rect(e, MAP_W, 0, PANEL_W, WIN_H, C_PANEL);
	fill_rect(e, MAP_W, 0, 1, WIN_H, C_BORDER);
	add_text_color(e, X0, 20, C_TITLE, "TOOLS");
	button(e, B_TOOL_DRAW, X0, 30, 84, "Draw (D)", e->tool == TOOL_DRAW);
	button(e, B_TOOL_SELECT, X0 + 90, 30, 84, "Select (E)",
		e->tool == TOOL_SELECT);
	button(e, B_TOOL_START, X0 + 180, 30, 84, "Start (P)",
		e->tool == TOOL_START);
	button(e, B_TOOL_THINGS, X0, 62, 84, "Things (T)", e->tool == TOOL_THINGS);
	button(e, B_TOOL_WALLS, X0 + 90, 62, 84, "Walls (W)", e->tool == TOOL_WALLS);
	snprintf(buf, sizeof(buf), "Grid %g", e->grid);
	button(e, B_GRID, X0 + 180, 62, 84, buf, 0);
	if (e->selected >= 0 && e->tool != TOOL_THINGS && e->tool != TOOL_WALLS)
		button(e, B_DELETE, X0, 94, 174, "Delete room (Del)", 0);
	if (e->tool == TOOL_THINGS)
		things_section(e, 140);
	else if (e->tool == TOOL_WALLS)
		walls_section(e, 140);
	else
		sector_section(e, 140);
	y = WIN_H - STATUS_H - 150;
	button(e, B_SAVE, X0, y, 130, "Save (Ctrl+S)", 0);
	button(e, B_PLAY, X0 + 136, y, 128, "Play (F5)", 0);
	add_text_color(e, X0, y + 50, 0x9AA0A8, "Wheel: zoom   right drag: pan");
	add_text_color(e, X0, y + 66, 0x9AA0A8, "Draw: click corners, click the");
	add_text_color(e, X0, y + 82, 0x9AA0A8, "  first one (or Enter) to close");
	add_text_color(e, X0, y + 98, 0x9AA0A8, "Select: drag a corner to move it");
	add_text_color(e, X0, y + 114, 0x9AA0A8, "Start: click = place, right = aim");
}

void		draw_status(t_ed *e)
{
	static const char	*tools[] = {"DRAW", "SELECT", "START", "THINGS",
		"WALLS"};
	char				buf[400];

	fill_rect(e, 0, MAP_H, MAP_W, STATUS_H, 0x15171B);
	snprintf(buf, sizeof(buf), "%.24s%s  %-6s  x %.2f  y %.2f   %.50s",
		strrchr(e->path, '/') ? strrchr(e->path, '/') + 1 : e->path, e->dirty ? " *" : "", tools[e->tool], e->cursor.x,
		e->cursor.y, e->msg);
	add_text(e, 8, MAP_H + 16, buf);
}

static void	change_height(t_ed *e, t_sector *s, int ceiling, double d)
{
	double	*h;

	h = ceiling ? &s->ceil_h : &s->floor_h;
	*h += d;
	if (s->ceil_h - s->floor_h < MIN_ROOM_H)
	{
		*h -= d;
		message(e, "a room must be at least 0.5 tall");
	}
}

/*
** Next texture of the right family: surfaces for rooms, a name prefix for
** posters and grates; -1 (none / plain colour) is part of the cycle.
*/

static int	tex_fits(t_ed *e, int tex, const char *prefix)
{
	if (tex < 0)
		return (1);
	if (prefix)
		return (texture_has_prefix(&e->lvl, tex, prefix));
	return (is_surface_texture(e->lvl.tex[tex].name));
}

static void	cycle_tex_family(t_ed *e, int *tex, int d, const char *prefix)
{
	int	guard;

	guard = e->lvl.ntex + 2;
	while (guard-- > 0)
	{
		*tex += d;
		if (*tex < -1)
			*tex = e->lvl.ntex - 1;
		if (*tex >= e->lvl.ntex)
			*tex = -1;
		if (tex_fits(e, *tex, prefix))
			return ;
	}
}

static void	cycle_tex(t_ed *e, int *tex, int d)
{
	cycle_tex_family(e, tex, d, NULL);
}

static void	decal_defaults(t_ed *e, t_side *sd, double len, double height)
{
	t_tex	*t;

	t = &e->tex[sd->decal_tex];
	sd->decal_w = fmin(1.2, len * 0.8);
	sd->decal_h = sd->decal_w * t->h / t->w;
	sd->decal_u = (len - sd->decal_w) / 2;
	sd->decal_z = fmax(0, fmin(0.9, height - sd->decal_h));
}

static void	wall_action(t_ed *e, int id)
{
	t_sector	*s;
	t_side		*sd;
	t_side		*other;
	t_vec2		a;
	t_vec2		b;

	if (e->wall_sector < 0 || e->wall_sector >= e->lvl.nsectors
		|| e->wall_edge >= e->lvl.sectors[e->wall_sector].nverts)
		return ;
	s = &e->lvl.sectors[e->wall_sector];
	sd = &s->sides[e->wall_edge];
	a = e->lvl.verts[s->verts[e->wall_edge]];
	b = e->lvl.verts[s->verts[(e->wall_edge + 1) % s->nverts]];
	if (id == B_MASK_PREV || id == B_MASK_NEXT)
	{
		cycle_tex_family(e, &sd->mask_tex, id == B_MASK_NEXT ? 1 : -1, "grate");
		if ((other = partner_side(e, e->wall_sector, e->wall_edge)))
			other->mask_tex = sd->mask_tex;
	}
	else if (id == B_DECAL_PREV || id == B_DECAL_NEXT)
	{
		cycle_tex_family(e, &sd->decal_tex, id == B_DECAL_NEXT ? 1 : -1,
			"decal_");
		if (sd->decal_tex >= 0)
			decal_defaults(e, sd, hypot(b.x - a.x, b.y - a.y),
				s->ceil_h - s->floor_h);
	}
	else if (id == B_DECAL_LEFT || id == B_DECAL_RIGHT)
		sd->decal_u += id == B_DECAL_RIGHT ? HEIGHT_STEP : -HEIGHT_STEP;
	else if (id == B_DECAL_DOWN || id == B_DECAL_UP)
		sd->decal_z += id == B_DECAL_UP ? HEIGHT_STEP : -HEIGHT_STEP;
	else if (id == B_DECAL_SMALLER || id == B_DECAL_BIGGER)
	{
		sd->decal_w *= id == B_DECAL_BIGGER ? 1.15 : 1 / 1.15;
		sd->decal_h *= id == B_DECAL_BIGGER ? 1.15 : 1 / 1.15;
	}
	e->dirty = 1;
}

static void	set_type(t_ed *e, t_sector *s)
{
	int	door;

	s->type = (s->type + 1) % SECTOR_TYPE_COUNT;
	door = level_find_texture(&e->lvl, "door_metal");
	if (s->type == SECTOR_DOOR && door >= 0 && !texture_has_prefix(&e->lvl,
			s->wall_tex, "door"))
		s->wall_tex = door;
	if (s->type == SECTOR_DOOR && s->wait == 0)
		s->wait = 4;
	if (s->type == SECTOR_LIFT && s->alt_h >= s->floor_h)
		s->alt_h = s->floor_h - 1;
}

static void	behaviour_action(t_ed *e, t_sector *s, int id)
{
	if (id == B_TYPE)
		set_type(e, s);
	else if (id == B_KEY)
		s->key = s->key == ITEM_NONE ? ITEM_KEY_RED
			: s->key == ITEM_KEY_RED ? ITEM_KEY_BLUE : ITEM_NONE;
	else if (id == B_TAG_DOWN || id == B_TAG_UP)
		s->tag = s->tag + (id == B_TAG_UP ? 1 : -1) < 0 ? 0
			: s->tag + (id == B_TAG_UP ? 1 : -1);
	else if (id == B_ALT_DOWN || id == B_ALT_UP)
		s->alt_h += id == B_ALT_UP ? HEIGHT_STEP : -HEIGHT_STEP;
	else if (id == B_WAIT_DOWN || id == B_WAIT_UP)
		s->wait = fmax(0, s->wait + (id == B_WAIT_UP ? 1 : -1));
	else if (id == B_FSLOPE_DOWN || id == B_FSLOPE_UP)
		s->floor_slope += id == B_FSLOPE_UP ? 0.05 : -0.05;
	else if (id == B_CSLOPE_DOWN || id == B_CSLOPE_UP)
		s->ceil_slope += id == B_CSLOPE_UP ? 0.05 : -0.05;
	else if (id == B_DAMAGE_DOWN || id == B_DAMAGE_UP)
		s->damage = s->damage + (id == B_DAMAGE_UP ? 5 : -5) < 0 ? 0
			: s->damage + (id == B_DAMAGE_UP ? 5 : -5);
	else if (id == B_SECRET || id == B_EXIT || id == B_LOCKED)
		s->flags ^= id == B_SECRET ? SF_SECRET : id == B_EXIT ? SF_EXIT
			: SF_LOCKED;
	else if (id == B_ENTER_DOWN || id == B_ENTER_UP)
		set_trigger_tag(e, SRC_ENTER, e->selected, 0, trigger_tag(e,
			SRC_ENTER, e->selected, 0) + (id == B_ENTER_UP ? 1 : -1));
	s->floor_slope = round(s->floor_slope * 100) / 100;
	s->ceil_slope = round(s->ceil_slope * 100) / 100;
	e->dirty = 1;
}

static void	button_action(t_ed *e, int id)
{
	t_side	*sd;
	int		tag;
	int		off;

	if (e->wall_sector < 0 || e->wall_sector >= e->lvl.nsectors)
		return ;
	tag = trigger_tag(e, SRC_USE, e->wall_sector, e->wall_edge)
		+ (id == B_BUTTON_UP ? 1 : -1);
	set_trigger_tag(e, SRC_USE, e->wall_sector, e->wall_edge, tag);
	sd = &e->lvl.sectors[e->wall_sector].sides[e->wall_edge];
	off = level_find_texture(&e->lvl, "decal_button_off");
	if (tag > 0 && sd->decal_tex < 0 && off >= 0)
	{
		sd->decal_tex = off;
		sd->decal_w = 0.5;
		sd->decal_h = 0.5;
		sd->decal_z = 1.0;
		sd->decal_u = 0.25;
	}
}

static void	sector_action(t_ed *e, int id)
{
	t_sector	*s;

	if (e->selected < 0)
		return ;
	s = &e->lvl.sectors[e->selected];
	if (id == B_FLOOR_DOWN || id == B_FLOOR_UP)
		change_height(e, s, 0, id == B_FLOOR_UP ? HEIGHT_STEP : -HEIGHT_STEP);
	else if (id == B_CEIL_DOWN || id == B_CEIL_UP)
		change_height(e, s, 1, id == B_CEIL_UP ? HEIGHT_STEP : -HEIGHT_STEP);
	else if (id == B_LIGHT_DOWN || id == B_LIGHT_UP)
		s->light = fmin(1, fmax(LIGHT_STEP, s->light
			+ (id == B_LIGHT_UP ? LIGHT_STEP : -LIGHT_STEP)));
	else if (id == B_SKY)
		s->sky = !s->sky;
	else if (id == B_FTEX_PREV || id == B_FTEX_NEXT)
		cycle_tex(e, &s->floor_tex, id == B_FTEX_NEXT ? 1 : -1);
	else if (id == B_CTEX_PREV || id == B_CTEX_NEXT)
		cycle_tex(e, &s->ceil_tex, id == B_CTEX_NEXT ? 1 : -1);
	else if (id == B_WTEX_PREV || id == B_WTEX_NEXT)
		cycle_tex(e, &s->wall_tex, id == B_WTEX_NEXT ? 1 : -1);
	else if (id == B_DELETE)
	{
		sector_delete(e, e->selected);
		message(e, "room deleted");
		return ;
	}
	e->dirty = 1;
	props_from_sector(e, e->selected);
}

void		panel_click(t_ed *e, int x, int y)
{
	t_button	*b;
	int			i;

	i = -1;
	while (++i < e->nbuttons)
	{
		b = &e->buttons[i];
		if (x < b->x || x >= b->x + b->w || y < b->y || y >= b->y + b->h)
			continue ;
		if (b->id <= B_WTEX_NEXT || b->id == B_DELETE)
			sector_action(e, b->id);
		else if (b->id >= B_TOOL_DRAW && b->id <= B_TOOL_WALLS)
		{
			e->tool = b->id - B_TOOL_DRAW;
			e->ndraft = 0;
		}
		else if (b->id >= B_DECAL_PREV && b->id <= B_MASK_NEXT)
			wall_action(e, b->id);
		else if (b->id == B_DELETE_THING)
			thing_delete(e, e->sel_thing);
		else if (b->id == B_TAB_LOOK || b->id == B_TAB_BEHAVIOUR)
			e->room_tab = b->id == B_TAB_BEHAVIOUR;
		else if (b->id >= B_TYPE && b->id <= B_ENTER_UP && e->selected >= 0)
			behaviour_action(e, &e->lvl.sectors[e->selected], b->id);
		else if (b->id == B_BUTTON_DOWN || b->id == B_BUTTON_UP)
			button_action(e, b->id);
		else if (b->id == B_SPLIT && e->wall_sector >= 0)
			edge_split(e, e->wall_sector, e->wall_edge);
		else if (b->id >= B_SPRITE_FIRST)
			e->thing_sprite = b->id - B_SPRITE_FIRST;
		else if (b->id == B_GRID)
			e->grid = e->grid <= 0.25 ? 1.0 : e->grid / 2;
		else if (b->id == B_SAVE)
			editor_save(e);
		else if (b->id == B_PLAY)
			editor_play(e);
		e->redraw = 1;
		return ;
	}
}
