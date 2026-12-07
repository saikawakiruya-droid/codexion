#include "internal.h"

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

static long long	next_sequence(t_simulation *simulation)
{
	long long	sequence;

	pthread_mutex_lock(&simulation->sequence_mutex);
	sequence = simulation->sequence;
	simulation->sequence++;
	pthread_mutex_unlock(&simulation->sequence_mutex);
	return (sequence);
}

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
	request.key = simulation->priority(coder, request.sequence);
	request.id = coder->index;
	heap_push(&simulation->dongles[coder->left].queue, request);
	heap_push(&simulation->dongles[coder->right].queue, request);
	unlock_dongles(simulation, dongle_ids, 2);
}

void	coder_release(t_coder *coder)
{
	t_simulation	*simulation;
	int				dongle_ids[2];
	long long		available;
	t_dongle		*dongle;

	simulation = coder->simulation;
	pair_dongle_ids(coder, dongle_ids);
	lock_dongles(simulation, dongle_ids, 2);
	available = now_nanoseconds()
		+ (long long)simulation->params.dongle_cooldown * NS_PER_MS;
	dongle = &simulation->dongles[coder->left];
	dongle->held = 0;
	dongle->available_at = available;
	dongle = &simulation->dongles[coder->right];
	dongle->held = 0;
	dongle->available_at = available;
	unlock_dongles(simulation, dongle_ids, 2);
	notify_neighbours(coder);
}

void	coder_dequeue(t_coder *coder)
{
	t_simulation	*simulation;

	simulation = coder->simulation;
	coder->queued = 0;
	heap_remove(&simulation->dongles[coder->left].queue, coder->index);
	heap_remove(&simulation->dongles[coder->right].queue, coder->index);
}
