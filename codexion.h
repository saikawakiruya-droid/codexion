#ifndef CODEXION_H
# define CODEXION_H

# include <stdbool.h>
# include <stdio.h>

/*
** Command-line layout: 8 mandatory positional arguments.
** argv[1..7] = the 7 numeric arguments, argv[8] = scheduler.
** ARGC_EXPECTED counts argv[0] too, so main checks argc == ARGC_EXPECTED.
*/
# define N_NUMERIC 7
# define IDX_SCHEDULER 8
# define ARGC_EXPECTED 9

/*
** scheduler policy. fifo / edf are the only accepted argument values.
** Kept unprefixed for now; if these ever clash, rename here and in
** src/parse_args.c (see docs/research §7).
*/
enum e_scheduler
{
	fifo = 0,
	edf = 1
};

/*
** Parsed command-line configuration. Every field is filled in by
** parse_args(); callers must not read it unless parse_args() returned true.
*/
typedef struct s_config
{
	int					number_of_coders;
	int					time_to_burnout;
	int					time_to_compile;
	int					time_to_debug;
	int					time_to_refactor;
	int					number_of_compiles_required;
	int					dongle_cooldown;
	enum e_scheduler	scheduler;
}	t_config;

/* src/parse_args.c: validates argv[1..8], fills *config. */
bool	parse_args(char **argv, t_config *config);
/* src/arg_error.c: DEBUG-only diagnostic, always returns false. */
bool	arg_fail(const char *what, const char *got);

#endif
