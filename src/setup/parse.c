#include "codexion.h"

/*
** Accept an optional leading '+' followed by a non-empty string of decimal
** digits whose value fits in an int. '-', spaces, decimal points, a second
** sign and any other character are rejected.
*/
static int	parse_uint(const char *s, int *out)
{
	long long	val;
	int			i;

	i = (s[0] == '+');
	if (!s[i])
		return (1);
	val = 0;
	while (s[i])
	{
		if (s[i] < '0' || s[i] > '9')
			return (1);
		val = val * 10 + (s[i] - '0');
		if (val > INT_MAX)
			return (1);
		i++;
	}
	*out = (int)val;
	return (0);
}

static int	parse_sched(const char *s, int *out)
{
	if (strcmp(s, "fifo") == 0)
		*out = SCHED_FIFO_MODE;
	else if (strcmp(s, "edf") == 0)
		*out = SCHED_EDF_MODE;
	else
		return (1);
	return (0);
}

/*
** Returns 0 if all arguments are valid, -1 if their number is wrong, or
** the index in argv of the first invalid value (number_of_coders must be
** at least 1, the other numbers at least 0, the scheduler fifo or edf).
*/
int	parse_args(int argc, char **argv, t_params *p)
{
	int	*fields[7];
	int	i;

	if (argc != 9)
		return (-1);
	fields[0] = &p->n;
	fields[1] = &p->t_burn;
	fields[2] = &p->t_comp;
	fields[3] = &p->t_debug;
	fields[4] = &p->t_refac;
	fields[5] = &p->required;
	fields[6] = &p->cooldown;
	i = 0;
	while (i < 7)
	{
		if (parse_uint(argv[i + 1], fields[i]) || p->n < 1)
			return (i + 1);
		i++;
	}
	if (parse_sched(argv[8], &p->sched))
		return (8);
	return (0);
}
