#include "internal.h"

/*
** コーダーが1人だとドングルも1本しかない。コーダーはそれを取るが、
** 2本目は決して取れないので、burnout するまで待つ。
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
	start = log_compile_start(coder);
	sleep_until(coder, start + (long long)params->time_to_compile * NS_PER_MS);
	log_debugging(coder);
	coder_release(coder);
	sleep_until(coder, now_nanoseconds()
		+ (long long)params->time_to_debug * NS_PER_MS);
	log_state(coder, "is refactoring");
	sleep_until(coder, now_nanoseconds()
		+ (long long)params->time_to_refactor * NS_PER_MS);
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
