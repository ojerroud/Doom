#include "doom.h"
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** Title menu (resume, new game, level, difficulty, controls, quit), the
** controls screen and the briefing shown before a mission. The level
** slowly turns behind the menu.
*/

#define LEVEL_DIR	"map"
#define ITEM_Y		230
#define ITEM_H		34
#define ITEM_W		320

enum	e_item_kind
{
	I_RESUME,
	I_NEW,
	I_LEVEL,
	I_DIFFICULTY,
	I_CONTROLS,
	I_QUIT
};

enum	e_screen
{
	SCREEN_MAIN,
	SCREEN_CONTROLS
};

static const char	*g_difficulty[DIFF_COUNT] = {"Easy", "Normal", "Hard"};

static const char	*g_controls[] = {
	"Z Q S D / W A S D   move and strafe",
	"Arrows              move and turn",
	"Mouse               look around (Tab frees the mouse)",
	"Left click          fire",
	"E                   open doors, press buttons, call lifts",
	"Space / C           jump / crouch",
	"Shift               run",
	"F                   fly",
	"P                   pause",
	"Esc                 menu",
	NULL
};

static int	cmp_names(const void *a, const void *b)
{
	return (strcmp(*(char *const *)a, *(char *const *)b));
}

static void	add_level(t_game *g, const char *path)
{
	int	i;

	i = -1;
	while (++i < g->menu.nlevels)
		if (!strcmp(g->menu.levels[i], path))
			return ;
	if (!(g->menu.levels = realloc(g->menu.levels,
			sizeof(char *) * (g->menu.nlevels + 1)))
		|| !(g->menu.levels[g->menu.nlevels] = strdup(path)))
		exit(1);
	g->menu.nlevels++;
}

/*
** Levels: every .dnk file of map/, plus the one given on the command line
** (selected first).
*/

int			menu_init(t_game *g, const char *path)
{
	DIR				*dir;
	struct dirent	*ent;
	char			buf[512];
	size_t			len;
	int				i;

	if ((dir = opendir(LEVEL_DIR)))
	{
		while ((ent = readdir(dir)))
			if ((len = strlen(ent->d_name)) > 4
				&& !strcmp(ent->d_name + len - 4, ".dnk"))
			{
				snprintf(buf, sizeof(buf), "%s/%s", LEVEL_DIR, ent->d_name);
				add_level(g, buf);
			}
		closedir(dir);
	}
	if (g->menu.nlevels)
		qsort(g->menu.levels, g->menu.nlevels, sizeof(char *), cmp_names);
	if (path)
		add_level(g, path);
	i = -1;
	while (path && ++i < g->menu.nlevels)
		if (!strcmp(g->menu.levels[i], path))
			g->menu.level = i;
	return (g->menu.nlevels ? 0 : -1);
}

void		menu_free(t_game *g)
{
	int	i;

	i = -1;
	while (++i < g->menu.nlevels)
		free(g->menu.levels[i]);
	free(g->menu.levels);
	g->menu.levels = NULL;
	g->menu.nlevels = 0;
}

void		menu_open(t_game *g)
{
	if (g->state != STATE_PLAY)
		g->menu.in_game = 0;
	g->state = STATE_MENU;
	g->menu.screen = SCREEN_MAIN;
	g->menu.item = 0;
	g->firing = 0;
	memset(g->keys, 0, sizeof(g->keys));
	if (g->mouse_captured)
		mouse_capture(g, 0);
}

static int	items(t_game *g, int *list)
{
	int	n;
	int	k;

	n = 0;
	if (g->menu.in_game)
		list[n++] = I_RESUME;
	k = I_NEW - 1;
	while (++k <= I_QUIT)
		list[n++] = k;
	return (n);
}

static void	change(t_game *g, int kind, int d)
{
	if (kind == I_DIFFICULTY)
		g->difficulty = (g->difficulty + d + DIFF_COUNT) % DIFF_COUNT;
	else if (kind == I_LEVEL && g->menu.nlevels > 1)
	{
		g->menu.level = (g->menu.level + d + g->menu.nlevels)
			% g->menu.nlevels;
		g->menu.in_game = 0;
		if (game_load(g, g->menu.levels[g->menu.level]) < 0)
			game_quit(g);
		g->state = STATE_MENU;
	}
}

