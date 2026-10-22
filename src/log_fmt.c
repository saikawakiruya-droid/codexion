#include "codexion.h"

static int	put_num(char *buf, long long n)
{
	char	tmp[24];
	int		len;
	int		i;

	len = 0;
	if (n < 0)
		n = 0;
	tmp[len++] = '0' + n % 10;
	n /= 10;
	while (n > 0)
	{
		tmp[len++] = '0' + n % 10;
		n /= 10;
	}
	i = 0;
	while (i < len)
	{
		buf[i] = tmp[len - 1 - i];
		i++;
	}
	return (len);
}

/*
** Format one log line "timestamp_in_ms X msg\n" for coder c at absolute
** time ts (microseconds) into buf, which must have room for LOG_LINE_MAX
** bytes. Nothing is written to the output here. Returns the line length.
*/
int	log_fmt_line(char *buf, t_coder *c, long long ts, const char *msg)
{
	int	len;
	int	i;

	len = put_num(buf, (ts - c->sim->start) / 1000);
	buf[len++] = ' ';
	len += put_num(buf + len, c->idx + 1);
	buf[len++] = ' ';
	i = 0;
	while (msg[i] && len < LOG_LINE_MAX - 1)
		buf[len++] = msg[i++];
	buf[len++] = '\n';
	return (len);
}
