#include "internal.h"

/*
** コーダーが burnout していれば true を返す(シミュレーションも止める)。
** 全員の達成はコーダー自身が判定する(log_debugging)ので、ここでは見ない。
*/
static bool	check_coder(t_simulation *simulation, t_coder *coder)
{
	long long	last;
	long long	now;

	pthread_mutex_lock(&coder->state_mutex);
	last = coder->last_start;
	now = now_nanoseconds();
	pthread_mutex_unlock(&coder->state_mutex);
	return (now - last
		> (long long)simulation->params.time_to_burnout * NS_PER_MS
		&& log_burnout(coder));
}

static void	notify_all(t_simulation *simulation)
{
	int	i;

	i = 0;
	while (i < simulation->params.number_of_coders)
		event_notify(&simulation->coders[i++].event);
}

/*
** burnout を見回り、止まったら(burnout か全員の達成)全コーダーを起こす。
*/
void	*monitor_routine(void *argument)
{
	t_simulation	*simulation;
	int				count;
	int				i;

	simulation = (t_simulation *)argument;
	count = simulation->params.number_of_coders;
	wait_gate(simulation);
	while (!simulation_stopped(simulation))
	{
		i = 0;
		while (i < count && !check_coder(simulation, &simulation->coders[i]))
			i++;
		if (i == count)
			usleep(MONITOR_PERIOD_MICROSECONDS);
	}
	notify_all(simulation);
	return (NULL);
}
