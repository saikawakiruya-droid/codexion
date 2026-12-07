/*
** Shared helpers of the codexion test programs (not part of the project,
** not subject to the 42 Norm or to the function whitelist).
*/
#ifndef HARNESS_H
# define HARNESS_H

# include <stddef.h>

/* Result of one run of a program. */
typedef struct s_run
{
	char	*out;		/* everything written on stdout, NUL-terminated */
	size_t	out_len;
	char	*err;		/* everything written on stderr, NUL-terminated */
	size_t	err_len;
	int		status;		/* exit code, 128 + signal, or -1 on error */
	int		timed_out;	/* killed by the timeout */
}	t_run;

/* Where the standard output of the child goes (see run_prog_ex). */
# define OUT_CAPTURE 0		/* a temporary file, as run_prog() does */
# define OUT_CLOSED 1		/* file descriptor 1 is closed */
# define OUT_FULL 2			/* /dev/full: every write fails with ENOSPC */
# define OUT_BROKEN_PIPE 3	/* a pipe nobody reads: SIGPIPE on write */

typedef struct s_run_opts
{
	int		out;		/* one of the OUT_* values */
	long	as_limit;	/* RLIMIT_AS in bytes for the child, 0 = none */
}	t_run_opts;

/* Expected outcome of a simulation run. */
# define EXPECT_ANY 0
# define EXPECT_DONE 1
# define EXPECT_BURNOUT 2

/* The 8 program arguments, parsed as numbers where possible. */
typedef struct s_case
{
	int		n;
	int		ttb;
	int		tc;
	int		td;
	int		tr;
	int		req;
	int		cd;
	int		edf;
}	t_case;

/*
** Run `bin` with the arguments `args` (NULL-terminated, without argv[0]).
** stdout and stderr are captured in temporary files (tmpfile(), i.e. /tmp),
** never in pipes, so the program is never slowed down by the reader.
** The child is killed after `timeout_s` seconds. Returns 0 if the program
** could be run (whatever its exit status), -1 otherwise.
*/
int		run_prog(const char *bin, char **args, int timeout_s, t_run *r);

/*
** Same as run_prog(), with the standard output redirected and/or the memory
** of the child limited as described by opts. stdout is not captured unless
** opts->out is OUT_CAPTURE (r->out is then empty).
*/
int		run_prog_ex(const char *bin, char **args, int timeout_s,
			const t_run_opts *opts, t_run *r);
void	run_free(t_run *r);

/*
** Split `line` in place on spaces into at most max - 1 words; argv is
** NULL-terminated. Returns the number of words.
*/
int		split_words(char *line, char **argv, int max);

/* Fill c from the 8 words of a valid argument list. */
void	case_from_args(char **args, t_case *c);

/*
** Validate one codexion log against the rules of the subject (see
** check_log.c). Returns 0 if valid; otherwise writes the reason in why
** (size why_sz). On success why receives a short summary.
*/
int		check_log(const char *log, const t_case *c, int expect,
			char *why, size_t why_sz);

/*
** Check the scheduler order of a log of a run with n <= 3 coders (every
** pair of coders shares a dongle). Same return convention as check_log.
*/
int		check_order(const char *log, const t_case *c, char *why,
			size_t why_sz);

#endif
