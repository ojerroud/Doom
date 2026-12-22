#include "doom.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/*
** The minilibx has no sound: effects and music are played by the system's
** command line player (paplay, pw-play, aplay or afplay), started in the
** background. The sounds come from the level file, written to a temporary
** directory when the level is loaded.
**
** DOOM_AUDIO=off disables sound; DOOM_AUDIO=<path> forces a player.
*/

static const char	*g_names[SND_COUNT] = {
	"shoot", "enemy_shoot", "explosion", "hit", "robot_hurt", "robot_death",
	"pickup", "door", "button", "hurt", "secret", "empty", "music"
};

static const char	*g_players[] = {
	"/usr/bin/paplay", "/usr/bin/pw-play", "/usr/bin/aplay", "/usr/bin/afplay"
};

#define HEARING_DIST	22.0
#define MUSIC_VOLUME	0.45
#define MUSIC_RETRY		5.0

int				audio_init(t_game *g)
{
	const char	*env;
	size_t		i;

	signal(SIGCHLD, SIG_IGN);
	env = getenv("DOOM_AUDIO");
	if (env && !strcmp(env, "off"))
		return (0);
	if (env && access(env, X_OK) == 0)
		snprintf(g->audio.player, sizeof(g->audio.player), "%s", env);
	i = 0;
	while (!g->audio.player[0] && i < sizeof(g_players) / sizeof(*g_players))
	{
		if (access(g_players[i], X_OK) == 0)
			snprintf(g->audio.player, sizeof(g->audio.player), "%s",
				g_players[i]);
		i++;
	}
	snprintf(g->audio.dir, sizeof(g->audio.dir), "/tmp/doom-nukem-XXXXXX");
	if (!g->audio.player[0] || !mkdtemp(g->audio.dir))
	{
		g->audio.dir[0] = '\0';
		return (0);
	}
	g->audio.enabled = 1;
	return (0);
}

/*
** Writes the level's sounds as files the player can open.
*/

void			audio_level(t_game *g)
{
	char	path[128];
	FILE	*f;
	int		i;
	int		s;

	i = -1;
	while (++i < SND_COUNT)
	{
		g->audio.have[i] = 0;
		if (!g->audio.enabled
			|| (s = level_find_sound(&g->lvl, g_names[i])) < 0)
			continue ;
		snprintf(path, sizeof(path), "%s/%s.wav", g->audio.dir, g_names[i]);
		if (!(f = fopen(path, "wb")))
			continue ;
		g->audio.have[i] = fwrite(g->lvl.sounds[s].data, 1,
			g->lvl.sounds[s].size, f) == g->lvl.sounds[s].size;
		g->audio.have[i] &= fclose(f) == 0;
	}
}

static int		spawn(t_game *g, int snd, double volume)
{
	char	path[128];
	char	vol[32];
	char	*name;
	int		pid;
	int		null;

	snprintf(path, sizeof(path), "%s/%s.wav", g->audio.dir, g_names[snd]);
	name = strrchr(g->audio.player, '/') ? strrchr(g->audio.player, '/') + 1
		: g->audio.player;
	if ((pid = fork()) != 0)
		return (pid < 0 ? 0 : pid);
	if ((null = open("/dev/null", O_WRONLY)) >= 0)
	{
		dup2(null, 1);
		dup2(null, 2);
	}
	if (!strcmp(name, "paplay"))
		snprintf(vol, sizeof(vol), "--volume=%d", (int)(volume * 65536));
	else if (!strcmp(name, "afplay"))
		snprintf(vol, sizeof(vol), "%.2f", volume);
	else
		snprintf(vol, sizeof(vol), "--volume=%.2f", volume);
	if (!strcmp(name, "aplay"))
		execl(g->audio.player, name, "-q", path, (char *)NULL);
	else if (!strcmp(name, "afplay"))
		execl(g->audio.player, name, "-v", vol, path, (char *)NULL);
	else
		execl(g->audio.player, name, vol, path, (char *)NULL);
	_exit(127);
}

void			audio_play(t_game *g, int snd, double volume)
{
	if (g->audio.enabled && snd >= 0 && snd < SND_COUNT && g->audio.have[snd]
		&& volume > 0.02)
		spawn(g, snd, fmin(1, volume));
}

void			audio_play_at(t_game *g, int snd, t_vec2 where)
{
	double	d;

	d = hypot(where.x - g->p.pos.x, where.y - g->p.pos.y);
	audio_play(g, snd, 1 - d / HEARING_DIST);
}

static double	seconds(void)
{
	struct timespec	ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (ts.tv_sec + ts.tv_nsec / 1e9);
}

/*
** The music is restarted whenever its player has finished (loop), but not
** more often than every few seconds: a player that fails at once must not
** be started again at every frame.
*/

void			audio_update(t_game *g)
{
	if (!g->audio.enabled || !g->audio.have[SND_MUSIC]
		|| g->audio.music_paused)
		return ;
	if (g->audio.music_pid > 0 && (kill(g->audio.music_pid, 0) == 0
			|| errno != ESRCH))
		return ;
	if (g->audio.music_pid > 0 && seconds() - g->audio.music_started
		< MUSIC_RETRY)
		return ;
	g->audio.music_pid = spawn(g, SND_MUSIC, MUSIC_VOLUME);
	g->audio.music_started = seconds();
}

void			audio_pause(t_game *g, int on)
{
	g->audio.music_paused = on;
	if (g->audio.music_pid > 0)
		kill(g->audio.music_pid, on ? SIGSTOP : SIGCONT);
}

void			audio_quit(t_game *g)
{
	char	path[128];
	int		i;

	if (g->audio.music_pid > 0)
	{
		kill(g->audio.music_pid, SIGCONT);
		kill(g->audio.music_pid, SIGTERM);
	}
	g->audio.music_pid = 0;
	if (!g->audio.dir[0])
		return ;
	i = -1;
	while (++i < SND_COUNT)
	{
		snprintf(path, sizeof(path), "%s/%s.wav", g->audio.dir, g_names[i]);
		unlink(path);
	}
	rmdir(g->audio.dir);
	g->audio.dir[0] = '\0';
	g->audio.enabled = 0;
}
