#include "editor.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define C_BACKGROUND	0x1A1D23
#define C_GRID			0x23272E
#define C_GRID_UNIT		0x2E333C
#define C_AXIS			0x434B57
#define C_WALL			0xDDDDDD
#define C_PORTAL		0xE0A030
#define C_SELECTED		0xFFE066
#define C_FILL			0x3A6EA5
#define C_VERTEX		0x9AA0A8
#define C_HOVER			0x50E070
#define C_DRAFT			0x40D0E0
#define C_START			0xFF5050
#define C_DECAL			0xE070E0
#define C_MASK			0x60E0FF
#define C_WALL_SEL		0xFF40C0

t_vec2		to_screen(const t_ed *e, t_vec2 w)
{
	t_vec2	s;

	s.x = (w.x - e->origin.x) * e->zoom;
	s.y = (w.y - e->origin.y) * e->zoom;
	return (s);
}

t_vec2		to_world(const t_ed *e, int x, int y)
{
	t_vec2	w;

	w.x = e->origin.x + x / e->zoom;
	w.y = e->origin.y + y / e->zoom;
	return (w);
}

void		view_zoom(t_ed *e, double factor, int x, int y)
{
	t_vec2	before;

	before = to_world(e, x, y);
	e->zoom = fmin(ZOOM_MAX, fmax(ZOOM_MIN, e->zoom * factor));
	e->origin.x = before.x - x / e->zoom;
	e->origin.y = before.y - y / e->zoom;
}

void		view_fit(t_ed *e)
{
	t_vec2	lo;
	t_vec2	hi;
	int		i;

	e->zoom = 40;
	e->origin.x = -2;
	e->origin.y = -2;
	if (e->lvl.nverts == 0)
		return ;
	lo = e->lvl.verts[0];
	hi = lo;
	i = 0;
	while (++i < e->lvl.nverts)
	{
		lo.x = fmin(lo.x, e->lvl.verts[i].x);
		lo.y = fmin(lo.y, e->lvl.verts[i].y);
		hi.x = fmax(hi.x, e->lvl.verts[i].x);
		hi.y = fmax(hi.y, e->lvl.verts[i].y);
	}
	e->zoom = fmin((MAP_W - 80) / fmax(hi.x - lo.x, 1),
		(MAP_H - 80) / fmax(hi.y - lo.y, 1));
	e->zoom = fmin(ZOOM_MAX, fmax(ZOOM_MIN, e->zoom));
	e->origin.x = (lo.x + hi.x) / 2 - MAP_W / 2.0 / e->zoom;
	e->origin.y = (lo.y + hi.y) / 2 - MAP_H / 2.0 / e->zoom;
}

static void	draw_grid(t_ed *e)
{
	double	step;
	double	v;
	t_vec2	a;
	t_vec2	b;
	int		color;

	fill_rect(e, 0, 0, MAP_W, MAP_H, C_BACKGROUND);
	step = e->grid;
	while (step * e->zoom < 8)
		step *= 2;
	v = floor(e->origin.x / step) * step;
	while ((a = to_screen(e, (t_vec2){v, 0})).x < MAP_W)
	{
		color = fabs(v) < 1e-9 ? C_AXIS : fabs(v - round(v)) < 1e-9
			? C_GRID_UNIT : C_GRID;
		draw_line(e, (t_vec2){a.x, 0}, (t_vec2){a.x, MAP_H - 1}, color);
		v += step;
	}
	v = floor(e->origin.y / step) * step;
	while ((b = to_screen(e, (t_vec2){0, v})).y < MAP_H)
	{
		color = fabs(v) < 1e-9 ? C_AXIS : fabs(v - round(v)) < 1e-9
			? C_GRID_UNIT : C_GRID;
		draw_line(e, (t_vec2){0, b.y}, (t_vec2){MAP_W - 1, b.y}, color);
		v += step;
	}
}

static void	draw_sectors(t_ed *e)
{
	t_vec2		pts[MAX_DRAFT * 4];
	t_sector	*s;
	int			i;
	int			k;
	int			color;

	if (e->selected >= 0)
	{
		s = &e->lvl.sectors[e->selected];
		k = -1;
		while (++k < s->nverts && k < MAX_DRAFT * 4)
			pts[k] = to_screen(e, e->lvl.verts[s->verts[k]]);
		fill_polygon(e, pts, k, C_FILL);
	}
	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		k = -1;
		while (++k < s->nverts)
		{
			color = s->neighbors[k] >= 0 ? C_PORTAL : C_WALL;
			if (s->sides[k].mask_tex >= 0)
				color = C_MASK;
			else if (s->sides[k].decal_tex >= 0)
				color = C_DECAL;
			if (i == e->selected && e->tool != TOOL_WALLS)
				color = C_SELECTED;
			draw_line(e, to_screen(e, e->lvl.verts[s->verts[k]]),
				to_screen(e, e->lvl.verts[s->verts[(k + 1) % s->nverts]]),
				color);
		}
	}
}

