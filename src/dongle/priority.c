#include "internal.h"

/* fifo: the arrival number itself. */
static long long	fifo_priority(t_coder *coder, long long sequence)
{
	(void)coder;
	return (sequence);
}

/* edf: the burnout deadline last_compile_start + time_to_burnout. */
static long long	edf_priority(t_coder *coder, long long sequence)
{
	(void)sequence;
	return (coder->last_start
		+ (long long)coder->simulation->params.time_to_burnout * 1000LL);
}

/* The priority function of a scheduler, looked up by its enum value. */
t_priority_function	priority_function(t_scheduler scheduler)
{
	t_priority_function	functions[SCHEDULER_COUNT];

	functions[SCHEDULER_FIFO] = fifo_priority;
	functions[SCHEDULER_EDF] = edf_priority;
	return (functions[scheduler]);
}
