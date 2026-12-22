#include "editor.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EPS			1e-6
#define PROBE_DIST	1e-3

static int		same_point(t_vec2 a, t_vec2 b)
{
	return (fabs(a.x - b.x) < EPS && fabs(a.y - b.y) < EPS);
}

static int		vertex_used(const t_level *l, int v)
{
	int	s;
	int	k;

	s = -1;
	while (++s < l->nsectors)
	{
		k = -1;
		while (++k < l->sectors[s].nverts)
			if (l->sectors[s].verts[k] == v)
				return (1);
	}
	return (0);
}

int				pick_vertex(t_ed *e, int sx, int sy)
{
	int		v;
	int		best;
	double	best_d;
	double	d;
	t_vec2	p;

	best = -1;
	best_d = SNAP_PX;
	v = -1;
	while (++v < e->lvl.nverts)
	{
		p = to_screen(e, e->lvl.verts[v]);
		d = hypot(p.x - sx, p.y - sy);
		if (d <= best_d && vertex_used(&e->lvl, v) && v != e->drag_vertex)
		{
			best_d = d;
			best = v;
		}
	}
	return (best);
}

/*
** Cursor position: an existing vertex if one is close enough on screen,
** a grid intersection otherwise.
*/

t_vec2			snap(t_ed *e, int sx, int sy)
{
	t_vec2	w;
	int		v;

	if ((v = pick_vertex(e, sx, sy)) >= 0)
		return (e->lvl.verts[v]);
	w = to_world(e, sx, sy);
	w.x = round(w.x / e->grid) * e->grid;
	w.y = round(w.y / e->grid) * e->grid;
	return (w);
}

static double	polygon_area(const t_vec2 *p, int n)
{
	double	a;
	int		i;

	a = 0;
	i = -1;
	while (++i < n)
		a += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
	return (a / 2);
}

static int		sector_points(const t_level *l, int s, t_vec2 *out, int max)
{
	int	k;

	k = -1;
	while (++k < l->sectors[s].nverts && k < max)
		out[k] = l->verts[l->sectors[s].verts[k]];
	return (k);
}

int				pick_sector(t_ed *e, t_vec2 p)
{
	t_vec2	pts[MAX_DRAFT * 4];
	int		s;
	int		best;
	double	area;
	double	best_area;

	best = -1;
	best_area = INFINITY;
	s = -1;
	while (++s < e->lvl.nsectors)
	{
		if (!point_in_sector(&e->lvl, s, p))
			continue ;
		area = fabs(polygon_area(pts, sector_points(&e->lvl, s, pts,
			MAX_DRAFT * 4)));
		if (area < best_area)
		{
			best_area = area;
			best = s;
		}
	}
	return (best);
}

static double	orient(t_vec2 a, t_vec2 b, t_vec2 c)
{
	return ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
}

/*
** Proper crossing only: segments touching at an end point (shared
** vertices) are allowed.
*/

static int		segments_cross(t_vec2 a, t_vec2 b, t_vec2 c, t_vec2 d)
{
	double	o1;
	double	o2;
	double	o3;
	double	o4;

	o1 = orient(a, b, c);
	o2 = orient(a, b, d);
	o3 = orient(c, d, a);
	o4 = orient(c, d, b);
	return (((o1 > EPS && o2 < -EPS) || (o1 < -EPS && o2 > EPS))
		&& ((o3 > EPS && o4 < -EPS) || (o3 < -EPS && o4 > EPS)));
}

static int		crosses_level(t_ed *e, t_vec2 a, t_vec2 b)
{
	t_sector	*s;
	int			i;
	int			k;

	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		k = -1;
		while (++k < s->nverts)
			if (segments_cross(a, b, e->lvl.verts[s->verts[k]],
					e->lvl.verts[s->verts[(k + 1) % s->nverts]]))
				return (1);
	}
	return (0);
}

static int		crosses_draft(t_ed *e, t_vec2 a, t_vec2 b)
{
	int	i;

	i = -1;
	while (++i < e->ndraft - 1)
		if (segments_cross(a, b, e->draft[i], e->draft[i + 1]))
			return (1);
	return (0);
}

int				draft_add(t_ed *e, t_vec2 p)
{
	int	i;

	if (e->ndraft >= 3 && same_point(p, e->draft[0]))
		return (draft_close(e));
	i = -1;
	while (++i < e->ndraft)
		if (same_point(p, e->draft[i]))
			return (message(e, "this corner is already in the room"), -1);
	if (e->ndraft == MAX_DRAFT)
		return (message(e, "too many corners"), -1);
	if (e->ndraft > 0 && (crosses_level(e, e->draft[e->ndraft - 1], p)
			|| crosses_draft(e, e->draft[e->ndraft - 1], p)))
		return (message(e, "this wall would cross another wall"), -1);
	e->draft[e->ndraft++] = p;
	e->msg[0] = '\0';
	return (0);
}

