#include "doom.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

/*
** Ray-casting through sectors, one screen column at a time.
**
** The ray starts in the player's sector and looks for the edge it leaves
** through. A solid edge ends the column with a wall. An edge shared with
** another sector is a portal: we draw the steps (upper/lower walls) caused
** by the height difference, shrink the visible window [ytop, ybot] and
** carry on into the next sector. Ceilings and floors are filled between the
** window borders and the projected heights of the current sector.
**
** With ray = dir + plane * cam, the ray parameter t is directly the
** perpendicular depth, so there is no fish-eye correction to make.
**
** Every pixel written also stores its depth (zb), used afterwards by the
** see-through walls and the sprites. See-through walls met on the way are
** remembered and drawn once the column is done, farthest first.
*/

#define MAX_PORTALS	128
#define Y_LIMIT		(WIN_H * 8.0)
#define SKY_DEPTH	1e30f

typedef struct	s_mask
{
	double		d;
	double		u;
	int			y0;
	int			y1;
	int			tex;
	double		light;
}				t_mask;

typedef struct	s_col
{
	t_game		*g;
	int			x;
	t_vec2		ray;
	double		ray_angle;
	double		eye_z;
	double		horizon;
	double		proj;
	int			ytop;
	int			ybot;
	t_mask		masks[MAX_MASKS];
	int			nmasks;
}				t_col;

typedef struct	s_hit
{
	int			edge;
	double		t;
	double		u;
	double		len;
	t_vec2		p;
	int			a;
	int			b;
}				t_hit;

int				shade(int color, double s)
{
	int	k;

	if (s >= 1.0)
		return (color & 0xFFFFFF);
	k = (int)(s * 256.0);
	if (k < 0)
		k = 0;
	return (((((color >> 16) & 0xFF) * k >> 8) << 16)
		| ((((color >> 8) & 0xFF) * k >> 8) << 8)
		| (((color & 0xFF) * k) >> 8));
}

double			light_at(const t_sector *s, double dist)
{
	return (s->light / (1.0 + dist * dist * 0.004));
}

static int		tex_sample(const t_game *g, int tex, double u, double v,
					int fallback)
{
	const t_tex	*t;
	int			tx;
	int			ty;

	if (tex < 0)
		return (fallback);
	t = &g->tex[tex];
	u -= floor(u);
	v -= floor(v);
	tx = (int)(u * t->w);
	ty = (int)(v * t->h);
	if (tx >= t->w)
		tx = t->w - 1;
	if (ty >= t->h)
		ty = t->h - 1;
	return (t->px[ty * t->pitch + tx]);
}

static void		put(t_col *c, int y, int color, float depth)
{
	c->g->fb[y * c->g->pitch + c->x] = color;
	c->g->zb[y * WIN_W + c->x] = depth;
}

static int		sky_color(t_col *c, int y)
{
	double	t;
	double	stars;
	int		r;
	int		gr;
	int		b;

	t = (c->horizon - y) / (double)WIN_H;
	if (t < 0)
		t = 0;
	if (t > 1)
		t = 1;
	r = (int)(40 + 10 * (1 - t));
	gr = (int)(60 + 70 * (1 - t));
	b = (int)(110 + 120 * (1 - t));
	stars = sin(c->ray_angle * 211.0)
		* sin((y - c->horizon) * 0.73 + c->ray_angle * 97.0);
	if (t > 0.25 && stars > 0.995)
		return (0xFFFFEE);
	return ((r << 16) | (gr << 8) | b);
}

/*
** Floors and ceilings, possibly sloped. Along the ray, the plane height is
** h(t) = hp + slope_rate * t and the height seen at row y is
** eye + k * t with k = (horizon - y) / proj: they meet at
** t = (hp - eye) / (k - slope_rate). Flat planes give the usual
** t = (h - eye) * proj / (horizon - y).
*/

