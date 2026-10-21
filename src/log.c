#include <unistd.h>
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
** Must be called with sim_mtx held, with ts = now_us() read inside the
** critical section so that printed timestamps never go backwards, and the
** whole line is emitted by a single unbuffered write().
*/
static void	write_line(t_sim *s, long long ts, int id, const char *msg)
{
	char	buf[96];
	int		len;
	int		i;

	len = put_num(buf, (ts - s->start) / 1000);
	buf[len++] = ' ';
	len += put_num(buf + len, id);
	buf[len++] = ' ';
	i = 0;
	while (msg[i] && len < (int) sizeof(buf) - 1)
		buf[len++] = msg[i++];
	buf[len++] = '\n';
	if (write(1, buf, len) < 0)
		return ;
}

void	log_state(t_coder *c, const char *msg)
{
	pthread_mutex_lock(&c->sim->sim_mtx);
	if (!c->sim->stop)
		write_line(c->sim, now_us(), c->idx + 1, msg);
	pthread_mutex_unlock(&c->sim->sim_mtx);
}

/*
** Called by the monitor when coder c looks overdue. The deadline is checked
** again inside the sim_mtx section, because the coder may have printed
** "is compiling" (and saved its new compile start, see log_take) in the
** meantime. If it is still overdue, the simulation is stopped and the
** burnout printed atomically: since every other log line checks `stop`
** under the same mutex, this is guaranteed to be the last line.
** Returns 1 if the coder burned out.
*/
int	log_burnout(t_coder *c)
{
	long long	last;
	long long	now;
	int			burned;

	burned = 0;
	pthread_mutex_lock(&c->sim->sim_mtx);
	pthread_mutex_lock(&c->state_mtx);
	last = c->last_start;
	pthread_mutex_unlock(&c->state_mtx);
	now = now_us();
	if (!c->sim->stop && now - last > (long long)c->sim->p.t_burn * 1000LL)
	{
		c->sim->stop = 1;
		write_line(c->sim, now, c->idx + 1, "burned out");
		burned = 1;
	}
	pthread_mutex_unlock(&c->sim->sim_mtx);
	return (burned);
}

/*
** The coder holds both dongles: print the two "has taken a dongle" lines
** and "is compiling" with one timestamp, which is also recorded as the
** compile start (last_start, read by the monitor and used for the edf
** deadline). Returns that timestamp.
*/
long long	log_take(t_coder *c)
{
	long long	now;

	pthread_mutex_lock(&c->sim->sim_mtx);
	now = now_us();
	if (!c->sim->stop)
	{
		pthread_mutex_lock(&c->state_mtx);
		c->last_start = now;
		pthread_mutex_unlock(&c->state_mtx);
		write_line(c->sim, now, c->idx + 1, "has taken a dongle");
		write_line(c->sim, now, c->idx + 1, "has taken a dongle");
		write_line(c->sim, now, c->idx + 1, "is compiling");
	}
	pthread_mutex_unlock(&c->sim->sim_mtx);
	return (now);
}
