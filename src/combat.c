#include "doom.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/*
** Plasma bolts fired by the player and the robots. They fly in small steps
** through the sectors and stop on walls, floors, ceilings, step edges,
** obstacles, robots and the player. Barrels explode and hurt everything
** around them (other barrels included).
*/

#define STEP_LEN		0.1
#define EXPLOSION_TIME	0.45
#define SPARK_TIME		0.15
#define OUT_OF_AMMO_MSG	2.0

double			difficulty_factor(const t_game *g, int what)
{
	static const double	f[3][DIFF_COUNT] = {
		{0.5, 1.0, 1.5},
		{1.6, 1.0, 0.7},
		{0.8, 1.0, 1.3}
	};

	return (f[what][g->difficulty]);
}

void			spawn_proj(t_game *g, const t_proj *model)
{
	int	i;

	i = -1;
	while (++i < MAX_PROJ)
		if (!g->proj[i].active)
		{
			g->proj[i] = *model;
			g->proj[i].active = 1;
			return ;
		}
}

void			spawn_fx(t_game *g, t_vec2 pos, double z, int kind)
{
	t_fx	*fx;
	int		i;

	i = -1;
	while (++i < MAX_FX && g->fx[i].active)
		;
	if (i == MAX_FX)
		return ;
	fx = &g->fx[i];
	fx->active = 1;
	fx->pos = pos;
	fx->z = z;
	fx->start = g->time;
	fx->dur = kind == FX_EXPLOSION ? EXPLOSION_TIME : SPARK_TIME;
	fx->tex = kind == FX_EXPLOSION ? g->tex_explosion : g->tex_spark;
	fx->nframes = kind == FX_EXPLOSION ? 4 : 1;
	fx->size = kind == FX_EXPLOSION ? 2.2 : 0.5;
}

void			player_fire(t_game *g)
{
	t_proj	p;
	double	proj;

	if (g->fire_cd > 0)
		return ;
	g->fire_cd = FIRE_DELAY;
	if (g->ammo <= 0)
	{
		audio_play(g, SND_EMPTY, 0.8);
		if (g->time > g->out_of_ammo_msg)
			game_message(g, "Out of ammo!");
		g->out_of_ammo_msg = g->time + OUT_OF_AMMO_MSG;
		return ;
	}
	memset(&p, 0, sizeof(p));
	proj = (WIN_W / 2.0) / FOV_K;
	p.pos = (t_vec2){g->p.pos.x + cos(g->p.angle) * 0.3,
		g->p.pos.y + sin(g->p.angle) * 0.3};
	p.sector = point_in_sector(&g->lvl, g->p.sector, p.pos) ? g->p.sector
		: level_find_sector(&g->lvl, p.pos);
	p.z = g->p.eye_z - 0.2;
	p.vel = (t_vec2){cos(g->p.angle) * PROJ_SPEED, sin(g->p.angle) * PROJ_SPEED};
	p.vz = PROJ_SPEED * g->p.look / proj;
	p.from_player = 1;
	p.damage = PLAYER_DAMAGE;
	if (p.sector < 0)
		return ;
	spawn_proj(g, &p);
	g->ammo--;
	g->muzzle = MUZZLE_TIME;
	audio_play(g, SND_SHOOT, 0.8);
	ai_alert(g, g->p.pos, HEAR_RADIUS);
}

void			damage_player(t_game *g, double amount)
{
	if (g->state != STATE_PLAY || amount <= 0)
		return ;
	g->health -= (int)ceil(amount);
	g->flash = DAMAGE_FLASH;
	audio_play(g, SND_HURT, 1);
	if (g->health <= 0)
	{
		g->health = 0;
		g->state = STATE_DEAD;
	}
}

static void		explode(t_game *g, int thing)
{
	t_vec2	at;
	double	d;
	int		i;

	at = g->lvl.things[thing].pos;
	g->objs[thing].active = 0;
	spawn_fx(g, at, g->objs[thing].z + 0.5, FX_EXPLOSION);
	audio_play_at(g, SND_EXPLOSION, at);
	ai_alert(g, at, HEAR_RADIUS);
	d = hypot(g->p.pos.x - at.x, g->p.pos.y - at.y);
	if (d < BLAST_RADIUS)
		damage_player(g, BLAST_DAMAGE * (1 - d / BLAST_RADIUS));
	i = -1;
	while (++i < g->lvl.nthings)
	{
		if (!g->objs[i].active || i == thing)
			continue ;
		d = hypot(g->lvl.things[i].pos.x - at.x,
			g->lvl.things[i].pos.y - at.y);
		if (d < BLAST_RADIUS)
			damage_thing(g, i, BLAST_DAMAGE * (1 - d / BLAST_RADIUS));
	}
}

/*
** Robots lose health and die (they become a wreck); barrels explode.
*/

