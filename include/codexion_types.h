#ifndef CODEXION_TYPES_H
# define CODEXION_TYPES_H

# include <pthread.h>
# include <stdbool.h>

/* ドングル1本の行列に入る要求の数。欲しがるのは両隣の2人だけ。 */
# define QUEUE_CAPACITY 2

/* スケジューラの引数。優先度関数の表の添字にもなる。 */
typedef enum e_scheduler
{
	SCHEDULER_FIFO,
	SCHEDULER_EDF,
	SCHEDULER_COUNT
}	t_scheduler;

/*
** ドングルの行列で待つ要求。(key, sequence, id) が小さいほど先に処理する。
** key: 期限(edf)または到着番号(fifo)。
** sequence: 到着番号。要求を出したときに取る全体の通し番号で一意なので、
** key が同じなら到着順になる。id: コーダーの番号。
*/
typedef struct s_request
{
	long long	key;
	long long	sequence;
	int			id;
}	t_request;

/* 要求の二分ヒープ(最小が先頭。自作の優先度付きキュー)。 */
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

/* 1回きりの「イベント」: mutex で守るフラグと条件変数の組。 */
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

/* t_coder と t_simulation は互いを指すので、片方だけ先に宣言する。 */
struct				s_simulation;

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

/*
** コーダーの新しい要求の優先度(小さいほど先)。sequence は
** その要求の到着番号。スケジューラごとに1つの関数がある。
*/
typedef long long	(*t_priority_function)(t_coder *, long long);

typedef struct s_simulation
{
	t_params			params;
	t_priority_function	priority;
	long long			start;
	int					stop;
	int					started;
	int					write_failed;
	long long			sequence;
	pthread_mutex_t		simulation_mutex;
	pthread_cond_t		gate;
	pthread_mutex_t		sequence_mutex;
	t_dongle			*dongles;
	t_request			*request_pool;
	t_coder				*coders;
	pthread_t			monitor;
	int					finished_count;
	int					initialized_count;
}	t_simulation;

#endif
