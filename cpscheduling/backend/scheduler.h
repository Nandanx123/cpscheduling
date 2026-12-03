#ifndef SCHEDULX_SCHEDULER_H
#define SCHEDULX_SCHEDULER_H

#include "process.h"
#include <stddef.h>

typedef enum { ALG_FCFS, ALG_SJF, ALG_SRTF, ALG_PRIORITY, ALG_ROUND_ROBIN } Algorithm;
typedef struct { Algorithm algorithm; int time_quantum; int priority_preemptive; int aging_interval; } SchedulerConfig;
typedef struct { int pid; int start_time; int end_time; } ExecutionSegment;
typedef struct { int pid; int request_time; int start_time; int end_time; } IoSegment;
typedef struct {
    Process *processes;
    size_t process_count;
    ExecutionSegment *timeline;
    size_t timeline_count;
    IoSegment *io_timeline;
    size_t io_timeline_count;
    int total_time, busy_time, idle_time, context_switches, preemptions;
    double cpu_utilization, throughput;
    double average_waiting_time, average_turnaround_time, average_response_time;
} ScheduleResult;

int scheduler_run(const ProcessSpec *specs, size_t count, const SchedulerConfig *config, ScheduleResult *result, char *error, size_t error_size);
void scheduler_result_destroy(ScheduleResult *result);
const char *scheduler_algorithm_name(Algorithm algorithm);

#endif
