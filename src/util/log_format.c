#include "codexion.h"

static int	put_number(char *buffer, long long number)
{
	char	digits[24];
	int		length;
	int		i;

	length = 0;
	if (number < 0)
		number = 0;
	digits[length++] = '0' + number % 10;
	number /= 10;
	while (number > 0)
	{
		digits[length++] = '0' + number % 10;
		number /= 10;
	}
	i = 0;
	while (i < length)
	{
		buffer[i] = digits[length - 1 - i];
		i++;
	}
	return (length);
}

/*
** Format one log line "timestamp_in_ms X message\n" for the coder at
** absolute time timestamp (microseconds) into buffer, which must have room
** for LOG_LINE_MAX bytes. Nothing is written to the output here. Returns
** the line length.
*/
int	log_format_line(char *buffer, t_coder *coder, long long timestamp,
	const char *message)
{
	int	length;
	int	i;

	length = put_number(buffer,
			(timestamp - coder->simulation->start) / 1000);
	buffer[length++] = ' ';
	length += put_number(buffer + length, coder->index + 1);
	buffer[length++] = ' ';
	i = 0;
	while (message[i] && length < LOG_LINE_MAX - 1)
		buffer[length++] = message[i++];
	buffer[length++] = '\n';
	return (length);
}