static void	draw_vertices(t_ed *e)
{
	t_sector	*s;
	t_vec2		p;
	int			i;
	int			k;

	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		k = -1;
		while (++k < s->nverts)
		{
			p = to_screen(e, e->lvl.verts[s->verts[k]]);
			if (p.x >= 2 && p.x < MAP_W - 2 && p.y >= 2 && p.y < MAP_H - 2)
				fill_rect(e, (int)p.x - 2, (int)p.y - 2, 5, 5,
					s->verts[k] == e->hover_vertex ? C_HOVER : C_VERTEX);
		}
	}
}

static void	draw_draft_and_cursor(t_ed *e)
{
	t_vec2	c;
	int		i;

	i = -1;
	while (++i < e->ndraft - 1)
		draw_line(e, to_screen(e, e->draft[i]), to_screen(e, e->draft[i + 1]),
			C_DRAFT);
	c = to_screen(e, e->cursor);
	if (e->tool == TOOL_DRAW && e->ndraft > 0)
		draw_line(e, to_screen(e, e->draft[e->ndraft - 1]), c, C_DRAFT);
	i = -1;
	while (++i < e->ndraft)
	{
		c = to_screen(e, e->draft[i]);
		fill_rect(e, (int)c.x - 3, (int)c.y - 3, 7, 7, C_DRAFT);
	}
	c = to_screen(e, e->cursor);
	if (e->mouse_x < MAP_W && e->mouse_y < MAP_H && e->tool != TOOL_SELECT)
	{
		draw_line(e, (t_vec2){c.x - 6, c.y}, (t_vec2){c.x + 6, c.y}, C_HOVER);
		draw_line(e, (t_vec2){c.x, c.y - 6}, (t_vec2){c.x, c.y + 6}, C_HOVER);
	}
}

static void	draw_start(t_ed *e)
{
	t_vec2	p;
	t_vec2	tip;
	t_vec2	l;
	t_vec2	r;
	double	a;

	a = e->lvl.start_angle * M_PI / 180;
	p = to_screen(e, e->lvl.start);
	tip = (t_vec2){p.x + cos(a) * 18, p.y + sin(a) * 18};
	l = (t_vec2){p.x + cos(a + 2.5) * 9, p.y + sin(a + 2.5) * 9};
	r = (t_vec2){p.x + cos(a - 2.5) * 9, p.y + sin(a - 2.5) * 9};
	draw_line(e, l, tip, C_START);
	draw_line(e, r, tip, C_START);
	draw_line(e, l, r, C_START);
	fill_rect(e, (int)p.x - 2, (int)p.y - 2, 5, 5, C_START);
}

static void	draw_selected_wall(t_ed *e)
{
	t_sector	*s;
	t_vec2		a;
	t_vec2		b;
	int			d;

	if (e->tool != TOOL_WALLS || e->wall_sector < 0
		|| e->wall_sector >= e->lvl.nsectors
		|| e->wall_edge >= e->lvl.sectors[e->wall_sector].nverts)
		return ;
	s = &e->lvl.sectors[e->wall_sector];
	a = to_screen(e, e->lvl.verts[s->verts[e->wall_edge]]);
	b = to_screen(e, e->lvl.verts[s->verts[(e->wall_edge + 1) % s->nverts]]);
	d = -2;
	while (++d < 2)
	{
		draw_line(e, (t_vec2){a.x + d, a.y}, (t_vec2){b.x + d, b.y},
			C_WALL_SEL);
		draw_line(e, (t_vec2){a.x, a.y + d}, (t_vec2){b.x, b.y + d},
			C_WALL_SEL);
	}
}

/*
** Short labels on rooms that behave in a special way.
*/

static void	draw_labels(t_ed *e)
{
	static const char	*types[] = {"", "DOOR", "LIFT"};
	char				buf[48];
	t_sector			*s;
	t_vec2				c;
	int					i;
	int					k;

	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		if (!s->type && !s->flags && !s->damage && !s->key)
			continue ;
		snprintf(buf, sizeof(buf), "%s%s%s%s%s", types[s->type],
			s->key == ITEM_KEY_RED ? " red" : s->key == ITEM_KEY_BLUE
			? " blue" : "", s->flags & SF_SECRET ? " SECRET" : "",
			s->flags & SF_EXIT ? " EXIT" : "", s->damage ? " ACID" : "");
		c = (t_vec2){0, 0};
		k = -1;
		while (++k < s->nverts)
		{
			c.x += e->lvl.verts[s->verts[k]].x / s->nverts;
			c.y += e->lvl.verts[s->verts[k]].y / s->nverts;
		}
		c = to_screen(e, c);
		if (c.x > 0 && c.x < MAP_W - 60 && c.y > 10 && c.y < MAP_H)
			add_text_color(e, (int)c.x - (int)strlen(buf) * 3, (int)c.y + 4,
				0xFFB060, buf[0] == ' ' ? buf + 1 : buf);
	}
}

void		draw_map(t_ed *e)
{
	draw_labels(e);
	draw_grid(e);
	draw_sectors(e);
	draw_selected_wall(e);
	draw_vertices(e);
	draw_things(e);
	draw_start(e);
	draw_draft_and_cursor(e);
}
