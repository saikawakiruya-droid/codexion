#include "codexion.h"

/*
** Arbitration, called with both dongle mutexes of the coder locked.
** A dongle is granted to the request at the top of its heap, and only
** when it is on the table and its cooldown has elapsed. A coder takes its
** two dongles together, so it needs to be first in both queues.
** Returns 0 if the coder may take both dongles now, -1 if it must wait
** for a notification, or the absolute time at which to look again (end of
** a dongle cooldown).
*/
static long long	check_take(t_coder *c, long long now)
{
	t_dongle	*l;
	t_dongle	*r;
	long long	ready;

	l = &c->sim->dongles[c->left];
	r = &c->sim->dongles[c->right];
	if (l->held || r->held)
		return (-1);
	if (heap_top_id(&l->queue) != c->idx || heap_top_id(&r->queue) != c->idx)
		return (-1);
	ready = l->avail_at;
	if (r->avail_at > ready)
		ready = r->avail_at;
	if (ready > now)
		return (ready);
	return (0);
}

/*
** Take both dongles at once (no hold-and-wait) and withdraw the request
** from both queues. The compile start is recorded by log_take(), when
** "is compiling" is printed.
*/
static void	take_dongles(t_coder *c)
{
	coder_dequeue(c);
	c->sim->dongles[c->left].held = 1;
	c->sim->dongles[c->right].held = 1;
}

/*
** One decision, taken with both dongle mutexes locked.
** Returns 1 if both dongles were taken, 0 if the simulation stopped (the
** request is withdrawn), 2 if the coder must wait; *wake then tells until
** when (-1: until notified).
*/
static int	attempt(t_coder *c, int *ids, long long *wake)
{
	int	res;

	lock_dongles(c->sim, ids, 2);
	*wake = -1;
	res = 2;
	if (sim_stopped(c->sim))
	{
		coder_dequeue(c);
		res = 0;
	}
	else
	{
		*wake = check_take(c, now_us());
		if (*wake == 0)
		{
			take_dongles(c);
			res = 1;
		}
	}
	unlock_dongles(c->sim, ids, 2);
	return (res);
}

/*
** Post a request (unless the initial one is still queued) and wait until
** the dongles grant it. Returns 1 when both dongles are held, 0 when the
** simulation stopped. Taking dongles changes the top of the neighbours'
** queues, so the neighbours are notified.
*/
int	coder_acquire(t_coder *c)
{
	int			ids[2];
	int			res;
	long long	wake;

	pair_ids(c, ids);
	coder_enqueue(c);
	res = attempt(c, ids, &wake);
	while (res == 2)
	{
		event_wait(&c->ev, wake);
		res = attempt(c, ids, &wake);
	}
	if (res == 1)
		notify_neighbours(c);
	return (res);
}
