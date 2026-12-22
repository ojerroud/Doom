#include "level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static char	*read_line(FILE *f, int *lineno)
{
	char	*line;
	size_t	cap;
	ssize_t	n;

	line = NULL;
	cap = 0;
	n = getline(&line, &cap, f);
	if (n < 0)
	{
		free(line);
		return (NULL);
	}
	(*lineno)++;
	while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
		line[--n] = '\0';
	return (line);
}

static int	parse_textures(t_level *l, FILE *f, int count, int *ln)
{
	char	*line;
	int		i;
	int		j;
	int		nl;

	if (count < 0 || !(l->tex = calloc(count ? count : 1, sizeof(t_texdef))))
		return (-1);
	l->ntex = count;
	i = -1;
	while (++i < count)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		if (sscanf(line, "texture %31s %d", l->tex[i].name, &nl) != 2
			|| nl < 1 || !(l->tex[i].xpm = calloc(nl + 1, sizeof(char *))))
		{
			free(line);
			return (-1);
		}
		free(line);
		l->tex[i].nlines = nl;
		j = -1;
		while (++j < nl)
			if (!(l->tex[i].xpm[j] = read_line(f, ln)))
				return (-1);
	}
	return (0);
}

static int	parse_vertices(t_level *l, FILE *f, int count, int *ln)
{
	char	*line;
	int		i;
	int		ok;

	if (count < 0 || !(l->verts = calloc(count ? count : 1, sizeof(t_vec2))))
		return (-1);
	l->nverts = count;
	i = -1;
	while (++i < count)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		ok = sscanf(line, "%lf %lf", &l->verts[i].x, &l->verts[i].y) == 2;
		free(line);
		if (!ok)
			return (-1);
	}
	return (0);
}

static int	parse_sector(t_level *l, t_sector *s, const char *line)
{
	int		off;
	int		i;
	char	*end;
	long	v;

	if (sscanf(line, "sector %lf %lf %d %d %d %lf %d %d%n", &s->floor_h,
			&s->ceil_h, &s->floor_tex, &s->ceil_tex, &s->wall_tex, &s->light,
			&s->sky, &s->nverts, &off) != 8 || s->nverts < 3
		|| s->ceil_h <= s->floor_h)
		return (-1);
	if (s->floor_tex < -1 || s->floor_tex >= l->ntex || s->ceil_tex < -1
		|| s->ceil_tex >= l->ntex || s->wall_tex < -1
		|| s->wall_tex >= l->ntex)
		return (-1);
	if (!(s->verts = calloc(s->nverts, sizeof(int)))
		|| !(s->sides = calloc(s->nverts, sizeof(t_side))))
		return (-1);
	i = -1;
	while (++i < s->nverts)
		side_reset(&s->sides[i]);
	line += off;
	i = -1;
	while (++i < s->nverts)
	{
		v = strtol(line, &end, 10);
		if (end == line || v < 0 || v >= l->nverts)
			return (-1);
		s->verts[i] = (int)v;
		line = end;
	}
	return (0);
}

static int	parse_sectors(t_level *l, FILE *f, int count, int *ln)
{
	char	*line;
	int		i;
	int		ret;

	if (count < 1 || !(l->sectors = calloc(count, sizeof(t_sector))))
		return (-1);
	l->nsectors = count;
	i = -1;
	while (++i < count)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		ret = parse_sector(l, &l->sectors[i], line);
		free(line);
		if (ret < 0)
			return (-1);
	}
	return (0);
}

static int	valid_tex(const t_level *l, int tex)
{
	return (tex >= -1 && tex < l->ntex);
}

static int	parse_wall(t_level *l, const char *line)
{
	int		sec;
	int		edge;
	t_side	sd;

	if (sscanf(line, "wall %d %d %d %lf %lf %lf %lf %d", &sec, &edge,
			&sd.decal_tex, &sd.decal_u, &sd.decal_z, &sd.decal_w, &sd.decal_h,
			&sd.mask_tex) != 8 || sec < 0 || sec >= l->nsectors || edge < 0
		|| edge >= l->sectors[sec].nverts || !valid_tex(l, sd.decal_tex)
		|| !valid_tex(l, sd.mask_tex) || sd.decal_w <= 0 || sd.decal_h <= 0)
		return (-1);
	l->sectors[sec].sides[edge] = sd;
	return (0);
}

