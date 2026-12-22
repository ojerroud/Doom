#include "doom.h"
#include <math.h>

/*
** Geometry shared by projectiles and robots: which edge a segment leaves
** a sector through, whether two points see each other, and moving a thing
** around the level.
*/

#define MAX_HOPS		64
#define THING_RADIUS_K	0.4

/*
** Nearest edge of sector crossed by segment a -> a + d, at a fraction
** in (*k, 1]. On return *k is that fraction.
*/

int			edge_crossed(const t_level *l, int sector, t_vec2 a, t_vec2 d,
				double *k)
{
	const t_sector	*s;
	t_vec2			p;
	t_vec2			e;
	double			den;
	double			kk;
	double			u;
	double			kmin;
	int				i;
	int				best;

	s = &l->sectors[sector];
	kmin = *k;
	*k = INFINITY;
	best = -1;
	i = -1;
	while (++i < s->nverts)
	{
		p = l->verts[s->verts[i]];
		e.x = l->verts[s->verts[(i + 1) % s->nverts]].x - p.x;
		e.y = l->verts[s->verts[(i + 1) % s->nverts]].y - p.y;
		if (fabs(den = d.x * e.y - d.y * e.x) < 1e-12)
			continue ;
		kk = ((p.x - a.x) * e.y - (p.y - a.y) * e.x) / den;
		u = ((p.x - a.x) * d.y - (p.y - a.y) * d.x) / den;
		if (kk > kmin + 1e-9 && kk <= 1 && u >= 0 && u <= 1 && kk < *k)
		{
			*k = kk;
			best = i;
		}
	}
	return (best);
}

/*
** Walks from sector to sector along a -> b; at each portal, the height of
** the line there must fit in the opening. Walls and see-through walls
** block the view.
*/

int			line_of_sight(t_game *g, t_vec2 a, double za, int sector, t_vec2 b,
				double zb)
{
	const t_sector	*s;
	const t_sector	*n;
	t_vec2			d;
	t_vec2			at;
	double			k;
	double			z;
	int				e;
	int				hops;

	d = (t_vec2){b.x - a.x, b.y - a.y};
	k = -1e-9;
	hops = -1;
	while (sector >= 0 && ++hops < MAX_HOPS)
	{
		s = &g->lvl.sectors[sector];
		if ((e = edge_crossed(&g->lvl, sector, a, d, &k)) < 0)
			return (1);
		if (s->neighbors[e] < 0 || s->sides[e].mask_tex >= 0)
			return (0);
		n = &g->lvl.sectors[s->neighbors[e]];
		at = (t_vec2){a.x + d.x * k, a.y + d.y * k};
		z = za + (zb - za) * k;
		if (z <= fmax(floor_at(s, at), floor_at(n, at))
			|| z >= fmin(ceil_at(s, at), ceil_at(n, at)))
			return (0);
		sector = s->neighbors[e];
	}
	return (0);
}

static int	passable(t_game *g, int sector, int edge, t_vec2 at, double z,
				double height)
{
	const t_sector	*s;
	const t_sector	*n;
	double			floor;

	s = &g->lvl.sectors[sector];
	if (s->neighbors[edge] < 0 || s->sides[edge].mask_tex >= 0)
		return (0);
	n = &g->lvl.sectors[s->neighbors[edge]];
	floor = floor_at(n, at);
	return (floor - z <= STEP_H && ceil_at(n, at) - fmax(floor, z) >= height);
}

static int	commit(t_game *g, int i, t_vec2 m, int sector)
{
	t_thing	*t;
	t_vec2	to;

	t = &g->lvl.things[i];
	to = (t_vec2){t->pos.x + m.x, t->pos.y + m.y};
	if (!point_in_sector(&g->lvl, sector, to)
		&& (sector = level_find_sector(&g->lvl, to)) < 0)
		return (0);
	t->pos = to;
	g->objs[i].sector = sector;
	return (1);
}

/*
** Moves a thing (robots) by m: blocked by walls, too high steps, low
** ceilings and the player; slides once along a wall.
*/

int			thing_move(t_game *g, int i, t_vec2 m)
{
	t_thing		*t;
	t_obj		*o;
	t_vec2		probe;
	double		len;
	double		r;
	double		k;
	int			e;
	int			tries;
	t_vec2		ed;
	const t_sector	*s;

	t = &g->lvl.things[i];
	o = &g->objs[i];
	r = g->lvl.sprites[t->sprite].width * THING_RADIUS_K;
	tries = -1;
	while (++tries < 2 && (len = hypot(m.x, m.y)) > 1e-9)
	{
		if (hypot(t->pos.x + m.x - g->p.pos.x, t->pos.y + m.y - g->p.pos.y)
			< r + RADIUS)
			return (0);
		probe = (t_vec2){m.x + m.x / len * r, m.y + m.y / len * r};
		k = -1e-9;
		if ((e = edge_crossed(&g->lvl, o->sector, t->pos, probe, &k)) < 0
			|| passable(g, o->sector, e, (t_vec2){t->pos.x + m.x,
				t->pos.y + m.y}, o->z, g->lvl.sprites[t->sprite].height))
		{
			return (commit(g, i, m, e >= 0 && k * (len + r) <= len
				? g->lvl.sectors[o->sector].neighbors[e] : o->sector));
		}
		s = &g->lvl.sectors[o->sector];
		ed.x = g->lvl.verts[s->verts[(e + 1) % s->nverts]].x
			- g->lvl.verts[s->verts[e]].x;
		ed.y = g->lvl.verts[s->verts[(e + 1) % s->nverts]].y
			- g->lvl.verts[s->verts[e]].y;
		len = (m.x * ed.x + m.y * ed.y) / (ed.x * ed.x + ed.y * ed.y);
		m = (t_vec2){ed.x * len, ed.y * len};
	}
	return (0);
}
