#ifndef CODEXION_TYPES_H
# define CODEXION_TYPES_H

# include <pthread.h>

/* The scheduler argument; also the index into the priority functions. */
typedef enum e_scheduler
{
	SCHEDULER_FIFO,
	SCHEDULER_EDF,
	SCHEDULER_COUNT
}	t_scheduler;

/*
** A request waiting in a dongle queue. Lower (key, sequence, id) = served
** first. key: deadline (edf) or arrival number (fifo); sequence: arrival
** number, a global sequence number taken when the request is posted
** (unique), so equal keys are served in arrival order; id: coder index.
*/
typedef struct s_request
{
	long long	key;
	long long	sequence;
	int			id;
}	t_request;

/* Binary min-heap of requests (hand-written priority queue). */
typedef struct s_heap
{
	t_request	*data;
	int			size;
	int			capacity;
}	t_heap;

typedef struct s_dongle
{
	pthread_mutex_t	mutex;
	int				held;
	long long		available_at;
	t_heap			queue;
}	t_dongle;

/* A one-shot "event": a flag protected by a mutex, plus a condvar. */
typedef struct s_event
{
	pthread_mutex_t	mutex;
	pthread_cond_t	condition;
	int				flag;
}	t_event;

typedef struct s_params
{
	int			number_of_coders;
	int			time_to_burnout;
	int			time_to_compile;
	int			time_to_debug;
	int			time_to_refactor;
	int			number_of_compiles_required;
	int			dongle_cooldown;
	t_scheduler	scheduler;
}	t_params;

struct				s_simulation;
struct				s_coder;

/*
** Priority of a new request of the coder (smaller = served first); sequence
** is the arrival number of the request. One function per scheduler.
*/
typedef long long	(*t_priority_function)(struct s_coder *, long long);

typedef struct s_coder
{
	int					index;
	int					queued;
	int					left;
	int					right;
	long long			last_start;
	int					compiles;
	pthread_mutex_t		state_mutex;
	t_event				event;
	pthread_t			thread;
	struct s_simulation	*simulation;
}	t_coder;

typedef struct s_simulation
{
	t_params			params;
	t_priority_function	priority;
	long long			start;
	int					stop;
	int					started;
	long long			sequence;
	pthread_mutex_t		simulation_mutex;
	pthread_cond_t		gate;
	pthread_mutex_t		sequence_mutex;
	t_dongle			*dongles;
	t_request			*request_pool;
	t_coder				*coders;
	pthread_t			monitor;
	int					initialized_count;
}	t_simulation;

#endif
