#include "level.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
** Imports an .xpm file as an embeddable texture: keeps the quoted strings
** (header, colours, pixel rows) and drops the C wrapping and comments.
*/

static char	*quoted_content(const char *line)
{
	const char	*first;
	const char	*last;
	char		*out;

	if (!(first = strchr(line, '"')) || (last = strrchr(line, '"')) == first)
		return (NULL);
	if (!(out = malloc(last - first)))
		return (NULL);
	memcpy(out, first + 1, last - first - 1);
	out[last - first - 1] = '\0';
	return (out);
}

static int	expected_lines(const char *header)
{
	int	w;
	int	h;
	int	ncolors;
	int	cpp;

	if (sscanf(header, "%d %d %d %d", &w, &h, &ncolors, &cpp) != 4
		|| w < 1 || h < 1 || ncolors < 1 || cpp < 1)
		return (-1);
	return (1 + ncolors + h);
}

static int	fail(t_texdef *t, FILE *f, char *line)
{
	free(line);
	texdef_free(t);
	if (f)
		fclose(f);
	return (-1);
}

int			texdef_from_xpm_file(t_texdef *t, const char *name, const char *path)
{
	FILE	*f;
	char	*line;
	size_t	cap;
	char	*str;
	int		count;

	memset(t, 0, sizeof(*t));
	snprintf(t->name, TEX_NAME_LEN, "%s", name);
	line = NULL;
	cap = 0;
	count = 0;
	if (!(f = fopen(path, "r")))
		return (-1);
	while (getline(&line, &cap, f) >= 0)
	{
		if (!(str = quoted_content(line)))
			continue ;
		if (!t->xpm && ((t->nlines = expected_lines(str)) < 0
				|| !(t->xpm = calloc(t->nlines + 1, sizeof(char *)))))
		{
			free(str);
			return (fail(t, f, line));
		}
		t->xpm[count++] = str;
		if (count == t->nlines)
			break ;
	}
	if (!t->xpm || count != t->nlines)
		return (fail(t, f, line));
	free(line);
	fclose(f);
	return (0);
}
