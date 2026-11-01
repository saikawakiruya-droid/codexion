#include "internal.h"

void	event_notify(t_event *event)
{
	pthread_mutex_lock(&event->mutex);
	event->flag = 1;
	pthread_cond_signal(&event->condition);
	pthread_mutex_unlock(&event->mutex);
}

/*
** イベントが通知されるか、絶対時刻 `until`(マイクロ秒、gettimeofday の時計)
** になるまで待つ。until < 0 は無期限。
** フラグを消費する方式なので、待ち始める前に送られた通知も失われない。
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

/* 中断できる sleep: シミュレーションが止まると早めに戻る。 */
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
