#include "editor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** The editor manages simple triggers: a button on a wall (SRC_USE) or a
** room you walk into (SRC_ENTER) moving the doors and lifts of a tag.
** Other triggers (messages, lights, timers...) written by tools are kept
** untouched, and their references fixed when rooms or things go away.
*/

static int	find(t_ed *e, int src, int a, int b)
{
	t_trigger	*t;
	int			i;

	i = -1;
	while (++i < e->lvl.ntriggers)
	{
		t = &e->lvl.triggers[i];
		if (t->src == src && t->a == a && (src != SRC_USE || t->b == b)
			&& t->action == ACT_TAG)
			return (i);
	}
	return (-1);
}

int			trigger_tag(t_ed *e, int src, int a, int b)
{
	int	i;

	i = find(e, src, a, b);
	return (i < 0 ? 0 : e->lvl.triggers[i].target);
}

static void	remove_trigger(t_ed *e, int i)
{
	memmove(&e->lvl.triggers[i], &e->lvl.triggers[i + 1],
		sizeof(t_trigger) * (e->lvl.ntriggers - i - 1));
	e->lvl.ntriggers--;
}

void		set_trigger_tag(t_ed *e, int src, int a, int b, int tag)
{
	t_trigger	*t;
	int			i;

	i = find(e, src, a, b);
	if (tag <= 0)
	{
		if (i >= 0)
			remove_trigger(e, i);
		return ;
	}
	if (i < 0)
	{
		if (!(e->lvl.triggers = realloc(e->lvl.triggers,
				sizeof(t_trigger) * (e->lvl.ntriggers + 1))))
			exit(1);
		i = e->lvl.ntriggers++;
		memset(&e->lvl.triggers[i], 0, sizeof(t_trigger));
	}
	t = &e->lvl.triggers[i];
	t->src = src;
	t->a = a;
	t->b = src == SRC_USE ? b : 0;
	t->action = ACT_TAG;
	t->target = tag;
	e->dirty = 1;
}

/*
** kind: SRC_ENTER for a deleted room (also covers SRC_USE), SRC_PICKUP for
** a deleted thing.
*/

void		triggers_item_deleted(t_ed *e, int kind, int index)
{
	t_trigger	*t;
	int			i;
	int			match;

	i = e->lvl.ntriggers;
	while (--i >= 0)
	{
		t = &e->lvl.triggers[i];
		match = kind == SRC_PICKUP ? t->src == SRC_PICKUP
			: (t->src == SRC_USE || t->src == SRC_ENTER);
		if (!match)
			continue ;
		if (t->a == index)
			remove_trigger(e, i);
		else if (t->a > index)
			t->a--;
	}
}

/*
** Before saving: buttons on edges that no longer exist are dropped.
*/

void		triggers_validate(t_ed *e)
{
	t_trigger	*t;
	int			i;

	i = e->lvl.ntriggers;
	while (--i >= 0)
	{
		t = &e->lvl.triggers[i];
		if (t->src == SRC_USE && (t->a >= e->lvl.nsectors
				|| t->b >= e->lvl.sectors[t->a].nverts))
			remove_trigger(e, i);
	}
}
