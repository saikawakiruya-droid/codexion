#include "internal.h"

/*
** With a single coder there is a single dongle on the table: the coder
** takes it, can never get a second one, and waits until it burns out.
*/
static void	*lone_coder(t_coder *coder)
{
	t_dongle	*dongle;

	dongle = &coder->simulation->dongles[0];
	pthread_mutex_lock(&dongle->mutex);
	dongle->held = 1;
	pthread_mutex_unlock(&dongle->mutex);
	log_state(coder, "has taken a dongle");
	wait_stop(coder);
	pthread_mutex_lock(&dongle->mutex);
	dongle->held = 0;
	pthread_mutex_unlock(&dongle->mutex);
	return (NULL);
}

static void	compile_debug_refactor(t_coder *coder)
{
	t_params	*params;
	long long	start;

	params = &coder->simulation->params;
	start = log_take(coder);
	sleep_until(coder, start + (long long)params->time_to_compile * 1000LL);
	log_state(coder, "is debugging");
	coder_release(coder);
	pthread_mutex_lock(&coder->state_mutex);
	coder->compiles++;
	pthread_mutex_unlock(&coder->state_mutex);
	sleep_until(coder, now_microseconds()
		+ (long long)params->time_to_debug * 1000LL);
	log_state(coder, "is refactoring");
	sleep_until(coder, now_microseconds()
		+ (long long)params->time_to_refactor * 1000LL);
}

void	*coder_routine(void *argument)
{
	t_coder	*coder;

	coder = (t_coder *)argument;
	wait_gate(coder->simulation);
	if (coder->simulation->params.number_of_coders == 1)
		return (lone_coder(coder));
	while (coder_acquire(coder))
		compile_debug_refactor(coder);
	return (NULL);
}
