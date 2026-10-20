#include <stdlib.h>
#include "codexion.h"

static void	fill_one(t_sim *s, int i)
{
	t_dongle	*d;
	t_coder		*c;

	d = &s->dongles[i];
	c = &s->coders[i];
	d->held = 0;
	d->avail_at = 0;
	d->queue.data = s->req_pool + 2 * (long)i;
	d->queue.size = 0;
	d->queue.cap = 2;
	c->idx = i;
	c->tie = (int)((long)(i % 2) * s->p.n + i);
	c->queued = 0;
	c->left = i;
	c->right = (int)(((long)i + 1) % s->p.n);
	c->last_start = 0;
	c->compiles = 0;
	c->ev.flag = 0;
	c->sim = s;
}

/* Initialise the primitives of dongle i and coder i; all or nothing. */
static int	init_one(t_sim *s, int i)
{
	t_dongle	*d;
	t_coder		*c;
	int			ok;

	fill_one(s, i);
	d = &s->dongles[i];
	c = &s->coders[i];
	ok = (pthread_mutex_init(&d->mtx, NULL) == 0);
	ok += (ok == 1 && pthread_mutex_init(&c->state_mtx, NULL) == 0);
	ok += (ok == 2 && pthread_mutex_init(&c->ev.mtx, NULL) == 0);
	ok += (ok == 3 && pthread_cond_init(&c->ev.cond, NULL) == 0);
	if (ok == 4)
		return (0);
	if (ok > 2)
		pthread_mutex_destroy(&c->ev.mtx);
	if (ok > 1)
		pthread_mutex_destroy(&c->state_mtx);
	if (ok > 0)
		pthread_mutex_destroy(&d->mtx);
	return (1);
}

static int	init_global(t_sim *s)
{
	int	ok;

	ok = (pthread_mutex_init(&s->sim_mtx, NULL) == 0);
	ok += (ok == 1 && pthread_cond_init(&s->gate, NULL) == 0);
	ok += (ok == 2 && pthread_mutex_init(&s->seq_mtx, NULL) == 0);
	if (ok == 3)
		return (0);
	if (ok > 1)
		pthread_cond_destroy(&s->gate);
	if (ok > 0)
		pthread_mutex_destroy(&s->sim_mtx);
	return (1);
}

void	sim_destroy(t_sim *s)
{
	int	i;

	i = 0;
	while (i < s->n_mtx_ok)
	{
		pthread_mutex_destroy(&s->dongles[i].mtx);
		pthread_mutex_destroy(&s->coders[i].state_mtx);
		pthread_mutex_destroy(&s->coders[i].ev.mtx);
		pthread_cond_destroy(&s->coders[i].ev.cond);
		i++;
	}
	pthread_mutex_destroy(&s->sim_mtx);
	pthread_cond_destroy(&s->gate);
	pthread_mutex_destroy(&s->seq_mtx);
	free(s->dongles);
	free(s->coders);
	free(s->req_pool);
}

int	sim_init(t_sim *s)
{
	s->dongles = malloc(sizeof(t_dongle) * (size_t)s->p.n);
	s->coders = malloc(sizeof(t_coder) * (size_t)s->p.n);
	s->req_pool = malloc(sizeof(t_req) * 2 * (size_t)s->p.n);
	if (!s->dongles || !s->coders || !s->req_pool || init_global(s))
	{
		free(s->dongles);
		free(s->coders);
		free(s->req_pool);
		return (1);
	}
	s->n_mtx_ok = 0;
	while (s->n_mtx_ok < s->p.n)
	{
		if (init_one(s, s->n_mtx_ok))
		{
			sim_destroy(s);
			return (1);
		}
		s->n_mtx_ok++;
	}
	return (0);
}
