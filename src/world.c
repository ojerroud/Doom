#include "doom.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** Everything in the level that moves or reacts: doors and lifts (movers),
** triggers and their delayed actions, the use key, rooms entered (secrets,
** exit), and floors that hurt.
*/

static const char	*g_key_names[ITEM_COUNT] = {
	"", "", "", "red key", "blue key", ""
};

static void		apply_mover(t_game *g, t_mover *m)
{
	t_sector	*s;

	s = &g->lvl.sectors[m->sector];
	if (s->type == SECTOR_DOOR)
		s->ceil_h = m->cur;
	else
		s->floor_h = m->cur;
}

static int		init_movers(t_game *g)
{
	t_sector	*s;
	t_mover		*m;
	int			i;

	if (!(g->sector_mover = malloc(sizeof(int) * g->lvl.nsectors))
		|| !(g->movers = calloc(g->lvl.nsectors, sizeof(t_mover))))
		return (-1);
	i = -1;
	while (++i < g->lvl.nsectors)
	{
		s = &g->lvl.sectors[i];
		g->sector_mover[i] = -1;
		if (s->type == SECTOR_NORMAL)
			continue ;
		g->sector_mover[i] = g->nmovers;
		m = &g->movers[g->nmovers++];
		m->sector = i;
		m->rest = s->type == SECTOR_DOOR ? s->floor_h : s->floor_h;
		m->active = s->type == SECTOR_DOOR ? s->ceil_h : s->alt_h;
		m->cur = m->rest;
		m->state = MV_REST;
		apply_mover(g, m);
	}
	return (0);
}

int				world_init(t_game *g)
{
	int	i;
	int	n;

	g->nmovers = 0;
	g->npending = 0;
	g->secrets_found = 0;
	g->secrets_total = 0;
	n = g->lvl.ntriggers ? g->lvl.ntriggers : 1;
	if (init_movers(g) < 0 || !(g->fired = calloc(n, sizeof(int)))
		|| !(g->next_fire = calloc(n, sizeof(double)))
		|| !(g->visited = calloc(g->lvl.nsectors, sizeof(int))))
		return (-1);
	i = -1;
	while (++i < g->lvl.ntriggers)
		g->next_fire[i] = g->lvl.triggers[i].delay;
	i = -1;
	while (++i < g->lvl.nsectors)
		g->secrets_total += (g->lvl.sectors[i].flags & SF_SECRET) != 0;
	g->prev_sector = -1;
	return (0);
}

void			world_free(t_game *g)
{
	free(g->movers);
	free(g->sector_mover);
	free(g->fired);
	free(g->next_fire);
	free(g->visited);
	g->movers = NULL;
	g->sector_mover = NULL;
	g->fired = NULL;
	g->next_fire = NULL;
	g->visited = NULL;
}

/*
** forced: started by a trigger, so keys and locks do not apply.
*/

static void		mover_activate(t_game *g, t_mover *m, int forced)
{
	t_sector	*s;
	char		msg[96];

	s = &g->lvl.sectors[m->sector];
	if (!forced && (s->flags & SF_LOCKED))
	{
		game_message(g, "It does not open from here");
		return ;
	}
	if (!forced && s->key && !g->inventory[s->key])
	{
		snprintf(msg, sizeof(msg), "You need the %s", g_key_names[s->key]);
		game_message(g, msg);
		return ;
	}
	if (m->state == MV_REST || m->state == MV_RETURNING)
		m->state = MV_GOING;
	else if (m->state == MV_ACTIVE && s->type == SECTOR_DOOR && !forced)
		m->state = MV_RETURNING;
	else
		return ;
	audio_play_at(g, SND_DOOR, g->lvl.verts[s->verts[0]]);
}

static int		player_in_the_way(t_game *g, t_mover *m)
{
	return (g->p.sector == m->sector
		&& g->lvl.sectors[m->sector].type == SECTOR_DOOR
		&& m->cur < g->p.z + player_height(&g->p));
}

static int		move_toward(double *cur, double target, double step)
{
	if (fabs(target - *cur) <= step)
	{
		*cur = target;
		return (1);
	}
	*cur += target > *cur ? step : -step;
	return (0);
}

