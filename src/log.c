#include <unistd.h>
#include "codexion.h"

/*
** Must be called with sim_mtx held, with ts = now_us() read inside the
** critical section so that printed timestamps never go backwards.
** Emits `takes` "has taken a dongle" lines followed by msg, all for coder
** c with timestamp ts, built in one local buffer and output by a single
** unbuffered write(): one system call per critical section keeps the time
** sim_mtx is held short, even when the output target is slow.
*/
static void	write_lines(t_coder *c, long long ts, const char *msg, int takes)
{
	char	buf[LOG_LINE_MAX * 3];
	int		len;

	len = 0;
	while (takes-- > 0)
		len += log_fmt_line(buf + len, c, ts, "has taken a dongle");
	len += log_fmt_line(buf + len, c, ts, msg);
	if (write(1, buf, len) < 0)
		return ;
}

void	log_state(t_coder *c, const char *msg)
{
	pthread_mutex_lock(&c->sim->sim_mtx);
	if (!c->sim->stop)
		write_lines(c, now_us(), msg, 0);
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
		write_lines(c, now, "burned out", 0);
		burned = 1;
	}
	pthread_mutex_unlock(&c->sim->sim_mtx);
	return (burned);
}

/*
** The coder holds both dongles: print the two "has taken a dongle" lines
** and "is compiling" with one timestamp and one write(). That timestamp is
** also recorded, in the same critical section, as the compile start
** (last_start, read by the monitor and used for the edf deadline).
** Returns that timestamp.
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
		write_lines(c, now, "is compiling", 2);
	}
	pthread_mutex_unlock(&c->sim->sim_mtx);
	return (now);
}
