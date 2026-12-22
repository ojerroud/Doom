#include "editor.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DEFAULT_PATH	"map/new.dnk"

void			message(t_ed *e, const char *msg)
{
	snprintf(e->msg, sizeof(e->msg), "%.150s", msg);
	e->redraw = 1;
}

int				editor_save(t_ed *e)
{
	char	buf[1200];

	if (e->lvl.nsectors == 0)
		return (message(e, "nothing to save: draw a room first"), -1);
	if (level_find_sector(&e->lvl, e->lvl.start) < 0)
		return (message(e, "place the player start in a room (P)"), -1);
	level_compact(&e->lvl);
	triggers_validate(e);
	e->hover_vertex = -1;
	if (level_save(&e->lvl, e->path) < 0)
	{
		snprintf(buf, sizeof(buf), "cannot write %s", e->path);
		return (message(e, buf), -1);
	}
	e->dirty = 0;
	snprintf(buf, sizeof(buf), "saved %s", e->path);
	message(e, buf);
	return (0);
}

void			editor_play(t_ed *e)
{
	pid_t	pid;

	if (editor_save(e) < 0)
		return ;
	if (access(GAME_BINARY, X_OK) < 0)
	{
		message(e, GAME_BINARY " not found: run make first");
		return ;
	}
	if ((pid = fork()) == 0)
	{
		execl(GAME_BINARY, "doom-nukem", e->path, (char *)NULL);
		_exit(127);
	}
	message(e, pid < 0 ? "cannot launch the game" : "game launched");
}

int				editor_quit(t_ed *e)
{
	char	backup[1100];

	if (e->dirty && e->lvl.nsectors > 0)
	{
		snprintf(backup, sizeof(backup), "%s.backup", e->path);
		level_compact(&e->lvl);
		if (level_save(&e->lvl, backup) == 0)
			fprintf(stderr, "editor: unsaved changes kept in %s\n", backup);
	}
	textures_free(e);
	if (e->img)
		mlx_destroy_image(e->mlx, e->img);
	if (e->win)
		mlx_destroy_window(e->mlx, e->win);
#ifdef __linux__
	mlx_destroy_display(e->mlx);
#endif
	free(e->mlx);
	level_free(&e->lvl);
	exit(0);
	return (0);
}

static int		frame(void *param)
{
	t_ed	*e;
	int		i;

	e = param;
	if (!e->redraw)
	{
		usleep(5000);
		return (0);
	}
	e->redraw = 0;
	e->ntexts = 0;
	e->nbuttons = 0;
	draw_map(e);
	draw_panel(e);
	draw_status(e);
	mlx_put_image_to_window(e->mlx, e->win, e->img, 0, 0);
	i = -1;
	while (++i < e->ntexts)
		mlx_string_put(e->mlx, e->win, e->texts[i].x, e->texts[i].y,
			e->texts[i].color, e->texts[i].str);
	return (0);
}

static int		first_texture(const t_level *l, const char *prefix)
{
	int	i;

	i = -1;
	while (++i < l->ntex)
		if (!strncmp(l->tex[i].name, prefix, strlen(prefix)))
			return (i);
	return (l->ntex > 0 ? 0 : -1);
}

static void		open_level(t_ed *e)
{
	char	err[256];
	int		before;

	if (access(e->path, F_OK) == 0)
	{
		if (level_load(&e->lvl, e->path, err, sizeof(err)) < 0)
		{
			fprintf(stderr, "editor: %s\n", err);
			exit(1);
		}
		props_from_sector(e, 0);
		before = e->lvl.ntex + e->lvl.nsprites + e->lvl.nsounds;
		if (catalog_install(&e->lvl, TEXTURE_DIR) < 0)
			fprintf(stderr, "editor: some catalog files are missing\n");
		e->dirty = before != e->lvl.ntex + e->lvl.nsprites + e->lvl.nsounds;
		return ;
	}
	if (import_default_textures(&e->lvl) <= 0)
		fprintf(stderr, "editor: no texture found in %s/\n", TEXTURE_DIR);
	if (catalog_install(&e->lvl, TEXTURE_DIR) < 0)
		fprintf(stderr, "editor: some catalog textures are missing\n");
	e->lvl.start.x = 1e9;
	e->props.floor_h = 0;
	e->props.ceil_h = 3;
	e->props.light = 1;
	e->props.floor_tex = first_texture(&e->lvl, "floor");
	e->props.ceil_tex = first_texture(&e->lvl, "ceil");
	e->props.wall_tex = first_texture(&e->lvl, "wall");
	e->dirty = 1;
	fprintf(stderr, "editor: new level %s (%d textures)\n", e->path,
		e->lvl.ntex);
}

int				main(int ac, char **av)
{
	t_ed	e;
	int		bpp;
	int		size_line;
	int		endian;
	char	title[1100];

	memset(&e, 0, sizeof(e));
	snprintf(e.path, sizeof(e.path), "%s", ac > 1 ? av[1] : DEFAULT_PATH);
	e.selected = -1;
	e.sel_thing = -1;
	e.drag_thing = -1;
	e.wall_sector = -1;
	e.drag_vertex = -1;
	e.hover_vertex = -1;
	e.grid = 0.5;
	e.redraw = 1;
	signal(SIGCHLD, SIG_IGN);
	open_level(&e);
	snprintf(title, sizeof(title), "doom-nukem editor - %s", e.path);
	if (!(e.mlx = mlx_init()) || textures_load(&e) < 0
		|| !(e.win = mlx_new_window(e.mlx, WIN_W, WIN_H, title))
		|| !(e.img = mlx_new_image(e.mlx, WIN_W, WIN_H)))
	{
		fprintf(stderr, "editor: cannot open the window\n");
		return (1);
	}
	e.fb = (int *)mlx_get_data_addr(e.img, &bpp, &size_line, &endian);
	e.pitch = size_line / 4;
	view_fit(&e);
	input_install(&e);
	mlx_loop_hook(e.mlx, frame, &e);
	mlx_loop(e.mlx);
	return (0);
}
