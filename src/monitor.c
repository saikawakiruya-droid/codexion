#include <unistd.h>
#include "codexion.h"

/*
** Returns 1 if coder c burned out (and stops the simulation).
** Clears *done if c has not compiled enough times yet.
*/
static int	check_coder(t_sim *s, t_coder *c, int *done)
{
	long long	last;
	long long	now;
	int			count;

	pthread_mutex_lock(&c->state_mtx);
	last = c->last_start;
	count = c->compiles;
	now = now_us();
	pthread_mutex_unlock(&c->state_mtx);
	if (now - last > (long long)s->p.t_burn * 1000LL)
	{
		log_burnout(c);
		return (1);
	}
	if (count < s->p.required)
		*done = 0;
	return (0);
}

static void	notify_all(t_sim *s)
{
	int	i;

	i = 0;
	while (i < s->p.n)
		event_notify(&s->coders[i++].ev);
}

void	*monitor_routine(void *arg)
{
	t_sim	*s;
	int		i;
	int		done;

	s = (t_sim *)arg;
	wait_gate(s);
	while (!sim_stopped(s))
	{
		done = 1;
		i = 0;
		while (i < s->p.n && !check_coder(s, &s->coders[i], &done))
			i++;
		if (i == s->p.n && done)
			sim_set_stop(s);
		else if (i == s->p.n)
			usleep(MONITOR_PERIOD_US);
	}
	notify_all(s);
	return (NULL);
}
