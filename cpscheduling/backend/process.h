#ifndef SCHEDULX_PROCESS_H
#define SCHEDULX_PROCESS_H

#include <stddef.h>

#define PROCESS_NAME_MAX 63

typedef enum {
    PROCESS_NEW = 0,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_WAITING,
    PROCESS_TERMINATED
} ProcessState;

typedef struct Process {
    int pid;
    char name[PROCESS_NAME_MAX + 1];
    int arrival_time;
    int burst_time;
    int remaining_time;
    int priority;
    int start_time;
    int completion_time;
    int turnaround_time;
    int waiting_time;
    int response_time;
    int state;
    int parent_pid;
    int cpu_time_used;
    int io_after_cpu;
    int io_burst_time;
    int io_requested;
    struct Process *next;
} Process;

typedef struct {
    int pid;
    char name[PROCESS_NAME_MAX + 1];
    int arrival_time;
    int burst_time;
    int priority;
    int io_after;
    int io_burst;
} ProcessSpec;

void process_init(Process *process, const ProcessSpec *spec);
int process_spec_valid(const ProcessSpec *spec);
void process_update_state(Process *process, ProcessState state);
void process_reset(Process *process);
void process_calculate_metrics(Process *process);
int process_list_insert(Process **head, Process *process);
Process *process_list_find(Process *head, int pid);
int process_list_remove(Process **head, int pid);
size_t process_list_count(const Process *head);
void process_list_free(Process **head);

#endif
