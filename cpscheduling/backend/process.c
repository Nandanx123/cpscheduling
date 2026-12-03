#include "process.h"

#include <stdlib.h>
#include <string.h>

void process_init(Process *p, const ProcessSpec *s) {
    size_t name_len=0;
    if (!p || !s) return;
    memset(p, 0, sizeof(*p));
    p->pid = s->pid;
    while(name_len<PROCESS_NAME_MAX&&s->name[name_len]){p->name[name_len]=s->name[name_len];++name_len;}
    p->name[name_len] = '\0';
    p->arrival_time = s->arrival_time;
    p->burst_time = s->burst_time;
    p->remaining_time = s->burst_time;
    p->priority = s->priority;
    p->io_after_cpu = s->io_after;
    p->io_burst_time = s->io_burst;
    p->start_time = -1;
    p->completion_time = -1;
    p->state = PROCESS_NEW;
}

int process_spec_valid(const ProcessSpec *s) {
    if (!s || s->pid <= 0 || s->arrival_time < 0 || s->burst_time <= 0 || s->priority < 0 || s->name[0] == '\0') return 0;
    if ((s->io_after == 0 && s->io_burst == 0) || (s->io_after > 0 && s->io_after <= s->burst_time && s->io_burst > 0)) return 1;
    return 0;
}

void process_update_state(Process *p, ProcessState state) { if (p) p->state = (int)state; }

void process_reset(Process *p) {
    if (!p) return;
    p->remaining_time = p->burst_time;
    p->start_time = p->completion_time = -1;
    p->turnaround_time = p->waiting_time = p->response_time = 0;
    p->cpu_time_used = 0;
    p->io_requested = 0;
    p->state = PROCESS_NEW;
}

void process_calculate_metrics(Process *p) {
    if (!p || p->completion_time < 0 || p->start_time < 0) return;
    p->turnaround_time = p->completion_time - p->arrival_time;
    p->waiting_time = p->turnaround_time - p->burst_time - p->io_burst_time;
    p->response_time = p->start_time - p->arrival_time;
}

int process_list_insert(Process **head, Process *p) {
    Process *it;
    if (!head || !p || p->pid <= 0 || process_list_find(*head, p->pid)) return 0;
    p->next = NULL;
    if (!*head) { *head = p; return 1; }
    for (it = *head; it->next; it = it->next) {}
    it->next = p;
    return 1;
}

Process *process_list_find(Process *head, int pid) {
    for (; head; head = head->next) if (head->pid == pid) return head;
    return NULL;
}

int process_list_remove(Process **head, int pid) {
    Process **link;
    if (!head) return 0;
    for (link = head; *link; link = &(*link)->next) {
        if ((*link)->pid == pid) { Process *old = *link; *link = old->next; old->next = NULL; return 1; }
    }
    return 0;
}

size_t process_list_count(const Process *head) {
    size_t n = 0;
    for (; head; head = head->next) ++n;
    return n;
}

void process_list_free(Process **head) {
    if (!head) return;
    while (*head) { Process *next = (*head)->next; free(*head); *head = next; }
}
