#include "doom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void			stats_reset(t_game *g)
{
	g->health = HEALTH_MAX;
	g->ammo = START_AMMO;
	g->state = STATE_PLAY;
	g->time = 0;
	g->damage_acc = 0;
	g->flash = 0;
	g->hurt_sound = 0;
	g->firing = 0;
	g->fire_cd = 0;
	g->muzzle = 0;
	g->out_of_ammo_msg = 0;
	memset(g->inventory, 0, sizeof(g->inventory));
	memset(g->msgs, 0, sizeof(g->msgs));
	memset(g->keys, 0, sizeof(g->keys));
	memset(g->proj, 0, sizeof(g->proj));
	memset(g->fx, 0, sizeof(g->fx));
}

static int		find_sprite(const t_level *l, const char *name)
{
	int	i;

	i = -1;
	while (++i < l->nsprites)
		if (!strcmp(l->sprites[i].name, name))
			return (i);
	return (-1);
}

/*
** Pictures the game uses by name. The explosion frames must follow each
** other in the texture list (as the catalog installs them).
*/

static void		lookup_assets(t_game *g)
{
	static const char	*icons[ITEM_COUNT] = {NULL, "item_medkit",
		"item_ammo", "item_key_red", "item_key_blue", "item_chip"};
	const t_level		*l;
	int					i;

	l = &g->lvl;
	g->hud.weapon = level_find_texture(l, "hud_blaster");
	i = -1;
	while (++i < ITEM_COUNT)
		g->hud.icon[i] = icons[i] ? level_find_texture(l, icons[i]) : -1;
	g->tex_proj[0] = level_find_texture(l, "proj_plasma");
	g->tex_proj[1] = level_find_texture(l, "proj_enemy");
	g->tex_spark = level_find_texture(l, "fx_spark");
	g->tex_explosion = level_find_texture(l, "fx_explosion0");
	if (g->tex_explosion >= 0 && (g->tex_explosion + 3 >= l->ntex
			|| strcmp(l->tex[g->tex_explosion + 3].name, "fx_explosion3")))
		g->tex_explosion = -1;
	g->tex_muzzle = level_find_texture(l, "hud_blaster_fire");
	g->tex_title = level_find_texture(l, "hud_title");
	g->sprite_wreck = find_sprite(l, "robot_wreck");
}

static void		unload(t_game *g)
{
	world_free(g);
	free(g->objs);
	free(g->ai);
	g->objs = NULL;
	g->ai = NULL;
	textures_free(g);
	level_free(&g->lvl);
}

/*
** Loads a level and puts everything in its initial state. The mission
** itself starts with game_begin (after the briefing).
*/

int				game_load(t_game *g, const char *path)
{
	char	err[256];

	unload(g);
	if (path != g->path)
		snprintf(g->path, sizeof(g->path), "%s", path);
	err[0] = '\0';
	if (level_load(&g->lvl, g->path, err, sizeof(err)) < 0)
	{
		fprintf(stderr, "doom-nukem: %s\n", err);
		return (-1);
	}
	if (level_find_sector(&g->lvl, g->lvl.start) < 0 || textures_load(g) < 0
		|| objects_init(g) < 0)
	{
		fprintf(stderr, "doom-nukem: %s: invalid level\n", g->path);
		return (-1);
	}
	stats_reset(g);
	lookup_assets(g);
	player_init(g);
	if (ai_init(g) < 0 || world_init(g) < 0)
		return (-1);
	audio_level(g);
	return (0);
}

void			game_begin(t_game *g)
{
	g->state = STATE_PLAY;
	g->menu.in_game = 1;
	world_fire(g, SRC_START, -1, -1);
	if (!g->mouse_captured)
		mouse_capture(g, 1);
}

/*
** Play again after death or victory: same level, no briefing.
*/

int				game_restart(t_game *g)
{
	if (game_load(g, g->path) < 0)
		return (game_quit(g));
	game_begin(g);
	return (0);
}
