#include "level.h"
#include <stdlib.h>
#include <math.h>

#define SAME_POINT_EPS	1e-6

/*
** Vertices with the same coordinates are merged, so that two sectors
** drawn separately still share their common edges.
*/

static void	merge_duplicate_vertices(t_level *l)
{
	int	s;
	int	i;
	int	j;
	int	v;

	s = -1;
	while (++s < l->nsectors)
	{
		i = -1;
		while (++i < l->sectors[s].nverts)
		{
			v = l->sectors[s].verts[i];
			j = -1;
			while (++j < v)
				if (fabs(l->verts[j].x - l->verts[v].x) < SAME_POINT_EPS
					&& fabs(l->verts[j].y - l->verts[v].y) < SAME_POINT_EPS)
				{
					l->sectors[s].verts[i] = j;
					break ;
				}
		}
	}
}

static int	find_neighbor(t_level *l, int self, int a, int b)
{
	int			s;
	int			e;
	t_sector	*o;
	int			c;
	int			d;

	s = -1;
	while (++s < l->nsectors)
	{
		if (s == self)
			continue ;
		o = &l->sectors[s];
		e = -1;
		while (++e < o->nverts)
		{
			c = o->verts[e];
			d = o->verts[(e + 1) % o->nverts];
			if ((a == c && b == d) || (a == d && b == c))
				return (s);
		}
	}
	return (-1);
}

/*
** Slope basis: the first edge of the sector and the unit normal pointing
** inside (the side of the polygon's interior depends on its winding).
*/

static void	slope_basis(t_level *l, t_sector *s)
{
	t_vec2	a;
	t_vec2	b;
	double	area;
	double	len;
	int		i;

	area = 0;
	i = -1;
	while (++i < s->nverts)
	{
		a = l->verts[s->verts[i]];
		b = l->verts[s->verts[(i + 1) % s->nverts]];
		area += a.x * b.y - b.x * a.y;
	}
	a = l->verts[s->verts[0]];
	b = l->verts[s->verts[1]];
	len = hypot(b.x - a.x, b.y - a.y);
	s->slope_o = a;
	s->winding = area > 0 ? 1 : -1;
	s->slope_n.x = (area > 0 ? -(b.y - a.y) : b.y - a.y) / (len > 0 ? len : 1);
	s->slope_n.y = (area > 0 ? b.x - a.x : -(b.x - a.x)) / (len > 0 ? len : 1);
}

double		floor_at(const t_sector *s, t_vec2 p)
{
	if (s->floor_slope == 0)
		return (s->floor_h);
	return (s->floor_h + s->floor_slope * ((p.x - s->slope_o.x) * s->slope_n.x
		+ (p.y - s->slope_o.y) * s->slope_n.y));
}

double		ceil_at(const t_sector *s, t_vec2 p)
{
	if (s->ceil_slope == 0)
		return (s->ceil_h);
	return (s->ceil_h + s->ceil_slope * ((p.x - s->slope_o.x) * s->slope_n.x
		+ (p.y - s->slope_o.y) * s->slope_n.y));
}

int			sector_has_extras(const t_sector *s)
{
	return (s->floor_slope != 0 || s->ceil_slope != 0 || s->type || s->key
		|| s->tag || s->damage || s->flags || s->alt_h != 0 || s->wait != 0);
}

void		level_link(t_level *l)
{
	int			s;
	int			e;
	t_sector	*sec;

	merge_duplicate_vertices(l);
	s = -1;
	while (++s < l->nsectors)
	{
		sec = &l->sectors[s];
		free(sec->neighbors);
		if (!(sec->neighbors = malloc(sizeof(int) * sec->nverts)))
			exit(1);
		e = -1;
		while (++e < sec->nverts)
			sec->neighbors[e] = find_neighbor(l, s, sec->verts[e],
				sec->verts[(e + 1) % sec->nverts]);
		slope_basis(l, sec);
	}
}

/*
** Even-odd rule: works for non-convex sectors.
*/

int			point_in_sector(const t_level *l, int s, t_vec2 p)
{
	const t_sector	*sec;
	int				i;
	int				inside;
	t_vec2			a;
	t_vec2			b;

	if (s < 0 || s >= l->nsectors)
		return (0);
	sec = &l->sectors[s];
	inside = 0;
	i = -1;
	while (++i < sec->nverts)
	{
		a = l->verts[sec->verts[i]];
		b = l->verts[sec->verts[(i + 1) % sec->nverts]];
		if ((a.y > p.y) != (b.y > p.y)
			&& p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
			inside = !inside;
	}
	return (inside);
}

int			level_find_sector(const t_level *l, t_vec2 p)
{
	int	s;

	s = -1;
	while (++s < l->nsectors)
		if (point_in_sector(l, s, p))
			return (s);
	return (-1);
}
