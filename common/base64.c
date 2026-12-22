#include "level.h"
#include <string.h>

/*
** Sounds are stored in the (text) level file as base64.
*/

static const char	g_b64[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t		base64_encode(const unsigned char *in, size_t len, char *out)
{
	size_t			i;
	size_t			o;
	unsigned int	v;

	i = 0;
	o = 0;
	while (i < len)
	{
		v = in[i] << 16;
		if (i + 1 < len)
			v |= in[i + 1] << 8;
		if (i + 2 < len)
			v |= in[i + 2];
		out[o++] = g_b64[(v >> 18) & 63];
		out[o++] = g_b64[(v >> 12) & 63];
		out[o++] = i + 1 < len ? g_b64[(v >> 6) & 63] : '=';
		out[o++] = i + 2 < len ? g_b64[v & 63] : '=';
		i += 3;
	}
	out[o] = '\0';
	return (o);
}

static int	b64_value(char c)
{
	const char	*p;

	if (c == '=' || !c || !(p = strchr(g_b64, c)))
		return (-1);
	return ((int)(p - g_b64));
}

/*
** Decodes a line (length multiple of 4); returns the number of bytes, or
** -1 on invalid input.
*/

long		base64_decode(const char *in, unsigned char *out)
{
	long	o;
	int		v[4];
	int		k;

	o = 0;
	while (*in)
	{
		k = -1;
		while (++k < 4)
		{
			if (!in[k] || (in[k] != '=' && (v[k] = b64_value(in[k])) < 0))
				return (-1);
			if (in[k] == '=')
				v[k] = -1;
		}
		if (v[0] < 0 || v[1] < 0)
			return (-1);
		out[o++] = (unsigned char)(v[0] << 2 | v[1] >> 4);
		if (v[2] >= 0)
			out[o++] = (unsigned char)((v[1] & 15) << 4 | v[2] >> 2);
		if (v[2] >= 0 && v[3] >= 0)
			out[o++] = (unsigned char)((v[2] & 3) << 6 | v[3]);
		in += 4;
	}
	return (o);
}
