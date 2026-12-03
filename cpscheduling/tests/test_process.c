#include "process.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

int main(void) {
    ProcessSpec a = {1,"alpha",0,5,1}, b = {2,"beta",1,3,2};
    Process *head = NULL, *pa = (Process *)malloc(sizeof(Process)), *pb = (Process *)malloc(sizeof(Process));
    assert(pa && pb); process_init(pa,&a); process_init(pb,&b);
    assert(process_list_insert(&head,pa)); assert(process_list_insert(&head,pb));
    assert(process_list_count(head)==2 && process_list_find(head,2)==pb);
    assert(!process_list_insert(&head,pb));
    assert(process_list_remove(&head,1)); assert(!process_list_find(head,1)); free(pa);
    process_reset(pb); assert(pb->remaining_time==3 && pb->state==PROCESS_NEW && pb->start_time==-1);
    process_list_free(&head); assert(!head); puts("All process registry tests passed."); return 0;
}