static int	parse_sprite(t_level *l, t_spritedef *sp, const char *line)
{
	int		off;
	int		i;
	char	*end;
	long	v;

	if (sscanf(line, "sprite %31s %lf %lf %d %d %d%n", sp->name, &sp->width,
			&sp->height, &sp->kind, &sp->param, &sp->nframes, &off) != 6
		|| sp->width <= 0 || sp->height <= 0 || sp->kind < 0
		|| sp->kind >= KIND_COUNT || (sp->nframes != 1
			&& sp->nframes != MAX_FRAMES))
		return (-1);
	line += off;
	i = -1;
	while (++i < sp->nframes)
	{
		v = strtol(line, &end, 10);
		if (end == line || v < 0 || v >= l->ntex)
			return (-1);
		sp->frames[i] = (int)v;
		line = end;
	}
	return (0);
}

static int	parse_thing(t_level *l, t_thing *t, const char *line)
{
	if (sscanf(line, "thing %d %lf %lf %lf", &t->sprite, &t->pos.x, &t->pos.y,
			&t->angle) != 4 || t->sprite < 0 || t->sprite >= l->nsprites)
		return (-1);
	return (0);
}

/*
** Reads <count> lines handled by parse(): walls, sprites or things.
*/

static int	parse_list(t_level *l, FILE *f, int *ln, int count, int kind)
{
	char	*line;
	int		i;
	int		ret;

	i = -1;
	while (++i < count)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		if (kind == 0)
			ret = parse_wall(l, line);
		else if (kind == 1)
			ret = parse_sprite(l, &l->sprites[i], line);
		else
			ret = parse_thing(l, &l->things[i], line);
		free(line);
		if (ret < 0)
			return (-1);
	}
	return (0);
}

static int	parse_sectorx(t_level *l, const char *line)
{
	int			i;
	t_sector	x;
	t_sector	*s;

	if (sscanf(line, "sectorx %d %lf %lf %d %d %d %d %d %lf %lf", &i,
			&x.floor_slope, &x.ceil_slope, &x.type, &x.key, &x.tag, &x.damage,
			&x.flags, &x.alt_h, &x.wait) != 10 || i < 0 || i >= l->nsectors
		|| x.type < 0 || x.type >= SECTOR_TYPE_COUNT || x.key < 0
		|| x.key >= ITEM_COUNT || x.damage < 0 || x.wait < 0
		|| fabs(x.floor_slope) > 4 || fabs(x.ceil_slope) > 4)
		return (-1);
	s = &l->sectors[i];
	s->floor_slope = x.floor_slope;
	s->ceil_slope = x.ceil_slope;
	s->type = x.type;
	s->key = x.key;
	s->tag = x.tag;
	s->damage = x.damage;
	s->flags = x.flags;
	s->alt_h = x.alt_h;
	s->wait = x.wait;
	return (0);
}

static int	parse_trigger(t_level *l, t_trigger *t, const char *line)
{
	int	off;

	if (sscanf(line, "trigger %d %d %d %d %d %lf %lf %d%n", &t->src, &t->a,
			&t->b, &t->action, &t->target, &t->value, &t->delay, &t->once,
			&off) != 8 || t->src < 0 || t->src >= SRC_COUNT || t->action < 0
		|| t->action >= ACT_COUNT || t->delay < 0
		|| (t->src == SRC_TIMER && t->delay <= 0))
		return (-1);
	if ((t->src == SRC_USE || t->src == SRC_ENTER)
		&& (t->a < 0 || t->a >= l->nsectors))
		return (-1);
	if (t->src == SRC_USE && (t->b < 0 || t->b >= l->sectors[t->a].nverts))
		return (-1);
	if (t->src == SRC_PICKUP && (t->a < 0 || t->a >= l->nthings))
		return (-1);
	line += off;
	while (*line == ' ')
		line++;
	snprintf(t->text, TRIGGER_TEXT, "%s", line);
	return (0);
}

