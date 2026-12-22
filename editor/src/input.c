#include "editor.h"
#include <math.h>
#include <stdio.h>

#define EV_KEY_PRESS		2
#define EV_KEY_RELEASE		3
#define EV_BUTTON_PRESS		4
#define EV_BUTTON_RELEASE	5
#define EV_MOTION			6
#define EV_EXPOSE			12
#define EV_DESTROY			17
#define BTN_LEFT			1
#define BTN_MIDDLE			2
#define BTN_RIGHT			3
#define BTN_WHEEL_UP		4
#define BTN_WHEEL_DOWN		5
#define PAN_STEP			40

static void	set_tool(t_ed *e, int tool)
{
	e->tool = tool;
	e->ndraft = 0;
	e->msg[0] = '\0';
}

static void	escape(t_ed *e)
{
	if (e->ndraft > 0)
		e->ndraft = 0;
	else if (e->selected >= 0)
		e->selected = -1;
	else if (!e->dirty || e->quit_armed)
		editor_quit(e);
	else
	{
		e->quit_armed = 1;
		message(e, "unsaved changes: Ctrl+S to save, Esc again to quit");
		return ;
	}
	e->quit_armed = 0;
}

static int	key_press(int ks, void *param)
{
	t_ed	*e;

	e = param;
	e->redraw = 1;
	if (ks == KS_CTRL_L || ks == KS_CTRL_R)
		e->ctrl = 1;
	else if (ks == KS_ESC)
		escape(e);
	else if (ks == KS_S && e->ctrl)
		editor_save(e);
	else if (ks == KS_F5)
		editor_play(e);
	else if (ks == KS_D)
		set_tool(e, TOOL_DRAW);
	else if (ks == KS_E)
		set_tool(e, TOOL_SELECT);
	else if (ks == KS_P)
		set_tool(e, TOOL_START);
	else if (ks == KS_T)
		set_tool(e, TOOL_THINGS);
	else if (ks == KS_W)
		set_tool(e, TOOL_WALLS);
	else if ((ks == KS_DELETE || ks == KS_BACKSPACE)
		&& e->tool == TOOL_THINGS)
		thing_delete(e, e->sel_thing);
	else if (ks == KS_RETURN && e->tool == TOOL_DRAW)
		draft_close(e);
	else if (ks == KS_BACKSPACE && e->ndraft > 0)
		e->ndraft--;
	else if ((ks == KS_DELETE || ks == KS_BACKSPACE) && e->selected >= 0
		&& e->tool != TOOL_WALLS)
		sector_delete(e, e->selected);
	else if (ks == KS_LEFT || ks == KS_RIGHT)
		e->origin.x += (ks == KS_RIGHT ? PAN_STEP : -PAN_STEP) / e->zoom;
	else if (ks == KS_UP || ks == KS_DOWN)
		e->origin.y += (ks == KS_DOWN ? PAN_STEP : -PAN_STEP) / e->zoom;
	return (0);
}

static int	key_release(int ks, void *param)
{
	t_ed	*e;

	e = param;
	if (ks == KS_CTRL_L || ks == KS_CTRL_R)
		e->ctrl = 0;
	return (0);
}

static void	map_left_click(t_ed *e, int x, int y)
{
	int	s;

	if (e->tool == TOOL_DRAW)
		draft_add(e, e->cursor);
	else if (e->tool == TOOL_THINGS)
	{
		if ((e->sel_thing = pick_thing(e, x, y)) >= 0)
		{
			e->drag_thing = e->sel_thing;
			e->drag_from = e->lvl.things[e->sel_thing].pos;
		}
		else
			thing_add(e, e->cursor);
	}
	else if (e->tool == TOOL_WALLS)
		e->wall_sector = pick_edge(e, x, y, &e->wall_edge);
	else if (e->tool == TOOL_START)
	{
		if (level_find_sector(&e->lvl, e->cursor) < 0)
			message(e, "the start must be inside a room");
		else
		{
			e->lvl.start = e->cursor;
			e->dirty = 1;
		}
	}
	else if ((e->drag_vertex = pick_vertex(e, x, y)) >= 0)
		e->drag_from = e->lvl.verts[e->drag_vertex];
	else
	{
		s = pick_sector(e, to_world(e, x, y));
		e->selected = s;
		props_from_sector(e, s);
	}
}