void			damage_thing(t_game *g, int i, double amount)
{
	t_ai	*ai;

	if (!g->objs[i].active)
		return ;
	if (!strcmp(g->lvl.sprites[g->lvl.things[i].sprite].name, "barrel"))
	{
		explode(g, i);
		return ;
	}
	ai = &g->ai[i];
	if (ai->state == AI_NONE || ai->state == AI_DEAD)
		return ;
	ai->health -= amount;
	ai->state = AI_CHASE;
	ai->pain = 0.2;
	if (ai->health > 0)
	{
		audio_play_at(g, SND_ROBOT_HURT, g->lvl.things[i].pos);
		return ;
	}
	ai->state = AI_DEAD;
	g->kills++;
	audio_play_at(g, SND_ROBOT_DEATH, g->lvl.things[i].pos);
	spawn_fx(g, g->lvl.things[i].pos, g->objs[i].z + 1.0, FX_EXPLOSION);
	if (g->sprite_wreck >= 0)
		g->lvl.things[i].sprite = g->sprite_wreck;
	else
		g->objs[i].active = 0;
}

/*
** What the bolt hits at its new position: a solid thing, or the player.
*/

static int		hit_something(t_game *g, t_proj *p)
{
	const t_spritedef	*sp;
	int					i;

	i = -1;
	while (++i < g->lvl.nthings)
	{
		sp = &g->lvl.sprites[g->lvl.things[i].sprite];
		if (!g->objs[i].active || (sp->kind != KIND_OBSTACLE
				&& sp->kind != KIND_CHARACTER)
			|| p->z < g->objs[i].z || p->z > g->objs[i].z + sp->height
			|| hypot(p->pos.x - g->lvl.things[i].pos.x, p->pos.y
				- g->lvl.things[i].pos.y) > sp->width * 0.4 + PROJ_SIZE / 2)
			continue ;
		if (!(p->from_player == 0 && sp->kind == KIND_CHARACTER))
			damage_thing(g, i, p->damage);
		return (1);
	}
	if (!p->from_player && p->z >= g->p.z && p->z <= g->p.z
		+ player_height(&g->p) && hypot(p->pos.x - g->p.pos.x,
			p->pos.y - g->p.pos.y) < RADIUS + PROJ_SIZE / 2)
	{
		damage_player(g, p->damage);
		return (1);
	}
	return (0);
}

/*
** One small step: through a portal if the bolt fits in the opening,
** otherwise it hits the wall (or the floor / ceiling).
*/

static int		step(t_game *g, t_proj *p, t_vec2 d, double dz)
{
	const t_sector	*s;
	t_vec2			at;
	double			k;
	double			z;
	int				e;
	int				n;

	s = &g->lvl.sectors[p->sector];
	k = -1e-9;
	if ((e = edge_crossed(&g->lvl, p->sector, p->pos, d, &k)) >= 0)
	{
		at = (t_vec2){p->pos.x + d.x * k, p->pos.y + d.y * k};
		z = p->z + dz * k;
		n = s->neighbors[e];
		if (n < 0 || s->sides[e].mask_tex >= 0
			|| z <= fmax(floor_at(s, at), floor_at(&g->lvl.sectors[n], at))
			|| z >= fmin(ceil_at(s, at), ceil_at(&g->lvl.sectors[n], at)))
		{
			p->pos = (t_vec2){at.x - d.x * 0.05, at.y - d.y * 0.05};
			return (0);
		}
		p->sector = n;
	}
	p->pos = (t_vec2){p->pos.x + d.x, p->pos.y + d.y};
	p->z += dz;
	s = &g->lvl.sectors[p->sector];
	if (p->z > ceil_at(s, p->pos) && s->sky)
		return (-1);
	if (p->z <= floor_at(s, p->pos) || p->z >= ceil_at(s, p->pos))
		return (0);
	return (hit_something(g, p) ? 0 : 1);
}

static void		update_proj(t_game *g, t_proj *p, double dt)
{
	int		n;
	int		i;
	int		r;
	t_vec2	d;

	n = (int)ceil(hypot(p->vel.x, p->vel.y) * dt / STEP_LEN);
	n = n < 1 ? 1 : n;
	d = (t_vec2){p->vel.x * dt / n, p->vel.y * dt / n};
	i = -1;
	while (++i < n)
	{
		if ((r = step(g, p, d, p->vz * dt / n)) == 1)
			continue ;
		p->active = 0;
		if (r == 0)
		{
			spawn_fx(g, p->pos, p->z, FX_SPARK);
			audio_play_at(g, SND_HIT, p->pos);
		}
		return ;
	}
}

void			combat_update(t_game *g, double dt)
{
	int	i;

	g->fire_cd -= dt;
	g->muzzle -= dt;
	if (g->firing && g->state == STATE_PLAY)
		player_fire(g);
	i = -1;
	while (++i < MAX_PROJ)
		if (g->proj[i].active)
			update_proj(g, &g->proj[i], dt);
	i = -1;
	while (++i < MAX_FX)
		if (g->fx[i].active && g->time > g->fx[i].start + g->fx[i].dur)
			g->fx[i].active = 0;
}
