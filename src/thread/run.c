#include "internal.h"

void	wait_gate(t_simulation *simulation)
{
	pthread_mutex_lock(&simulation->simulation_mutex);
	while (!simulation->started)
		pthread_cond_wait(&simulation->gate, &simulation->simulation_mutex);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

/*
** All threads are created first and released together, so that every
** coder starts from the same timestamp. Every coder requests its dongles
** at time 0: these initial requests are posted here, before anyone runs,
** odd-numbered coders first, then by number. Their keys are all equal
** (edf: same deadline), so this posting order is the arrival order that
** decides the first arbitration, deterministically. With
** number_of_compiles_required == 0 every coder has already compiled
** "at least 0 times": the simulation is over at once.
*/
static void	open_gate(t_simulation *simulation)
{
	t_coder	*coder;
	int		count;
	int		i;

	simulation->start = now_microseconds();
	count = simulation->params.number_of_coders;
	i = 0;
	while (i < count)
	{
		coder = &simulation->coders[i];
		pthread_mutex_lock(&coder->state_mutex);
		coder->last_start = simulation->start;
		pthread_mutex_unlock(&coder->state_mutex);
		if (count > 1)
			coder_enqueue(coder);
		i += 2;
		if (i >= count && i % 2 == 0)
			i = 1;
	}
	pthread_mutex_lock(&simulation->simulation_mutex);
	if (simulation->params.number_of_compiles_required == 0)
		simulation->stop = 1;
	simulation->started = 1;
	pthread_cond_broadcast(&simulation->gate);
	pthread_mutex_unlock(&simulation->simulation_mutex);
}

int	simulation_run(t_simulation *simulation)
{
	t_coder	*coders;
	int		i;
	int		failed;

	coders = simulation->coders;
	if (pthread_create(&simulation->monitor, NULL, monitor_routine,
			simulation) != 0)
		return (1);
	failed = 0;
	i = 0;
	while (i < simulation->params.number_of_coders && !failed)
	{
		if (pthread_create(&coders[i].thread, NULL, coder_routine,
				&coders[i]) != 0)
			failed = 1;
		else
			i++;
	}
	if (failed)
		simulation_set_stop(simulation);
	open_gate(simulation);
	pthread_join(simulation->monitor, NULL);
	while (i-- > 0)
		pthread_join(coders[i].thread, NULL);
	return (failed);
}

int	simulation_stopped(t_simulation *simulation)
{
	int	stop;

	pthread_mutex_lock(&simulation->simulation_mutex);
	stop = simulation->stop;
	pthread_mutex_unlock(&simulation->simulation_mutex);
	return (stop);
}

void	simulation_set_stop(t_simulation *simulation)
{
	pthread_mutex_lock(&simulation->simulation_mutex);
	simulation->stop = 1;
	pthread_mutex_unlock(&simulation->simulation_mutex);
}
