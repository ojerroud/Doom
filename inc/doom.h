#ifndef DOOM_H
# define DOOM_H

# include "level.h"
# include <mlx.h>

# define WIN_W			960
# define WIN_H			600
# define FOV_K			0.66

# define FRAME_TIME		(1.0 / 60.0)
# define MAX_DT			0.05

# define PLAYER_H		1.65
# define CROUCH_H		0.95
# define EYE_BELOW_TOP	0.12
# define STEP_H			0.55
# define RADIUS			0.25
# define WALK_SPEED		3.2
# define RUN_FACTOR		1.9
# define CROUCH_FACTOR	0.5
# define FLY_SPEED		4.0
# define GRAVITY		14.0
# define JUMP_SPEED		5.6
# define TURN_SPEED		2.6
# define MOUSE_SENS		0.0025
# define LOOK_SENS		1.0
# define LOOK_MAX		(WIN_H * 0.8)
# define EYE_SMOOTHING	14.0

# define MAX_MASKS		16
# define MSG_COUNT		4
# define MSG_TIME		3.0
# define PICKUP_DIST	0.6
# define HEALTH_MAX		100
# define AMMO_MAX		99
# define MEDKIT_HEAL	25
# define AMMO_BOX		10
# define START_AMMO		20
# define TRANSPARENT(c)	(((unsigned int)(c) >> 24) != 0)

# define USE_DIST		1.6
# define DOOR_SPEED		2.5
# define LIFT_SPEED		1.6
# define LIFT_WAIT		3.0
# define MAX_PENDING	32
# define DAMAGE_FLASH	0.25

# define MAX_PROJ		64
# define MAX_FX			64
# define PROJ_SPEED		16.0
# define ENEMY_PROJ_SPEED	9.0
# define PROJ_SIZE		0.3
# define FIRE_DELAY		0.25
# define MUZZLE_TIME	0.08
# define PLAYER_DAMAGE	25
# define ENEMY_DAMAGE	8
# define ROBOT_HEALTH	70
# define ROBOT_SPEED	1.5
# define ROBOT_SIGHT	14.0
# define ROBOT_KEEP		3.5
# define BLAST_DAMAGE	60
# define BLAST_RADIUS	2.5
# define HEAR_RADIUS	10.0
# define MENU_ITEMS		6

# ifdef __linux__
#  define KS_ESC		65307
#  define KS_TAB		65289
#  define KS_LEFT		65361
#  define KS_UP			65362
#  define KS_RIGHT		65363
#  define KS_DOWN		65364
#  define KS_SHIFT_L	65505
#  define KS_SHIFT_R	65506
#  define KS_CTRL_L		65507
#  define KS_SPACE		32
#  define KS_Z			'z'
#  define KS_W			'w'
#  define KS_Q			'q'
#  define KS_A			'a'
#  define KS_S			's'
#  define KS_D			'd'
#  define KS_C			'c'
#  define KS_F			'f'
#  define KS_P			'p'
#  define KS_E			'e'
#  define KS_R			'r'
#  define KS_RETURN		65293
#  define KS_KP_ENTER	65421
# else
#  define KS_ESC		53
#  define KS_TAB		48
#  define KS_LEFT		123
#  define KS_UP			126
#  define KS_RIGHT		124
#  define KS_DOWN		125
#  define KS_SHIFT_L	257
#  define KS_SHIFT_R	258
#  define KS_CTRL_L		256
#  define KS_SPACE		49
#  define KS_Z			13
#  define KS_W			13
#  define KS_Q			0
#  define KS_A			0
#  define KS_S			1
#  define KS_D			2
#  define KS_C			8
#  define KS_F			3
#  define KS_P			35
#  define KS_E			14
#  define KS_R			15
#  define KS_RETURN		36
#  define KS_KP_ENTER	76
# endif

enum			e_key
{
	K_FORWARD,
	K_BACK,
	K_STRAFE_L,
	K_STRAFE_R,
	K_TURN_L,
	K_TURN_R,
	K_JUMP,
	K_CROUCH,
	K_RUN,
	K_COUNT
};

typedef struct	s_tex
{
	void		*img;
	int			*px;
	int			w;
	int			h;
	int			pitch;
}				t_tex;

typedef struct	s_player
{
	t_vec2		pos;
	double		z;
	double		vz;
	double		eye_z;
	double		angle;
	double		look;
	int			sector;
	int			on_ground;
	int			crouched;
	int			fly;
}				t_player;

enum			e_state
{
	STATE_PLAY,
	STATE_DEAD,
	STATE_WON,
	STATE_MENU,
	STATE_BRIEFING
};

enum			e_difficulty
{
	DIFF_EASY,
	DIFF_NORMAL,
	DIFF_HARD,
	DIFF_COUNT
};

enum			e_sound
{
	SND_SHOOT,
	SND_ENEMY_SHOOT,
	SND_EXPLOSION,
	SND_HIT,
	SND_ROBOT_HURT,
	SND_ROBOT_DEATH,
	SND_PICKUP,
	SND_DOOR,
	SND_BUTTON,
	SND_HURT,
	SND_SECRET,
	SND_EMPTY,
	SND_MUSIC,
	SND_COUNT
};

enum			e_ai_state
{
	AI_NONE,
	AI_IDLE,
	AI_CHASE,
	AI_DEAD
};

typedef struct	s_proj
{
	int			active;
	t_vec2		pos;
	double		z;
	t_vec2		vel;
	double		vz;
	int			sector;
	int			from_player;
	double		damage;
}				t_proj;

typedef struct	s_fx
{
	int			active;
	t_vec2		pos;
	double		z;
	double		start;
	double		dur;
	int			tex;
	int			nframes;
	double		size;
}				t_fx;

