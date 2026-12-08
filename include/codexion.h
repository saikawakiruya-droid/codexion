#ifndef CODEXION_H
# define CODEXION_H

# include <stdio.h>
# include <string.h>

# include "codexion_types.h"

# define ERROR_FORMAT "Error: %s\n"
# define ERROR_INVALID_VALUE_FORMAT "Error: invalid argument %d: %s\n"
# define EMPTY_VALUE "\"\""
# define ERROR_INITIALIZATION "initialisation failed"
# define ERROR_THREAD_CREATION "thread creation failed"
# define ERROR_WRITE "write failed"

# define ERROR_USAGE "invalid arguments (usage: ./codexion number_of_coders \
time_to_burnout time_to_compile time_to_debug time_to_refactor \
number_of_compiles_required dongle_cooldown fifo|edf)"

int		parse_arguments(int argc, char **argv, t_params *params);

bool	simulation_initialize(t_simulation *simulation);
void	simulation_destroy(t_simulation *simulation);

bool	simulation_run(t_simulation *simulation);

#endif