static int	button_press(int button, int x, int y, void *param)
{
	t_ed	*e;
	t_vec2	w;

	e = param;
	e->redraw = 1;
	if (button == BTN_WHEEL_UP || button == BTN_WHEEL_DOWN)
	{
		if (x < MAP_W && y < MAP_H)
			view_zoom(e, button == BTN_WHEEL_UP ? 1.15 : 1 / 1.15, x, y);
	}
	else if (x >= MAP_W)
		panel_click(e, x, y);
	else if (y >= MAP_H)
		;
	else if (button == BTN_LEFT)
	{
		e->cursor = snap(e, x, y);
		map_left_click(e, x, y);
	}
	else if (button == BTN_RIGHT && e->tool == TOOL_THINGS
		&& e->sel_thing >= 0)
		thing_aim(e, e->sel_thing, to_world(e, x, y));
	else if (button == BTN_RIGHT && e->tool == TOOL_START)
	{
		w = to_world(e, x, y);
		e->lvl.start_angle = atan2(w.y - e->lvl.start.y, w.x - e->lvl.start.x)
			* 180 / M_PI;
		e->dirty = 1;
	}
	else if (button == BTN_RIGHT || button == BTN_MIDDLE)
	{
		e->panning = 1;
		e->pan_x = x;
		e->pan_y = y;
	}
	return (0);
}

static int	button_release(int button, int x, int y, void *param)
{
	t_ed	*e;

	(void)x;
	(void)y;
	e = param;
	e->redraw = 1;
	if (button == BTN_RIGHT || button == BTN_MIDDLE)
		e->panning = 0;
	if (button == BTN_LEFT && e->drag_thing >= 0)
	{
		if (level_find_sector(&e->lvl, e->lvl.things[e->drag_thing].pos) < 0)
		{
			e->lvl.things[e->drag_thing].pos = e->drag_from;
			message(e, "things must stay inside a room");
		}
		e->drag_thing = -1;
	}
	if (button != BTN_LEFT || e->drag_vertex < 0)
		return (0);
	if (!vertex_move_valid(e, e->drag_vertex))
	{
		e->lvl.verts[e->drag_vertex] = e->drag_from;
		message(e, "a wall would cross another one: move cancelled");
	}
	else if (e->lvl.verts[e->drag_vertex].x != e->drag_from.x
		|| e->lvl.verts[e->drag_vertex].y != e->drag_from.y)
		e->dirty = 1;
	e->drag_vertex = -1;
	level_relink(e);
	if (e->selected >= e->lvl.nsectors)
		e->selected = -1;
	return (0);
}

static int	motion(int x, int y, void *param)
{
	t_ed	*e;

	e = param;
	if (e->panning)
	{
		e->origin.x -= (x - e->pan_x) / e->zoom;
		e->origin.y -= (y - e->pan_y) / e->zoom;
		e->pan_x = x;
		e->pan_y = y;
	}
	e->mouse_x = x;
	e->mouse_y = y;
	e->cursor = snap(e, x, y);
	e->hover_vertex = e->tool == TOOL_SELECT ? pick_vertex(e, x, y) : -1;
	if (e->drag_vertex >= 0)
		e->lvl.verts[e->drag_vertex] = e->cursor;
	if (e->drag_thing >= 0)
	{
		e->lvl.things[e->drag_thing].pos = e->cursor;
		e->dirty = 1;
	}
	e->redraw = 1;
	return (0);
}

static int	expose(void *param)
{
	((t_ed *)param)->redraw = 1;
	return (0);
}

static int	close_window(void *param)
{
	return (editor_quit(param));
}

void		input_install(t_ed *e)
{
	mlx_hook(e->win, EV_KEY_PRESS, 1L << 0, key_press, e);
	mlx_hook(e->win, EV_KEY_RELEASE, 1L << 1, key_release, e);
	mlx_hook(e->win, EV_BUTTON_PRESS, 1L << 2, button_press, e);
	mlx_hook(e->win, EV_BUTTON_RELEASE, 1L << 3, button_release, e);
	mlx_hook(e->win, EV_MOTION, 1L << 6, motion, e);
	mlx_hook(e->win, EV_EXPOSE, 1L << 15, expose, e);
	mlx_hook(e->win, EV_DESTROY, 1L << 17, close_window, e);
}
