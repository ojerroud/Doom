#include "doom.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/*
** HUD: weapon in hand (swaying while walking), health and ammo panels,
** inventory (data chips, keys), and timed messages. Shapes go into the
** frame buffer; texts are put on the window afterwards (hud_text).
*/

#define ICON		36
#define PANEL_W		230
#define PANEL_H		54
#define BAR_W		140
#define HELP_TIME	12.0

static void	darken_rect(t_game *g, int x0, int y0, int w, int h)
{
	int	x;
	int	y;
	int	*p;

	y = y0 - 1;
	while (++y < y0 + h)
	{
		x = x0 - 1;
		while (++x < x0 + w)
		{
			p = &g->fb[y * g->pitch + x];
			*p = (*p >> 1) & 0x7F7F7F;
		}
	}
	x = x0 - 1;
	while (++x < x0 + w)
	{
		g->fb[y0 * g->pitch + x] = 0x8090A0;
		g->fb[(y0 + h - 1) * g->pitch + x] = 0x8090A0;
	}
}

static void	blit(t_game *g, int tex, int x0, int y0, int size_w, int size_h,
				int dim)
{
	const t_tex	*t;
	int			x;
	int			y;
	int			c;

	if (tex < 0)
		return ;
	t = &g->tex[tex];
	y = -1;
	while (++y < size_h)
	{
		x = -1;
		while (++x < size_w)
		{
			if (x0 + x < 0 || x0 + x >= WIN_W || y0 + y < 0 || y0 + y >= WIN_H)
				continue ;
			c = t->px[(y * t->h / size_h) * t->pitch + x * t->w / size_w];
			if (!TRANSPARENT(c))
				g->fb[(y0 + y) * g->pitch + x0 + x] = dim ? shade(c, 0.25) : c;
		}
	}
}

static void	bar(t_game *g, int x0, int y0, int value, int max)
{
	int	w;
	int	x;
	int	y;
	int	color;

	w = BAR_W * value / max;
	color = value * 3 < max ? 0xE04040 : value * 3 < max * 2 ? 0xE0B040
		: 0x50D070;
	y = -1;
	while (++y < 10)
	{
		x = -1;
		while (++x < BAR_W)
			g->fb[(y0 + y) * g->pitch + x0 + x] = x < w ? color : 0x303030;
	}
}

static void	draw_weapon(t_game *g)
{
	int	bx;
	int	by;

	if (g->hud.weapon < 0)
		return ;
	bx = (int)(sin(g->bob) * 14);
	by = (int)(fabs(cos(g->bob)) * 10) + (g->muzzle > 0 ? 14 : 0);
	blit(g, g->muzzle > 0 && g->tex_muzzle >= 0 ? g->tex_muzzle
		: g->hud.weapon, WIN_W / 2 - 160 + bx, WIN_H - 220 + by, 320, 240, 0);
}

/*
** Red tint when hurt, and the whole view tinted when the game is over.
*/

static void	tint(t_game *g, int add, int keep)
{
	int	i;
	int	c;
	int	r;

	i = -1;
	while (++i < WIN_H * g->pitch)
	{
		c = g->fb[i];
		r = ((c >> 16) & 0xFF) * keep / 256 + ((add >> 16) & 0xFF);
		g->fb[i] = ((r > 255 ? 255 : r) << 16)
			| ((((c >> 8) & 0xFF) * keep / 256 + ((add >> 8) & 0xFF)) << 8)
			| ((c & 0xFF) * keep / 256 + (add & 0xFF));
	}
}

