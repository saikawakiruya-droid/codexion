#include "codexion.h"

long long	now_microseconds(void)
{
	struct timeval	now;

	gettimeofday(&now, NULL);
	return ((long long)now.tv_sec * 1000000LL + now.tv_usec);
}

void	microseconds_to_timespec(long long microseconds,
	struct timespec *result)
{
	result->tv_sec = microseconds / 1000000LL;
	result->tv_nsec = (microseconds % 1000000LL) * 1000L;
}