static int	parse_v3_list(t_level *l, FILE *f, int *ln, int count)
{
	char	*line;
	int		i;
	int		ret;

	i = -1;
	while (++i < count)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		if (l->triggers && !strncmp(line, "trigger ", 8))
			ret = parse_trigger(l, &l->triggers[l->ntriggers++], line);
		else if (!l->triggers)
			ret = parse_sectorx(l, line);
		else
			ret = -1;
		free(line);
		if (ret < 0)
			return (-1);
	}
	return (0);
}

#define B64_LINE	76

static int	parse_sound(t_level *l, t_sounddef *sd, FILE *f, int *ln)
{
	char			*line;
	unsigned char	chunk[B64_LINE];
	int				nlines;
	long			got;
	size_t			pos;

	if (!(line = read_line(f, ln)) || sscanf(line, "sound %31s %zu %d",
			sd->name, &sd->size, &nlines) != 3 || sd->size == 0
		|| sd->size > (64u << 20) || nlines < 1
		|| !(sd->data = malloc(sd->size)))
		return (free(line), -1);
	free(line);
	l->nsounds++;
	pos = 0;
	while (nlines-- > 0)
	{
		if (!(line = read_line(f, ln)))
			return (-1);
		got = strlen(line) <= B64_LINE ? base64_decode(line, chunk) : -1;
		free(line);
		if (got < 0 || pos + got > sd->size)
			return (-1);
		memcpy(sd->data + pos, chunk, got);
		pos += got;
	}
	return (pos == sd->size ? 0 : -1);
}

static int	parse_v4_section(t_level *l, FILE *f, int *ln, const char *kw,
				int n)
{
	int	i;

	if (!strcmp(kw, "sounds") && !l->sounds && n >= 0
		&& (l->sounds = calloc(n ? n : 1, sizeof(t_sounddef))))
	{
		i = -1;
		while (++i < n)
			if (parse_sound(l, &l->sounds[i], f, ln) < 0)
				return (-1);
		return (0);
	}
	if (!strcmp(kw, "story") && !l->story && n >= 0
		&& (l->story = calloc(n + 1, sizeof(char *))))
	{
		i = -1;
		while (++i < n)
		{
			if (!(l->story[i] = read_line(f, ln)))
				return (-1);
			l->nstory++;
		}
		return (0);
	}
	return (-1);
}

static int	parse_v2_section(t_level *l, FILE *f, int *ln, const char *kw,
				int n)
{
	if (!strcmp(kw, "sounds") || !strcmp(kw, "story"))
		return (parse_v4_section(l, f, ln, kw, n));
	if (n < 0)
		return (-1);
	if (!strcmp(kw, "sectorsx") && l->sectors && !l->triggers)
		return (parse_v3_list(l, f, ln, n));
	if (!strcmp(kw, "triggers") && !l->triggers && l->sectors
		&& (l->triggers = calloc(n ? n : 1, sizeof(t_trigger))))
		return (parse_v3_list(l, f, ln, n));
	if (!strcmp(kw, "walls") && l->sectors)
		return (parse_list(l, f, ln, n, 0));
	if (!strcmp(kw, "sprites") && !l->sprites
		&& (l->sprites = calloc(n ? n : 1, sizeof(t_spritedef))))
	{
		l->nsprites = n;
		return (parse_list(l, f, ln, n, 1));
	}
	if (!strcmp(kw, "things") && !l->things && l->sprites
		&& (l->things = calloc(n ? n : 1, sizeof(t_thing))))
	{
		l->nthings = n;
		return (parse_list(l, f, ln, n, 2));
	}
	return (-1);
}

