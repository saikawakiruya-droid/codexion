#include "codexion.h"

void	wait_gate(t_sim *s)
{
	pthread_mutex_lock(&s->sim_mtx);
	while (!s->started)
		pthread_cond_wait(&s->gate, &s->sim_mtx);
	pthread_mutex_unlock(&s->sim_mtx);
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
static void	open_gate(t_sim *s)
{
	int	i;

	s->start = now_us();
	i = 0;
	while (i < s->p.n)
	{
		pthread_mutex_lock(&s->coders[i].state_mtx);
		s->coders[i].last_start = s->start;
		pthread_mutex_unlock(&s->coders[i].state_mtx);
		if (s->p.n > 1)
			coder_enqueue(&s->coders[i]);
		i += 2;
		if (i >= s->p.n && i % 2 == 0)
			i = 1;
	}
	pthread_mutex_lock(&s->sim_mtx);
	if (s->p.required == 0)
		s->stop = 1;
	s->started = 1;
	pthread_cond_broadcast(&s->gate);
	pthread_mutex_unlock(&s->sim_mtx);
}

int	sim_run(t_sim *s)
{
	int	i;
	int	err;

	if (pthread_create(&s->monitor, NULL, monitor_routine, s) != 0)
		return (1);
	err = 0;
	i = 0;
	while (i < s->p.n && !err)
	{
		if (pthread_create(&s->coders[i].thread, NULL, coder_routine,
				&s->coders[i]) != 0)
			err = 1;
		else
			i++;
	}
	if (err)
		sim_set_stop(s);
	open_gate(s);
	pthread_join(s->monitor, NULL);
	while (i-- > 0)
		pthread_join(s->coders[i].thread, NULL);
	return (err);
}

int	sim_stopped(t_sim *s)
{
	int	stop;

	pthread_mutex_lock(&s->sim_mtx);
	stop = s->stop;
	pthread_mutex_unlock(&s->sim_mtx);
	return (stop);
}

void	sim_set_stop(t_sim *s)
{
	pthread_mutex_lock(&s->sim_mtx);
	s->stop = 1;
	pthread_mutex_unlock(&s->sim_mtx);
}
