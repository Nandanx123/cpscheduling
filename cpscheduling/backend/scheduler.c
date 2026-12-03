#include "scheduler.h"
#include "queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cpu_burst_remaining(const Process *p) {
    if (p->io_burst_time > 0 && !p->io_requested) return p->io_after_cpu - p->cpu_time_used;
    return p->remaining_time;
}

static int process_blocked_time(const ScheduleResult *r, int pid, int now) {
    size_t i; int total = 0;
    for (i = 0; i < r->io_timeline_count; ++i) if (r->io_timeline[i].pid == pid) {
        int end = r->io_timeline[i].end_time < 0 || r->io_timeline[i].end_time > now ? now : r->io_timeline[i].end_time;
        if (end > r->io_timeline[i].request_time) total += end - r->io_timeline[i].request_time;
    }
    return total;
}

static int better(const Process *candidate, const Process *best, Algorithm alg, int now,
                  int aging_interval, const ScheduleResult *result) {
    int cp, bp;
    if (!best) return 1;
    switch (alg) {
    case ALG_SJF: return cpu_burst_remaining(candidate) < cpu_burst_remaining(best) ||
        (cpu_burst_remaining(candidate) == cpu_burst_remaining(best) && (candidate->arrival_time < best->arrival_time || (candidate->arrival_time == best->arrival_time && candidate->pid < best->pid)));
    case ALG_SRTF: return cpu_burst_remaining(candidate) < cpu_burst_remaining(best) ||
        (cpu_burst_remaining(candidate) == cpu_burst_remaining(best) && (candidate->arrival_time < best->arrival_time || (candidate->arrival_time == best->arrival_time && candidate->pid < best->pid)));
    case ALG_PRIORITY:
        cp = candidate->priority; bp = best->priority;
        if (aging_interval > 0) {
            int cw = now - candidate->arrival_time - candidate->cpu_time_used - process_blocked_time(result,candidate->pid,now);
            int bw = now - best->arrival_time - best->cpu_time_used - process_blocked_time(result,best->pid,now);
            if (cw > 0) cp -= cw / aging_interval;
            if (bw > 0) bp -= bw / aging_interval;
        }
        if (cp != bp) return cp < bp;
        return candidate->arrival_time < best->arrival_time || (candidate->arrival_time == best->arrival_time && candidate->pid < best->pid);
    default: return 0;
    }
}

static int append_io_segment(ScheduleResult *r,size_t *cap,int pid,int request) {
    IoSegment *p;
    if(r->io_timeline_count==*cap){size_t nc=*cap?*cap*2:8;p=(IoSegment*)realloc(r->io_timeline,nc*sizeof(*p));if(!p)return 0;r->io_timeline=p;*cap=nc;}
    r->io_timeline[r->io_timeline_count++]=(IoSegment){pid,request,-1,-1};return 1;
}

static IoSegment *find_io_segment(ScheduleResult *r,int pid) {
    size_t i=r->io_timeline_count;
    while(i>0){--i;if(r->io_timeline[i].pid==pid&&r->io_timeline[i].start_time<0)return &r->io_timeline[i];}
    return NULL;
}

static int mark_arrivals(Process *p,size_t n,int now,Algorithm algorithm,IntQueue *ready) {
    size_t i;
    for(i=0;i<n;++i) if(p[i].state==PROCESS_NEW&&p[i].arrival_time<=now) {
        if((algorithm==ALG_FCFS||algorithm==ALG_ROUND_ROBIN)&&!queue_enqueue(ready,(int)i))return 0;
        process_update_state(&p[i],PROCESS_READY);
    }
    return 1;
}

static int append_segment(ScheduleResult *r, size_t *cap, int pid, int start, int end) {
    ExecutionSegment *p;
    if (r->timeline_count && r->timeline[r->timeline_count - 1].pid == pid && r->timeline[r->timeline_count - 1].end_time == start) {
        r->timeline[r->timeline_count - 1].end_time = end; return 1;
    }
    if (r->timeline_count == *cap) {
        size_t nc = *cap ? *cap * 2 : 16;
        p = (ExecutionSegment *)realloc(r->timeline, nc * sizeof(*p));
        if (!p) return 0;
        r->timeline = p; *cap = nc;
    }
    r->timeline[r->timeline_count++] = (ExecutionSegment){pid, start, end}; return 1;
}

static int next_arrival(const Process *p, size_t n, int now) {
    int next = -1;
    size_t i;
    for (i = 0; i < n; ++i) if (p[i].state == PROCESS_NEW && p[i].arrival_time >= now && (next < 0 || p[i].arrival_time < next)) next = p[i].arrival_time;
    return next;
}