static int	parse_body(t_level *l, FILE *f, int *ln)
{
	char	*line;
	char	kw[32];
	int		n;
	int		ret;

	while ((line = read_line(f, ln)))
	{
		ret = 0;
		if (line[0] == '\0' || line[0] == '#' || sscanf(line, "%31s", kw) != 1)
			;
		else if (!strcmp(kw, "end"))
		{
			free(line);
			return (0);
		}
		else if (!strcmp(kw, "player"))
			ret = sscanf(line, "player %lf %lf %lf", &l->start.x, &l->start.y,
					&l->start_angle) == 3 ? 0 : -1;
		else if (sscanf(line, "%*s %d", &n) != 1)
			ret = -1;
		else if (!strcmp(kw, "textures") && !l->tex)
			ret = parse_textures(l, f, n, ln);
		else if (!strcmp(kw, "vertices") && !l->verts)
			ret = parse_vertices(l, f, n, ln);
		else if (!strcmp(kw, "sectors") && !l->sectors && l->verts)
			ret = parse_sectors(l, f, n, ln);
		else
			ret = parse_v2_section(l, f, ln, kw, n);
		free(line);
		if (ret < 0)
			return (-1);
	}
	return (-1);
}

int			level_load(t_level *l, const char *path, char *err, int errlen)
{
	FILE	*f;
	char	*line;
	int		ln;
	int		version;

	memset(l, 0, sizeof(*l));
	ln = 0;
	if (!(f = fopen(path, "r")))
	{
		snprintf(err, errlen, "cannot open '%s'", path);
		return (-1);
	}
	line = read_line(f, &ln);
	if (!line || sscanf(line, "DOOMNUKEM %d", &version) != 1
		|| version < 1 || version > LEVEL_VERSION || parse_body(l, f, &ln) < 0
		|| !l->sectors)
	{
		snprintf(err, errlen, "%s: invalid level file (line %d)", path, ln);
		free(line);
		fclose(f);
		level_free(l);
		return (-1);
	}
	free(line);
	fclose(f);
	level_link(l);
	return (0);
}

static void	save_walls(FILE *f, const t_level *l)
{
	int		i;
	int		e;
	int		n;
	t_side	*sd;

	n = 0;
	i = -1;
	while (++i < l->nsectors)
	{
		e = -1;
		while (++e < l->sectors[i].nverts)
			n += !side_is_default(&l->sectors[i].sides[e]);
	}
	fprintf(f, "walls %d\n", n);
	i = -1;
	while (++i < l->nsectors)
	{
		e = -1;
		while (++e < l->sectors[i].nverts)
		{
			sd = &l->sectors[i].sides[e];
			if (!side_is_default(sd))
				fprintf(f, "wall %d %d %d %.4f %.4f %.4f %.4f %d\n", i, e,
					sd->decal_tex, sd->decal_u, sd->decal_z, sd->decal_w,
					sd->decal_h, sd->mask_tex);
		}
	}
}

static void	save_v3(FILE *f, const t_level *l)
{
	const t_sector	*s;
	const t_trigger	*t;
	int				i;
	int				n;

	n = 0;
	i = -1;
	while (++i < l->nsectors)
		n += sector_has_extras(&l->sectors[i]);
	fprintf(f, "sectorsx %d\n", n);
	i = -1;
	while (++i < l->nsectors)
		if (sector_has_extras(s = &l->sectors[i]))
			fprintf(f, "sectorx %d %.4f %.4f %d %d %d %d %d %.4f %.2f\n", i,
				s->floor_slope, s->ceil_slope, s->type, s->key, s->tag,
				s->damage, s->flags, s->alt_h, s->wait);
	fprintf(f, "triggers %d\n", l->ntriggers);
	i = -1;
	while (++i < l->ntriggers)
	{
		t = &l->triggers[i];
		fprintf(f, "trigger %d %d %d %d %d %.3f %.3f %d%s%s\n", t->src, t->a,
			t->b, t->action, t->target, t->value, t->delay, t->once,
			t->text[0] ? " " : "", t->text);
	}
}

static void	save_v4(FILE *f, const t_level *l)
{
	char	line[B64_LINE + 4];
	size_t	pos;
	size_t	n;
	int		i;

	fprintf(f, "sounds %d\n", l->nsounds);
	i = -1;
	while (++i < l->nsounds)
	{
		fprintf(f, "sound %s %zu %zu\n", l->sounds[i].name, l->sounds[i].size,
			(l->sounds[i].size + 56) / 57);
		pos = 0;
		while (pos < l->sounds[i].size)
		{
			n = l->sounds[i].size - pos > 57 ? 57 : l->sounds[i].size - pos;
			base64_encode(l->sounds[i].data + pos, n, line);
			fprintf(f, "%s\n", line);
			pos += n;
		}
	}
	fprintf(f, "story %d\n", l->nstory);
	i = -1;
	while (++i < l->nstory)
		fprintf(f, "%s\n", l->story[i]);
}

