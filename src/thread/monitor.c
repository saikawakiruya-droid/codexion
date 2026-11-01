#include "internal.h"

/*
** コーダーが burnout していれば 1 を返す(シミュレーションも止める)。
** まだ必要な回数コンパイルしていなければ *done を 0 にする。
*/
static int	check_coder(t_simulation *simulation, t_coder *coder, int *done)
{
	long long	last;
	long long	now;
	int			count;

	pthread_mutex_lock(&coder->state_mutex);
	last = coder->last_start;
	count = coder->compiles;
	now = now_microseconds();
	pthread_mutex_unlock(&coder->state_mutex);
	if (now - last > (long long)simulation->params.time_to_burnout * 1000LL
		&& log_burnout(coder))
		return (1);
	if (count < simulation->params.number_of_compiles_required)
		*done = 0;
	return (0);
}

static void	notify_all(t_simulation *simulation)
{
	int	i;

	i = 0;
	while (i < simulation->params.number_of_coders)
		event_notify(&simulation->coders[i++].event);
}

void	*monitor_routine(void *argument)
{
	t_simulation	*simulation;
	int				count;
	int				i;
	int				done;

	simulation = (t_simulation *)argument;
	count = simulation->params.number_of_coders;
	wait_gate(simulation);
	while (!simulation_stopped(simulation))
	{
		done = 1;
		i = 0;
		while (i < count && !check_coder(simulation, &simulation->coders[i],
				&done))
			i++;
		if (i == count && done)
			simulation_set_stop(simulation);
		else if (i == count)
			usleep(MONITOR_PERIOD_MICROSECONDS);
	}
	notify_all(simulation);
	return (NULL);
}
