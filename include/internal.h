#ifndef INTERNAL_H
# define INTERNAL_H

# include <errno.h>
# include <limits.h>
# include <pthread.h>
# include <stdio.h>
# include <stdlib.h>
# include <string.h>
# include <sys/time.h>
# include <unistd.h>

# include "codexion.h"

/* Polling period of the monitor thread (microseconds). */
# define MONITOR_PERIOD_MICROSECONDS 500

/* Size of the buffer for one log line, newline included (log_format.c). */
# define LOG_LINE_MAX 96

/* thread/run.c */
void				wait_gate(t_simulation *simulation);
int					simulation_stopped(t_simulation *simulation);
void				simulation_set_stop(t_simulation *simulation);

/* util/time.c */
long long			now_microseconds(void);
void				microseconds_to_timespec(long long microseconds,
						struct timespec *result);

/* thread/event.c */
void				event_notify(t_event *event);
void				event_wait(t_event *event, long long until);
void				sleep_until(t_coder *coder, long long until);
void				wait_stop(t_coder *coder);

/* util/log.c, util/log_format.c */
void				log_state(t_coder *coder, const char *message);
int					log_burnout(t_coder *coder);
long long			log_take(t_coder *coder);
int					log_format_line(char *buffer, t_coder *coder,
						long long timestamp, const char *message);

/* dongle/heap.c, dongle/heap_operations.c */
void				heap_sift_up(t_heap *heap, int i);
void				heap_sift_down(t_heap *heap, int i);
int					heap_push(t_heap *heap, t_request request);
void				heap_remove(t_heap *heap, int id);
int					heap_top_id(t_heap *heap);

/* dongle/priority.c */
t_priority_function	priority_function(t_scheduler scheduler);

/* dongle/dongle.c */
void				lock_dongles(t_simulation *simulation, int *dongle_ids,
						int count);
void				unlock_dongles(t_simulation *simulation, int *dongle_ids,
						int count);
void				notify_neighbours(t_coder *coder);

/* dongle/request.c, dongle/acquire.c */
void				pair_dongle_ids(t_coder *coder, int *dongle_ids);
void				coder_enqueue(t_coder *coder);
void				coder_dequeue(t_coder *coder);
int					coder_acquire(t_coder *coder);
void				coder_release(t_coder *coder);

/* thread/coder.c */
void				*coder_routine(void *argument);

/* thread/monitor.c */
void				*monitor_routine(void *argument);

#endif
