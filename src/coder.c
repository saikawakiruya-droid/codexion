#include "codexion.h"

/*
** With a single coder there is a single dongle on the table: the coder
** takes it, can never get a second one, and waits until it burns out.
*/
static void	*lone_coder(t_coder *c)
{
	t_dongle	*d;

	d = &c->sim->dongles[0];
	pthread_mutex_lock(&d->mtx);
	d->held = 1;
	pthread_mutex_unlock(&d->mtx);
	log_state(c, "has taken a dongle");
	wait_stop(c);
	pthread_mutex_lock(&d->mtx);
	d->held = 0;
	pthread_mutex_unlock(&d->mtx);
	return (NULL);
}

static void	compile_debug_refactor(t_coder *c)
{
	t_params	*p;
	long long	start;

	p = &c->sim->p;
	start = log_take(c);
	sleep_until(c, start + (long long)p->t_comp * 1000LL);
	log_state(c, "is debugging");
	coder_release(c);
	pthread_mutex_lock(&c->state_mtx);
	c->compiles++;
	pthread_mutex_unlock(&c->state_mtx);
	sleep_until(c, now_us() + (long long)p->t_debug * 1000LL);
	log_state(c, "is refactoring");
	sleep_until(c, now_us() + (long long)p->t_refac * 1000LL);
}

void	*coder_routine(void *arg)
{
	t_coder	*c;

	c = (t_coder *)arg;
	wait_gate(c->sim);
	if (c->sim->p.n == 1)
		return (lone_coder(c));
	while (coder_acquire(c))
		compile_debug_refactor(c);
	return (NULL);
}
