#include "internal.h"

/*
** 先頭の '+' は省略可。そのあとに空でない10進の数字が続き、値が int に
** 収まるものだけ受け付ける。'-'、空白、小数点、2つ目の符号、その他の文字は
** 拒否する。
*/
static bool	parse_unsigned_int(const char *text, int *out)
{
	long long	value;
	int			i;

	i = (text[0] == '+');
	if (!text[i])
		return (false);
	value = 0;
	while (text[i])
	{
		if (text[i] < '0' || text[i] > '9')
			return (false);
		value = value * 10 + (text[i] - '0');
		if (value > INT_MAX)
			return (false);
		i++;
	}
	*out = (int)value;
	return (true);
}

/* スケジューラの名前。t_scheduler を添字にする。 */
static bool	parse_scheduler(const char *text, t_scheduler *out)
{
	const char	*names[SCHEDULER_COUNT];
	int			i;

	names[SCHEDULER_FIFO] = "fifo";
	names[SCHEDULER_EDF] = "edf";
	i = 0;
	while (i < SCHEDULER_COUNT)
	{
		if (strcmp(text, names[i]) == 0)
		{
			*out = (t_scheduler)i;
			return (true);
		}
		i++;
	}
	return (false);
}

/*
** 引数がすべて正しければ 0、個数が違えば -1、それ以外は最初の不正な値の
** argv での位置を返す(number_of_coders は 1 以上、他の数値は 0 以上、
** スケジューラは fifo か edf)。
*/
int	parse_arguments(int argc, char **argv, t_params *params)
{
	int	*fields[7];
	int	i;

	if (argc != 9)
		return (-1);
	fields[0] = &params->number_of_coders;
	fields[1] = &params->time_to_burnout;
	fields[2] = &params->time_to_compile;
	fields[3] = &params->time_to_debug;
	fields[4] = &params->time_to_refactor;
	fields[5] = &params->number_of_compiles_required;
	fields[6] = &params->dongle_cooldown;
	i = 0;
	while (i < 7)
	{
		if (!parse_unsigned_int(argv[i + 1], fields[i])
			|| params->number_of_coders < 1)
			return (i + 1);
		i++;
	}
	if (!parse_scheduler(argv[8], &params->scheduler))
		return (8);
	return (0);
}
