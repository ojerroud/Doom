#include "doom.h"
#include <stdlib.h>
#include <string.h>

/*
** Keys are tracked as held/released. Auto-repeat is left on (it is a
** global X server setting): repeated press/release pairs arrive together
** and are both handled before the next frame, so they are harmless.
*/

#define EV_KEY_PRESS		2
#define EV_KEY_RELEASE		3
#define EV_MOTION			6
#define EV_FOCUS_OUT		10
#define EV_DESTROY			17
#define MASK_KEY_PRESS		(1L << 0)
#define MASK_KEY_RELEASE	(1L << 1)
#define MASK_MOTION			(1L << 6)
#define MASK_FOCUS			(1L << 21)
#define MASK_STRUCTURE		(1L << 17)

static int	key_index(int ks)
{
	if (ks == KS_Z || ks == KS_W || ks == KS_UP)
		return (K_FORWARD);
	if (ks == KS_S || ks == KS_DOWN)
		return (K_BACK);
	if (ks == KS_Q || ks == KS_A)
		return (K_STRAFE_L);
	if (ks == KS_D)
		return (K_STRAFE_R);
	if (ks == KS_LEFT)
		return (K_TURN_L);
	if (ks == KS_RIGHT)
		return (K_TURN_R);
	if (ks == KS_SPACE)
		return (K_JUMP);
	if (ks == KS_C || ks == KS_CTRL_L)
		return (K_CROUCH);
	if (ks == KS_SHIFT_L || ks == KS_SHIFT_R)
		return (K_RUN);
	return (-1);
}

void		mouse_capture(t_game *g, int on)
{
	g->mouse_captured = on;
	g->mouse_dx = 0;
	g->mouse_dy = 0;
#ifdef __linux__
	if (on)
	{
		mlx_mouse_hide(g->mlx, g->win);
		mlx_mouse_move(g->mlx, g->win, WIN_W / 2, WIN_H / 2);
	}
	else
		mlx_mouse_show(g->mlx, g->win);
#endif
}

static int	key_press(int ks, void *param)
{
	t_game	*g;
	int		k;

	g = param;
	if (g->state == STATE_MENU || g->state == STATE_BRIEFING)
		return (menu_key(g, ks));
	if (ks == KS_ESC)
	{
		if (g->paused)
			game_pause(g, 0);
		menu_open(g);
		return (0);
	}
	if (g->state != STATE_PLAY)
	{
		if (ks == KS_R || ks == KS_SPACE)
			game_restart(g);
		return (0);
	}
	if (ks == KS_P)
		game_pause(g, !g->paused);
	else if (g->paused)
		return (0);
	else if (ks == KS_TAB)
		mouse_capture(g, !g->mouse_captured);
	else if (ks == KS_F)
		g->p.fly = !g->p.fly;
	else if (ks == KS_E)
		world_use(g);
	else if ((k = key_index(ks)) >= 0)
		g->keys[k] = 1;
	return (0);
}

static int	key_release(int ks, void *param)
{
	t_game	*g;
	int		k;

	g = param;
	if ((k = key_index(ks)) >= 0)
		g->keys[k] = 0;
	return (0);
}

/*
** Mouse look: the pointer is put back in the middle of the window after
** each motion, the offset from the middle is the look delta.
*/

static int	mouse_motion(int x, int y, void *param)
{
	t_game	*g;
	int		dx;
	int		dy;

	g = param;
	if (!g->mouse_captured)
	{
		menu_hover(g, x, y);
		return (0);
	}
	dx = x - WIN_W / 2;
	dy = y - WIN_H / 2;
	if (!dx && !dy)
		return (0);
	g->mouse_dx += dx;
	g->mouse_dy += dy;
#ifdef __linux__
	mlx_mouse_move(g->mlx, g->win, WIN_W / 2, WIN_H / 2);
#endif
	return (0);
}

static int	mouse_button(int button, int x, int y, void *param)
{
	t_game	*g;

	g = param;
	if (g->state == STATE_MENU || g->state == STATE_BRIEFING)
		return (menu_mouse(g, button, x, y));
	if (button == 1 && g->paused)
		game_pause(g, 0);
	else if (button == 1 && !g->mouse_captured)
		mouse_capture(g, 1);
	else if (button == 1 && g->state == STATE_PLAY)
	{
		g->firing = 1;
		player_fire(g);
	}
	return (0);
}

static int	mouse_release(int button, int x, int y, void *param)
{
	(void)x;
	(void)y;
	if (button == 1)
		((t_game *)param)->firing = 0;
	return (0);
}

/*
** Pause: the game stops and the mouse is released, so that the window
** can be moved or another application used. It also happens by itself
** when the window loses the focus.
*/

void		game_pause(t_game *g, int on)
{
	memset(g->keys, 0, sizeof(g->keys));
	g->firing = 0;
	g->paused = on;
	g->pause_drawn = 0;
	mouse_capture(g, !on);
	audio_pause(g, on);
}

static int	focus_out(void *param)
{
	t_game	*g;

	g = param;
	if (!g->paused && g->state == STATE_PLAY)
		game_pause(g, 1);
	return (0);
}

static int	close_window(void *param)
{
	return (game_quit(param));
}

void		input_install(t_game *g)
{
	mlx_hook(g->win, EV_KEY_PRESS, MASK_KEY_PRESS, key_press, g);
	mlx_hook(g->win, EV_KEY_RELEASE, MASK_KEY_RELEASE, key_release, g);
	mlx_hook(g->win, EV_MOTION, MASK_MOTION, mouse_motion, g);
	mlx_hook(g->win, EV_FOCUS_OUT, MASK_FOCUS, focus_out, g);
	mlx_hook(g->win, 5, 1L << 3, mouse_release, g);
	mlx_hook(g->win, EV_DESTROY, MASK_STRUCTURE, close_window, g);
	mlx_mouse_hook(g->win, mouse_button, g);
}
