#include "codexion.h"

static int	fail(const char *message)
{
	fprintf(stderr, "Error: %s\n", message);
	return (1);
}

/* One line naming the invalid value; an empty value is shown as "". */
static int	bad_value(const char *value)
{
	if (!value[0])
		value = "\"\"";
	fprintf(stderr, "Error: invalid argument: %s\n", value);
	return (1);
}

int	main(int argc, char **argv)
{
	t_simulation	simulation;
	int				status;

	memset(&simulation, 0, sizeof(simulation));
	status = parse_arguments(argc, argv, &simulation.params);
	if (status < 0)
		return (fail("invalid arguments (usage: ./codexion number_of_coders "
				"time_to_burnout time_to_compile time_to_debug "
				"time_to_refactor number_of_compiles_required "
				"dongle_cooldown fifo|edf)"));
	if (status > 0)
		return (bad_value(argv[status]));
	if (simulation_initialize(&simulation))
		return (fail("initialisation failed"));
	status = simulation_run(&simulation);
	simulation_destroy(&simulation);
	if (status)
		return (fail("thread creation failed"));
	return (0);
}
