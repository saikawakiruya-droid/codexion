#include "internal.h"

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
