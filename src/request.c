#include "codexion.h"

/* The coder's own two dongles, in ascending (= locking) order. */
void	pair_ids(t_coder *c, int *ids)
{
	ids[0] = c->left;
	ids[1] = c->right;
	if (c->right < c->left)
	{
		ids[0] = c->right;
		ids[1] = c->left;
	}
}

/*
** Priority of a new request.
** edf : the burnout deadline last_compile_start + time_to_burnout.
** fifo: a global arrival ticket, taken while both dongles are locked so
**       that the ticket order is the order in which requests reach them.
** Ties are broken by the coder index (see heap.c), so the order is total.
*/
static long long	request_key(t_coder *c)
{
	long long	key;

	if (c->sim->p.sched == SCHED_EDF_MODE)
		return (c->last_start + (long long)c->sim->p.t_burn * 1000LL);
	pthread_mutex_lock(&c->sim->seq_mtx);
	key = c->sim->seq;
	c->sim->seq++;
	pthread_mutex_unlock(&c->sim->seq_mtx);
	return (key);
}

/*
** Put one request for this coder in the queue of each of its dongles
** (no-op if its request is already queued, e.g. the initial request that
** is posted for every coder before the simulation starts).
*/
void	coder_enqueue(t_coder *c)
{
	int		ids[2];
	t_req	r;

	if (c->queued)
		return ;
	pair_ids(c, ids);
	lock_dongles(c->sim, ids, 2);
	c->queued = 1;
	r.key = request_key(c);
	r.tie = c->tie;
	r.id = c->idx;
	heap_push(&c->sim->dongles[c->left].queue, r);
	heap_push(&c->sim->dongles[c->right].queue, r);
	unlock_dongles(c->sim, ids, 2);
}

/*
** Put both dongles back on the table. They stay unavailable until the
** cooldown has elapsed (avail_at), then the neighbours are woken up.
*/
void	coder_release(t_coder *c)
{
	int			ids[2];
	long long	avail;
	t_dongle	*d;

	pair_ids(c, ids);
	lock_dongles(c->sim, ids, 2);
	avail = now_us() + (long long)c->sim->p.cooldown * 1000LL;
	d = &c->sim->dongles[c->left];
	d->held = 0;
	d->avail_at = avail;
	d = &c->sim->dongles[c->right];
	d->held = 0;
	d->avail_at = avail;
	unlock_dongles(c->sim, ids, 2);
	notify_neighbours(c);
}

/* Withdraw the pending request (caller holds both dongle mutexes). */
void	coder_dequeue(t_coder *c)
{
	c->queued = 0;
	heap_remove(&c->sim->dongles[c->left].queue, c->idx);
	heap_remove(&c->sim->dongles[c->right].queue, c->idx);
}