int scheduler_run(const ProcessSpec *specs, size_t n, const SchedulerConfig *cfg, ScheduleResult *out, char *err, size_t errsz) {
    Process *p = NULL;
    IntQueue q = {0}, ioq = {0};
    size_t i, timeline_cap = 0, io_cap = 0;
    int now = 0, finished = 0, running = -1, last_pid = -1, previous_incomplete = 0;
    int quantum_left = 0, io_running = -1, io_remaining = 0;
    if (err && errsz) err[0] = '\0';
    if (!out || !cfg || (!specs && n) || !n) { if (err && errsz) snprintf(err, errsz, "A non-empty workload and output/config are required."); return 0; }
    memset(out, 0, sizeof(*out));
    if (cfg->algorithm < ALG_FCFS || cfg->algorithm > ALG_ROUND_ROBIN ||
        (cfg->algorithm == ALG_ROUND_ROBIN && cfg->time_quantum <= 0) || cfg->aging_interval < 0) {
        if (err && errsz) snprintf(err, errsz, "Invalid algorithm, time quantum, or aging interval.");
        return 0;
    }
    p = (Process *)calloc(n, sizeof(*p));
    if (!p) { if (err && errsz) snprintf(err, errsz, "Out of memory."); return 0; }
    for (i = 0; i < n; ++i) {
        size_t j;
        if (!process_spec_valid(&specs[i])) { if (err && errsz) snprintf(err, errsz, "Invalid process at index %lu.", (unsigned long)i); free(p); return 0; }
        for (j = 0; j < i; ++j) if (specs[j].pid == specs[i].pid) { if (err && errsz) snprintf(err, errsz, "Duplicate PID %d.", specs[i].pid); free(p); return 0; }
        process_init(&p[i], &specs[i]);
    }
    if (cfg->algorithm == ALG_FCFS || cfg->algorithm == ALG_ROUND_ROBIN) {
        if (!queue_init(&q, n + 1)) { if (err && errsz) snprintf(err, errsz, "Unable to allocate ready queue."); free(p); return 0; }
    }
    if(!queue_init(&ioq,n+1)){if(err&&errsz)snprintf(err,errsz,"Unable to allocate I/O queue.");queue_destroy(&q);free(p);return 0;}
    while (finished < (int)n) {
        if(!mark_arrivals(p,n,now,cfg->algorithm,&q)){if(err&&errsz)snprintf(err,errsz,"Ready queue overflow.");goto fail;}
        if(io_running<0){int next_io;if(queue_dequeue(&ioq,&next_io)){IoSegment *record=find_io_segment(out,p[next_io].pid);if(!record){if(err&&errsz)snprintf(err,errsz,"I/O event history is inconsistent.");goto fail;}io_running=next_io;io_remaining=p[next_io].io_burst_time;record->start_time=now;}}

        if (cfg->algorithm == ALG_FCFS || cfg->algorithm == ALG_ROUND_ROBIN) {
            if (running < 0) {
                int selected;
                if (queue_dequeue(&q, &selected)) { running = selected; quantum_left = cfg->algorithm == ALG_ROUND_ROBIN ? cfg->time_quantum : 0; }
            }
        } else {
            int best = -1;
            if (((cfg->algorithm == ALG_PRIORITY && !cfg->priority_preemptive) || cfg->algorithm == ALG_SJF) && running >= 0) best = running;
            else {
                for (i = 0; i < n; ++i) if (p[i].state == PROCESS_READY || (cfg->algorithm == ALG_SRTF && (int)i == running) || (cfg->algorithm == ALG_PRIORITY && cfg->priority_preemptive && (int)i == running)) {
                    if (better(&p[i], best >= 0 ? &p[best] : NULL, cfg->algorithm, now, cfg->aging_interval,out)) best = (int)i;
                }
            }
            if (best >= 0 && best != running) {
                if (running >= 0) { process_update_state(&p[running], PROCESS_READY); previous_incomplete = 1; }
                running = best;
            }
        }

        if (running < 0) {
            int arrival = next_arrival(p, n, now);
            if(io_running>=0){arrival=now+1;}
            else if (arrival < 0) { if (err && errsz) snprintf(err, errsz, "Scheduler deadlock."); goto fail; }
            if (!append_segment(out, &timeline_cap, -1, now, arrival)) { if (err && errsz) snprintf(err, errsz, "Out of memory."); goto fail; }
            out->idle_time += arrival - now; now = arrival;
            if(io_running>=0&&--io_remaining==0){IoSegment *record=NULL;size_t k;for(k=out->io_timeline_count;k>0;--k)if(out->io_timeline[k-1].pid==p[io_running].pid&&out->io_timeline[k-1].end_time<0){record=&out->io_timeline[k-1];break;}if(record)record->end_time=now;if(p[io_running].remaining_time==0){p[io_running].completion_time=now;process_update_state(&p[io_running],PROCESS_TERMINATED);process_calculate_metrics(&p[io_running]);++finished;}else{process_update_state(&p[io_running],PROCESS_READY);if((cfg->algorithm==ALG_FCFS||cfg->algorithm==ALG_ROUND_ROBIN)&&!queue_enqueue(&q,io_running)){if(err&&errsz)snprintf(err,errsz,"Ready queue overflow.");goto fail;}}io_running=-1;io_remaining=0;}
            continue;
        }

        if (p[running].start_time < 0) { p[running].start_time = now; p[running].response_time = now - p[running].arrival_time; }
        if (p[running].state != PROCESS_RUNNING) process_update_state(&p[running], PROCESS_RUNNING);
        if (last_pid >= 0 && last_pid != p[running].pid) ++out->context_switches;
        if (previous_incomplete && last_pid >= 0 && last_pid != p[running].pid) ++out->preemptions;
        previous_incomplete = 0;
        last_pid = p[running].pid;
        if (!append_segment(out, &timeline_cap, p[running].pid, now, now + 1)) { if (err && errsz) snprintf(err, errsz, "Out of memory."); goto fail; }
        {int current=running;--p[current].remaining_time;++p[current].cpu_time_used;++now;++out->busy_time;
         if(!mark_arrivals(p,n,now,cfg->algorithm,&q)){if(err&&errsz)snprintf(err,errsz,"Ready queue overflow.");goto fail;}
         if(io_running>=0&&--io_remaining==0){IoSegment *record=NULL;size_t k;for(k=out->io_timeline_count;k>0;--k)if(out->io_timeline[k-1].pid==p[io_running].pid&&out->io_timeline[k-1].end_time<0){record=&out->io_timeline[k-1];break;}if(record)record->end_time=now;if(p[io_running].remaining_time==0){p[io_running].completion_time=now;process_update_state(&p[io_running],PROCESS_TERMINATED);process_calculate_metrics(&p[io_running]);++finished;}else{process_update_state(&p[io_running],PROCESS_READY);if((cfg->algorithm==ALG_FCFS||cfg->algorithm==ALG_ROUND_ROBIN)&&!queue_enqueue(&q,io_running)){if(err&&errsz)snprintf(err,errsz,"Ready queue overflow.");goto fail;}}io_running=-1;io_remaining=0;}
         if(p[current].io_burst_time>0&&!p[current].io_requested&&p[current].cpu_time_used==p[current].io_after_cpu){p[current].io_requested=1;process_update_state(&p[current],PROCESS_WAITING);if(!append_io_segment(out,&io_cap,p[current].pid,now)||!queue_enqueue(&ioq,current)){if(err&&errsz)snprintf(err,errsz,"Unable to record I/O request.");goto fail;}running=-1;previous_incomplete=0;}
         else if(p[current].remaining_time==0){p[current].completion_time=now;process_update_state(&p[current],PROCESS_TERMINATED);process_calculate_metrics(&p[current]);++finished;running=-1;previous_incomplete=0;}
         else if(cfg->algorithm==ALG_ROUND_ROBIN&&--quantum_left==0){process_update_state(&p[current],PROCESS_READY);if(!queue_enqueue(&q,current)){if(err&&errsz)snprintf(err,errsz,"Ready queue overflow.");goto fail;}running=-1;quantum_left=cfg->time_quantum;if(!queue_is_empty(&q))previous_incomplete=1;}
        }
    }
    queue_destroy(&q);queue_destroy(&ioq);
    out->processes = p; out->process_count = n; out->total_time = now;
    out->cpu_utilization = now ? 100.0 * out->busy_time / now : 0.0;
    out->throughput = now ? (double)n / now : 0.0;
    for (i = 0; i < n; ++i) {
        out->average_waiting_time += p[i].waiting_time;
        out->average_turnaround_time += p[i].turnaround_time;
        out->average_response_time += p[i].response_time;
    }
    out->average_waiting_time /= n; out->average_turnaround_time /= n; out->average_response_time /= n;
    return 1;
fail:
    queue_destroy(&q);queue_destroy(&ioq);free(p);free(out->timeline);free(out->io_timeline);memset(out,0,sizeof(*out));return 0;
}

void scheduler_result_destroy(ScheduleResult *r) { if (r) { free(r->processes); free(r->timeline); free(r->io_timeline); memset(r, 0, sizeof(*r)); } }
const char *scheduler_algorithm_name(Algorithm a) {
    switch (a) { case ALG_FCFS: return "FCFS"; case ALG_SJF: return "SJF"; case ALG_SRTF: return "SRTF"; case ALG_PRIORITY: return "Priority"; case ALG_ROUND_ROBIN: return "Round Robin"; default: return "Unknown"; }
}
