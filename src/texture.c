#include "doom.h"
#include <stdlib.h>

/*
** Textures come from the level file itself (embedded XPM strings),
** never from separate files: the level stays self-sufficient.
*/

int		textures_load(t_game *g)
{
	int		i;
	int		bpp;
	int		size_line;
	int		endian;
	t_tex	*t;

	if (!(g->tex = calloc(g->lvl.ntex ? g->lvl.ntex : 1, sizeof(t_tex))))
		return (-1);
	i = -1;
	while (++i < g->lvl.ntex)
	{
		t = &g->tex[i];
		t->img = mlx_xpm_to_image(g->mlx, g->lvl.tex[i].xpm, &t->w, &t->h);
		if (!t->img || t->w < 1 || t->h < 1)
			return (-1);
		t->px = (int *)mlx_get_data_addr(t->img, &bpp, &size_line, &endian);
		t->pitch = size_line / 4;
	}
	return (0);
}

void	textures_free(t_game *g)
{
	int	i;

	i = -1;
	while (g->tex && ++i < g->lvl.ntex)
		if (g->tex[i].img)
			mlx_destroy_image(g->mlx, g->tex[i].img);
	free(g->tex);
	g->tex = NULL;
}