static void		update_mover(t_game *g, t_mover *m, double dt)
{
	t_sector	*s;
	double		speed;

	s = &g->lvl.sectors[m->sector];
	speed = (s->type == SECTOR_DOOR ? DOOR_SPEED : LIFT_SPEED) * dt;
	if (m->state == MV_GOING && move_toward(&m->cur, m->active, speed))
	{
		m->timer = s->wait > 0 ? s->wait : LIFT_WAIT;
		m->state = s->type == SECTOR_DOOR && s->wait <= 0 ? MV_ACTIVE
			: MV_WAITING;
	}
	else if (m->state == MV_WAITING && (m->timer -= dt) <= 0)
		m->state = MV_RETURNING;
	else if (m->state == MV_RETURNING)
	{
		if (move_toward(&m->cur, m->rest, speed))
			m->state = MV_REST;
		else if (player_in_the_way(g, m))
			m->state = MV_GOING;
	}
	apply_mover(g, m);
}

static void		set_tagged(t_game *g, const t_trigger *t)
{
	t_sector	*s;
	int			i;

	i = -1;
	while (++i < g->lvl.nsectors)
	{
		s = &g->lvl.sectors[i];
		if (s->tag != t->target || t->target == 0)
			continue ;
		if (t->action == ACT_TAG && g->sector_mover[i] >= 0)
			mover_activate(g, &g->movers[g->sector_mover[i]], 1);
		else if (t->action == ACT_LIGHT)
			s->light = fmax(0, fmin(1, t->value));
		else if (t->action == ACT_WALLTEX && t->value >= -1
			&& t->value < g->lvl.ntex)
			s->wall_tex = (int)t->value;
	}
}

static void		run_action(t_game *g, const t_trigger *t)
{
	if (t->action == ACT_MESSAGE)
		game_message(g, t->text);
	else if (t->action == ACT_EXIT && g->state == STATE_PLAY)
	{
		g->state = STATE_WON;
		if (t->text[0])
			game_message(g, t->text);
	}
	else if (t->action == ACT_DAMAGE)
	{
		g->health -= (int)t->value;
		g->flash = DAMAGE_FLASH;
	}
	else
		set_tagged(g, t);
	if (t->action != ACT_MESSAGE && t->action != ACT_EXIT && t->text[0])
		game_message(g, t->text);
}

static void		schedule(t_game *g, int i)
{
	const t_trigger	*t;

	t = &g->lvl.triggers[i];
	if (t->once && g->fired[i])
		return ;
	g->fired[i] = 1;
	if (t->src == SRC_TIMER || t->delay <= 0)
		run_action(g, t);
	else if (g->npending < MAX_PENDING)
	{
		g->pending[g->npending].at = g->time + t->delay;
		g->pending[g->npending++].trigger = i;
	}
}

void			world_fire(t_game *g, int src, int a, int b)
{
	const t_trigger	*t;
	int				i;

	i = -1;
	while (++i < g->lvl.ntriggers)
	{
		t = &g->lvl.triggers[i];
		if (t->src == src && (src == SRC_START || (t->a == a
				&& (src != SRC_USE || t->b == b))))
			schedule(g, i);
	}
}

static void		update_triggers(t_game *g)
{
	int	i;

	i = -1;
	while (++i < g->lvl.ntriggers)
		if (g->lvl.triggers[i].src == SRC_TIMER && g->time >= g->next_fire[i])
		{
			g->next_fire[i] += g->lvl.triggers[i].delay;
			schedule(g, i);
		}
	i = 0;
	while (i < g->npending)
	{
		if (g->time < g->pending[i].at)
		{
			i++;
			continue ;
		}
		run_action(g, &g->lvl.triggers[g->pending[i].trigger]);
		g->pending[i] = g->pending[--g->npending];
	}
}

static void		entered(t_game *g, int sector)
{
	t_sector	*s;
	char		msg[96];

	s = &g->lvl.sectors[sector];
	world_fire(g, SRC_ENTER, sector, -1);
	if ((s->flags & SF_SECRET) && !g->visited[sector])
	{
		audio_play(g, SND_SECRET, 1);
		g->secrets_found++;
		snprintf(msg, sizeof(msg), "Secret area found! (%d/%d)",
			g->secrets_found, g->secrets_total);
		game_message(g, msg);
	}
	g->visited[sector] = 1;
	if ((s->flags & SF_EXIT) && g->state == STATE_PLAY)
		g->state = STATE_WON;
}

