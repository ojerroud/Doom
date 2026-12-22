#include "editor.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** A new level starts with the wall, floor and ceiling textures found in
** texture/. They are copied into the level, which stays self-sufficient.
*/

static int	wanted(const char *name)
{
	size_t	len;

	len = strlen(name);
	if (len < 5 || strcmp(name + len - 4, ".xpm"))
		return (0);
	return (!strncmp(name, "wall", 4) || !strncmp(name, "floor", 5)
		|| !strncmp(name, "ceil", 4));
}

static int	cmp_names(const void *a, const void *b)
{
	return (strcmp(*(char *const *)a, *(char *const *)b));
}

static int	list_files(char ***out)
{
	DIR				*dir;
	struct dirent	*ent;
	char			**names;
	int				n;

	names = NULL;
	n = 0;
	if (!(dir = opendir(TEXTURE_DIR)))
		return (-1);
	while ((ent = readdir(dir)))
	{
		if (!wanted(ent->d_name))
			continue ;
		if (!(names = realloc(names, sizeof(char *) * (n + 1)))
			|| !(names[n] = strdup(ent->d_name)))
			exit(1);
		n++;
	}
	closedir(dir);
	qsort(names, n, sizeof(char *), cmp_names);
	*out = names;
	return (n);
}

int			import_default_textures(t_level *l)
{
	char	**names;
	char	path[512];
	char	tname[TEX_NAME_LEN];
	int		n;
	int		i;

	if ((n = list_files(&names)) <= 0)
		return (n);
	if (!(l->tex = calloc(n, sizeof(t_texdef))))
		exit(1);
	i = -1;
	while (++i < n)
	{
		snprintf(path, sizeof(path), "%s/%s", TEXTURE_DIR, names[i]);
		snprintf(tname, sizeof(tname), "%.*s", (int)strlen(names[i]) - 4,
			names[i]);
		if (texdef_from_xpm_file(&l->tex[l->ntex], tname, path) == 0)
			l->ntex++;
		else
			fprintf(stderr, "editor: skipped %s\n", path);
		free(names[i]);
	}
	free(names);
	return (l->ntex);
}

int			textures_load(t_ed *e)
{
	int		i;
	int		bpp;
	int		size_line;
	int		endian;
	t_tex	*t;

	if (!(e->tex = calloc(e->lvl.ntex ? e->lvl.ntex : 1, sizeof(t_tex))))
		return (-1);
	i = -1;
	while (++i < e->lvl.ntex)
	{
		t = &e->tex[i];
		t->img = mlx_xpm_to_image(e->mlx, e->lvl.tex[i].xpm, &t->w, &t->h);
		if (!t->img)
			return (-1);
		t->px = (int *)mlx_get_data_addr(t->img, &bpp, &size_line, &endian);
		t->pitch = size_line / 4;
	}
	return (0);
}

void		textures_free(t_ed *e)
{
	int	i;

	i = -1;
	while (e->tex && ++i < e->lvl.ntex)
		if (e->tex[i].img)
			mlx_destroy_image(e->mlx, e->tex[i].img);
	free(e->tex);
	e->tex = NULL;
}
