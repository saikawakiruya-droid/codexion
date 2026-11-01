#include "internal.h"

/*
** Arbitration, called with both dongle mutexes of the coder locked.
** A dongle is granted to the request at the top of its heap, and only
** when it is on the table and its cooldown has elapsed. A coder takes its
** two dongles together, so it needs to be first in both queues.
** Returns 0 if the coder may take both dongles now, -1 if it must wait
** for a notification, or the absolute time at which to look again (end of
** a dongle cooldown).
*/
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

/*
** Take both dongles at once (no hold-and-wait) and withdraw the request
** from both queues. The compile start is recorded by log_take(), when
** "is compiling" is printed.
*/
static void	take_dongles(t_coder *coder)
{
	coder_dequeue(coder);
	coder->simulation->dongles[coder->left].held = 1;
	coder->simulation->dongles[coder->right].held = 1;
}

/*
** One decision, taken with both dongle mutexes locked.
** Returns 1 if both dongles were taken, 0 if the simulation stopped (the
** request is withdrawn), 2 if the coder must wait; *wake then tells until
** when (-1: until notified).
*/
static int	attempt(t_coder *coder, int *dongle_ids, long long *wake)
{
	int	result;

	lock_dongles(coder->simulation, dongle_ids, 2);
	*wake = -1;
	result = 2;
	if (simulation_stopped(coder->simulation))
	{
		coder_dequeue(coder);
		result = 0;
	}
	else
	{
		*wake = check_take(coder, now_microseconds());
		if (*wake == 0)
		{
			take_dongles(coder);
			result = 1;
		}
	}
	unlock_dongles(coder->simulation, dongle_ids, 2);
	return (result);
}

/*
** Post a request (unless the initial one is still queued) and wait until
** the dongles grant it. Returns 1 when both dongles are held, 0 when the
** simulation stopped. Taking dongles changes the top of the neighbours'
** queues, so the neighbours are notified.
*/
int	coder_acquire(t_coder *coder)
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
	return (result);
}
