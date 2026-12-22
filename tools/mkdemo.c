#include "level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** Builds map/demo.dnk, the showcase level. Textures are imported from
** texture/ and embedded in the level file.
**
** Walkthrough: the start room opens on the stairs to the courtyard and on
** the east hall (sloped floor). The red key lies in the courtyard; the red
** door (west wall of the courtyard) leads to the control room, whose
** button opens the exit and lights it. The blue key is at the bottom of
** the acid pit (a lift brings you back up); the blue door, in the east
** hall, opens the vault seen through the grate of the start room. A
** crouch-only tunnel leads to the hidden room, which has a secret door.
*/

enum	e_tex
{
	T_WALL_ROOM,
	T_WALL_STONE,
	T_WALL_BRICK,
	T_WALL_DARK,
	T_FLOOR_ROOM,
	T_FLOOR_STONE,
	T_FLOOR_GRASS,
	T_CEIL_ROOM,
	T_CEIL_DARK,
	T_COUNT
};

static const char	*g_tex_files[T_COUNT][2] = {
	{"wall_room", "texture/wall1h.xpm"},
	{"wall_stone", "texture/wall3h.xpm"},
	{"wall_brick", "texture/wall2h.xpm"},
	{"wall_dark", "texture/wall4v.xpm"},
	{"floor_room", "texture/floor1.xpm"},
	{"floor_stone", "texture/floor3.xpm"},
	{"floor_grass", "texture/floor5.xpm"},
	{"ceil_room", "texture/ceil1.xpm"},
	{"ceil_dark", "texture/ceil3.xpm"},
};

enum	e_sector
{
	S_START,
	S_STEP0,
	S_COURTYARD = 5,
	S_PIT,
	S_TUNNEL,
	S_HIDDEN,
	S_VAULT,
	S_LIFT,
	S_RED_DOOR,
	S_CONTROL,
	S_EAST_HALL,
	S_BLUE_DOOR,
	S_SECRET_DOOR,
	S_CLOSET,
	S_EXIT_DOOR,
	S_EXIT
};

#define TAG_EXIT_DOOR	2
#define TAG_EXIT_LIGHT	3
#define BUTTON_EDGE		5

typedef struct	s_builder
{
	t_level		lvl;
	int			cap_verts;
}				t_builder;

static int		vertex(t_builder *b, double x, double y)
{
	int	i;

	i = -1;
	while (++i < b->lvl.nverts)
		if (b->lvl.verts[i].x == x && b->lvl.verts[i].y == y)
			return (i);
	if (b->lvl.nverts == b->cap_verts)
	{
		b->cap_verts = b->cap_verts ? b->cap_verts * 2 : 64;
		if (!(b->lvl.verts = realloc(b->lvl.verts,
				sizeof(t_vec2) * b->cap_verts)))
			exit(1);
	}
	b->lvl.verts[b->lvl.nverts].x = x;
	b->lvl.verts[b->lvl.nverts].y = y;
	return (b->lvl.nverts++);
}

/*
** pts: x0, y0, x1, y1, ... (count points)
*/

static t_sector	*sector(t_builder *b, const double *heights, const int *tex,
					double light, int sky, int count, const double *pts)
{
	t_sector	*s;
	int			i;

	if (!(b->lvl.sectors = realloc(b->lvl.sectors,
			sizeof(t_sector) * (b->lvl.nsectors + 1))))
		exit(1);
	s = &b->lvl.sectors[b->lvl.nsectors++];
	memset(s, 0, sizeof(*s));
	s->floor_h = heights[0];
	s->ceil_h = heights[1];
	s->floor_tex = tex[0];
	s->ceil_tex = tex[1];
	s->wall_tex = tex[2];
	s->light = light;
	s->sky = sky;
	s->nverts = count;
	if (!(s->verts = malloc(sizeof(int) * count))
		|| !(s->sides = malloc(sizeof(t_side) * count)))
		exit(1);
	i = -1;
	while (++i < count)
	{
		s->verts[i] = vertex(b, pts[i * 2], pts[i * 2 + 1]);
		side_reset(&s->sides[i]);
	}
	return (s);
}

static int		tex(t_builder *b, const char *name)
{
	int	i;

	if ((i = level_find_texture(&b->lvl, name)) < 0)
	{
		fprintf(stderr, "mkdemo: texture %s missing\n", name);
		exit(1);
	}
	return (i);
}

