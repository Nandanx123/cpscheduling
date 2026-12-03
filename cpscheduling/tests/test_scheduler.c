#include "scheduler.h"
#include "queue.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const ProcessSpec basic[] = {
    {1, "P1", 0, 8, 2}, {2, "P2", 1, 4, 1}, {3, "P3", 2, 2, 3}
};

static ScheduleResult run(const ProcessSpec *p, size_t n, Algorithm a, int quantum, int preempt, int aging) {
    ScheduleResult r;
    SchedulerConfig c = {a, quantum, preempt, aging};
    char error[160];
    if (!scheduler_run(p, n, &c, &r, error, sizeof(error))) { fprintf(stderr, "%s: %s\n", scheduler_algorithm_name(a), error); assert(0); }
    return r;
}
static Process *by_pid(ScheduleResult *r, int pid) { size_t i; for (i = 0; i < r->process_count; ++i) if (r->processes[i].pid == pid) return &r->processes[i]; return NULL; }
static void check_complete(ScheduleResult *r, const ProcessSpec *spec, size_t n) {
    size_t i; int cpu = 0;
    for (i = 0; i < r->process_count; ++i) {
        Process *p = &r->processes[i];
        assert(p->state == PROCESS_TERMINATED && p->remaining_time == 0);
        assert(p->completion_time >= p->arrival_time + p->burst_time);
        assert(p->turnaround_time == p->completion_time - p->arrival_time);
        assert(p->waiting_time == p->turnaround_time - p->burst_time - p->io_burst_time);
        assert(p->response_time == p->start_time - p->arrival_time);
        cpu += p->cpu_time_used;
    }
    assert(cpu == r->busy_time);
    assert(r->busy_time + r->idle_time == r->total_time);
    (void)spec; (void)n;
}
static void test_known_orderings(void) {
    ScheduleResult r;
    r = run(basic, 3, ALG_FCFS, 0, 0, 0);
    assert(by_pid(&r,1)->completion_time == 8 && by_pid(&r,2)->completion_time == 12 && by_pid(&r,3)->completion_time == 14);
    assert(by_pid(&r,2)->waiting_time == 7 && r.context_switches == 2); check_complete(&r,basic,3); scheduler_result_destroy(&r);
    r = run(basic, 3, ALG_SJF, 0, 0, 0);
    assert(by_pid(&r,1)->completion_time == 8 && by_pid(&r,3)->completion_time == 10 && by_pid(&r,2)->completion_time == 14);
    scheduler_result_destroy(&r);
    r = run(basic, 3, ALG_SRTF, 0, 0, 0);
    assert(by_pid(&r,3)->completion_time == 4 && by_pid(&r,2)->completion_time == 7 && by_pid(&r,1)->completion_time == 14);
    assert(r.preemptions == 2); check_complete(&r,basic,3); scheduler_result_destroy(&r);
    r = run(basic, 3, ALG_PRIORITY, 0, 0, 0);
    assert(by_pid(&r,1)->completion_time == 8 && by_pid(&r,2)->completion_time == 12 && by_pid(&r,3)->completion_time == 14);
    scheduler_result_destroy(&r);
    r = run(basic, 3, ALG_PRIORITY, 0, 1, 0);
    assert(by_pid(&r,2)->completion_time == 5 && by_pid(&r,1)->completion_time == 12);
    scheduler_result_destroy(&r);
    r = run(basic, 3, ALG_ROUND_ROBIN, 2, 0, 0);
    assert(by_pid(&r,3)->completion_time == 6 && by_pid(&r,2)->completion_time == 10 && by_pid(&r,1)->completion_time == 14);
    check_complete(&r,basic,3); scheduler_result_destroy(&r);
}
static void test_idle_and_metrics(void) {
    const ProcessSpec p[] = {{1,"late",5,2,0}};
    ScheduleResult r = run(p,1,ALG_FCFS,0,0,0);
    assert(r.idle_time == 5 && r.busy_time == 2 && r.total_time == 7);
    assert(fabs(r.cpu_utilization - (200.0/7.0)) < 0.001);
    assert(by_pid(&r,1)->waiting_time == 0 && by_pid(&r,1)->response_time == 0);
    check_complete(&r,p,1); scheduler_result_destroy(&r);
}
static void test_ties_and_quantum_arrival(void) {
    const ProcessSpec p[] = {{9,"A",0,3,2},{4,"B",0,3,2}};
    ScheduleResult r = run(p,2,ALG_SJF,0,0,0);
    assert(r.timeline[0].pid == 4); scheduler_result_destroy(&r);
    { const ProcessSpec q[] = {{1,"A",0,4,0},{2,"B",2,1,0}};
      r = run(q,2,ALG_ROUND_ROBIN,2,0,0);
      assert(r.timeline[0].pid == 1 && r.timeline[0].end_time == 2);
      assert(r.timeline[1].pid == 2 && r.timeline[1].start_time == 2);
      scheduler_result_destroy(&r); }
}
static void test_priority_aging(void) {
    const ProcessSpec p[] = {{1,"Leader",0,2,0},{2,"Aged",0,1,5},{3,"New priority",2,1,4}};
    ScheduleResult r = run(p,3,ALG_PRIORITY,0,1,1);
    assert(by_pid(&r,1)->completion_time==2);
    assert(by_pid(&r,2)->start_time==2 && by_pid(&r,2)->completion_time==3);
    assert(by_pid(&r,3)->completion_time==4);
    scheduler_result_destroy(&r);
}
static void test_io_waiting_and_completion(void) {
    const ProcessSpec p[]={{1,"Reader",0,6,2,2,3},{2,"Editor",0,5,1,0,0}};
    ScheduleResult r=run(p,2,ALG_FCFS,0,0,0);
    assert(r.io_timeline_count==1);
    assert(r.io_timeline[0].pid==1&&r.io_timeline[0].request_time==2);
    assert(r.io_timeline[0].start_time==2&&r.io_timeline[0].end_time==5);
    assert(by_pid(&r,1)->completion_time==11&&by_pid(&r,1)->waiting_time==2);
    assert(by_pid(&r,2)->completion_time==7&&r.total_time==11);
    check_complete(&r,p,2);scheduler_result_destroy(&r);
}
static void test_validation_and_queue(void) {
    ScheduleResult r; SchedulerConfig c = {ALG_ROUND_ROBIN,0,0,0}; char e[80];
    const ProcessSpec invalid[] = {{1,"bad",0,0,0}};
    assert(!scheduler_run(invalid,1,&c,&r,e,sizeof(e)));
    c.time_quantum = 2;
    { const ProcessSpec dup[] = {{1,"A",0,1,0},{1,"B",0,1,0}}; assert(!scheduler_run(dup,2,&c,&r,e,sizeof(e))); }
    { IntQueue q; int x; assert(queue_init(&q,2)); assert(queue_is_empty(&q)); assert(!queue_dequeue(&q,&x));
      assert(queue_enqueue(&q,7) && queue_enqueue(&q,8) && !queue_enqueue(&q,9)); assert(queue_dequeue(&q,&x)&&x==7);
      assert(queue_enqueue(&q,9)); assert(queue_dequeue(&q,&x)&&x==8); assert(queue_dequeue(&q,&x)&&x==9); queue_destroy(&q); }
}
int main(void) {
    test_known_orderings(); test_idle_and_metrics(); test_ties_and_quantum_arrival(); test_priority_aging(); test_io_waiting_and_completion(); test_validation_and_queue();
    puts("All scheduler tests passed."); return 0;
}
