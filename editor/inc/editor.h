#ifndef EDITOR_H
# define EDITOR_H

# include "level.h"
# include <mlx.h>

# define WIN_W			1280
# define WIN_H			800
# define PANEL_W		300
# define MAP_W			(WIN_W - PANEL_W)
# define STATUS_H		24
# define MAP_H			(WIN_H - STATUS_H)

# define MAX_DRAFT		64
# define MAX_BUTTONS	48
# define MAX_TEXTS		64
# define SNAP_PX		10
# define THUMB			40
# define ZOOM_MIN		4.0
# define ZOOM_MAX		400.0

# define TEXTURE_DIR	"texture"
# define GAME_BINARY	"./doom-nukem"

# define HEIGHT_STEP	0.25
# define LIGHT_STEP		0.05

# ifdef __linux__
#  define KS_ESC		65307
#  define KS_RETURN		65293
#  define KS_BACKSPACE	65288
#  define KS_DELETE		65535
#  define KS_LEFT		65361
#  define KS_UP			65362
#  define KS_RIGHT		65363
#  define KS_DOWN		65364
#  define KS_CTRL_L		65507
#  define KS_CTRL_R		65508
#  define KS_F5			65474
#  define KS_D			'd'
#  define KS_E			'e'
#  define KS_P			'p'
#  define KS_S			's'
#  define KS_T			't'
#  define KS_W			'w'
# else
#  define KS_ESC		53
#  define KS_RETURN		36
#  define KS_BACKSPACE	51
#  define KS_DELETE		117
#  define KS_LEFT		123
#  define KS_UP			126
#  define KS_RIGHT		124
#  define KS_DOWN		125
#  define KS_CTRL_L		256
#  define KS_CTRL_R		269
#  define KS_F5			96
#  define KS_D			2
#  define KS_E			14
#  define KS_P			35
#  define KS_S			1
#  define KS_T			17
#  define KS_W			13
# endif

enum			e_tool
{
	TOOL_DRAW,
	TOOL_SELECT,
	TOOL_START,
	TOOL_THINGS,
	TOOL_WALLS
};

enum			e_button
{
	B_FLOOR_DOWN,
	B_FLOOR_UP,
	B_CEIL_DOWN,
	B_CEIL_UP,
	B_LIGHT_DOWN,
	B_LIGHT_UP,
	B_SKY,
	B_FTEX_PREV,
	B_FTEX_NEXT,
	B_CTEX_PREV,
	B_CTEX_NEXT,
	B_WTEX_PREV,
	B_WTEX_NEXT,
	B_TOOL_DRAW,
	B_TOOL_SELECT,
	B_TOOL_START,
	B_TOOL_THINGS,
	B_TOOL_WALLS,
	B_GRID,
	B_DELETE,
	B_SAVE,
	B_PLAY,
	B_DECAL_PREV,
	B_DECAL_NEXT,
	B_DECAL_LEFT,
	B_DECAL_RIGHT,
	B_DECAL_DOWN,
	B_DECAL_UP,
	B_DECAL_SMALLER,
	B_DECAL_BIGGER,
	B_MASK_PREV,
	B_MASK_NEXT,
	B_DELETE_THING,
	B_TAB_LOOK,
	B_TAB_BEHAVIOUR,
	B_TYPE,
	B_KEY,
	B_TAG_DOWN,
	B_TAG_UP,
	B_ALT_DOWN,
	B_ALT_UP,
	B_WAIT_DOWN,
	B_WAIT_UP,
	B_FSLOPE_DOWN,
	B_FSLOPE_UP,
	B_CSLOPE_DOWN,
	B_CSLOPE_UP,
	B_DAMAGE_DOWN,
	B_DAMAGE_UP,
	B_SECRET,
	B_EXIT,
	B_LOCKED,
	B_ENTER_DOWN,
	B_ENTER_UP,
	B_BUTTON_DOWN,
	B_BUTTON_UP,
	B_SPLIT,
	B_SPRITE_FIRST
};

typedef struct	s_button
{
	int			x;
	int			y;
	int			w;
	int			h;
	int			id;
	int			active;
	char		label[16];
}				t_button;

typedef struct	s_text
{
	int			x;
	int			y;
	int			color;
	char		str[160];
}				t_text;

typedef struct	s_tex
{
	void		*img;
	int			*px;
	int			w;
	int			h;
	int			pitch;
}				t_tex;

