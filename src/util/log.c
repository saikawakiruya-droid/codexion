#include "internal.h"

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

void	log_debugging(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
	{
		write_lines(coder, now_microseconds(), "is debugging", 0);
		coder->compiles++;
		if (coder->compiles == simulation->params.number_of_compiles_required)
			simulation->finished_count++;
		if (simulation->finished_count == simulation->params.number_of_coders)
			simulation->stop = 1;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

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
