#include "doom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double	now(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (ts.tv_sec + ts.tv_nsec / 1e9);
}

static void		game_cleanup(t_game *g)
{
	audio_quit(g);
	if (g->mlx && g->mouse_captured)
		mouse_capture(g, 0);
	textures_free(g);
	world_free(g);
	free(g->zb);
	free(g->objs);
	free(g->ai);
	g->zb = NULL;
	g->objs = NULL;
	g->ai = NULL;
	if (g->img)
		mlx_destroy_image(g->mlx, g->img);
	if (g->win)
		mlx_destroy_window(g->mlx, g->win);
#ifdef __linux__
	if (g->mlx)
		mlx_destroy_display(g->mlx);
#endif
	free(g->mlx);
	g->mlx = NULL;
	level_free(&g->lvl);
	menu_free(g);
}

int				game_quit(t_game *g)
{
	game_cleanup(g);
	exit(0);
	return (0);
}

/*
** While paused, the last image stays on screen, darkened, and is put
** again from time to time (after the window was moved or covered).
** Game time does not advance.
*/

static int		pause_frame(t_game *g)
{
	int	i;

	if (!g->pause_drawn)
	{
		i = -1;
		while (++i < WIN_H * g->pitch)
			g->fb[i] = (g->fb[i] >> 2) & 0x3F3F3F;
		g->pause_drawn = 1;
	}
	mlx_put_image_to_window(g->mlx, g->win, g->img, 0, 0);
	mlx_string_put(g->mlx, g->win, WIN_W / 2 - 18, WIN_H / 2 - 10, 0xFFFFFF,
		"PAUSE");
	mlx_string_put(g->mlx, g->win, WIN_W / 2 - 117, WIN_H / 2 + 14, 0xCCCCCC,
		"P or click to resume - Esc: menu");
	usleep(50000);
	g->last_time = now();
	return (0);
}

static double	tick(t_game *g)
{
	double	t;
	double	dt;

	t = now();
	dt = t - g->last_time;
	if (dt < FRAME_TIME)
	{
		usleep((FRAME_TIME - dt) * 1e6);
		t = now();
		dt = t - g->last_time;
	}
	g->fps = g->fps * 0.9 + (dt > 0 ? 1.0 / dt : 0) * 0.1;
	g->last_time = t;
	return (dt > MAX_DT ? MAX_DT : dt);
}

static int		frame(void *param)
{
	t_game	*g;
	double	dt;

	g = param;
	audio_update(g);
	if (g->paused)
		return (pause_frame(g));
	dt = tick(g);
	if (g->state == STATE_MENU || g->state == STATE_BRIEFING)
		return (menu_frame(g, dt));
	if (g->state == STATE_PLAY)
	{
		g->time += dt;
		player_update(g, dt);
		objects_update(g);
		world_update(g, dt);
		combat_update(g, dt);
		ai_update(g, dt);
	}
	render(g);
	hud_draw(g);
	mlx_put_image_to_window(g->mlx, g->win, g->img, 0, 0);
	hud_text(g);
	return (0);
}

static void		fail(t_game *g, const char *msg)
{
	if (msg)
		fprintf(stderr, "doom-nukem: %s\n", msg);
	game_cleanup(g);
	exit(1);
}

/*
** doom-nukem [level.dnk]: opens on the title menu, with every level of
** map/ to choose from (the one given selected first).
*/

int				main(int ac, char **av)
{
	static t_game	g;
	int				bpp;
	int				size_line;
	int				endian;

	g.difficulty = DIFF_NORMAL;
	if (ac > 2)
	{
		fprintf(stderr, "usage: %s [level.dnk]\n", av[0]);
		return (1);
	}
	if (menu_init(&g, ac == 2 ? av[1] : NULL) < 0)
		fail(&g, "no level found (give a .dnk file or put some in map/)");
	audio_init(&g);
	if (!(g.mlx = mlx_init()))
		fail(&g, "cannot connect to the display");
	g.win = mlx_new_window(g.mlx, WIN_W, WIN_H, "doom-nukem");
	g.img = mlx_new_image(g.mlx, WIN_W, WIN_H);
	if (!g.win || !g.img || !(g.zb = malloc(sizeof(float) * WIN_W * WIN_H)))
		fail(&g, "cannot create the window");
	g.fb = (int *)mlx_get_data_addr(g.img, &bpp, &size_line, &endian);
	g.pitch = size_line / 4;
	if (game_load(&g, g.menu.levels[g.menu.level]) < 0)
		fail(&g, NULL);
	g.state = STATE_MENU;
	input_install(&g);
	g.last_time = now();
	mlx_loop_hook(g.mlx, frame, &g);
	mlx_loop(g.mlx);
	return (0);
}