/*
** Properties given to the next sector drawn: those of the last sector
** edited, so that a series of similar rooms is quick to draw.
*/

typedef struct	s_props
{
	double		floor_h;
	double		ceil_h;
	double		light;
	int			sky;
	int			floor_tex;
	int			ceil_tex;
	int			wall_tex;
}				t_props;

typedef struct	s_ed
{
	void		*mlx;
	void		*win;
	void		*img;
	int			*fb;
	int			pitch;
	t_level		lvl;
	t_tex		*tex;
	char		path[1024];
	double		zoom;
	t_vec2		origin;
	int			mouse_x;
	int			mouse_y;
	t_vec2		cursor;
	int			hover_vertex;
	int			tool;
	t_vec2		draft[MAX_DRAFT];
	int			ndraft;
	int			selected;
	int			thing_sprite;
	int			sel_thing;
	int			drag_thing;
	int			wall_sector;
	int			wall_edge;
	int			room_tab;
	int			drag_vertex;
	t_vec2		drag_from;
	int			panning;
	int			pan_x;
	int			pan_y;
	double		grid;
	int			ctrl;
	int			dirty;
	int			quit_armed;
	t_props		props;
	t_button	buttons[MAX_BUTTONS];
	int			nbuttons;
	t_text		texts[MAX_TEXTS];
	int			ntexts;
	char		msg[160];
	int			redraw;
}				t_ed;

/*
** draw.c
*/
void			put_px(t_ed *e, int x, int y, int color);
void			fill_rect(t_ed *e, int x, int y, int w, int h, int color);
void			rect_outline(t_ed *e, int x, int y, int w, int h, int color);
void			draw_line(t_ed *e, t_vec2 a, t_vec2 b, int color);
void			fill_polygon(t_ed *e, const t_vec2 *pts, int n, int color);
void			draw_thumb(t_ed *e, int tex, int x, int y);
void			add_text(t_ed *e, int x, int y, const char *str);
void			add_text_color(t_ed *e, int x, int y, int color,
					const char *str);

/*
** view.c
*/
t_vec2			to_screen(const t_ed *e, t_vec2 w);
t_vec2			to_world(const t_ed *e, int x, int y);
void			view_fit(t_ed *e);
void			view_zoom(t_ed *e, double factor, int x, int y);
void			draw_map(t_ed *e);

/*
** edit.c
*/
t_vec2			snap(t_ed *e, int sx, int sy);
int				pick_vertex(t_ed *e, int sx, int sy);
int				pick_sector(t_ed *e, t_vec2 p);
int				draft_add(t_ed *e, t_vec2 p);
int				draft_close(t_ed *e);
void			sector_delete(t_ed *e, int s);
int				vertex_move_valid(t_ed *e, int v);
void			level_relink(t_ed *e);
void			level_compact(t_level *l);
void			props_from_sector(t_ed *e, int s);
int				sector_add_sides(t_sector *s);

/*
** triggers.c
*/
int				trigger_tag(t_ed *e, int src, int a, int b);
void			set_trigger_tag(t_ed *e, int src, int a, int b, int tag);
void			triggers_item_deleted(t_ed *e, int kind, int index);
void			triggers_validate(t_ed *e);

/*
** things.c
*/
int				pick_thing(t_ed *e, int sx, int sy);
void			thing_add(t_ed *e, t_vec2 p);
void			thing_delete(t_ed *e, int i);
void			thing_aim(t_ed *e, int i, t_vec2 target);
int				pick_edge(t_ed *e, int sx, int sy, int *edge);
t_side			*partner_side(t_ed *e, int sector, int edge);
void			edge_split(t_ed *e, int sector, int edge);
void			draw_things(t_ed *e);
int				is_surface_texture(const char *name);
int				texture_has_prefix(const t_level *l, int tex, const char *p);

/*
** panel.c
*/
void			draw_panel(t_ed *e);
void			draw_status(t_ed *e);
void			panel_click(t_ed *e, int x, int y);

/*
** textures.c
*/
int				import_default_textures(t_level *l);
int				textures_load(t_ed *e);
void			textures_free(t_ed *e);

/*
** input.c
*/
void			input_install(t_ed *e);

/*
** main.c
*/
void			message(t_ed *e, const char *msg);
int				editor_save(t_ed *e);
void			editor_play(t_ed *e);
int				editor_quit(t_ed *e);

#endif
