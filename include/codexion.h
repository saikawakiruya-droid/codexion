#ifndef CODEXION_H
# define CODEXION_H

# include <errno.h>
# include <limits.h>
# include <pthread.h>
# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <sys/time.h>
# include <unistd.h>

# define SCHEDULER_FIFO 0
# define SCHEDULER_EDF 1

/* Polling period of the monitor thread (microseconds). */
# define MONITOR_PERIOD_MICROSECONDS 500

/* Size of the buffer for one log line, newline included (log_format.c). */
# define LOG_LINE_MAX 96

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
	int	number_of_coders;
	int	time_to_burnout;
	int	time_to_compile;
	int	time_to_debug;
	int	time_to_refactor;
	int	number_of_compiles_required;
	int	dongle_cooldown;
	int	scheduler;
}	t_params;

struct	s_simulation;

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
	t_params		params;
	long long		start;
	int				stop;
	int				started;
	long long		sequence;
	pthread_mutex_t	simulation_mutex;
	pthread_cond_t	gate;
	pthread_mutex_t	sequence_mutex;
	t_dongle		*dongles;
	t_request		*request_pool;
	t_coder			*coders;
	pthread_t		monitor;
	int				initialized_count;
}	t_simulation;

/* setup/parse.c */
int			parse_arguments(int argc, char **argv, t_params *params);

/* setup/init.c */
int			simulation_initialize(t_simulation *simulation);
void		simulation_destroy(t_simulation *simulation);

/* thread/run.c */
int			simulation_run(t_simulation *simulation);
void		wait_gate(t_simulation *simulation);

/* util/time.c */
long long	now_microseconds(void);
void		microseconds_to_timespec(long long microseconds,
				struct timespec *result);

/* thread/event.c */
void		event_notify(t_event *event);
void		event_wait(t_event *event, long long until);
void		sleep_until(t_coder *coder, long long until);
void		wait_stop(t_coder *coder);

/* thread/run.c, util/log.c, util/log_format.c */
int			simulation_stopped(t_simulation *simulation);
void		simulation_set_stop(t_simulation *simulation);
void		log_state(t_coder *coder, const char *message);
int			log_burnout(t_coder *coder);
long long	log_take(t_coder *coder);
int			log_format_line(char *buffer, t_coder *coder, long long timestamp,
				const char *message);

/* dongle/heap.c, dongle/heap_operations.c */
void		heap_sift_up(t_heap *heap, int i);
void		heap_sift_down(t_heap *heap, int i);
int			heap_push(t_heap *heap, t_request request);
void		heap_remove(t_heap *heap, int id);
int			heap_top_id(t_heap *heap);

/* dongle/dongle.c */
void		lock_dongles(t_simulation *simulation, int *dongle_ids,
				int count);
void		unlock_dongles(t_simulation *simulation, int *dongle_ids,
				int count);
void		notify_neighbours(t_coder *coder);

/* dongle/request.c, dongle/acquire.c */
void		pair_dongle_ids(t_coder *coder, int *dongle_ids);
void		coder_enqueue(t_coder *coder);
void		coder_dequeue(t_coder *coder);
int			coder_acquire(t_coder *coder);
void		coder_release(t_coder *coder);

/* thread/coder.c */
void		*coder_routine(void *argument);

/* thread/monitor.c */
void		*monitor_routine(void *argument);

#endif
