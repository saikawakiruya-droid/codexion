#include "codexion.h"

/* The coder's own two dongles, in ascending (= locking) order. */
void	pair_dongle_ids(t_coder *coder, int *dongle_ids)
{
	dongle_ids[0] = coder->left;
	dongle_ids[1] = coder->right;
	if (coder->right < coder->left)
	{
		dongle_ids[0] = coder->right;
		dongle_ids[1] = coder->left;
	}
}

/*
** Arrival number of a new request: a global sequence number, taken while
** both dongles of the coder are locked, so that its order is the order in
** which requests reach the dongles.
*/
static long long	next_sequence(t_simulation *simulation)
{
	long long	sequence;

	pthread_mutex_lock(&simulation->sequence_mutex);
	sequence = simulation->sequence;
	simulation->sequence++;
	pthread_mutex_unlock(&simulation->sequence_mutex);
	return (sequence);
}

/*
** Put one request for this coder in the queue of each of its dongles
** (no-op if its request is already queued, e.g. the initial request that
** is posted for every coder before the simulation starts).
** Priority: edf: the burnout deadline last_compile_start + time_to_burnout;
** fifo: the arrival number. Equal keys go by arrival (see heap.c).
*/
void	coder_enqueue(t_coder *coder)
{
	t_simulation	*simulation;
	int				dongle_ids[2];
	t_request		request;

	if (coder->queued)
		return ;
	simulation = coder->simulation;
	pair_dongle_ids(coder, dongle_ids);
	lock_dongles(simulation, dongle_ids, 2);
	coder->queued = 1;
	request.sequence = next_sequence(simulation);
	request.key = request.sequence;
	if (simulation->params.scheduler == SCHEDULER_EDF)
		request.key = coder->last_start
			+ (long long)simulation->params.time_to_burnout * 1000LL;
	request.id = coder->index;
	heap_push(&simulation->dongles[coder->left].queue, request);
	heap_push(&simulation->dongles[coder->right].queue, request);
	unlock_dongles(simulation, dongle_ids, 2);
}

/*
** Put both dongles back on the table. They stay unavailable until the
** cooldown has elapsed (available_at), then the neighbours are woken up.
*/
void	coder_release(t_coder *coder)
{
	t_simulation	*simulation;
	int				dongle_ids[2];
	long long		available;
	t_dongle		*dongle;

	simulation = coder->simulation;
	pair_dongle_ids(coder, dongle_ids);
	lock_dongles(simulation, dongle_ids, 2);
	available = now_microseconds()
		+ (long long)simulation->params.dongle_cooldown * 1000LL;
	dongle = &simulation->dongles[coder->left];
	dongle->held = 0;
	dongle->available_at = available;
	dongle = &simulation->dongles[coder->right];
	dongle->held = 0;
	dongle->available_at = available;
	unlock_dongles(simulation, dongle_ids, 2);
	notify_neighbours(coder);
}

/* Withdraw the pending request (caller holds both dongle mutexes). */
void	coder_dequeue(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	coder->queued = 0;
	heap_remove(&simulation->dongles[coder->left].queue, coder->index);
	heap_remove(&simulation->dongles[coder->right].queue, coder->index);
}