static void		draw_plane(t_col *c, const t_sector *s, int y0, int y1,
					int ceiling)
{
	double	hp;
	double	rate;
	double	den;
	double	dist;
	t_vec2	w;
	int		y;

	y0 = y0 < c->ytop ? c->ytop : y0;
	y1 = y1 > c->ybot ? c->ybot : y1;
	hp = ceiling ? ceil_at(s, c->g->p.pos) : floor_at(s, c->g->p.pos);
	rate = (ceiling ? s->ceil_slope : s->floor_slope)
		* (s->slope_n.x * c->ray.x + s->slope_n.y * c->ray.y);
	y = y0 - 1;
	while (++y <= y1)
	{
		den = (c->horizon - y) / c->proj - rate;
		dist = fabs(den) > 1e-9 ? (hp - c->eye_z) / den : -1;
		if (ceiling && s->sky)
			put(c, y, sky_color(c, y), SKY_DEPTH);
		else if (!(dist > 0) || dist > 1e4)
			put(c, y, 0, SKY_DEPTH);
		else
		{
			w.x = c->g->p.pos.x + c->ray.x * dist;
			w.y = c->g->p.pos.y + c->ray.y * dist;
			put(c, y, shade(tex_sample(c->g, ceiling ? s->ceil_tex
				: s->floor_tex, w.x, w.y, ceiling ? 0x505050 : 0x303030),
				light_at(s, dist)), (float)dist);
		}
	}
}

/*
** A decal pixel, if (u, height) falls on the decal of this wall side and
** the decal is not transparent there.
*/

static int		decal_pixel(t_col *c, const t_sector *s, const t_side *sd,
					double u, double h)
{
	double	du;
	double	dz;
	int		color;

	if (!sd || sd->decal_tex < 0)
		return (-1);
	du = (u - sd->decal_u) / sd->decal_w;
	if (s->winding < 0)
		du = 1 - du;
	dz = (h - s->floor_h - sd->decal_z) / sd->decal_h;
	if (du < 0 || du >= 1 || dz < 0 || dz >= 1)
		return (-1);
	color = tex_sample(c->g, sd->decal_tex, du, 1 - dz, 0);
	return (TRANSPARENT(color) ? -1 : color);
}

/*
** Walls are textured in world space: one texture tile per world unit,
** horizontally along the edge and vertically from height 0.
*/

static void		draw_wall(t_col *c, const t_sector *s, double ya, double yb,
					double d, double u, const t_side *sd)
{
	int		y;
	int		y1;
	double	h;
	double	l;
	int		color;

	y = (int)ceil(ya);
	y = y < c->ytop ? c->ytop : y;
	y1 = (int)floor(yb);
	y1 = y1 > c->ybot ? c->ybot : y1;
	l = light_at(s, d);
	while (y <= y1)
	{
		h = c->eye_z + (c->horizon - y) * d / c->proj;
		if ((color = decal_pixel(c, s, sd, u, h)) < 0)
			color = tex_sample(c->g, s->wall_tex, u, -h, 0x808080);
		put(c, y, shade(color, l), (float)d);
		y++;
	}
}

static int		find_exit(const t_level *l, const t_sector *s, t_col *c,
					t_hit *hit)
{
	int		e;
	t_vec2	a;
	t_vec2	ed;
	t_vec2	ap;
	double	den;
	double	t;
	double	u;
	int		va;
	int		vb;
	double	tmin;

	tmin = hit->t;
	hit->edge = -1;
	hit->t = INFINITY;
	e = -1;
	while (++e < s->nverts)
	{
		va = s->verts[e];
		vb = s->verts[(e + 1) % s->nverts];
		if ((va == hit->a && vb == hit->b) || (va == hit->b && vb == hit->a))
			continue ;
		a = l->verts[va];
		ed.x = l->verts[vb].x - a.x;
		ed.y = l->verts[vb].y - a.y;
		den = c->ray.x * ed.y - c->ray.y * ed.x;
		if (fabs(den) < 1e-12)
			continue ;
		ap.x = a.x - c->g->p.pos.x;
		ap.y = a.y - c->g->p.pos.y;
		t = (ap.x * ed.y - ap.y * ed.x) / den;
		u = (ap.x * c->ray.y - ap.y * c->ray.x) / den;
		if (u < -1e-9 || u > 1 + 1e-9 || t <= tmin + 1e-9 || t >= hit->t)
			continue ;
		hit->t = t;
		hit->len = sqrt(ed.x * ed.x + ed.y * ed.y);
		hit->u = u * hit->len;
		hit->edge = e;
	}
	if (hit->edge < 0)
		return (0);
	hit->a = s->verts[hit->edge];
	hit->b = s->verts[(hit->edge + 1) % s->nverts];
	hit->p.x = c->g->p.pos.x + c->ray.x * hit->t;
	hit->p.y = c->g->p.pos.y + c->ray.y * hit->t;
	return (1);
}

