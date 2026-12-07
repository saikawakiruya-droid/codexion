#include "internal.h"

static long long	fifo_priority(t_coder *coder, long long sequence)
{
	(void)coder;
	return (sequence);
}

static long long	edf_priority(t_coder *coder, long long sequence)
{
	(void)sequence;
	return (coder->last_start
		+ (long long)coder->simulation->params.time_to_burnout * NS_PER_MS);
}

t_priority_function	priority_function(t_scheduler scheduler)
{
	t_priority_function	functions[SCHEDULER_COUNT];

	functions[SCHEDULER_FIFO] = fifo_priority;
	functions[SCHEDULER_EDF] = edf_priority;
	return (functions[scheduler]);
}
