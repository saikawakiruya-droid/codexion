#include "codexion.h"

/* Insert v into the ascending array ids[0..*cnt) unless already present. */
static void	add_sorted(int *ids, int *cnt, int v)
{
	int	i;
	int	j;

	i = 0;
	while (i < *cnt && ids[i] < v)
		i++;
	if (i < *cnt && ids[i] == v)
		return ;
	j = *cnt;
	while (j > i)
	{
		ids[j] = ids[j - 1];
		j--;
	}
	ids[i] = v;
	(*cnt)++;
}

/*
** The dongles a coder must look at to decide whether it may compile:
** its own two dongles (k, k+1) and the far dongles of both neighbours
** (k-1, k+2). Returned deduplicated and in ascending order, which is the
** single global order in which dongle mutexes are ever locked.
*/
int	dongle_window(t_coder *c, int *ids)
{
	long	n;
	long	k;
	int		cnt;

	n = c->sim->p.n;
	k = c->idx;
	cnt = 0;
	add_sorted(ids, &cnt, (int)((k + n - 1) % n));
	add_sorted(ids, &cnt, (int)k);
	add_sorted(ids, &cnt, (int)((k + 1) % n));
	add_sorted(ids, &cnt, (int)((k + 2) % n));
	return (cnt);
}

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
** Wake every coder whose decision may depend on the dongles of coder k:
** coders k-2 .. k+2 (their windows overlap dongles k and k+1).
*/
void	notify_neighbours(t_coder *c)
{
	int		ids[5];
	int		cnt;
	long	n;
	long	k;

	n = c->sim->p.n;
	k = c->idx;
	cnt = 0;
	add_sorted(ids, &cnt, (int)((k + 2 * n - 2) % n));
	add_sorted(ids, &cnt, (int)((k + n - 1) % n));
	add_sorted(ids, &cnt, (int)((k + 1) % n));
	add_sorted(ids, &cnt, (int)((k + 2) % n));
	while (cnt-- > 0)
	{
		if (ids[cnt] != c->idx)
			event_notify(&c->sim->coders[ids[cnt]].ev);
	}
}
