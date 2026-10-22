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

# define SCHED_FIFO_MODE 0
# define SCHED_EDF_MODE 1

/* Polling period of the monitor thread (microseconds). */
# define MONITOR_PERIOD_US 500

/* Size of the buffer for one log line, newline included (util/log_fmt.c). */
# define LOG_LINE_MAX 96

/*
** A request waiting in a dongle queue. Lower (key, seq, id) = served first.
** key: deadline (edf) or arrival number (fifo); seq: arrival number, a
** global sequence number taken when the request is posted (unique), so
** equal keys are served in arrival order; id: coder index.
*/
typedef struct s_req
{
	long long	key;
	long long	seq;
	int			id;
}	t_req;

/* Binary min-heap of requests (hand-written priority queue). */
typedef struct s_heap
{
	t_req	*data;
	int		size;
	int		cap;
}	t_heap;

typedef struct s_dongle
{
	pthread_mutex_t	mtx;
	int				held;
	long long		avail_at;
	t_heap			queue;
}	t_dongle;

/* A one-shot "event": a flag protected by a mutex, plus a condvar. */
typedef struct s_event
{
	pthread_mutex_t	mtx;
	pthread_cond_t	cond;
	int				flag;
}	t_event;

typedef struct s_params
{
	int	n;
	int	t_burn;
	int	t_comp;
	int	t_debug;
	int	t_refac;
	int	required;
	int	cooldown;
	int	sched;
}	t_params;

struct	s_sim;

typedef struct s_coder
{
	int				idx;
	int				queued;
	int				left;
	int				right;
	long long		last_start;
	int				compiles;
	pthread_mutex_t	state_mtx;
	t_event			ev;
	pthread_t		thread;
	struct s_sim	*sim;
}	t_coder;

typedef struct s_sim
{
	t_params		p;
	long long		start;
	int				stop;
	int				started;
	long long		seq;
	pthread_mutex_t	sim_mtx;
	pthread_cond_t	gate;
	pthread_mutex_t	seq_mtx;
	t_dongle		*dongles;
	t_req			*req_pool;
	t_coder			*coders;
	pthread_t		monitor;
	int				n_mtx_ok;
}	t_sim;

/* setup/parse.c */
int			parse_args(int argc, char **argv, t_params *p);

/* setup/init.c */
int			sim_init(t_sim *s);
void		sim_destroy(t_sim *s);

/* thread/run.c */
int			sim_run(t_sim *s);
void		wait_gate(t_sim *s);

/* util/time.c */
long long	now_us(void);
void		us_to_ts(long long us, struct timespec *ts);

/* thread/event.c */
void		event_notify(t_event *ev);
void		event_wait(t_event *ev, long long until);
void		sleep_until(t_coder *c, long long until);
void		wait_stop(t_coder *c);

/* thread/run.c, util/log.c, util/log_fmt.c */
int			sim_stopped(t_sim *s);
void		sim_set_stop(t_sim *s);
void		log_state(t_coder *c, const char *msg);
int			log_burnout(t_coder *c);
long long	log_take(t_coder *c);
int			log_fmt_line(char *buf, t_coder *c, long long ts, const char *msg);

/* dongle/heap.c, dongle/heap_ops.c */
void		heap_sift_up(t_heap *h, int i);
void		heap_sift_down(t_heap *h, int i);
int			heap_push(t_heap *h, t_req r);
void		heap_remove(t_heap *h, int id);
int			heap_top_id(t_heap *h);

/* dongle/dongle.c */
void		lock_dongles(t_sim *s, int *ids, int cnt);
void		unlock_dongles(t_sim *s, int *ids, int cnt);
void		notify_neighbours(t_coder *c);

/* dongle/request.c, dongle/acquire.c */
void		pair_ids(t_coder *c, int *ids);
void		coder_enqueue(t_coder *c);
void		coder_dequeue(t_coder *c);
int			coder_acquire(t_coder *c);
void		coder_release(t_coder *c);

/* thread/coder.c */
void		*coder_routine(void *arg);

/* thread/monitor.c */
void		*monitor_routine(void *arg);

#endif