static void	activate(t_game *g, int kind)
{
	if (kind == I_RESUME)
	{
		g->state = STATE_PLAY;
		mouse_capture(g, 1);
	}
	else if (kind == I_NEW)
	{
		if (game_load(g, g->menu.levels[g->menu.level]) < 0)
			game_quit(g);
		g->menu.in_game = 0;
		g->state = STATE_BRIEFING;
	}
	else if (kind == I_LEVEL || kind == I_DIFFICULTY)
		change(g, kind, 1);
	else if (kind == I_CONTROLS)
		g->menu.screen = SCREEN_CONTROLS;
	else if (kind == I_QUIT)
		game_quit(g);
}

int			menu_key(t_game *g, int ks)
{
	int	list[MENU_ITEMS];
	int	n;

	n = items(g, list);
	g->menu.item = g->menu.item >= n ? n - 1 : g->menu.item;
	if (g->state == STATE_BRIEFING)
	{
		if (ks == KS_RETURN || ks == KS_KP_ENTER || ks == KS_SPACE
			|| ks == KS_E)
			game_begin(g);
		else if (ks == KS_ESC)
			menu_open(g);
	}
	else if (g->menu.screen == SCREEN_CONTROLS)
		g->menu.screen = (ks == KS_ESC || ks == KS_RETURN || ks == KS_SPACE
			|| ks == KS_KP_ENTER) ? SCREEN_MAIN : SCREEN_CONTROLS;
	else if (ks == KS_UP || ks == KS_Z || ks == KS_W)
		g->menu.item = (g->menu.item + n - 1) % n;
	else if (ks == KS_DOWN || ks == KS_S)
		g->menu.item = (g->menu.item + 1) % n;
	else if (ks == KS_LEFT || ks == KS_Q || ks == KS_A)
		change(g, list[g->menu.item], -1);
	else if (ks == KS_RIGHT || ks == KS_D)
		change(g, list[g->menu.item], 1);
	else if (ks == KS_RETURN || ks == KS_KP_ENTER || ks == KS_SPACE)
		activate(g, list[g->menu.item]);
	else if (ks == KS_ESC)
		activate(g, g->menu.in_game ? I_RESUME : I_QUIT);
	return (0);
}

static int	item_at(t_game *g, int x, int y)
{
	int	list[MENU_ITEMS];
	int	n;
	int	i;

	n = items(g, list);
	i = (y - ITEM_Y + 6) / ITEM_H;
	if (x < WIN_W / 2 - ITEM_W / 2 || x > WIN_W / 2 + ITEM_W / 2
		|| y < ITEM_Y - 6 || i >= n)
		return (-1);
	return (i);
}

void		menu_hover(t_game *g, int x, int y)
{
	int	i;

	if (g->state == STATE_MENU && g->menu.screen == SCREEN_MAIN
		&& (i = item_at(g, x, y)) >= 0)
		g->menu.item = i;
}

int			menu_mouse(t_game *g, int button, int x, int y)
{
	int	list[MENU_ITEMS];
	int	i;

	if (button != 1)
		return (0);
	if (g->state == STATE_BRIEFING)
		game_begin(g);
	else if (g->menu.screen == SCREEN_CONTROLS)
		g->menu.screen = SCREEN_MAIN;
	else if ((i = item_at(g, x, y)) >= 0)
	{
		items(g, list);
		g->menu.item = i;
		activate(g, list[i]);
	}
	return (0);
}

/*
** Background: the level seen from its start, slowly turning (the
** player's own state is kept aside while drawing).
*/

static void	background(t_game *g, double t)
{
	t_player	saved;
	int			i;

	saved = g->p;
	if (!g->menu.in_game)
	{
		g->p.pos = g->lvl.start;
		g->p.sector = level_find_sector(&g->lvl, g->p.pos);
		g->p.angle = g->lvl.start_angle * M_PI / 180 + t * 0.12;
		g->p.look = 0;
		g->p.eye_z = floor_at(&g->lvl.sectors[g->p.sector], g->p.pos)
			+ PLAYER_H - EYE_BELOW_TOP;
	}
	render(g);
	g->p = saved;
	i = -1;
	while (++i < WIN_H * g->pitch)
		g->fb[i] = (g->fb[i] >> 2) & 0x3F3F3F;
}

