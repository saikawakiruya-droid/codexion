#include "internal.h"

void	lock_dongles(t_simulation *simulation, int *dongle_ids, int count)
{
	int	i;

	i = 0;
	while (i < count)
		pthread_mutex_lock(&simulation->dongles[dongle_ids[i++]].mutex);
}

void	unlock_dongles(t_simulation *simulation, int *dongle_ids, int count)
{
	while (count-- > 0)
		pthread_mutex_unlock(&simulation->dongles[dongle_ids[count]].mutex);
}

void	notify_neighbours(t_coder *coder)
{
	t_coder	*left;
	t_coder	*right;
	long	count;

	count = coder->simulation->params.number_of_coders;
	left = &coder->simulation->coders[((long)coder->index + count - 1)
		% count];
	right = &coder->simulation->coders[((long)coder->index + 1) % count];
	if (left != coder)
		event_notify(&left->event);
	if (right != coder && right != left)
		event_notify(&right->event);
}
