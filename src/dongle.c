#include "codexion.h"

/*
** Dongle mutexes are always locked in ascending dongle index (callers pass
** sorted ids, see pair_ids), the single global order that rules out a
** circular wait between dongle mutexes.
*/
void	lock_dongles(t_sim *s, int *ids, int cnt)
{
	int	i;

	i = 0;
	while (i < cnt)
		pthread_mutex_lock(&s->dongles[ids[i++]].mtx);
}

void	unlock_dongles(t_sim *s, int *ids, int cnt)
{
	while (cnt-- > 0)
		pthread_mutex_unlock(&s->dongles[ids[cnt]].mtx);
}

/*
** A coder's decision depends only on its own two dongles, which are
** shared with its left and right neighbours: wake those two.
*/
void	notify_neighbours(t_coder *c)
{
	t_coder	*left;
	t_coder	*right;

	left = &c->sim->coders[((long)c->idx + c->sim->p.n - 1) % c->sim->p.n];
	right = &c->sim->coders[((long)c->idx + 1) % c->sim->p.n];
	if (left != c)
		event_notify(&left->ev);
	if (right != c && right != left)
		event_notify(&right->ev);
}