static void	save_extras(FILE *f, const t_level *l)
{
	int			i;
	int			k;
	t_spritedef	*sp;

	save_walls(f, l);
	fprintf(f, "sprites %d\n", l->nsprites);
	i = -1;
	while (++i < l->nsprites)
	{
		sp = &l->sprites[i];
		fprintf(f, "sprite %s %.4f %.4f %d %d %d", sp->name, sp->width,
			sp->height, sp->kind, sp->param, sp->nframes);
		k = -1;
		while (++k < sp->nframes)
			fprintf(f, " %d", sp->frames[k]);
		fprintf(f, "\n");
	}
	fprintf(f, "things %d\n", l->nthings);
	i = -1;
	while (++i < l->nthings)
		fprintf(f, "thing %d %.4f %.4f %.2f\n", l->things[i].sprite,
			l->things[i].pos.x, l->things[i].pos.y, l->things[i].angle);
	save_v3(f, l);
	save_v4(f, l);
}

int			level_save(const t_level *l, const char *path)
{
	FILE		*f;
	int			i;
	int			j;
	t_sector	*s;

	if (!(f = fopen(path, "w")))
		return (-1);
	fprintf(f, "DOOMNUKEM %d\ntextures %d\n", LEVEL_VERSION, l->ntex);
	i = -1;
	while (++i < l->ntex)
	{
		fprintf(f, "texture %s %d\n", l->tex[i].name, l->tex[i].nlines);
		j = -1;
		while (++j < l->tex[i].nlines)
			fprintf(f, "%s\n", l->tex[i].xpm[j]);
	}
	fprintf(f, "vertices %d\n", l->nverts);
	i = -1;
	while (++i < l->nverts)
		fprintf(f, "%.4f %.4f\n", l->verts[i].x, l->verts[i].y);
	fprintf(f, "sectors %d\n", l->nsectors);
	i = -1;
	while (++i < l->nsectors)
	{
		s = &l->sectors[i];
		fprintf(f, "sector %.4f %.4f %d %d %d %.3f %d %d", s->floor_h,
			s->ceil_h, s->floor_tex, s->ceil_tex, s->wall_tex, s->light,
			s->sky, s->nverts);
		j = -1;
		while (++j < s->nverts)
			fprintf(f, " %d", s->verts[j]);
		fprintf(f, "\n");
	}
	save_extras(f, l);
	fprintf(f, "player %.4f %.4f %.2f\nend\n", l->start.x, l->start.y,
		l->start_angle);
	return (fclose(f) == 0 ? 0 : -1);
}

void		side_reset(t_side *sd)
{
	sd->decal_tex = -1;
	sd->decal_u = 0;
	sd->decal_z = 0;
	sd->decal_w = 1;
	sd->decal_h = 1;
	sd->mask_tex = -1;
}

int			side_is_default(const t_side *sd)
{
	return (sd->decal_tex < 0 && sd->mask_tex < 0);
}

void		texdef_free(t_texdef *t)
{
	int	i;

	if (!t->xpm)
		return ;
	i = -1;
	while (++i < t->nlines)
		free(t->xpm[i]);
	free(t->xpm);
	t->xpm = NULL;
}

void		level_free(t_level *l)
{
	int	i;

	i = -1;
	while (l->tex && ++i < l->ntex)
		texdef_free(&l->tex[i]);
	i = -1;
	while (l->sectors && ++i < l->nsectors)
	{
		free(l->sectors[i].verts);
		free(l->sectors[i].neighbors);
		free(l->sectors[i].sides);
	}
	i = -1;
	while (l->sounds && ++i < l->nsounds)
		free(l->sounds[i].data);
	i = -1;
	while (l->story && ++i < l->nstory)
		free(l->story[i]);
	free(l->sounds);
	free(l->story);
	free(l->sprites);
	free(l->things);
	free(l->triggers);
	free(l->tex);
	free(l->verts);
	free(l->sectors);
	memset(l, 0, sizeof(*l));
}
