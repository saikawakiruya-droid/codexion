#include "internal.h"

/*
** Accept an optional leading '+' followed by a non-empty string of decimal
** digits whose value fits in an int. '-', spaces, decimal points, a second
** sign and any other character are rejected.
*/
static int	parse_unsigned_int(const char *text, int *out)
{
	long long	value;
	int			i;

	i = (text[0] == '+');
	if (!text[i])
		return (1);
	value = 0;
	while (text[i])
	{
		if (text[i] < '0' || text[i] > '9')
			return (1);
		value = value * 10 + (text[i] - '0');
		if (value > INT_MAX)
			return (1);
		i++;
	}
	*out = (int)value;
	return (0);
}

/* The scheduler names, indexed by t_scheduler. */
static int	parse_scheduler(const char *text, t_scheduler *out)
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
			return (0);
		}
		i++;
	}
	return (1);
}

/*
** Returns 0 if all arguments are valid, -1 if their number is wrong, or
** the index in argv of the first invalid value (number_of_coders must be
** at least 1, the other numbers at least 0, the scheduler fifo or edf).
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
		if (parse_unsigned_int(argv[i + 1], fields[i])
			|| params->number_of_coders < 1)
			return (i + 1);
		i++;
	}
	if (parse_scheduler(argv[8], &params->scheduler))
		return (8);
	return (0);
}
