#ifndef LEVEL_H
# define LEVEL_H

# include <stddef.h>

/*
** Level file (.dnk), shared by the game and the editor.
**
** A level is self-sufficient: textures are embedded as XPM strings.
** Rooms (sectors) are polygons of any shape, convex or not. Two sectors
** sharing an edge (same two vertices) are linked through that edge.
**
**   DOOMNUKEM 1
**   textures <n>
**   texture <name> <line count>
**   <xpm string, one per line, without quotes>
**   vertices <n>
**   <x> <y>
**   sectors <n>
**   sector <floor> <ceil> <floor tex> <ceil tex> <wall tex> <light> <sky>
**          <vertex count> <vertex index>...
**   walls <n>                                  (version 2)
**   wall <sector> <edge> <decal tex> <decal u> <decal z> <decal w>
**        <decal h> <mask tex>
**   sprites <n>                                (version 2)
**   sprite <name> <width> <height> <kind> <param> <frame count> <tex>...
**   things <n>                                 (version 2)
**   thing <sprite> <x> <y> <angle in degrees>
**   sectorsx <n>                               (version 3)
**   sectorx <sector> <floor slope> <ceil slope> <type> <key> <tag>
**           <damage> <flags> <alt height> <wait>
**   triggers <n>                               (version 3)
**   trigger <source> <a> <b> <action> <target> <value> <delay> <once>
**           [message text until the end of the line]
**   sounds <n>                                 (version 4)
**   sound <name> <byte count> <line count>
**   <base64 of the WAV file, one chunk per line>
**   story <n>                                  (version 4)
**   <one line of the briefing>
**   player <x> <y> <angle in degrees>
**   end
**
** Walls: edge e of a sector goes from its vertex e to vertex e + 1. A decal
** (poster...) is drawn over the wall texture, u along the edge from its
** first vertex, z above the sector floor. A mask texture makes a portal a
** see-through wall (grate, window): it is drawn with its holes and blocks
** the way.
**
** Sprites have 1 frame (always facing the player) or 8 frames: frame k is
** the thing seen from k * 45 degrees clockwise from the way it faces.
**
** Slopes: height change per unit of distance from the sector's first edge,
** towards the inside. Doors: the ceiling height in the file is the open
** height, the door starts closed (ceiling on the floor). Lifts: the floor
** height in the file is the top position, alt height the bottom one.
** Movers with a tag are also moved by triggers aiming at that tag.
**
** Texture indices may be -1 (plain colour). Map coordinates: x right,
** y down (same as the editor screen), angle 0 = +x, growing clockwise.
*/

# define LEVEL_VERSION	4
# define TRIGGER_TEXT	80
# define MAX_FRAMES		8
# define TEX_NAME_LEN	32

typedef struct s_vec2
{
	double		x;
	double		y;
}				t_vec2;

typedef struct s_texdef
{
	char		name[TEX_NAME_LEN];
	int			nlines;
	char		**xpm;
}				t_texdef;

enum			e_kind
{
	KIND_DECOR,
	KIND_OBSTACLE,
	KIND_PICKUP,
	KIND_CHARACTER,
	KIND_COUNT
};

enum			e_item
{
	ITEM_NONE,
	ITEM_MEDKIT,
	ITEM_AMMO,
	ITEM_KEY_RED,
	ITEM_KEY_BLUE,
	ITEM_CHIP,
	ITEM_COUNT
};

enum			e_sector_type
{
	SECTOR_NORMAL,
	SECTOR_DOOR,
	SECTOR_LIFT,
	SECTOR_TYPE_COUNT
};

/*
** SF_LOCKED: the mover ignores the use key, only triggers move it.
*/

enum			e_sector_flag
{
	SF_SECRET = 1,
	SF_EXIT = 2,
	SF_LOCKED = 4
};