void			world_update(t_game *g, double dt)
{
	const t_sector	*s;
	int				i;

	i = -1;
	while (++i < g->nmovers)
		update_mover(g, &g->movers[i], dt);
	update_triggers(g);
	if (g->p.sector >= 0 && g->p.sector != g->prev_sector)
	{
		g->prev_sector = g->p.sector;
		entered(g, g->p.sector);
	}
	g->flash = fmax(0, g->flash - dt);
	s = g->p.sector >= 0 ? &g->lvl.sectors[g->p.sector] : NULL;
	if (s && s->damage > 0 && g->p.on_ground && !g->p.fly)
	{
		g->damage_acc += s->damage * dt;
		while (g->damage_acc >= 1)
		{
			g->health--;
			g->damage_acc -= 1;
			g->flash = DAMAGE_FLASH;
		}
		if (g->time > g->hurt_sound)
		{
			audio_play(g, SND_HURT, 0.6);
			g->hurt_sound = g->time + 0.8;
		}
	}
	if (g->health <= 0 && g->state == STATE_PLAY)
	{
		g->health = 0;
		g->state = STATE_DEAD;
	}
}

/*
** A button decal named ..._off becomes ..._on when pressed.
*/

static void		press_button(t_game *g, t_side *sd)
{
	char	name[TEX_NAME_LEN + 4];
	size_t	len;
	int		on;

	if (sd->decal_tex < 0)
		return ;
	len = strlen(g->lvl.tex[sd->decal_tex].name);
	if (len < 4 || strcmp(g->lvl.tex[sd->decal_tex].name + len - 4, "_off"))
		return ;
	snprintf(name, sizeof(name), "%.*s_on", (int)len - 4,
		g->lvl.tex[sd->decal_tex].name);
	if ((on = level_find_texture(&g->lvl, name)) >= 0)
		sd->decal_tex = on;
}

static int		has_use_trigger(t_game *g, int sector, int edge)
{
	int	i;

	i = -1;
	while (++i < g->lvl.ntriggers)
		if (g->lvl.triggers[i].src == SRC_USE && g->lvl.triggers[i].a == sector
			&& g->lvl.triggers[i].b == edge)
			return (1);
	return (0);
}

/*
** Nearest edge of sector s crossed by the segment p -> p + d, beyond the
** fraction kmin.
*/

static int		crossed_edge(t_game *g, int s, t_vec2 d, double *k)
{
	const t_sector	*sec;
	t_vec2			a;
	t_vec2			e;
	double			den;
	double			kk;
	double			u;
	double			kmin;
	int				i;
	int				best;

	sec = &g->lvl.sectors[s];
	kmin = *k;
	*k = INFINITY;
	best = -1;
	i = -1;
	while (++i < sec->nverts)
	{
		a = g->lvl.verts[sec->verts[i]];
		e.x = g->lvl.verts[sec->verts[(i + 1) % sec->nverts]].x - a.x;
		e.y = g->lvl.verts[sec->verts[(i + 1) % sec->nverts]].y - a.y;
		if (fabs(den = d.x * e.y - d.y * e.x) < 1e-12)
			continue ;
		kk = ((a.x - g->p.pos.x) * e.y - (a.y - g->p.pos.y) * e.x) / den;
		u = ((a.x - g->p.pos.x) * d.y - (a.y - g->p.pos.y) * d.x) / den;
		if (kk > kmin + 1e-9 && kk <= 1 && u >= 0 && u <= 1 && kk < *k)
		{
			*k = kk;
			best = i;
		}
	}
	return (best);
}

void			world_use(t_game *g)
{
	t_vec2	d;
	double	k;
	int		s;
	int		e;
	int		nb;
	int		hops;

	d = (t_vec2){cos(g->p.angle) * USE_DIST, sin(g->p.angle) * USE_DIST};
	s = g->p.sector;
	k = -1e-9;
	hops = -1;
	while (s >= 0 && ++hops < 3 && (e = crossed_edge(g, s, d, &k)) >= 0)
	{
		if (has_use_trigger(g, s, e))
		{
			audio_play(g, SND_BUTTON, 1);
			press_button(g, &g->lvl.sectors[s].sides[e]);
			world_fire(g, SRC_USE, s, e);
			return ;
		}
		nb = g->lvl.sectors[s].neighbors[e];
		if (nb >= 0 && g->sector_mover[nb] >= 0)
		{
			mover_activate(g, &g->movers[g->sector_mover[nb]], 0);
			return ;
		}
		if (nb < 0 || g->lvl.sectors[s].sides[e].mask_tex >= 0)
			return ;
		s = nb;
	}
}
