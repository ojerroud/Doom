#include "doom.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/*
** Robots (things of kind "character") stand still until they see the
** player or hear a shot / an explosion nearby. Then they turn to face the
** player and, while they see him, walk closer (keeping some distance) and
** fire.
*/

#define LOS_PERIOD		0.2
#define EYE_HEIGHT		1.6
#define CANNON_HEIGHT	1.1
#define MUZZLE_OFFSET	0.8
#define SPREAD			0.10
#define FIRE_RANGE		18.0
#define FIRE_MIN_CD		1.6
#define FIRE_RAND_CD	1.4

int				ai_init(t_game *g)
{
	int	i;

	free(g->ai);
	if (!(g->ai = calloc(g->lvl.nthings ? g->lvl.nthings : 1, sizeof(t_ai))))
		return (-1);
	g->robots_total = 0;
	g->kills = 0;
	i = -1;
	while (++i < g->lvl.nthings)
	{
		if (!g->objs[i].active || g->lvl.sprites[g->lvl.things[i].sprite].kind
			!= KIND_CHARACTER)
			continue ;
		g->ai[i].state = AI_IDLE;
		g->ai[i].health = ROBOT_HEALTH * difficulty_factor(g, F_ENEMY_HEALTH);
		g->ai[i].cooldown = 1.0;
		g->ai[i].los_timer = (i % 7) * LOS_PERIOD / 7;
		g->robots_total++;
	}
	return (0);
}

void			ai_alert(t_game *g, t_vec2 where, double radius)
{
	int	i;

	i = -1;
	while (++i < g->lvl.nthings)
		if (g->ai && g->ai[i].state == AI_IDLE && hypot(g->lvl.things[i].pos.x
				- where.x, g->lvl.things[i].pos.y - where.y) < radius)
			g->ai[i].state = AI_CHASE;
}

static double	frand(void)
{
	return (rand() / (double)RAND_MAX);
}

static void		fire(t_game *g, int i)
{
	t_thing	*t;
	t_proj	p;
	t_vec2	dir;
	double	dist;
	double	a;

	t = &g->lvl.things[i];
	memset(&p, 0, sizeof(p));
	a = atan2(g->p.pos.y - t->pos.y, g->p.pos.x - t->pos.x)
		+ (frand() - 0.5) * 2 * SPREAD;
	dir = (t_vec2){cos(a), sin(a)};
	p.pos = (t_vec2){t->pos.x + dir.x * MUZZLE_OFFSET,
		t->pos.y + dir.y * MUZZLE_OFFSET};
	p.sector = point_in_sector(&g->lvl, g->objs[i].sector, p.pos)
		? g->objs[i].sector : level_find_sector(&g->lvl, p.pos);
	if (p.sector < 0)
		return ;
	p.z = g->objs[i].z + CANNON_HEIGHT;
	dist = hypot(g->p.pos.x - p.pos.x, g->p.pos.y - p.pos.y);
	p.vel = (t_vec2){dir.x * ENEMY_PROJ_SPEED, dir.y * ENEMY_PROJ_SPEED};
	p.vz = (g->p.z + player_height(&g->p) * 0.6 - p.z) / dist
		* ENEMY_PROJ_SPEED;
	p.damage = ENEMY_DAMAGE * difficulty_factor(g, F_ENEMY_DAMAGE);
	spawn_proj(g, &p);
	audio_play_at(g, SND_ENEMY_SHOOT, t->pos);
}

static void		chase(t_game *g, int i, t_ai *ai, double dt)
{
	t_thing	*t;
	double	dist;
	t_vec2	to;

	t = &g->lvl.things[i];
	to = (t_vec2){g->p.pos.x - t->pos.x, g->p.pos.y - t->pos.y};
	dist = hypot(to.x, to.y);
	t->angle = atan2(to.y, to.x) * 180 / M_PI;
	if ((ai->cooldown -= dt) <= 0 && ai->los && dist < FIRE_RANGE)
	{
		fire(g, i);
		ai->cooldown = (FIRE_MIN_CD + frand() * FIRE_RAND_CD)
			* difficulty_factor(g, F_ENEMY_COOLDOWN);
	}
	if (ai->pain > 0 || !ai->los || dist < ROBOT_KEEP || dist < 1e-6)
		return ;
	thing_move(g, i, (t_vec2){to.x / dist * ROBOT_SPEED * dt,
		to.y / dist * ROBOT_SPEED * dt});
}

void			ai_update(t_game *g, double dt)
{
	t_ai	*ai;
	t_thing	*t;
	int		i;

	i = -1;
	while (++i < g->lvl.nthings)
	{
		ai = &g->ai[i];
		if (ai->state == AI_NONE || ai->state == AI_DEAD
			|| !g->objs[i].active || g->objs[i].sector < 0)
			continue ;
		t = &g->lvl.things[i];
		ai->pain -= dt;
		if ((ai->los_timer -= dt) <= 0)
		{
			ai->los_timer = LOS_PERIOD;
			ai->los = hypot(g->p.pos.x - t->pos.x, g->p.pos.y - t->pos.y)
				< ROBOT_SIGHT * 1.5 && line_of_sight(g, t->pos,
				g->objs[i].z + EYE_HEIGHT, g->objs[i].sector, g->p.pos,
				g->p.eye_z);
		}
		if (ai->state == AI_IDLE && ai->los && hypot(g->p.pos.x - t->pos.x,
				g->p.pos.y - t->pos.y) < ROBOT_SIGHT)
			ai->state = AI_CHASE;
		if (ai->state == AI_CHASE)
			chase(g, i, ai, dt);
	}
}