static void		build_first_rooms(t_builder *b)
{
	int	i;

	sector(b, (double[]){0, 3}, (int[]){T_FLOOR_ROOM, T_CEIL_ROOM,
		T_WALL_ROOM}, 1.0, 0, 8, (double[]){0, 0, 6, 0, 8, 2, 8, 4, 6, 6,
		0, 6, 0, 4, 0, 2});
	i = -1;
	while (++i < 4)
		sector(b, (double[]){0.25 * (i + 1), 3 + 0.25 * (i + 1)},
			(int[]){T_FLOOR_STONE, T_CEIL_ROOM, T_WALL_STONE}, 0.9, 0, 4,
			(double[]){8 + i, 2, 9 + i, 2, 9 + i, 4, 8 + i, 4});
	sector(b, (double[]){1, 7}, (int[]){T_FLOOR_GRASS, -1, T_WALL_BRICK},
		1.0, 1, 12, (double[]){12, 2, 12, -1, 12, -2.5, 12, -4, 20, -6,
		22, -4, 23.5, -2.5, 26, 0, 24.5, 6, 24, 8, 16, 10, 12, 4});
	sector(b, (double[]){-0.5, 4}, (int[]){tex(b, "floor_acid"), T_CEIL_DARK,
		T_WALL_DARK}, 0.45, 0, 6, (double[]){26, 0, 30, 2, 30, 8, 26.5, 8,
		26.5, 6, 24.5, 6})->damage = 8;
	sector(b, (double[]){0, 1.1}, (int[]){T_FLOOR_STONE, T_CEIL_DARK,
		T_WALL_STONE}, 0.6, 0, 4, (double[]){-4, 2, 0, 2, 0, 4, -4, 4});
	sector(b, (double[]){0, 4}, (int[]){T_FLOOR_ROOM, T_CEIL_DARK,
		T_WALL_BRICK}, 0.8, 0, 8, (double[]){-9, -1, -4, -1, -4, 2, -4, 4,
		-4, 7, -9, 7, -9, 4, -9, 2});
	sector(b, (double[]){0, 3}, (int[]){T_FLOOR_ROOM, T_CEIL_DARK,
		T_WALL_STONE}, 0.7, 0, 6, (double[]){0, 6, 6, 6, 6, 7.5, 6, 9, 6, 10,
		0, 10});
}

static t_sector	*door(t_builder *b, double floor_h, double open_h, int wall,
					const double *pts)
{
	t_sector	*s;

	s = sector(b, (double[]){floor_h, open_h}, (int[]){T_FLOOR_STONE,
		T_CEIL_DARK, wall}, 0.9, 0, 4, pts);
	s->type = SECTOR_DOOR;
	s->wait = 4;
	return (s);
}

static void		build_phase4_rooms(t_builder *b)
{
	t_sector	*s;

	s = sector(b, (double[]){1, 4}, (int[]){T_FLOOR_STONE, T_CEIL_DARK,
		T_WALL_STONE}, 0.8, 0, 4, (double[]){24.5, 6, 26.5, 6, 26.5, 8, 24, 8});
	s->type = SECTOR_LIFT;
	s->alt_h = -0.5;
	s->wait = 3;
	door(b, 1, 3.5, tex(b, "door_red"), (double[]){11.6, -2.5, 12, -2.5, 12, -1,
		11.6, -1})->key = ITEM_KEY_RED;
	sector(b, (double[]){1, 4}, (int[]){T_FLOOR_ROOM, T_CEIL_ROOM,
		T_WALL_ROOM}, 0.85, 0, 6, (double[]){8.5, -4, 11.6, -4, 11.6, -2.5,
		11.6, -1, 11.6, 1.5, 8.5, 1.5})->ceil_slope = -0.15;
	s = sector(b, (double[]){0, 3}, (int[]){T_FLOOR_ROOM, T_CEIL_ROOM,
		T_WALL_ROOM}, 0.75, 0, 6, (double[]){6, 6, 8, 4, 9.5, 5.5, 9.5, 9,
		6.4, 9, 6.4, 7.5});
	s->floor_slope = 0.12;
	s->ceil_slope = 0.12;
	door(b, 0, 2.6, tex(b, "door_blue"), (double[]){6, 7.5, 6.4, 7.5, 6.4, 9,
		6, 9})->key = ITEM_KEY_BLUE;
	door(b, 0, 2.5, T_WALL_BRICK, (double[]){-9.4, 2, -9, 2, -9, 4, -9.4, 4});
	sector(b, (double[]){0, 2.5}, (int[]){T_FLOOR_STONE, T_CEIL_DARK,
		T_WALL_BRICK}, 0.55, 0, 6, (double[]){-12, 1, -9.4, 1, -9.4, 2,
		-9.4, 4, -9.4, 5, -12, 5})->flags = SF_SECRET;
	s = door(b, 1, 3.5, tex(b, "door_metal"), (double[]){22, -4, 23.5, -2.5,
		23.783, -2.783, 22.283, -4.283});
	s->flags = SF_LOCKED;
	s->tag = TAG_EXIT_DOOR;
	s->wait = 0;
	s = sector(b, (double[]){1, 3.5}, (int[]){T_FLOOR_STONE, T_CEIL_DARK,
		T_WALL_STONE}, 0.2, 0, 4, (double[]){22.283, -4.283, 23.783, -2.783,
		25.5, -4.5, 24, -6});
	s->flags = SF_EXIT;
	s->tag = TAG_EXIT_LIGHT;
}

