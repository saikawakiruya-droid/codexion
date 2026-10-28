#include "codexion.h"

void	event_notify(t_event *event)
{
	pthread_mutex_lock(&event->mutex);
	event->flag = 1;
	pthread_cond_signal(&event->condition);
	pthread_mutex_unlock(&event->mutex);
}

/*
** Block until the event is notified or the absolute time `until`
** (microseconds, gettimeofday clock) is reached. until < 0 means no limit.
** The flag is consumed, so a notification sent before the wait started is
** never lost.
*/
void	event_wait(t_event *event, long long until)
{
	struct timespec	deadline;
	int				result;

	pthread_mutex_lock(&event->mutex);
	if (until >= 0)
		microseconds_to_timespec(until, &deadline);
	result = 0;
	while (!event->flag && result != ETIMEDOUT)
	{
		if (until < 0)
			result = pthread_cond_wait(&event->condition, &event->mutex);
		else if (now_microseconds() >= until)
			result = ETIMEDOUT;
		else
			result = pthread_cond_timedwait(&event->condition,
					&event->mutex, &deadline);
	}
	event->flag = 0;
	pthread_mutex_unlock(&event->mutex);
}

/* Interruptible sleep: returns early when the simulation stops. */
void	sleep_until(t_coder *coder, long long until)
{
	while (!simulation_stopped(coder->simulation)
		&& now_microseconds() < until)
		event_wait(&coder->event, until);
}

void	wait_stop(t_coder *coder)
{
	while (!simulation_stopped(coder->simulation))
		event_wait(&coder->event, -1);
}