static int		inside_polygon(const t_vec2 *pts, int n, t_vec2 p)
{
	int		i;
	int		in;
	t_vec2	a;
	t_vec2	b;

	in = 0;
	i = -1;
	while (++i < n)
	{
		a = pts[i];
		b = pts[(i + 1) % n];
		if ((a.y > p.y) != (b.y > p.y)
			&& p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
			in = !in;
	}
	return (in);
}

static int		on_outline(const t_vec2 *pts, int n, t_vec2 p)
{
	int		i;
	t_vec2	a;
	t_vec2	b;

	i = -1;
	while (++i < n)
	{
		a = pts[i];
		b = pts[(i + 1) % n];
		if (fabs(orient(a, b, p)) < EPS
			&& p.x >= fmin(a.x, b.x) - EPS && p.x <= fmax(a.x, b.x) + EPS
			&& p.y >= fmin(a.y, b.y) - EPS && p.y <= fmax(a.y, b.y) + EPS)
			return (1);
	}
	return (0);
}

/*
** The new room must not overlap an existing one. Its edges do not cross
** existing edges (checked while drawing), so it is enough to test points
** just inside each new edge, and existing vertices against the new room.
*/

static int		draft_overlaps(t_ed *e)
{
	double	sign;
	t_vec2	m;
	t_vec2	d;
	double	len;
	int		i;

	sign = polygon_area(e->draft, e->ndraft) > 0 ? 1 : -1;
	i = -1;
	while (++i < e->ndraft)
	{
		d.x = e->draft[(i + 1) % e->ndraft].x - e->draft[i].x;
		d.y = e->draft[(i + 1) % e->ndraft].y - e->draft[i].y;
		len = hypot(d.x, d.y);
		m.x = (e->draft[i].x + e->draft[(i + 1) % e->ndraft].x) / 2
			- d.y / len * PROBE_DIST * sign;
		m.y = (e->draft[i].y + e->draft[(i + 1) % e->ndraft].y) / 2
			+ d.x / len * PROBE_DIST * sign;
		if (level_find_sector(&e->lvl, m) >= 0)
			return (1);
	}
	i = -1;
	while (++i < e->lvl.nverts)
		if (vertex_used(&e->lvl, i)
			&& !on_outline(e->draft, e->ndraft, e->lvl.verts[i])
			&& inside_polygon(e->draft, e->ndraft, e->lvl.verts[i]))
			return (1);
	return (0);
}

static int		find_or_add_vertex(t_level *l, t_vec2 p)
{
	int	i;

	i = -1;
	while (++i < l->nverts)
		if (same_point(l->verts[i], p))
			return (i);
	if (!(l->verts = realloc(l->verts, sizeof(t_vec2) * (l->nverts + 1))))
		exit(1);
	l->verts[l->nverts] = p;
	return (l->nverts++);
}

int				draft_close(t_ed *e)
{
	t_sector	*s;
	int			i;

	if (e->ndraft < 3)
		return (message(e, "a room needs at least 3 corners"), -1);
	if (crosses_level(e, e->draft[e->ndraft - 1], e->draft[0])
		|| crosses_draft(e, e->draft[e->ndraft - 1], e->draft[0]))
		return (message(e, "the closing wall would cross another wall"), -1);
	if (fabs(polygon_area(e->draft, e->ndraft)) < EPS)
		return (message(e, "this room is flat"), -1);
	if (draft_overlaps(e))
		return (message(e, "this room overlaps another room"), -1);
	if (!(e->lvl.sectors = realloc(e->lvl.sectors,
			sizeof(t_sector) * (e->lvl.nsectors + 1))))
		exit(1);
	s = &e->lvl.sectors[e->lvl.nsectors];
	memset(s, 0, sizeof(*s));
	s->floor_h = e->props.floor_h;
	s->ceil_h = e->props.ceil_h;
	s->light = e->props.light;
	s->sky = e->props.sky;
	s->floor_tex = e->props.floor_tex;
	s->ceil_tex = e->props.ceil_tex;
	s->wall_tex = e->props.wall_tex;
	s->nverts = e->ndraft;
	if (!(s->verts = malloc(sizeof(int) * e->ndraft)) || sector_add_sides(s))
		exit(1);
	i = -1;
	while (++i < e->ndraft)
		s->verts[i] = find_or_add_vertex(&e->lvl, e->draft[i]);
	e->selected = e->lvl.nsectors++;
	e->ndraft = 0;
	e->dirty = 1;
	level_relink(e);
	message(e, "room created");
	return (0);
}

void			sector_delete(t_ed *e, int s)
{
	if (s < 0 || s >= e->lvl.nsectors)
		return ;
	free(e->lvl.sectors[s].verts);
	free(e->lvl.sectors[s].neighbors);
	free(e->lvl.sectors[s].sides);
	triggers_item_deleted(e, SRC_ENTER, s);
	memmove(&e->lvl.sectors[s], &e->lvl.sectors[s + 1],
		sizeof(t_sector) * (e->lvl.nsectors - s - 1));
	e->lvl.nsectors--;
	e->selected = -1;
	e->wall_sector = -1;
	e->dirty = 1;
	level_relink(e);
}

/*
** Dropping a corner onto another corner of the same room is only allowed
** for its two neighbours (the edge between them collapses).
*/

static int		lands_on_own_corner(t_ed *e, t_sector *s, int v)
{
	int	k;
	int	pos;

	pos = -1;
	k = -1;
	while (++k < s->nverts)
		if (s->verts[k] == v)
			pos = k;
	if (pos < 0)
		return (0);
	k = -1;
	while (++k < s->nverts)
		if (k != pos && k != (pos + 1) % s->nverts
			&& k != (pos + s->nverts - 1) % s->nverts
			&& same_point(e->lvl.verts[s->verts[k]], e->lvl.verts[v]))
			return (1);
	return (0);
}

/*
** After a vertex moved, no edge touching it may cross another edge.
*/

int				vertex_move_valid(t_ed *e, int v)
{
	t_sector	*s;
	int			i;
	int			k;
	int			a;
	int			b;

	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		if (lands_on_own_corner(e, s, v))
			return (0);
		k = -1;
		while (++k < s->nverts)
		{
			a = s->verts[k];
			b = s->verts[(k + 1) % s->nverts];
			if ((a == v || b == v) && crosses_level(e, e->lvl.verts[a],
					e->lvl.verts[b]))
				return (0);
		}
	}
	return (1);
}

