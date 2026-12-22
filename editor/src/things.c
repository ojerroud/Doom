#include "editor.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define THING_PX		7
#define EDGE_PICK_PX	8
#define C_THING			0x60C0FF
#define C_PICKUP		0x70E070
#define C_CHARACTER		0xFF7060
#define C_THING_SEL		0xFFE066

static const char	*g_object_prefixes[] = {
	"spr_", "item_", "obj_", "hud_", "decal_", "grate", "mask"
};

int			texture_has_prefix(const t_level *l, int tex, const char *prefix)
{
	return (tex >= 0 && tex < l->ntex
		&& !strncmp(l->tex[tex].name, prefix, strlen(prefix)));
}

/*
** Textures that make sense on floors, ceilings and walls (not sprites,
** HUD pictures, decals or grates).
*/

int			is_surface_texture(const char *name)
{
	size_t	i;

	i = 0;
	while (i < sizeof(g_object_prefixes) / sizeof(g_object_prefixes[0]))
	{
		if (!strncmp(name, g_object_prefixes[i], strlen(g_object_prefixes[i])))
			return (0);
		i++;
	}
	return (1);
}

int			pick_thing(t_ed *e, int sx, int sy)
{
	int		i;
	int		best;
	double	best_d;
	double	d;
	t_vec2	p;

	best = -1;
	best_d = THING_PX + 3;
	i = -1;
	while (++i < e->lvl.nthings)
	{
		p = to_screen(e, e->lvl.things[i].pos);
		d = hypot(p.x - sx, p.y - sy);
		if (d <= best_d)
		{
			best_d = d;
			best = i;
		}
	}
	return (best);
}

void		thing_add(t_ed *e, t_vec2 p)
{
	t_thing	*t;

	if (e->thing_sprite < 0 || e->thing_sprite >= e->lvl.nsprites)
	{
		message(e, "choose a thing in the panel first");
		return ;
	}
	if (level_find_sector(&e->lvl, p) < 0)
	{
		message(e, "things must be placed inside a room");
		return ;
	}
	if (!(e->lvl.things = realloc(e->lvl.things,
			sizeof(t_thing) * (e->lvl.nthings + 1))))
		exit(1);
	t = &e->lvl.things[e->lvl.nthings];
	t->sprite = e->thing_sprite;
	t->pos = p;
	t->angle = 0;
	e->sel_thing = e->lvl.nthings++;
	e->dirty = 1;
}

void		thing_delete(t_ed *e, int i)
{
	if (i < 0 || i >= e->lvl.nthings)
		return ;
	memmove(&e->lvl.things[i], &e->lvl.things[i + 1],
		sizeof(t_thing) * (e->lvl.nthings - i - 1));
	e->lvl.nthings--;
	triggers_item_deleted(e, SRC_PICKUP, i);
	e->sel_thing = -1;
	e->drag_thing = -1;
	e->dirty = 1;
}

void		thing_aim(t_ed *e, int i, t_vec2 target)
{
	t_thing	*t;

	if (i < 0 || i >= e->lvl.nthings)
		return ;
	t = &e->lvl.things[i];
	t->angle = atan2(target.y - t->pos.y, target.x - t->pos.x) * 180 / M_PI;
	e->dirty = 1;
}

static double	seg_dist(t_vec2 p, t_vec2 a, t_vec2 b)
{
	double	dx;
	double	dy;
	double	t;

	dx = b.x - a.x;
	dy = b.y - a.y;
	t = dx * dx + dy * dy;
	t = t > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / t : 0;
	t = fmax(0, fmin(1, t));
	return (hypot(p.x - a.x - t * dx, p.y - a.y - t * dy));
}

/*
** Closest edge on screen. For an edge shared by two rooms, the side
** returned is the one of the room the click is in.
*/

int			pick_edge(t_ed *e, int sx, int sy, int *edge)
{
	t_sector	*s;
	t_vec2		click;
	int			i;
	int			k;
	int			best;
	double		best_d;
	double		d;
	int			inside;

	click = (t_vec2){sx, sy};
	inside = pick_sector(e, to_world(e, sx, sy));
	best = -1;
	best_d = EDGE_PICK_PX;
	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		k = -1;
		while (++k < s->nverts)
		{
			d = seg_dist(click, to_screen(e, e->lvl.verts[s->verts[k]]),
				to_screen(e, e->lvl.verts[s->verts[(k + 1) % s->nverts]]));
			if (d < best_d || (d <= best_d + 1e-9 && i == inside))
			{
				best_d = d;
				best = i;
				*edge = k;
			}
		}
	}
	return (best);
}

/*
** The other side of a portal: same two vertices, in the neighbour room.
*/

