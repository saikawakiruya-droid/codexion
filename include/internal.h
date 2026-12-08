#ifndef INTERNAL_H
# define INTERNAL_H

# include <errno.h>
# include <limits.h>
# include <pthread.h>
# include <stdbool.h>
# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <sys/time.h>
# include <unistd.h>

# include "codexion.h"

# define NS_PER_MS 1000000LL

# define MONITOR_PERIOD_MICROSECONDS 500

# define LOG_LINE_MAX 96

void				wait_gate(t_simulation *simulation);
bool				simulation_stopped(t_simulation *simulation);
void				simulation_set_stop(t_simulation *simulation);

long long			now_nanoseconds(void);
void				nanoseconds_to_timespec(long long microseconds,
						struct timespec *result);

void				event_notify(t_event *event);
void				event_wait(t_event *event, long long until);
void				sleep_until(t_coder *coder, long long until);
void				wait_stop(t_coder *coder);

void				log_state(t_coder *coder, const char *message);
void				log_debugging(t_coder *coder);
bool				log_burnout(t_coder *coder);
void				log_compile_start(t_coder *coder);
int					log_format_line(char *buffer, t_coder *coder,
						long long timestamp, const char *message);
bool				log_write_all(const char *buffer, int length);

void				heap_sift_up(t_heap *heap, int i);
void				heap_sift_down(t_heap *heap, int i);
bool				heap_push(t_heap *heap, t_request request);
void				heap_remove(t_heap *heap, int id);
int					heap_top_id(t_heap *heap);

t_priority_function	priority_function(t_scheduler scheduler);

void				lock_dongles(t_simulation *simulation, int *dongle_ids,
						int count);
void				unlock_dongles(t_simulation *simulation, int *dongle_ids,
						int count);
void				notify_neighbours(t_coder *coder);

void				pair_dongle_ids(t_coder *coder, int *dongle_ids);
void				coder_enqueue(t_coder *coder);
void				coder_dequeue(t_coder *coder);
bool				coder_acquire(t_coder *coder);
void				coder_release(t_coder *coder);

void				*coder_routine(void *argument);

void				*monitor_routine(void *argument);

#endif
