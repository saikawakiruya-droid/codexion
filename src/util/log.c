#include "internal.h"

/*
** Must be called with simulation_mutex held, with timestamp =
** now_microseconds() read inside the critical section so that printed
** timestamps never go backwards. Emits `takes` "has taken a dongle" lines
** followed by message, all for this coder with this timestamp, built in one
** local buffer and output by a single unbuffered write(): one system call
** per critical section keeps the time simulation_mutex is held short, even
** when the output target is slow.
*/
static void	write_lines(t_coder *coder, long long timestamp,
	const char *message, int takes)
{
	char	buffer[LOG_LINE_MAX * 3];
	int		length;

	length = 0;
	while (takes-- > 0)
		length += log_format_line(buffer + length, coder, timestamp,
				"has taken a dongle");
	length += log_format_line(buffer + length, coder, timestamp, message);
	if (write(1, buffer, length) < 0)
		return ;
}

void	log_state(t_coder *coder, const char *message)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
		write_lines(coder, now_microseconds(), message, 0);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

/*
** Called by the monitor when the coder looks overdue. The deadline is
** checked again inside the simulation_mutex section, because the coder may
** have printed "is compiling" (and saved its new compile start, see
** log_take) in the meantime. If it is still overdue, the simulation is
** stopped and the burnout printed atomically: since every other log line
** checks `stop` under the same mutex, this is guaranteed to be the last
** line. Returns 1 if the coder burned out.
*/
int	log_burnout(t_coder *coder)
{
	t_simulation	*simulation;
	long long		last;
	long long		now;
	int				burned;

	simulation = coder->simulation;
	burned = 0;
	pthread_mutex_lock(&simulation->simulation_mutex);
	pthread_mutex_lock(&coder->state_mutex);
	last = coder->last_start;
	pthread_mutex_unlock(&coder->state_mutex);
	now = now_microseconds();
	if (!simulation->stop && now - last
		> (long long)simulation->params.time_to_burnout * 1000LL)
	{
		simulation->stop = 1;
		write_lines(coder, now, "burned out", 0);
		burned = 1;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (burned);
}

/*
** The coder holds both dongles: print the two "has taken a dongle" lines
** and "is compiling" with one timestamp and one write(). That timestamp is
** also recorded, in the same critical section, as the compile start
** (last_start, read by the monitor and used for the edf deadline).
** Returns that timestamp.
*/
long long	log_take(t_coder *coder)
{
	t_simulation	*simulation;
	long long		now;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	now = now_microseconds();
	if (!simulation->stop)
	{
		pthread_mutex_lock(&coder->state_mutex);
		coder->last_start = now;
		pthread_mutex_unlock(&coder->state_mutex);
		write_lines(coder, now, "is compiling", 2);
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (now);
}