static void		decal(t_builder *b, int sector, int edge, const double *d,
					const char *name)
{
	t_side	*sd;

	sd = &b->lvl.sectors[sector].sides[edge];
	sd->decal_tex = tex(b, name);
	sd->decal_u = d[0];
	sd->decal_z = d[1];
	sd->decal_w = d[2];
	sd->decal_h = d[3];
}

static int		thing(t_builder *b, const char *name, double x, double y,
					double angle)
{
	int	i;

	i = -1;
	while (++i < b->lvl.nsprites)
		if (!strcmp(b->lvl.sprites[i].name, name))
			break ;
	if (i == b->lvl.nsprites)
		exit(1);
	if (!(b->lvl.things = realloc(b->lvl.things,
			sizeof(t_thing) * (b->lvl.nthings + 1))))
		exit(1);
	b->lvl.things[b->lvl.nthings].sprite = i;
	b->lvl.things[b->lvl.nthings].pos.x = x;
	b->lvl.things[b->lvl.nthings].pos.y = y;
	b->lvl.things[b->lvl.nthings].angle = angle;
	return (b->lvl.nthings++);
}

static void		trigger(t_builder *b, const int *def, double value,
					double delay, const char *text)
{
	t_trigger	*t;

	if (!(b->lvl.triggers = realloc(b->lvl.triggers,
			sizeof(t_trigger) * (b->lvl.ntriggers + 1))))
		exit(1);
	t = &b->lvl.triggers[b->lvl.ntriggers++];
	t->src = def[0];
	t->a = def[1];
	t->b = def[2];
	t->action = def[3];
	t->target = def[4];
	t->once = def[5];
	t->value = value;
	t->delay = delay;
	snprintf(t->text, TRIGGER_TEXT, "%s", text);
}

static void		build_things(t_builder *b, int *red_key, int *blue_key)
{
	static const struct {
		const char	*name;
		double		x;
		double		y;
		double		angle;
	}				list[] = {
		{"plant", 0.7, 0.7, 0}, {"lamp", 5.3, 0.7, 0}, {"chip", 4, 3, 0},
		{"robot", 3, 8.6, -90}, {"crate", 1, 9.2, 0}, {"crate", 5, 9.2, 0},
		{"barrel", 5.2, 7.2, 0}, {"medkit", 1.2, 7.2, 0},
		{"chip", 2.5, 9.3, 0}, {"chip", 3.5, 9.3, 0},
		{"chip", 9.5, 3, 0}, {"chip", 10.5, 3, 0},
		{"robot", 18, -1.5, 90}, {"robot", 21.5, 4.5, 180},
		{"robot", 15, 6, 45}, {"barrel", 15.2, 7.4, 0},
		{"barrel", 16.2, 8.2, 0}, {"crate", 23, 0.5, 0},
		{"medkit", 17, 7.5, 0}, {"ammo", 20, 2, 0}, {"chip", 27, 7, 0},
		{"ammo", -7, 1, 0}, {"medkit", -7, 5, 0}, {"plant", -8.4, -0.4, 0},
		{"chip", 10, 0, 0}, {"chip", -11, 2, 0}, {"chip", -11, 3, 0},
		{"chip", -11, 4, 0}, {"plant", 9, 8.5, 0}, {"ammo", 8.5, 6.5, 0},
		{"robot", 9.6, -3.2, 0},
	};
	size_t			i;

	i = 0;
	while (i < sizeof(list) / sizeof(list[0]))
	{
		thing(b, list[i].name, list[i].x, list[i].y, list[i].angle);
		i++;
	}
	*red_key = thing(b, "key_red", 19, -3.5, 0);
	*blue_key = thing(b, "key_blue", 28.5, 5, 0);
}

