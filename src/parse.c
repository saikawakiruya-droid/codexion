#include <limits.h>
#include <string.h>
#include "codexion.h"

/*
** Accept only a non-empty string of decimal digits whose value fits in an
** int. Signs, spaces, decimal points and any other character are rejected.
*/
static int	parse_uint(const char *s, int *out)
{
	long long	val;
	int			i;

	if (!s || !s[0])
		return (1);
	val = 0;
	i = 0;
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

int	parse_args(int argc, char **argv, t_params *p)
{
	if (argc != 9)
		return (1);
	if (parse_uint(argv[1], &p->n) || p->n < 1)
		return (1);
	if (parse_uint(argv[2], &p->t_burn)
		|| parse_uint(argv[3], &p->t_comp)
		|| parse_uint(argv[4], &p->t_debug)
		|| parse_uint(argv[5], &p->t_refac)
		|| parse_uint(argv[6], &p->required)
		|| parse_uint(argv[7], &p->cooldown))
		return (1);
	return (parse_sched(argv[8], &p->sched));
}