t_side		*partner_side(t_ed *e, int sector, int edge)
{
	t_sector	*s;
	t_sector	*n;
	int			a;
	int			b;
	int			k;

	s = &e->lvl.sectors[sector];
	if (s->neighbors[edge] < 0)
		return (NULL);
	n = &e->lvl.sectors[s->neighbors[edge]];
	a = s->verts[edge];
	b = s->verts[(edge + 1) % s->nverts];
	k = -1;
	while (++k < n->nverts)
		if ((n->verts[k] == b && n->verts[(k + 1) % n->nverts] == a)
			|| (n->verts[k] == a && n->verts[(k + 1) % n->nverts] == b))
			return (&n->sides[k]);
	return (NULL);
}

static int	thing_color(t_ed *e, int i)
{
	int	kind;

	if (i == e->sel_thing)
		return (C_THING_SEL);
	kind = e->lvl.sprites[e->lvl.things[i].sprite].kind;
	if (kind == KIND_PICKUP)
		return (C_PICKUP);
	return (kind == KIND_CHARACTER ? C_CHARACTER : C_THING);
}

void		draw_things(t_ed *e)
{
	t_vec2	p;
	t_vec2	tip;
	double	a;
	int		i;
	int		c;

	i = -1;
	while (++i < e->lvl.nthings)
	{
		p = to_screen(e, e->lvl.things[i].pos);
		if (p.x < THING_PX || p.x >= MAP_W - THING_PX || p.y < THING_PX
			|| p.y >= MAP_H - THING_PX)
			continue ;
		c = thing_color(e, i);
		rect_outline(e, (int)p.x - THING_PX / 2 - 1, (int)p.y - THING_PX / 2
			- 1, THING_PX + 2, THING_PX + 2, c);
		fill_rect(e, (int)p.x - 1, (int)p.y - 1, 3, 3, c);
		if (e->lvl.sprites[e->lvl.things[i].sprite].nframes == MAX_FRAMES)
		{
			a = e->lvl.things[i].angle * M_PI / 180;
			tip = (t_vec2){p.x + cos(a) * 12, p.y + sin(a) * 12};
			draw_line(e, p, tip, c);
		}
	}
}

/*
** Inserts vertex v after position pos in sector s (its side copied from
** the split edge), and shifts the buttons on the following edges.
*/

static void	insert_vertex(t_ed *e, int s, int pos, int v)
{
	t_sector	*sec;
	int			i;

	sec = &e->lvl.sectors[s];
	if (!(sec->verts = realloc(sec->verts, sizeof(int) * (sec->nverts + 1)))
		|| !(sec->sides = realloc(sec->sides,
			sizeof(t_side) * (sec->nverts + 1))))
		exit(1);
	memmove(&sec->verts[pos + 2], &sec->verts[pos + 1],
		sizeof(int) * (sec->nverts - pos - 1));
	memmove(&sec->sides[pos + 1], &sec->sides[pos],
		sizeof(t_side) * (sec->nverts - pos));
	sec->verts[pos + 1] = v;
	sec->nverts++;
	i = -1;
	while (++i < e->lvl.ntriggers)
		if (e->lvl.triggers[i].src == SRC_USE && e->lvl.triggers[i].a == s
			&& e->lvl.triggers[i].b > pos)
			e->lvl.triggers[i].b++;
}

/*
** Adds a corner in the middle of a wall, on both rooms if the wall is a
** passage, so that a door or another room can be attached there.
*/

void		edge_split(t_ed *e, int s, int edge)
{
	t_sector	*sec;
	int			a;
	int			b;
	int			n;
	int			k;

	sec = &e->lvl.sectors[s];
	a = sec->verts[edge];
	b = sec->verts[(edge + 1) % sec->nverts];
	n = sec->neighbors[edge];
	if (!(e->lvl.verts = realloc(e->lvl.verts,
			sizeof(t_vec2) * (e->lvl.nverts + 1))))
		exit(1);
	e->lvl.verts[e->lvl.nverts].x = (e->lvl.verts[a].x + e->lvl.verts[b].x) / 2;
	e->lvl.verts[e->lvl.nverts].y = (e->lvl.verts[a].y + e->lvl.verts[b].y) / 2;
	insert_vertex(e, s, edge, e->lvl.nverts);
	k = -1;
	while (n >= 0 && ++k < e->lvl.sectors[n].nverts)
		if ((e->lvl.sectors[n].verts[k] == b && e->lvl.sectors[n].verts[(k + 1)
				% e->lvl.sectors[n].nverts] == a) || (e->lvl.sectors[n].verts[k]
				== a && e->lvl.sectors[n].verts[(k + 1)
				% e->lvl.sectors[n].nverts] == b))
		{
			insert_vertex(e, n, k, e->lvl.nverts);
			break ;
		}
	e->lvl.nverts++;
	e->dirty = 1;
	level_relink(e);
	message(e, "wall split: drag the new corner with Select (E)");
}
