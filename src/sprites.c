#include "doom.h"
#include <math.h>
#include <stdlib.h>

/*
** Things, plasma bolts and effects are drawn after the walls, farthest
** first, each pixel tested against the depth buffer: walls, steps and
** floors hide them properly, and they show through the holes of
** see-through walls. Bolts and explosions are not shaded (they glow).
*/

#define MAX_VISIBLE	640
#define NEAR_CLIP	0.1

typedef struct	s_vis
{
	double		depth;
	double		side;
	double		bottom;
	double		w;
	double		h;
	int			tex;
	double		light;
}				t_vis;

typedef struct	s_spr
{
	const t_tex	*t;
	double		left;
	double		top;
	double		w;
	double		h;
	double		depth;
	double		light;
}				t_spr;

static int		far_first(const void *a, const void *b)
{
	double	d;

	d = ((const t_vis *)b)->depth - ((const t_vis *)a)->depth;
	return (d < 0 ? -1 : d > 0);
}

/*
** 8-direction sprites: the frame depends on where the player stands
** relative to the way the thing faces.
*/

static int		frame_for(const t_game *g, const t_thing *th,
					const t_spritedef *sp)
{
	double	view;
	int		k;

	if (sp->nframes == 1)
		return (sp->frames[0]);
	view = atan2(g->p.pos.y - th->pos.y, g->p.pos.x - th->pos.x)
		- th->angle * M_PI / 180.0;
	k = (int)floor(view / (M_PI / 4) + 0.5);
	k = ((k % MAX_FRAMES) + MAX_FRAMES) % MAX_FRAMES;
	return (sp->frames[k]);
}

static void		draw_sprite(t_game *g, const t_spr *s)
{
	int		x;
	int		y;
	int		x1;
	int		y1;
	int		color;

	x = s->left < 0 ? 0 : (int)ceil(s->left);
	x1 = (int)fmin(WIN_W - 1, s->left + s->w);
	y1 = (int)fmin(WIN_H - 1, s->top + s->h);
	while (x <= x1)
	{
		y = s->top < 0 ? 0 : (int)ceil(s->top);
		while (y <= y1)
		{
			if (g->zb[y * WIN_W + x] > s->depth)
			{
				color = s->t->px[(int)((y - s->top) / s->h * s->t->h)
					% s->t->h * s->t->pitch
					+ (int)((x - s->left) / s->w * s->t->w) % s->t->w];
				if (!TRANSPARENT(color))
					g->fb[y * g->pitch + x] = shade(color, s->light);
			}
			y++;
		}
		x++;
	}
}

static void		project(t_game *g, const t_vis *v)
{
	t_spr	s;
	double	proj;
	double	sx;

	if (v->tex < 0 || v->tex >= g->lvl.ntex)
		return ;
	proj = (WIN_W / 2.0) / FOV_K;
	sx = WIN_W / 2.0 * (1 + v->side / (v->depth * FOV_K));
	s.t = &g->tex[v->tex];
	s.w = v->w * proj / v->depth;
	s.h = v->h * proj / v->depth;
	s.left = sx - s.w / 2;
	s.top = WIN_H / 2.0 + g->p.look
		- (v->bottom + v->h - g->p.eye_z) * proj / v->depth;
	s.depth = v->depth;
	s.light = v->light;
	if (s.left + s.w >= 0 && s.left < WIN_W && s.w >= 1)
		draw_sprite(g, &s);
}

/*
** Camera-space position; returns 0 if behind the player.
*/

static int		place(t_game *g, t_vis *v, t_vec2 pos)
{
	t_vec2	dir;
	t_vec2	rel;

	dir = (t_vec2){cos(g->p.angle), sin(g->p.angle)};
	rel = (t_vec2){pos.x - g->p.pos.x, pos.y - g->p.pos.y};
	v->depth = rel.x * dir.x + rel.y * dir.y;
	v->side = rel.y * dir.x - rel.x * dir.y;
	return (v->depth > NEAR_CLIP);
}

static int		collect_dynamic(t_game *g, t_vis *vis, int n)
{
	int		i;
	int		frame;

	i = -1;
	while (++i < MAX_PROJ && n < MAX_VISIBLE)
		if (g->proj[i].active && place(g, &vis[n], g->proj[i].pos))
		{
			vis[n].bottom = g->proj[i].z - PROJ_SIZE / 2;
			vis[n].w = PROJ_SIZE;
			vis[n].h = PROJ_SIZE;
			vis[n].tex = g->tex_proj[g->proj[i].from_player ? 0 : 1];
			vis[n++].light = 1;
		}
	i = -1;
	while (++i < MAX_FX && n < MAX_VISIBLE)
		if (g->fx[i].active && place(g, &vis[n], g->fx[i].pos))
		{
			frame = (int)((g->time - g->fx[i].start) / g->fx[i].dur
				* g->fx[i].nframes);
			vis[n].bottom = g->fx[i].z - g->fx[i].size / 2;
			vis[n].w = g->fx[i].size;
			vis[n].h = g->fx[i].size;
			vis[n].tex = g->fx[i].tex < 0 ? -1 : g->fx[i].tex
				+ (frame < g->fx[i].nframes ? frame : g->fx[i].nframes - 1);
			vis[n++].light = 1;
		}
	return (n);
}

void			render_sprites(t_game *g)
{
	t_vis				vis[MAX_VISIBLE];
	const t_thing		*th;
	const t_spritedef	*sp;
	int					n;
	int					i;

	n = 0;
	i = -1;
	while (++i < g->lvl.nthings && n < MAX_VISIBLE)
	{
		th = &g->lvl.things[i];
		if (!g->objs[i].active || !place(g, &vis[n], th->pos))
			continue ;
		sp = &g->lvl.sprites[th->sprite];
		vis[n].bottom = g->objs[i].z;
		vis[n].w = sp->width;
		vis[n].h = sp->height;
		vis[n].tex = frame_for(g, th, sp);
		vis[n++].light = g->objs[i].sector >= 0 ? light_at(&g->lvl.sectors
			[g->objs[i].sector], hypot(th->pos.x - g->p.pos.x, th->pos.y
			- g->p.pos.y)) : 1.0;
	}
	n = collect_dynamic(g, vis, n);
	qsort(vis, n, sizeof(t_vis), far_first);
	i = -1;
	while (++i < n)
		project(g, &vis[i]);
}
