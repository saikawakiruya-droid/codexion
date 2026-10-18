#include "codexion.h"
#include <limits.h>
#include <string.h>

/*
** parse_args.c -- command-line argument validation for Codexion.
** Validates the 8 fixed-position arguments (argv[1]..argv[8]) and fills
** *config. Stops at the first invalid argument. Caller (main) must
** guarantee argc == ARGC_EXPECTED before calling.
** Rules: docs/decisions.md 2026-09-10 / 2026-09-11.
*/

/*
** Accept the string form of a non-negative int and store it in *out.
** acc is rejected once it passes INT_MAX, so long long never overflows.
*/
static bool	parse_uint(const char *s, int *out)
{
	size_t		i;
	long long	acc;

	i = 0;
	acc = 0;
	if (s[i] == '+')
		i++;
	if (s[i] == '\0')
		return (false);
	while (s[i] != '\0')
	{
		if (s[i] < '0' || s[i] > '9')
			return (false);
		acc = acc * 10 + (s[i] - '0');
		if (acc > INT_MAX)
			return (false);
		i++;
	}
	*out = (int)acc;
	return (true);
}

static bool	check_numeric(char **argv, t_config *config)
{
	static const int	min[N_NUMERIC] = {1, 1, 0, 0, 0, 1, 0};
	int *const			dst[N_NUMERIC] = {
		&config->number_of_coders, &config->time_to_burnout,
		&config->time_to_compile, &config->time_to_debug,
		&config->time_to_refactor, &config->number_of_compiles_required,
		&config->dongle_cooldown};
	int					i;
	int					v;

	i = 0;
	while (i < N_NUMERIC)
	{
		if (!parse_uint(argv[i + 1], &v) || v < min[i])
			return (arg_fail("numeric argument", argv[i + 1]));
		*dst[i] = v;
		i++;
	}
	return (true);
}

static bool	check_scheduler(const char *s, t_config *config)
{
	if (strcmp(s, "fifo") == 0)
		config->scheduler = fifo;
	else if (strcmp(s, "edf") == 0)
		config->scheduler = edf;
	else
		return (arg_fail("scheduler", s));
	return (true);
}

bool	parse_args(char **argv, t_config *config)
{
	if (!check_numeric(argv, config))
		return (false);
	if (!check_scheduler(argv[IDX_SCHEDULER], config))
		return (false);
	return (true);
}
