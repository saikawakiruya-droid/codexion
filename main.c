#include "codexion.h"

static void	print_usage(const char *prog)
{
	fprintf(stderr, "ERROR - Usage: %s\n", prog);
	fprintf(stderr, "  number_of_coders time_to_burnout time_to_compile\n");
	fprintf(stderr, "  time_to_debug time_to_refactor\n");
	fprintf(stderr, "  number_of_compiles_required dongle_cooldown\n");
	fprintf(stderr, "  scheduler\n");
}

int	main(int argc, char **argv)
{
	t_config	config;

	if (argc != ARGC_EXPECTED)
	{
		print_usage(argv[0]);
		return (1);
	}
	if (!parse_args(argv, &config))
		return (1);
	return (0);
}
