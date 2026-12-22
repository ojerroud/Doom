#include "doom.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** Things rest on the floor of their sector. Obstacles and characters block
** the player in proportion to their size (radius from the sprite width);
** jumping above a low one lets the player pass over it. Pickups are
** collected by walking onto them.
*/

#define BLOCK_RADIUS_K	0.4

static const char	*g_item_names[ITEM_COUNT] = {
	"", "medkit", "ammo box", "red key", "blue key", "data chip"
};

int				objects_init(t_game *g)
{
	int		i;
	t_obj	*o;

	if (!(g->objs = calloc(g->lvl.nthings ? g->lvl.nthings : 1,
			sizeof(t_obj))))
		return (-1);
	i = -1;
	while (++i < g->lvl.nthings)
	{
		o = &g->objs[i];
		o->sector = level_find_sector(&g->lvl, g->lvl.things[i].pos);
		o->active = o->sector >= 0;
		o->z = o->active ? floor_at(&g->lvl.sectors[o->sector],
			g->lvl.things[i].pos) : 0;
	}
	return (0);
}

static int		blocks(const t_game *g, int i)
{
	const t_spritedef	*sp;

	sp = &g->lvl.sprites[g->lvl.things[i].sprite];
	return (g->objs[i].active && (sp->kind == KIND_OBSTACLE
		|| sp->kind == KIND_CHARACTER)
		&& g->p.z < g->objs[i].z + sp->height - 0.05);
}

/*
** Removes from the move the part that would bring the player inside a
** blocking thing: the player slides around it.
*/

void			objects_block(t_game *g, t_vec2 *m)
{
	t_vec2	to;
	t_vec2	n;
	double	dist;
	double	r;
	double	dot;
	int		i;

	i = -1;
	while (++i < g->lvl.nthings)
	{
		if (!blocks(g, i))
			continue ;
		r = RADIUS + g->lvl.sprites[g->lvl.things[i].sprite].width
			* BLOCK_RADIUS_K;
		to.x = g->p.pos.x + m->x - g->lvl.things[i].pos.x;
		to.y = g->p.pos.y + m->y - g->lvl.things[i].pos.y;
		dist = hypot(to.x, to.y);
		if (dist >= r || dist < 1e-9)
			continue ;
		n.x = g->p.pos.x - g->lvl.things[i].pos.x;
		n.y = g->p.pos.y - g->lvl.things[i].pos.y;
		dist = hypot(n.x, n.y);
		if (dist < 1e-9)
			continue ;
		n.x /= dist;
		n.y /= dist;
		dot = m->x * n.x + m->y * n.y;
		if (dot < 0)
		{
			m->x -= n.x * dot;
			m->y -= n.y * dot;
		}
	}
}

static int		take(t_game *g, int item)
{
	char	msg[96];

	if (item == ITEM_MEDKIT && g->health >= HEALTH_MAX)
		return (0);
	if (item == ITEM_AMMO && g->ammo >= AMMO_MAX)
		return (0);
	if (item == ITEM_MEDKIT)
		g->health = g->health + MEDKIT_HEAL > HEALTH_MAX ? HEALTH_MAX
			: g->health + MEDKIT_HEAL;
	else if (item == ITEM_AMMO)
		g->ammo = g->ammo + AMMO_BOX > AMMO_MAX ? AMMO_MAX
			: g->ammo + AMMO_BOX;
	else
		g->inventory[item]++;
	snprintf(msg, sizeof(msg), "Picked up a %s", g_item_names[item]);
	game_message(g, msg);
	audio_play(g, SND_PICKUP, 0.9);
	return (1);
}

void			objects_update(t_game *g)
{
	const t_spritedef	*sp;
	int					i;
	double				dist;

	i = -1;
	while (++i < g->lvl.nthings)
	{
		if (g->objs[i].sector >= 0)
			g->objs[i].z = floor_at(&g->lvl.sectors[g->objs[i].sector],
				g->lvl.things[i].pos);
		sp = &g->lvl.sprites[g->lvl.things[i].sprite];
		if (!g->objs[i].active || sp->kind != KIND_PICKUP
			|| sp->param <= ITEM_NONE || sp->param >= ITEM_COUNT)
			continue ;
		dist = hypot(g->lvl.things[i].pos.x - g->p.pos.x,
			g->lvl.things[i].pos.y - g->p.pos.y);
		if (dist < PICKUP_DIST && fabs(g->objs[i].z - g->p.z) < 1.0
			&& take(g, sp->param))
		{
			g->objs[i].active = 0;
			world_fire(g, SRC_PICKUP, i, -1);
		}
	}
}

void			game_message(t_game *g, const char *text)
{
	int	i;

	i = MSG_COUNT - 1;
	while (--i >= 0)
		g->msgs[i + 1] = g->msgs[i];
	snprintf(g->msgs[0].text, sizeof(g->msgs[0].text), "%s", text);
	g->msgs[0].until = g->time + MSG_TIME;
}