static double	proj_y(t_col *c, double height, double d)
{
	double	y;

	y = c->horizon - (height - c->eye_z) * c->proj / d;
	if (y < -Y_LIMIT)
		return (-Y_LIMIT);
	return (y > Y_LIMIT ? Y_LIMIT : y);
}

static void		push_mask(t_col *c, const t_sector *s, t_hit *hit,
					double top, double bottom)
{
	t_mask	*m;
	int		tex;

	tex = s->sides[hit->edge].mask_tex;
	if (tex < 0 || c->nmasks == MAX_MASKS)
		return ;
	m = &c->masks[c->nmasks++];
	m->d = hit->t;
	m->u = hit->u;
	m->tex = tex;
	m->light = light_at(s, hit->t);
	m->y0 = (int)ceil(top) > c->ytop ? (int)ceil(top) : c->ytop;
	m->y1 = (int)floor(bottom) < c->ybot ? (int)floor(bottom) : c->ybot;
}

/*
** The part of a door above the doorway: the door texture is stretched over
** the whole door (handle included) and slides up with the door. Above the
** door panel, the usual wall texture.
*/

static void		draw_door(t_col *c, const t_sector *s, int door, t_hit *hit,
					double range[2])
{
	const t_mover	*m;
	const t_sector	*n;
	int				y;
	int				y1;
	double			h;
	double			full;

	m = &c->g->movers[c->g->sector_mover[door]];
	n = &c->g->lvl.sectors[door];
	full = m->active - m->rest > 0.01 ? m->active - m->rest : 0.01;
	y = (int)ceil(range[0]) < c->ytop ? c->ytop : (int)ceil(range[0]);
	y1 = (int)floor(range[1]) > c->ybot ? c->ybot : (int)floor(range[1]);
	while (y <= y1)
	{
		h = c->eye_z + (c->horizon - y) * hit->t / c->proj;
		if (h <= n->ceil_h + full)
			put(c, y, shade(tex_sample(c->g, n->wall_tex, hit->u / hit->len,
				(n->ceil_h + full - h) / full, 0x808080),
				light_at(s, hit->t)), (float)hit->t);
		else
			put(c, y, shade(tex_sample(c->g, s->wall_tex, hit->u, -h, 0x808080),
				light_at(s, hit->t)), (float)hit->t);
		y++;
	}
}

static int		cross_portal(t_col *c, const t_sector *s, int nb, t_hit *hit)
{
	const t_sector	*n;
	double			d;
	double			yc;
	double			yf;
	double			ync;
	double			ynf;

	n = &c->g->lvl.sectors[nb];
	d = hit->t;
	yc = proj_y(c, ceil_at(s, hit->p), d);
	yf = proj_y(c, floor_at(s, hit->p), d);
	ync = proj_y(c, ceil_at(n, hit->p), d);
	ynf = proj_y(c, floor_at(n, hit->p), d);
	if (ync > yc)
	{
		if (s->sky && n->sky)
			draw_plane(c, s, (int)ceil(yc), (int)floor(ync), 1);
		else if (n->type == SECTOR_DOOR && c->g->sector_mover[nb] >= 0
			&& n->wall_tex >= 0
			&& !strncmp(c->g->lvl.tex[n->wall_tex].name, "door", 4))
			draw_door(c, s, nb, hit, (double[2]){yc, ync});
		else
			draw_wall(c, s, yc, ync, d, hit->u, NULL);
	}
	if (ynf < yf)
		draw_wall(c, s, ynf, yf, d, hit->u, NULL);
	yc = yc > ync ? yc : ync;
	yf = yf < ynf ? yf : ynf;
	push_mask(c, s, hit, yc, yf);
	c->ytop = (int)ceil(yc) > c->ytop ? (int)ceil(yc) : c->ytop;
	c->ybot = (int)floor(yf) < c->ybot ? (int)floor(yf) : c->ybot;
	return (c->ytop <= c->ybot);
}