typedef struct	s_ai
{
	int			state;
	double		health;
	double		cooldown;
	double		pain;
	double		los_timer;
	int			los;
}				t_ai;

typedef struct	s_audio
{
	int			enabled;
	char		player[128];
	char		dir[64];
	int			have[SND_COUNT];
	int			music_pid;
	int			music_paused;
	double		music_started;
}				t_audio;

typedef struct	s_menu
{
	int			item;
	int			screen;
	char		**levels;
	int			nlevels;
	int			level;
	int			loaded;
	int			in_game;
}				t_menu;

enum			e_mover_state
{
	MV_REST,
	MV_GOING,
	MV_WAITING,
	MV_ACTIVE,
	MV_RETURNING
};

/*
** A door moves its ceiling between rest (closed, on the floor) and active
** (open); a lift moves its floor between rest (top) and active (bottom).
*/

typedef struct	s_mover
{
	int			sector;
	double		rest;
	double		active;
	double		cur;
	int			state;
	double		timer;
}				t_mover;

typedef struct	s_pending
{
	double		at;
	int			trigger;
}				t_pending;

typedef struct	s_obj
{
	int			active;
	int			sector;
	double		z;
}				t_obj;

typedef struct	s_msg
{
	char		text[96];
	double		until;
}				t_msg;

typedef struct	s_hud
{
	int			weapon;
	int			icon[ITEM_COUNT];
}				t_hud;

typedef struct	s_game
{
	char		path[1024];
	void		*mlx;
	void		*win;
	void		*img;
	int			*fb;
	int			pitch;
	float		*zb;
	t_level		lvl;
	t_obj		*objs;
	t_tex		*tex;
	t_player	p;
	int			keys[K_COUNT];
	double		mouse_dx;
	double		mouse_dy;
	int			mouse_captured;
	double		last_time;
	double		fps;
	int			paused;
	int			pause_drawn;
	double		time;
	double		bob;
	int			health;
	int			ammo;
	int			inventory[ITEM_COUNT];
	t_msg		msgs[MSG_COUNT];
	t_hud		hud;
	int			state;
	t_mover		*movers;
	int			nmovers;
	int			*sector_mover;
	int			*fired;
	double		*next_fire;
	int			*visited;
	t_pending	pending[MAX_PENDING];
	int			npending;
	int			prev_sector;
	int			secrets_found;
	int			secrets_total;
	double		damage_acc;
	double		flash;
	double		hurt_sound;
	t_proj		proj[MAX_PROJ];
	t_fx		fx[MAX_FX];
	t_ai		*ai;
	int			difficulty;
	int			firing;
	double		fire_cd;
	double		muzzle;
	double		out_of_ammo_msg;
	int			kills;
	int			robots_total;
	int			sprite_wreck;
	int			tex_proj[2];
	int			tex_spark;
	int			tex_explosion;
	int			tex_muzzle;
	int			tex_title;
	t_audio		audio;
	t_menu		menu;
}				t_game;

int				textures_load(t_game *g);
void			textures_free(t_game *g);

void			render(t_game *g);
void			render_sprites(t_game *g);
int				shade(int color, double s);
double			light_at(const t_sector *s, double dist);

int				objects_init(t_game *g);
void			objects_update(t_game *g);
void			objects_block(t_game *g, t_vec2 *move);

int				world_init(t_game *g);
void			world_free(t_game *g);
void			world_update(t_game *g, double dt);
void			world_use(t_game *g);
void			world_fire(t_game *g, int src, int a, int b);
int				game_restart(t_game *g);
int				game_load(t_game *g, const char *path);
void			game_begin(t_game *g);

int				audio_init(t_game *g);
void			audio_level(t_game *g);
void			audio_play(t_game *g, int snd, double volume);
void			audio_play_at(t_game *g, int snd, t_vec2 where);
void			audio_update(t_game *g);
void			audio_pause(t_game *g, int on);
void			audio_quit(t_game *g);

void			combat_update(t_game *g, double dt);
void			player_fire(t_game *g);
void			spawn_proj(t_game *g, const t_proj *model);
void			spawn_fx(t_game *g, t_vec2 pos, double z, int kind);
void			damage_player(t_game *g, double amount);
void			damage_thing(t_game *g, int thing, double amount);
double			difficulty_factor(const t_game *g, int what);

int				ai_init(t_game *g);
void			ai_update(t_game *g, double dt);
void			ai_alert(t_game *g, t_vec2 where, double radius);

int				edge_crossed(const t_level *l, int sector, t_vec2 a, t_vec2 d,
					double *k);
int				line_of_sight(t_game *g, t_vec2 a, double za, int sector,
					t_vec2 b, double zb);
int				thing_move(t_game *g, int thing, t_vec2 m);

int				menu_init(t_game *g, const char *path);
void			menu_free(t_game *g);
void			menu_open(t_game *g);
int				menu_frame(t_game *g, double dt);
int				menu_key(t_game *g, int ks);
int				menu_mouse(t_game *g, int button, int x, int y);
void			menu_hover(t_game *g, int x, int y);
void			stats_reset(t_game *g);

enum			e_factor
{
	F_ENEMY_DAMAGE,
	F_ENEMY_COOLDOWN,
	F_ENEMY_HEALTH
};

enum			e_fx_kind
{
	FX_SPARK,
	FX_EXPLOSION
};

void			hud_draw(t_game *g);
void			hud_text(t_game *g);
void			game_message(t_game *g, const char *text);

void			player_init(t_game *g);
void			player_update(t_game *g, double dt);
double			player_height(const t_player *p);

void			input_install(t_game *g);
void			mouse_capture(t_game *g, int on);
void			game_pause(t_game *g, int on);
int				game_quit(t_game *g);

#endif