void		hud_draw(t_game *g)
{
	if (g->state == STATE_DEAD)
		tint(g, 0x500000, 110);
	else if (g->state == STATE_WON)
		tint(g, 0x003010, 110);
	else if (g->flash > 0)
		tint(g, ((int)(g->flash / DAMAGE_FLASH * 120) << 16), 200);
	if (g->state != STATE_PLAY)
		return ;
	draw_weapon(g);
	darken_rect(g, 16, WIN_H - PANEL_H - 16, PANEL_W, PANEL_H);
	blit(g, g->hud.icon[ITEM_MEDKIT], 24, WIN_H - PANEL_H - 7, ICON, ICON, 0);
	bar(g, 72 + 2, WIN_H - 40, g->health, HEALTH_MAX);
	darken_rect(g, WIN_W - PANEL_W - 16, WIN_H - PANEL_H - 16, PANEL_W,
		PANEL_H);
	blit(g, g->hud.icon[ITEM_AMMO], WIN_W - PANEL_W - 8, WIN_H - PANEL_H - 7,
		ICON, ICON, 0);
	bar(g, WIN_W - PANEL_W + 42, WIN_H - 40, g->ammo, AMMO_MAX);
	darken_rect(g, WIN_W - 196, 12, 180, 50);
	blit(g, g->hud.icon[ITEM_CHIP], WIN_W - 190, 18, ICON, ICON, 0);
	blit(g, g->hud.icon[ITEM_KEY_RED], WIN_W - 100, 18, ICON, ICON,
		!g->inventory[ITEM_KEY_RED]);
	blit(g, g->hud.icon[ITEM_KEY_BLUE], WIN_W - 58, 18, ICON, ICON,
		!g->inventory[ITEM_KEY_BLUE]);
}

static void	text(t_game *g, int x, int y, int color, const char *s)
{
	mlx_string_put(g->mlx, g->win, x, y, color, (char *)s);
}

static void	end_text(t_game *g)
{
	char	buf[96];
	int		y;

	y = WIN_H / 2 - 40;
	if (g->state == STATE_DEAD)
		text(g, WIN_W / 2 - 24, y, 0xFF8080, "YOU DIED");
	else
		text(g, WIN_W / 2 - 48, y, 0x80FFA0, "MISSION COMPLETE");
	snprintf(buf, sizeof(buf), "Time %d:%02d   Robots %d/%d   Secrets %d/%d"
		"   Chips %d", (int)g->time / 60, (int)g->time % 60, g->kills,
		g->robots_total, g->secrets_found, g->secrets_total,
		g->inventory[ITEM_CHIP]);
	text(g, WIN_W / 2 - (int)strlen(buf) * 3, y + 30, 0xFFFFFF, buf);
	text(g, WIN_W / 2 - 108, y + 60, 0xCCCCCC,
		"R or Space: play again - Esc: menu");
}

void		hud_text(t_game *g)
{
	char	buf[96];
	int		i;
	int		line;

	if (g->state != STATE_PLAY)
	{
		end_text(g);
		return ;
	}
	snprintf(buf, sizeof(buf), "HEALTH %d", g->health);
	text(g, 74, WIN_H - 50, 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "AMMO %d", g->ammo);
	text(g, WIN_W - PANEL_W + 44, WIN_H - 50, 0xFFFFFF, buf);
	snprintf(buf, sizeof(buf), "x %d", g->inventory[ITEM_CHIP]);
	text(g, WIN_W - 150, 42, 0xFFE080, buf);
	snprintf(buf, sizeof(buf), "Robots %d/%d   Secrets %d/%d", g->kills,
		g->robots_total, g->secrets_found, g->secrets_total);
	text(g, WIN_W - 190, 78, 0xC0C0FF, buf);
	line = 0;
	i = -1;
	while (++i < MSG_COUNT)
		if (g->msgs[i].until > g->time)
			text(g, WIN_W / 2 - (int)strlen(g->msgs[i].text) * 3,
				80 + 16 * line++, 0xFFFFFF, g->msgs[i].text);
	snprintf(buf, sizeof(buf), "%3.0f fps%s%s", g->fps,
		g->p.fly ? "   FLY" : "", g->p.crouched ? "   crouched" : "");
	text(g, 10, 20, 0xFFFFFF, buf);
	if (g->time < HELP_TIME)
	{
		text(g, 10, 38, 0xCCCCCC, "ZQSD/arrows move, mouse look, click fire,"
			" E use (doors, buttons)");
		text(g, 10, 54, 0xCCCCCC, "Space jump, C crouch, Shift run, P pause,"
			" Esc menu");
	}
}
