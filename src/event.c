#include <errno.h>
#include "codexion.h"

void	event_notify(t_event *ev)
{
	pthread_mutex_lock(&ev->mtx);
	ev->flag = 1;
	pthread_cond_signal(&ev->cond);
	pthread_mutex_unlock(&ev->mtx);
}

/*
** Block until the event is notified or the absolute time `until`
** (microseconds, gettimeofday clock) is reached. until < 0 means no limit.
** The flag is consumed, so a notification sent before the wait started is
** never lost.
*/
void	event_wait(t_event *ev, long long until)
{
	struct timespec	ts;
	int				ret;

	pthread_mutex_lock(&ev->mtx);
	if (until >= 0)
		us_to_ts(until, &ts);
	ret = 0;
	while (!ev->flag && ret != ETIMEDOUT)
	{
		if (until < 0)
			ret = pthread_cond_wait(&ev->cond, &ev->mtx);
		else if (now_us() >= until)
			ret = ETIMEDOUT;
		else
			ret = pthread_cond_timedwait(&ev->cond, &ev->mtx, &ts);
	}
	ev->flag = 0;
	pthread_mutex_unlock(&ev->mtx);
}

/* Interruptible sleep: returns early when the simulation stops. */
void	sleep_until(t_coder *c, long long until)
{
	while (!sim_stopped(c->sim) && now_us() < until)
		event_wait(&c->ev, until);
}

void	wait_stop(t_coder *c)
{
	while (!sim_stopped(c->sim))
		event_wait(&c->ev, -1);
}