static void		draw_masks(t_col *c)
{
	t_mask	*m;
	int		y;
	double	h;
	int		color;

	while (c->nmasks > 0)
	{
		m = &c->masks[--c->nmasks];
		y = m->y0 - 1;
		while (++y <= m->y1)
		{
			h = c->eye_z + (c->horizon - y) * m->d / c->proj;
			color = tex_sample(c->g, m->tex, m->u, -h, 0);
			if (!TRANSPARENT(color))
				put(c, y, shade(color, m->light), (float)m->d);
		}
	}
}

/*
** The sides of a door (its jambs) would show the door picture: they use
** the door's ceiling texture instead.
*/

static const t_sector	*jamb_or_self(t_game *g, const t_sector *s,
							t_sector *jamb)
{
	if (s->type != SECTOR_DOOR || s->wall_tex < 0
		|| strncmp(g->lvl.tex[s->wall_tex].name, "door", 4))
		return (s);
	*jamb = *s;
	jamb->wall_tex = s->ceil_tex;
	return (jamb);
}

static void		render_column(t_col *c)
{
	const t_level	*l;
	const t_sector	*s;
	t_sector		jamb;
	t_hit			hit;
	int				sec;
	int				i;

	l = &c->g->lvl;
	sec = c->g->p.sector;
	hit.t = 0;
	hit.a = -1;
	hit.b = -1;
	i = -1;
	while (++i < MAX_PORTALS && sec >= 0)
	{
		s = &l->sectors[sec];
		if (!find_exit(l, s, c, &hit))
			break ;
		if (hit.t < 1e-4)
			hit.t = 1e-4;
		draw_plane(c, s, c->ytop,
			(int)ceil(proj_y(c, ceil_at(s, hit.p), hit.t)) - 1, 1);
		draw_plane(c, s, (int)floor(proj_y(c, floor_at(s, hit.p), hit.t)) + 1,
			c->ybot, 0);
		if (s->neighbors[hit.edge] < 0)
		{
			draw_wall(c, jamb_or_self(c->g, s, &jamb), proj_y(c, ceil_at(s,
				hit.p), hit.t), proj_y(c, floor_at(s, hit.p), hit.t), hit.t,
				hit.u, &s->sides[hit.edge]);
			c->ytop = c->ybot + 1;
			break ;
		}
		sec = s->neighbors[hit.edge];
		if (!cross_portal(c, s, sec, &hit))
			break ;
	}
	while (c->ytop <= c->ybot)
		put(c, c->ytop++, 0, SKY_DEPTH);
	draw_masks(c);
}

static void		draw_crosshair(t_game *g)
{
	int	i;

	i = -6;
	while (++i < 6)
	{
		if (i > -2 && i < 2)
			continue ;
		g->fb[(WIN_H / 2) * g->pitch + WIN_W / 2 + i] = 0xFFFFFF;
		g->fb[(WIN_H / 2 + i) * g->pitch + WIN_W / 2] = 0xFFFFFF;
	}
}

void			render(t_game *g)
{
	t_col	c;
	t_vec2	dir;
	t_vec2	plane;
	double	cam;

	dir.x = cos(g->p.angle);
	dir.y = sin(g->p.angle);
	plane.x = -dir.y * FOV_K;
	plane.y = dir.x * FOV_K;
	c.g = g;
	c.eye_z = g->p.eye_z;
	c.horizon = WIN_H / 2.0 + g->p.look;
	c.proj = (WIN_W / 2.0) / FOV_K;
	c.nmasks = 0;
	c.x = -1;
	while (++c.x < WIN_W)
	{
		cam = 2.0 * c.x / WIN_W - 1.0;
		c.ray.x = dir.x + plane.x * cam;
		c.ray.y = dir.y + plane.y * cam;
		c.ray_angle = atan2(c.ray.y, c.ray.x);
		c.ytop = 0;
		c.ybot = WIN_H - 1;
		render_column(&c);
	}
	render_sprites(g);
	draw_crosshair(g);
}
