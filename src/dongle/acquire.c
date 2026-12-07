#include "internal.h"

static long long	check_take(t_coder *coder, long long now)
{
	t_dongle	*left;
	t_dongle	*right;
	long long	ready;

	left = &coder->simulation->dongles[coder->left];
	right = &coder->simulation->dongles[coder->right];
	if (left->held || right->held)
		return (-1);
	if (heap_top_id(&left->queue) != coder->index
		|| heap_top_id(&right->queue) != coder->index)
		return (-1);
	ready = left->available_at;
	if (right->available_at > ready)
		ready = right->available_at;
	if (ready > now)
		return (ready);
	return (0);
}

static void	take_dongles(t_coder *coder)
{
	coder_dequeue(coder);
	coder->simulation->dongles[coder->left].held = 1;
	coder->simulation->dongles[coder->right].held = 1;
	log_compile_start(coder);
}

static int	attempt(t_coder *coder, int *dongle_ids, long long *wake)
{
	t_simulation	*simulation;
	int				result;

	simulation = coder->simulation;
	lock_dongles(simulation, dongle_ids, 2);
	pthread_mutex_lock(&simulation->simulation_mutex);
	*wake = -1;
	result = 2;
	if (simulation->stop)
	{
		coder_dequeue(coder);
		result = 0;
	}
	else
	{
		*wake = check_take(coder, now_nanoseconds());
		if (*wake == 0)
		{
			take_dongles(coder);
			result = 1;
		}
	}
	pthread_mutex_unlock(&simulation->simulation_mutex);
	unlock_dongles(simulation, dongle_ids, 2);
	return (result);
}

bool	coder_acquire(t_coder *coder)
{
	int			dongle_ids[2];
	int			result;
	long long	wake;

	pair_dongle_ids(coder, dongle_ids);
	coder_enqueue(coder);
	result = attempt(coder, dongle_ids, &wake);
	while (result == 2)
	{
		event_wait(&coder->event, wake);
		result = attempt(coder, dongle_ids, &wake);
	}
	if (result == 1)
		notify_neighbours(coder);
	return (result == 1);
}
