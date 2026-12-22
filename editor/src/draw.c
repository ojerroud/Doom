#include "editor.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

void		put_px(t_ed *e, int x, int y, int color)
{
	if (x >= 0 && x < WIN_W && y >= 0 && y < WIN_H)
		e->fb[y * e->pitch + x] = color;
}

void		fill_rect(t_ed *e, int x, int y, int w, int h, int color)
{
	int	i;
	int	j;

	j = -1;
	while (++j < h)
	{
		i = -1;
		while (++i < w)
			put_px(e, x + i, y + j, color);
	}
}

void		rect_outline(t_ed *e, int x, int y, int w, int h, int color)
{
	fill_rect(e, x, y, w, 1, color);
	fill_rect(e, x, y + h - 1, w, 1, color);
	fill_rect(e, x, y, 1, h, color);
	fill_rect(e, x + w - 1, y, 1, h, color);
}

/*
** Liang-Barsky clipping to the map area first: zoomed-in segments can
** be thousands of pixels long.
*/

static int	clip(double p, double q, double *t0, double *t1)
{
	double	r;

	if (fabs(p) < 1e-12)
		return (q >= 0);
	r = q / p;
	if (p < 0)
	{
		if (r > *t1)
			return (0);
		if (r > *t0)
			*t0 = r;
	}
	else
	{
		if (r < *t0)
			return (0);
		if (r < *t1)
			*t1 = r;
	}
	return (1);
}

void		draw_line(t_ed *e, t_vec2 a, t_vec2 b, int color)
{
	double	t0;
	double	t1;
	double	dx;
	double	dy;
	int		steps;
	int		i;

	t0 = 0;
	t1 = 1;
	dx = b.x - a.x;
	dy = b.y - a.y;
	if (!clip(-dx, a.x, &t0, &t1) || !clip(dx, MAP_W - 1 - a.x, &t0, &t1)
		|| !clip(-dy, a.y, &t0, &t1) || !clip(dy, MAP_H - 1 - a.y, &t0, &t1))
		return ;
	b.x = a.x + dx * t1;
	b.y = a.y + dy * t1;
	a.x += dx * t0;
	a.y += dy * t0;
	steps = (int)fmax(fabs(b.x - a.x), fabs(b.y - a.y)) + 1;
	i = -1;
	while (++i <= steps)
		put_px(e, (int)lround(a.x + (b.x - a.x) * i / steps),
			(int)lround(a.y + (b.y - a.y) * i / steps), color);
}

static int	blend(int dst, int src)
{
	return ((((dst >> 1) & 0x7F7F7F) + ((src >> 2) & 0x3F3F3F)
		+ ((dst >> 2) & 0x3F3F3F)) & 0xFFFFFF);
}

static int	cmp_double(const void *a, const void *b)
{
	double	d;

	d = *(const double *)a - *(const double *)b;
	return (d < 0 ? -1 : d > 0);
}

/*
** Even-odd scanline fill, blended over what is already drawn.
*/

void		fill_polygon(t_ed *e, const t_vec2 *pts, int n, int color)
{
	double	xs[MAX_DRAFT * 4];
	int		count;
	int		y;
	int		i;
	int		x;
	t_vec2	a;
	t_vec2	b;

	y = -1;
	while (++y < MAP_H)
	{
		count = 0;
		i = -1;
		while (++i < n && count < MAX_DRAFT * 4)
		{
			a = pts[i];
			b = pts[(i + 1) % n];
			if ((a.y > y + 0.5) != (b.y > y + 0.5))
				xs[count++] = a.x + (y + 0.5 - a.y) * (b.x - a.x) / (b.y - a.y);
		}
		qsort(xs, count, sizeof(double), cmp_double);
		i = 0;
		while (i + 1 < count)
		{
			x = (int)fmax(0, ceil(xs[i] - 0.5)) - 1;
			while (++x < MAP_W && x <= xs[i + 1] - 0.5)
				e->fb[y * e->pitch + x] = blend(e->fb[y * e->pitch + x], color);
			i += 2;
		}
	}
}

void		draw_thumb(t_ed *e, int tex, int x, int y)
{
	t_tex	*t;
	int		i;
	int		j;

	if (tex < 0 || tex >= e->lvl.ntex)
	{
		fill_rect(e, x, y, THUMB, THUMB, 0x404040);
		return ;
	}
	t = &e->tex[tex];
	j = -1;
	while (++j < THUMB)
	{
		i = -1;
		while (++i < THUMB)
			put_px(e, x + i, y + j,
				t->px[(j * t->h / THUMB) * t->pitch + i * t->w / THUMB]);
	}
	rect_outline(e, x - 1, y - 1, THUMB + 2, THUMB + 2, 0x888888);
}

void		add_text_color(t_ed *e, int x, int y, int color, const char *str)
{
	t_text	*t;

	if (e->ntexts >= MAX_TEXTS)
		return ;
	t = &e->texts[e->ntexts++];
	t->x = x;
	t->y = y;
	t->color = color;
	strncpy(t->str, str, sizeof(t->str) - 1);
	t->str[sizeof(t->str) - 1] = '\0';
}

void		add_text(t_ed *e, int x, int y, const char *str)
{
	add_text_color(e, x, y, 0xDDDDDD, str);
}
