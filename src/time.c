#include <sys/time.h>
#include "codexion.h"

long long	now_us(void)
{
	struct timeval	tv;

	gettimeofday(&tv, NULL);
	return ((long long)tv.tv_sec * 1000000LL + tv.tv_usec);
}

void	us_to_ts(long long us, struct timespec *ts)
{
	ts->tv_sec = us / 1000000LL;
	ts->tv_nsec = (us % 1000000LL) * 1000L;
}