/*
** Trigger sources (a, b) and actions (target, value):
**   SRC_USE     a = sector, b = edge: the use key on that wall (button)
**   SRC_ENTER   a = sector: the player walks into it
**   SRC_PICKUP  a = thing: the player picks it up
**   SRC_TIMER   every <delay> seconds
**   SRC_START   when the level starts
**   ACT_TAG     opens / starts the movers whose tag is <target>
**   ACT_LIGHT   sectors tagged <target> get light <value>
**   ACT_WALLTEX sectors tagged <target> get wall texture <value>
**   ACT_MESSAGE shows the text
**   ACT_EXIT    the level is won
**   ACT_DAMAGE  the player loses <value> health
** <delay> postpones the action (except for timers, where it is the
** period); <once> makes the trigger work only the first time.
*/

enum			e_source
{
	SRC_USE,
	SRC_ENTER,
	SRC_PICKUP,
	SRC_TIMER,
	SRC_START,
	SRC_COUNT
};

enum			e_action
{
	ACT_TAG,
	ACT_LIGHT,
	ACT_WALLTEX,
	ACT_MESSAGE,
	ACT_EXIT,
	ACT_DAMAGE,
	ACT_COUNT
};

typedef struct s_sounddef
{
	char			name[TEX_NAME_LEN];
	unsigned char	*data;
	size_t			size;
}				t_sounddef;

typedef struct s_trigger
{
	int			src;
	int			a;
	int			b;
	int			action;
	int			target;
	double		value;
	double		delay;
	int			once;
	char		text[TRIGGER_TEXT];
}				t_trigger;

typedef struct s_side
{
	int			decal_tex;
	double		decal_u;
	double		decal_z;
	double		decal_w;
	double		decal_h;
	int			mask_tex;
}				t_side;

typedef struct s_spritedef
{
	char		name[TEX_NAME_LEN];
	double		width;
	double		height;
	int			kind;
	int			param;
	int			nframes;
	int			frames[MAX_FRAMES];
}				t_spritedef;

typedef struct s_thing
{
	int			sprite;
	t_vec2		pos;
	double		angle;
}				t_thing;

typedef struct s_sector
{
	double		floor_h;
	double		ceil_h;
	int			floor_tex;
	int			ceil_tex;
	int			wall_tex;
	double		light;
	int			sky;
	int			nverts;
	int			*verts;
	int			*neighbors;
	t_side		*sides;
	double		floor_slope;
	double		ceil_slope;
	int			type;
	int			key;
	int			tag;
	int			damage;
	int			flags;
	double		alt_h;
	double		wait;
	t_vec2		slope_o;
	t_vec2		slope_n;
	int			winding;
}				t_sector;

typedef struct s_level
{
	int			ntex;
	t_texdef	*tex;
	int			nverts;
	t_vec2		*verts;
	int			nsectors;
	t_sector	*sectors;
	int			nsprites;
	t_spritedef	*sprites;
	int			nthings;
	t_thing		*things;
	int			ntriggers;
	t_trigger	*triggers;
	int			nsounds;
	t_sounddef	*sounds;
	int			nstory;
	char		**story;
	t_vec2		start;
	double		start_angle;
}				t_level;

int				level_load(t_level *lvl, const char *path, char *err, int errlen);
int				level_save(const t_level *lvl, const char *path);
void			level_free(t_level *lvl);

void			level_link(t_level *lvl);
int				point_in_sector(const t_level *lvl, int sector, t_vec2 p);
int				level_find_sector(const t_level *lvl, t_vec2 p);
double			floor_at(const t_sector *s, t_vec2 p);
double			ceil_at(const t_sector *s, t_vec2 p);
int				sector_has_extras(const t_sector *s);

void			side_reset(t_side *side);
int				side_is_default(const t_side *side);
int				level_find_texture(const t_level *lvl, const char *name);
int				level_add_texture(t_level *lvl, const char *name,
					const char *path);
int				catalog_install(t_level *lvl, const char *texture_dir);
int				level_find_sound(const t_level *lvl, const char *name);
int				level_add_sound(t_level *lvl, const char *name,
					const char *path);

size_t			base64_encode(const unsigned char *in, size_t len, char *out);
long			base64_decode(const char *in, unsigned char *out);

int				texdef_from_xpm_file(t_texdef *tex, const char *name,
					const char *path);
void			texdef_free(t_texdef *tex);

#endif
