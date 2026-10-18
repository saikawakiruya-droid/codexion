#include "codexion.h"

/*
** arg_error.c -- DEBUG-only argument-validation diagnostics.
** Split into its own file because a single function cannot switch its
** body on #ifdef DEBUG under 42 Norm (no preprocessor inside a function,
** no function-like macros); see docs/research/2026-09-10_norminette-check.md.
*/

#ifdef DEBUG

bool	arg_fail(const char *what, const char *got)
{
	fprintf(stderr, "ERROR - %s: %s\n", what, got);
	return (false);
}

#else

bool	arg_fail(const char *what, const char *got)
{
	(void)what;
	(void)got;
	return (false);
}

#endif
