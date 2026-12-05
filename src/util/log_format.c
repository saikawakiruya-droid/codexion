#include "internal.h"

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
** このコーダーの絶対時刻 timestamp(ナノ秒)のログ1行
** "timestamp_in_ms X message\n" を buffer に組み立てる。buffer には
** LOG_LINE_MAX バイトの余裕が必要。ここでは出力しない。行の長さを返す。
*/
int	log_format_line(char *buffer, t_coder *coder, long long timestamp,
	const char *message)
{
	int	length;
	int	i;

	length = put_number(buffer,
			(timestamp - coder->simulation->start) / NS_PER_MS);
	buffer[length++] = ' ';
	length += put_number(buffer + length, coder->index + 1);
	buffer[length++] = ' ';
	i = 0;
	while (message[i] && length < LOG_LINE_MAX - 1)
		buffer[length++] = message[i++];
	buffer[length++] = '\n';
	return (length);
}
