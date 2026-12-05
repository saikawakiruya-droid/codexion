#include "internal.h"

/*
** CLOCK_REALTIME のナノ秒。pthread_cond_timedwait の期限が既定で
** この時計で解釈されるので、同じ時計に揃えている。
*/
long long	now_nanoseconds(void)
{
	struct timespec	now;

	clock_gettime(CLOCK_REALTIME, &now);
	return ((long long)now.tv_sec * 1000000000LL + now.tv_nsec);
}

void	nanoseconds_to_timespec(long long nanoseconds,
	struct timespec *result)
{
	result->tv_sec = nanoseconds / 1000000000LL;
	result->tv_nsec = nanoseconds % 1000000000LL;
}
