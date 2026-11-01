#include "codexion.h"

static int	fail(const char *message)
{
	fprintf(stderr, ERROR_FORMAT, message);
	return (1);
}

/* 不正だった値を1行で示す。空の値は "" と表示する。 */
static int	bad_value(const char *value)
{
	if (!value[0])
		value = EMPTY_VALUE;
	fprintf(stderr, ERROR_INVALID_VALUE_FORMAT, value);
	return (1);
}

int	main(int argc, char **argv)
{
	t_simulation	simulation;
	int				status;

	memset(&simulation, 0, sizeof(simulation));
	status = parse_arguments(argc, argv, &simulation.params);
	if (status < 0)
		return (fail(ERROR_USAGE));
	if (status > 0)
		return (bad_value(argv[status]));
	if (simulation_initialize(&simulation))
		return (fail(ERROR_INITIALIZATION));
	status = simulation_run(&simulation);
	simulation_destroy(&simulation);
	if (status)
		return (fail(ERROR_THREAD_CREATION));
	return (0);
}