static void		build_details(t_builder *b)
{
	int	grate;
	int	red_key;
	int	blue_key;

	decal(b, S_START, 0, (double[]){2.4, 0.9, 1.2, 1.5}, "decal_poster");
	decal(b, S_HIDDEN, 0, (double[]){1.9, 1.2, 1.2, 1.5}, "decal_poster");
	decal(b, S_CONTROL, BUTTON_EDGE, (double[]){2.5, 1.0, 0.5, 0.5},
		"decal_button_off");
	decal(b, S_EXIT, 2, (double[]){0.56, 1.3, 1.0, 0.5}, "decal_exit");
	grate = tex(b, "grate");
	b->lvl.sectors[S_START].sides[4].mask_tex = grate;
	b->lvl.sectors[S_VAULT].sides[0].mask_tex = grate;
	build_things(b, &red_key, &blue_key);
	trigger(b, (int[]){SRC_START, 0, 0, ACT_MESSAGE, 0, 1}, 0, 0,
		"Find the red key in the courtyard.");
	trigger(b, (int[]){SRC_START, 0, 0, ACT_MESSAGE, 0, 1}, 0, 4,
		"Click to fire. E opens doors and presses buttons.");
	trigger(b, (int[]){SRC_USE, S_CONTROL, BUTTON_EDGE, ACT_TAG,
		TAG_EXIT_DOOR, 1}, 0, 0, "Beacon online! The exit door is open.");
	trigger(b, (int[]){SRC_USE, S_CONTROL, BUTTON_EDGE, ACT_LIGHT,
		TAG_EXIT_LIGHT, 1}, 1.0, 1.5, "");
	trigger(b, (int[]){SRC_PICKUP, red_key, 0, ACT_MESSAGE, 0, 1}, 0, 0,
		"The red door is in the west wall of the courtyard.");
	trigger(b, (int[]){SRC_PICKUP, blue_key, 0, ACT_MESSAGE, 0, 1}, 0, 0,
		"The blue door is in the east hall, near the start.");
	trigger(b, (int[]){SRC_ENTER, S_PIT, 0, ACT_MESSAGE, 0, 1}, 0, 0,
		"Acid! Jump out or use the lift (E).");
	trigger(b, (int[]){SRC_TIMER, 0, 0, ACT_MESSAGE, 0, 1}, 0, 90,
		"Hurry, the beacon battery is running low...");
}

static void		story(t_builder *b)
{
	static const char	*lines[] = {
		"Year 2187. The mining outpost Kepler-9 has gone silent.",
		"When its beacon failed, the maintenance robots turned hostile.",
		"",
		"Your mission: reboot the beacon from the control room,",
		"behind the red door, then reach the exit.",
		"",
		"Ammo is scarce. Barrels explode. Acid burns.",
	};
	int					i;

	b->lvl.nstory = sizeof(lines) / sizeof(lines[0]);
	if (!(b->lvl.story = calloc(b->lvl.nstory + 1, sizeof(char *))))
		exit(1);
	i = -1;
	while (++i < b->lvl.nstory)
		if (!(b->lvl.story[i] = strdup(lines[i])))
			exit(1);
}

int				main(int ac, char **av)
{
	t_builder	b;
	const char	*out;
	int			i;

	out = ac > 1 ? av[1] : "map/demo.dnk";
	memset(&b, 0, sizeof(b));
	if (!(b.lvl.tex = calloc(T_COUNT, sizeof(t_texdef))))
		return (1);
	b.lvl.ntex = T_COUNT;
	i = -1;
	while (++i < T_COUNT)
		if (texdef_from_xpm_file(&b.lvl.tex[i], g_tex_files[i][0],
				g_tex_files[i][1]) < 0)
		{
			fprintf(stderr, "mkdemo: cannot import %s\n", g_tex_files[i][1]);
			return (1);
		}
	if (catalog_install(&b.lvl, "texture") < 0)
		return (1);
	build_first_rooms(&b);
	build_phase4_rooms(&b);
	build_details(&b);
	story(&b);
	b.lvl.start.x = 3;
	b.lvl.start.y = 3;
	b.lvl.start_angle = 0;
	if (level_save(&b.lvl, out) < 0)
	{
		fprintf(stderr, "mkdemo: cannot write %s\n", out);
		return (1);
	}
	printf("mkdemo: %s written (%d sectors, %d textures, %d things, "
		"%d triggers)\n", out, b.lvl.nsectors, b.lvl.ntex, b.lvl.nthings,
		b.lvl.ntriggers);
	level_free(&b.lvl);
	return (0);
}
