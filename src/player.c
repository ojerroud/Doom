#include "doom.h"
#include <math.h>

/*
** Movement is resolved in 2D against the edges of the current sector.
** A solid edge, or a portal the player cannot take (step too high, not
** enough headroom), blocks the move and we slide along it. Heights are
** handled afterwards: gravity, jumps, stepping up and falling down.
*/

#define MAX_SLIDES	3

double		player_height(const t_player *p)
{
	return (p->crouched ? CROUCH_H : PLAYER_H);
}

void		player_init(t_game *g)
{
	t_player	*p;

	p = &g->p;
	p->pos = g->lvl.start;
	p->angle = g->lvl.start_angle * M_PI / 180.0;
	p->look = 0;
	p->sector = level_find_sector(&g->lvl, p->pos);
	p->z = p->sector >= 0 ? floor_at(&g->lvl.sectors[p->sector], p->pos) : 0;
	p->vz = 0;
	p->on_ground = 1;
	p->crouched = 0;
	p->fly = 0;
	p->eye_z = p->z + PLAYER_H - EYE_BELOW_TOP;
}

/*
** Heights are taken where the player would stand (sloped floors).
*/

static int	can_enter(t_game *g, int sector, t_vec2 at)
{
	const t_sector	*n;
	double			floor;
	double			feet;

	if (sector < 0)
		return (0);
	n = &g->lvl.sectors[sector];
	floor = floor_at(n, at);
	if (!g->p.fly && floor - g->p.z > STEP_H)
		return (0);
	feet = g->p.z > floor ? g->p.z : floor;
	return (ceil_at(n, at) - feet >= player_height(&g->p));
}

/*
** First edge of the current sector crossed by the segment p -> p + m.
** Returns the edge index (or -1) and its position along the segment.
*/

static int	first_crossed_edge(const t_game *g, t_vec2 p, t_vec2 m, double *s)
{
	const t_sector	*sec;
	t_vec2			a;
	t_vec2			e;
	double			den;
	double			best;
	double			u;
	double			k;
	int				i;
	int				found;

	sec = &g->lvl.sectors[g->p.sector];
	best = INFINITY;
	found = -1;
	i = -1;
	while (++i < sec->nverts)
	{
		a = g->lvl.verts[sec->verts[i]];
		e.x = g->lvl.verts[sec->verts[(i + 1) % sec->nverts]].x - a.x;
		e.y = g->lvl.verts[sec->verts[(i + 1) % sec->nverts]].y - a.y;
		den = m.x * e.y - m.y * e.x;
		if (fabs(den) < 1e-12)
			continue ;
		k = ((a.x - p.x) * e.y - (a.y - p.y) * e.x) / den;
		u = ((a.x - p.x) * m.y - (a.y - p.y) * m.x) / den;
		if (k < 0 || k > 1 || u < 0 || u > 1 || k >= best)
			continue ;
		best = k;
		found = i;
	}
	*s = best;
	return (found);
}

static t_vec2	edge_dir(const t_game *g, int edge)
{
	const t_sector	*sec;
	t_vec2			a;
	t_vec2			b;
	t_vec2			d;
	double			len;

	sec = &g->lvl.sectors[g->p.sector];
	a = g->lvl.verts[sec->verts[edge]];
	b = g->lvl.verts[sec->verts[(edge + 1) % sec->nverts]];
	d.x = b.x - a.x;
	d.y = b.y - a.y;
	len = sqrt(d.x * d.x + d.y * d.y);
	d.x /= len;
	d.y /= len;
	return (d);
}

static void	try_move(t_game *g, t_vec2 m)
{
	t_vec2	probe;
	t_vec2	d;
	double	len;
	double	s;
	int		edge;
	int		i;
	int		nb;

	i = -1;
	while (++i < MAX_SLIDES && (len = sqrt(m.x * m.x + m.y * m.y)) > 1e-9)
	{
		probe.x = m.x + m.x / len * RADIUS;
		probe.y = m.y + m.y / len * RADIUS;
		if ((edge = first_crossed_edge(g, g->p.pos, probe, &s)) < 0)
		{
			g->p.pos.x += m.x;
			g->p.pos.y += m.y;
			return ;
		}
		nb = g->lvl.sectors[g->p.sector].neighbors[edge];
		if (g->lvl.sectors[g->p.sector].sides[edge].mask_tex < 0
			&& can_enter(g, nb, (t_vec2){g->p.pos.x + m.x, g->p.pos.y + m.y}))
		{
			g->p.pos.x += m.x;
			g->p.pos.y += m.y;
			if (s * (len + RADIUS) <= len)
				g->p.sector = nb;
			return ;
		}
		d = edge_dir(g, edge);
		len = m.x * d.x + m.y * d.y;
		m.x = d.x * len;
		m.y = d.y * len;
	}
}

