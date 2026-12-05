#include "internal.h"

/* fifo: 到着番号そのもの。 */
static long long	fifo_priority(t_coder *coder, long long sequence)
{
	(void)coder;
	return (sequence);
}

/* edf: burnout の期限 last_compile_start + time_to_burnout。 */
static long long	edf_priority(t_coder *coder, long long sequence)
{
	(void)sequence;
	return (coder->last_start
		+ (long long)coder->simulation->params.time_to_burnout * NS_PER_MS);
}

/* スケジューラの優先度関数を、enum の値を添字にして引く。 */
t_priority_function	priority_function(t_scheduler scheduler)
{
	t_priority_function	functions[SCHEDULER_COUNT];

	functions[SCHEDULER_FIFO] = fifo_priority;
	functions[SCHEDULER_EDF] = edf_priority;
	return (functions[scheduler]);
}
