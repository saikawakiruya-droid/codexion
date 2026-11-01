#include "internal.h"

static void	fill_one(t_simulation *simulation, int i)
{
	t_dongle	*dongle;
	t_coder		*coder;

	dongle = &simulation->dongles[i];
	coder = &simulation->coders[i];
	dongle->held = 0;
	dongle->available_at = 0;
	dongle->queue.data = simulation->request_pool + 2 * (long)i;
	dongle->queue.size = 0;
	dongle->queue.capacity = 2;
	coder->index = i;
	coder->queued = 0;
	coder->left = i;
	coder->right = (int)(((long)i + 1)
			% simulation->params.number_of_coders);
	coder->last_start = 0;
	coder->compiles = 0;
	coder->event.flag = 0;
	coder->simulation = simulation;
}

/* Initialise the primitives of dongle i and coder i; all or nothing. */
static int	initialize_one(t_simulation *simulation, int i)
{
	t_dongle	*dongle;
	t_coder		*coder;
	int			ok;

	fill_one(simulation, i);
	dongle = &simulation->dongles[i];
	coder = &simulation->coders[i];
	ok = (pthread_mutex_init(&dongle->mutex, NULL) == 0);
	ok += (ok == 1 && pthread_mutex_init(&coder->state_mutex, NULL) == 0);
	ok += (ok == 2 && pthread_mutex_init(&coder->event.mutex, NULL) == 0);
	ok += (ok == 3 && pthread_cond_init(&coder->event.condition, NULL) == 0);
	if (ok == 4)
		return (0);
	if (ok > 2)
		pthread_mutex_destroy(&coder->event.mutex);
	if (ok > 1)
		pthread_mutex_destroy(&coder->state_mutex);
	if (ok > 0)
		pthread_mutex_destroy(&dongle->mutex);
	return (1);
}

/* The simulation-wide primitives, and the priority function. */
static int	initialize_global(t_simulation *simulation)
{
	int	ok;

	simulation->priority = priority_function(simulation->params.scheduler);
	ok = (pthread_mutex_init(&simulation->simulation_mutex, NULL) == 0);
	ok += (ok == 1 && pthread_cond_init(&simulation->gate, NULL) == 0);
	ok += (ok == 2
			&& pthread_mutex_init(&simulation->sequence_mutex, NULL) == 0);
	if (ok == 3)
		return (0);
	if (ok > 1)
		pthread_cond_destroy(&simulation->gate);
	if (ok > 0)
		pthread_mutex_destroy(&simulation->simulation_mutex);
	return (1);
}

void	simulation_destroy(t_simulation *simulation)
{
	t_coder	*coder;
	int		i;

	i = 0;
	while (i < simulation->initialized_count)
	{
		coder = &simulation->coders[i];
		pthread_mutex_destroy(&simulation->dongles[i].mutex);
		pthread_mutex_destroy(&coder->state_mutex);
		pthread_mutex_destroy(&coder->event.mutex);
		pthread_cond_destroy(&coder->event.condition);
		i++;
	}
	pthread_mutex_destroy(&simulation->simulation_mutex);
	pthread_cond_destroy(&simulation->gate);
	pthread_mutex_destroy(&simulation->sequence_mutex);
	free(simulation->dongles);
	free(simulation->coders);
	free(simulation->request_pool);
}

int	simulation_initialize(t_simulation *simulation)
{
	size_t	count;

	count = (size_t)simulation->params.number_of_coders;
	simulation->dongles = malloc(sizeof(t_dongle) * count);
	simulation->coders = malloc(sizeof(t_coder) * count);
	simulation->request_pool = malloc(sizeof(t_request) * 2 * count);
	if (!simulation->dongles || !simulation->coders
		|| !simulation->request_pool || initialize_global(simulation))
	{
		free(simulation->dongles);
		free(simulation->coders);
		free(simulation->request_pool);
		return (1);
	}
	simulation->initialized_count = 0;
	while (simulation->initialized_count < (int)count)
	{
		if (initialize_one(simulation, simulation->initialized_count))
		{
			simulation_destroy(simulation);
			return (1);
		}
		simulation->initialized_count++;
	}
	return (0);
}