static void	move_horizontal(t_game *g, double dt)
{
	t_player	*p;
	t_vec2		m;
	t_vec2		dir;
	double		len;
	double		speed;

	p = &g->p;
	dir.x = cos(p->angle);
	dir.y = sin(p->angle);
	m.x = dir.x * (g->keys[K_FORWARD] - g->keys[K_BACK])
		- dir.y * (g->keys[K_STRAFE_R] - g->keys[K_STRAFE_L]);
	m.y = dir.y * (g->keys[K_FORWARD] - g->keys[K_BACK])
		+ dir.x * (g->keys[K_STRAFE_R] - g->keys[K_STRAFE_L]);
	len = sqrt(m.x * m.x + m.y * m.y);
	if (len < 1e-9)
		return ;
	speed = WALK_SPEED;
	if (g->keys[K_RUN])
		speed *= RUN_FACTOR;
	if (p->crouched && !p->fly)
		speed *= CROUCH_FACTOR;
	m.x = m.x / len * speed * dt;
	m.y = m.y / len * speed * dt;
	objects_block(g, &m);
	try_move(g, m);
	if (p->on_ground || p->fly)
		g->bob += dt * (g->keys[K_RUN] ? 13 : 9);
	if (!point_in_sector(&g->lvl, p->sector, p->pos))
		p->sector = level_find_sector(&g->lvl, p->pos);
}

static void	move_vertical(t_game *g, double dt)
{
	t_player		*p;
	const t_sector	*s;

	double			floor;
	double			ceil;
	int				was_on_ground;

	p = &g->p;
	s = &g->lvl.sectors[p->sector];
	floor = floor_at(s, p->pos);
	ceil = ceil_at(s, p->pos);
	was_on_ground = p->on_ground;
	if (p->fly)
	{
		p->vz = 0;
		p->z += (g->keys[K_JUMP] - g->keys[K_CROUCH]) * FLY_SPEED * dt;
	}
	else
	{
		if (p->on_ground && g->keys[K_JUMP])
			p->vz = JUMP_SPEED;
		p->vz -= GRAVITY * dt;
		p->z += p->vz * dt;
	}
	p->on_ground = 0;
	if (was_on_ground && !p->fly && p->vz <= 0 && p->z > floor
		&& p->z - floor <= STEP_H)
		p->z = floor;
	if (p->z <= floor)
	{
		p->z = floor;
		p->vz = 0;
		p->on_ground = 1;
	}
	if (p->z + player_height(p) > ceil)
	{
		p->z = ceil - player_height(p);
		if (p->vz > 0)
			p->vz = 0;
	}
}

static void	update_crouch(t_game *g)
{
	t_player		*p;
	const t_sector	*s;

	p = &g->p;
	s = &g->lvl.sectors[p->sector];
	if (p->fly)
		p->crouched = 0;
	else if (g->keys[K_CROUCH])
		p->crouched = 1;
	else if (ceil_at(s, p->pos) - p->z >= PLAYER_H)
		p->crouched = 0;
}

void		player_update(t_game *g, double dt)
{
	t_player	*p;
	t_vec2		saved;
	double		target;
	double		k;

	p = &g->p;
	p->angle += (g->keys[K_TURN_R] - g->keys[K_TURN_L]) * TURN_SPEED * dt
		+ g->mouse_dx * MOUSE_SENS;
	p->angle = fmod(p->angle, 2 * M_PI);
	p->look -= g->mouse_dy * LOOK_SENS;
	p->look = p->look > LOOK_MAX ? LOOK_MAX : p->look;
	p->look = p->look < -LOOK_MAX ? -LOOK_MAX : p->look;
	g->mouse_dx = 0;
	g->mouse_dy = 0;
	update_crouch(g);
	saved = p->pos;
	move_horizontal(g, dt);
	if (p->sector < 0)
	{
		p->pos = saved;
		p->sector = level_find_sector(&g->lvl, p->pos);
	}
	if (p->sector < 0)
		return ;
	move_vertical(g, dt);
	target = p->z + player_height(p) - EYE_BELOW_TOP;
	k = EYE_SMOOTHING * dt;
	p->eye_z += (target - p->eye_z) * (k > 1 ? 1 : k);
}
