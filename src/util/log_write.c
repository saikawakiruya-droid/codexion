#include "internal.h"

bool	log_write_all(const char *buffer, int length)
{
	int		done;
	long	written;

	done = 0;
	while (done < length)
	{
		written = write(1, buffer + done, length - done);
		if (written > 0)
			done += (int)written;
		else if (written == 0 || errno != EINTR)
			return (false);
	}
	return (true);
}
