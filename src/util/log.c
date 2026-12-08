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
	if (!log_write_all(buffer, length))
	{
		coder->simulation->write_failed = 1;
		coder->simulation->stop = 1;
	}
}

void	log_state(t_coder *coder, const char *message)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
		write_lines(coder, now_nanoseconds(), message, 0);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

void	log_debugging(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (!simulation->stop)
	{
		write_lines(coder, now_nanoseconds(), "is debugging", 0);
		coder->compiles++;
		if (coder->compiles == simulation->params.number_of_compiles_required)
			simulation->finished_count++;
		if (simulation->finished_count == simulation->params.number_of_coders)
			simulation->stop = 1;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

bool	log_burnout(t_coder *coder)
{
	t_simulation	*simulation;
	long long		last;
	long long		now;
	bool			burned;

	simulation = coder->simulation;
	burned = false;
	pthread_mutex_lock(&simulation->simulation_mutex);
	pthread_mutex_lock(&coder->state_mutex);
	last = coder->last_start;
	pthread_mutex_unlock(&coder->state_mutex);
	now = now_nanoseconds();
	if (!simulation->stop && now - last
		> (long long)simulation->params.time_to_burnout * NS_PER_MS)
	{
		simulation->stop = 1;
		write_lines(coder, now, "burned out", 0);
		burned = true;
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (burned);
}

void	log_compile_start(t_coder *coder)
{
	long long	now;

	now = now_nanoseconds();
	pthread_mutex_lock(&coder->state_mutex);
	coder->last_start = now;
	pthread_mutex_unlock(&coder->state_mutex);
	write_lines(coder, now, "is compiling", 2);
}
