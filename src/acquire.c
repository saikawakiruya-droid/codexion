#include "codexion.h"

/*
** Would using dongle d until `finish` delay a request that the dongle's
** queue ranks before ours? The only other coder that can queue on d is
** the neighbour sharing it. That neighbour cannot start before its other
** dongle becomes available (avail_at, which for a held dongle is the
** predicted end of the holder's compile plus cooldown). If we are done
** with d by then, we do not delay it, so we may use d ("backfilling").
*/
static int	delays_other(t_coder *c, int d, long long finish)
{
	t_sim	*s;
	t_coder	*u;
	int		top;
	int		other;

	s = c->sim;
	top = heap_top_id(&s->dongles[d].queue);
	if (top < 0 || top == c->idx)
		return (0);
	u = &s->coders[top];
	other = u->left;
	if (other == d)
		other = u->right;
	return (s->dongles[other].avail_at + BACKFILL_TOL_US < finish);
}

/*
** Must be called with the whole dongle window locked.
** Returns 0 if the coder may take both dongles now, -1 if it must wait
** for a notification, or the absolute time at which to look again
** (end of a dongle cooldown).
*/
static long long	check_take(t_coder *c, long long now)
{
	t_dongle	*l;
	t_dongle	*r;
	long long	ready;
	long long	finish;

	l = &c->sim->dongles[c->left];
	r = &c->sim->dongles[c->right];
	if (l->held || r->held)
		return (-1);
	ready = l->avail_at;
	if (r->avail_at > ready)
		ready = r->avail_at;
	if (ready < now)
		ready = now;
	finish = ready + ((long long)c->sim->p.t_comp
			+ c->sim->p.cooldown) * 1000LL;
	if (delays_other(c, c->left, finish) || delays_other(c, c->right, finish))
		return (-1);
	if (ready > now)
		return (ready);
	return (0);
}

/*
** Take both dongles at once (no hold-and-wait). The predicted end of use
** (now + compile + cooldown) is published in avail_at so that neighbours
** can tell whether they would delay us. The actual compile start is
** recorded by log_take(), when "is compiling" is printed.
*/
static void	take_dongles(t_coder *c)
{
	long long	until;
	t_dongle	*d;

	until = now_us()
		+ ((long long)c->sim->p.t_comp + c->sim->p.cooldown) * 1000LL;
	coder_dequeue(c);
	d = &c->sim->dongles[c->left];
	d->held = 1;
	d->avail_at = until;
	d = &c->sim->dongles[c->right];
	d->held = 1;
	d->avail_at = until;
}

/*
** One decision, taken with the whole dongle window locked.
** Returns 1 if both dongles were taken, 0 if the simulation stopped (the
** request is withdrawn), 2 if the coder must wait; *wake then tells until
** when (-1: until notified).
*/
static int	attempt(t_coder *c, int *ids, int cnt, long long *wake)
{
	int	res;

	lock_dongles(c->sim, ids, cnt);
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
	unlock_dongles(c->sim, ids, cnt);
	return (res);
}

/* Returns 1 when both dongles are held, 0 when the simulation stopped. */
int	coder_acquire(t_coder *c)
{
	int			ids[4];
	int			cnt;
	int			res;
	long long	wake;

	cnt = dongle_window(c, ids);
	coder_enqueue(c);
	res = attempt(c, ids, cnt, &wake);
	while (res == 2)
	{
		event_wait(&c->ev, wake);
		res = attempt(c, ids, cnt, &wake);
	}
	if (res == 1)
		notify_neighbours(c);
	return (res);
}