static void	draw_title(t_game *g)
{
	const t_tex	*t;
	int			x;
	int			y;
	int			c;

	if (g->tex_title < 0)
		return ;
	t = &g->tex[g->tex_title];
	y = -1;
	while (++y < t->h * 2)
	{
		x = -1;
		while (++x < t->w * 2)
		{
			c = t->px[(y / 2) * t->pitch + x / 2];
			if (!TRANSPARENT(c))
				g->fb[(50 + y) * g->pitch + WIN_W / 2 - t->w + x] = c;
		}
	}
}

static void	text(t_game *g, int x, int y, int color, const char *s)
{
	mlx_string_put(g->mlx, g->win, x, y, color, (char *)s);
}

static void	main_texts(t_game *g)
{
	int		list[MENU_ITEMS];
	char	buf[128];
	int		n;
	int		i;
	char	*name;

	n = items(g, list);
	i = -1;
	while (++i < n)
	{
		name = strrchr(g->menu.levels[g->menu.level], '/');
		name = name ? name + 1 : g->menu.levels[g->menu.level];
		if (list[i] == I_LEVEL)
			snprintf(buf, sizeof(buf), "< Level: %s >", name);
		else if (list[i] == I_DIFFICULTY)
			snprintf(buf, sizeof(buf), "< Difficulty: %s >",
				g_difficulty[g->difficulty]);
		else
			snprintf(buf, sizeof(buf), "%s", (const char *[]){"Resume",
				"New game", "", "", "Controls", "Quit"}[list[i]]);
		text(g, WIN_W / 2 - (int)strlen(buf) * 3, ITEM_Y + i * ITEM_H + 13,
			i == g->menu.item ? 0xFFE080 : 0xDDDDDD, buf);
	}
	text(g, WIN_W / 2 - 162, WIN_H - 30, 0x8890A0,
		"Arrows / mouse to choose - Enter to confirm");
}

static void	screen_texts(t_game *g)
{
	const char	*s;
	int			i;

	if (g->state == STATE_BRIEFING)
	{
		text(g, WIN_W / 2 - 24, 210, 0x8FB8E8, "BRIEFING");
		i = -1;
		while (++i < g->lvl.nstory)
			text(g, WIN_W / 2 - 230, 250 + i * 20, 0xEEEEEE, g->lvl.story[i]);
		if (g->lvl.nstory == 0)
			text(g, WIN_W / 2 - 120, 250, 0xEEEEEE, "Reach the exit alive.");
		text(g, WIN_W / 2 - 132, WIN_H - 60, 0xFFE080,
			"Enter or click to start the mission");
		return ;
	}
	if (g->menu.screen == SCREEN_MAIN)
	{
		main_texts(g);
		return ;
	}
	text(g, WIN_W / 2 - 24, 210, 0x8FB8E8, "CONTROLS");
	i = -1;
	while ((s = g_controls[++i]))
		text(g, WIN_W / 2 - 200, 250 + i * 20, 0xEEEEEE, s);
	text(g, WIN_W / 2 - 66, WIN_H - 60, 0xFFE080, "Esc or click: back");
}

int			menu_frame(t_game *g, double dt)
{
	static double	t;
	int				list[MENU_ITEMS];
	int				y;
	int				x;

	t += dt;
	background(g, t);
	draw_title(g);
	if (g->state == STATE_MENU && g->menu.screen == SCREEN_MAIN)
	{
		items(g, list);
		y = -1;
		while (++y < ITEM_H - 6)
		{
			x = -1;
			while (++x < ITEM_W)
				g->fb[(ITEM_Y + g->menu.item * ITEM_H + y - 6) * g->pitch
					+ WIN_W / 2 - ITEM_W / 2 + x] = 0x203858;
		}
	}
	mlx_put_image_to_window(g->mlx, g->win, g->img, 0, 0);
	screen_texts(g);
	return (0);
}