/*
** Relink after any geometry change: merges vertices dragged onto each
** other, drops the edges that collapsed, and rooms left with fewer than
** 3 corners.
*/

void			level_relink(t_ed *e)
{
	t_sector	*s;
	int			i;
	int			k;
	int			n;

	level_link(&e->lvl);
	i = -1;
	while (++i < e->lvl.nsectors)
	{
		s = &e->lvl.sectors[i];
		n = 0;
		k = -1;
		while (++k < s->nverts)
			if (s->verts[k] != s->verts[(k + 1) % s->nverts])
			{
				s->sides[n] = s->sides[k];
				s->verts[n++] = s->verts[k];
			}
		if (n == s->nverts)
			continue ;
		s->nverts = n;
		if (n < 3)
		{
			sector_delete(e, i);
			return ;
		}
		level_relink(e);
		return ;
	}
}

/*
** Drops the vertices no sector uses any more (before saving).
*/

void			level_compact(t_level *l)
{
	int	*remap;
	int	i;
	int	k;
	int	n;

	if (!(remap = malloc(sizeof(int) * (l->nverts ? l->nverts : 1))))
		exit(1);
	n = 0;
	i = -1;
	while (++i < l->nverts)
	{
		remap[i] = vertex_used(l, i) ? n : -1;
		if (remap[i] >= 0)
			l->verts[n++] = l->verts[i];
	}
	i = -1;
	while (++i < l->nsectors)
	{
		k = -1;
		while (++k < l->sectors[i].nverts)
			l->sectors[i].verts[k] = remap[l->sectors[i].verts[k]];
	}
	l->nverts = n;
	free(remap);
}

int				sector_add_sides(t_sector *s)
{
	int	i;

	if (!(s->sides = malloc(sizeof(t_side) * s->nverts)))
		return (-1);
	i = -1;
	while (++i < s->nverts)
		side_reset(&s->sides[i]);
	return (0);
}

void			props_from_sector(t_ed *e, int s)
{
	t_sector	*sec;

	if (s < 0)
		return ;
	sec = &e->lvl.sectors[s];
	e->props.floor_h = sec->floor_h;
	e->props.ceil_h = sec->ceil_h;
	e->props.light = sec->light;
	e->props.sky = sec->sky;
	e->props.floor_tex = sec->floor_tex;
	e->props.ceil_tex = sec->ceil_tex;
	e->props.wall_tex = sec->wall_tex;
}
