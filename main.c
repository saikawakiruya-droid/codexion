#include "codexion.h"

static int	fail(const char *message)
{
	fprintf(stderr, ERROR_FORMAT, message);
	return (1);
}

/* 不正だった値を、その位置とともに1行で示す。空の値は "" と表示する。 */
static int	bad_value(int position, const char *value)
{
	if (!value[0])
		value = EMPTY_VALUE;
	fprintf(stderr, ERROR_INVALID_VALUE_FORMAT, position, value);
	return (1);
}

int	main(int argc, char **argv)
{
	t_simulation	simulation;
	int				status;
	bool			completed;

	memset(&simulation, 0, sizeof(simulation));
	status = parse_arguments(argc, argv, &simulation.params);
	if (status < 0)
		return (fail(ERROR_USAGE));
	if (status > 0)
		return (bad_value(status, argv[status]));
	if (!simulation_initialize(&simulation))
		return (fail(ERROR_INITIALIZATION));
	completed = simulation_run(&simulation);
	simulation_destroy(&simulation);
	if (!completed)
		return (fail(ERROR_THREAD_CREATION));
	if (simulation.write_failed)
		return (fail(ERROR_WRITE));
	return (0);
}
