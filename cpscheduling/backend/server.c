#include "server.h"
#include "scheduler.h"
#include "dsa.h"
#include "memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define CLOSESOCK closesocket
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
typedef int sock_t;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define CLOSESOCK close
#endif

#define REQUEST_MAX 65536
#define BODY_MAX 131072
#define PROCESS_MAX 128
static ScheduleResult sim;
static int sim_ready = 0, sim_time = 0, sim_paused = 1;
static ProcessSpec workload[PROCESS_MAX];
static size_t workload_count;
static SchedulerConfig sim_cfg = {ALG_FCFS, 2, 0, 0};
static DsaState dsa_state;
static DsaState dsa_history[DSA_HISTORY];
static size_t dsa_history_count;
static int dsa_ready;
static MemoryState memory_state;

static int send_all(sock_t s, const char *p, size_t n) {
    while (n) {
        int sent = (int)send(s, p, (int)n, 0);
        if (sent <= 0) return 0;
        p += sent; n -= (size_t)sent;
    }
    return 1;
}
static void response(sock_t s, int status, const char *type, const char *body) {
    char head[256]; int n = snprintf(head,sizeof(head),"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\nAccess-Control-Allow-Headers: Content-Type\r\nConnection: close\r\nContent-Length: %lu\r\n\r\n",status,status==200?"OK":status==400?"Bad Request":status==404?"Not Found":"Internal Server Error",type,(unsigned long)strlen(body));
    send_all(s,head,(size_t)n); send_all(s,body,strlen(body));
}
static const char *skip_ws(const char*p){while(*p&&isspace((unsigned char)*p))++p;return p;}
static int json_string(const char **cursor,char*out,size_t cap){const char*p=*cursor;size_t n=0;if(*p!='"'||cap<1)return 0;++p;while(*p&&*p!='"'){unsigned char c=(unsigned char)*p++;if(c=='\\'){c=(unsigned char)*p++;if(!c)return 0;switch(c){case '"':case '\\':case '/':break;case 'b':c=' ';break;case 'f':case 'n':case 'r':case 't':c=' ';break;case 'u':{int value=0,k;for(k=0;k<4;++k){int h=*p++;if(h>='0'&&h<='9')value=value*16+h-'0';else if(h>='a'&&h<='f')value=value*16+h-'a'+10;else if(h>='A'&&h<='F')value=value*16+h-'A'+10;else return 0;}c=value<128?(unsigned char)value:'?';break;}default:return 0;}}if(c<32)return 0;if(n+1<cap)out[n++]=(char)c;}if(*p!='"')return 0;out[n]=0;*cursor=p+1;return 1;}
static const char *skip_value(const char*p,int depth){char tmp[2];p=skip_ws(p);if(depth>32)return NULL;if(*p=='"'){if(!json_string(&p,tmp,sizeof(tmp)))return NULL;while(*p=='?' )++p;return p;}if(*p=='{'||*p=='['){char close=*p=='{'?'}':']';++p;p=skip_ws(p);if(*p==close)return p+1;for(;;){if(close=='}'){char key[128];if(!json_string(&p,key,sizeof(key)))return NULL;p=skip_ws(p);if(*p++!=':')return NULL;}p=skip_value(p,depth+1);if(!p)return NULL;p=skip_ws(p);if(*p==close)return p+1;if(*p++!=',')return NULL;p=skip_ws(p);}}{const char*start=p;while(*p&&!strchr(",]} \t\r\n",*p))++p;return p>start?p:NULL;}}
static const char *json_find_value(const char*obj,const char*key){const char*p=skip_ws(obj);if(*p++!='{')return NULL;p=skip_ws(p);while(*p&&*p!='}'){char name[128];const char*value;if(!json_string(&p,name,sizeof(name)))return NULL;p=skip_ws(p);if(*p++!=':')return NULL;value=skip_ws(p);if(!strcmp(name,key))return value;p=skip_value(value,0);if(!p)return NULL;p=skip_ws(p);if(*p=='}')break;if(*p++!=',')return NULL;p=skip_ws(p);}return NULL;}
static int get_int(const char*obj,const char*key,int fallback){const char*p=json_find_value(obj,key);char*end;long v;if(!p)return fallback;if(*p=='-'||isdigit((unsigned char)*p)){v=strtol(p,&end,10);if(end==p||(*end&&!strchr(",]} \t\r\n",*end))||v<INT_MIN||v>INT_MAX)return fallback;return(int)v;}return fallback;}
static int get_string(const char*obj,const char*key,char*out,size_t cap){const char*p=json_find_value(obj,key);if(!p)return 0;p=skip_ws(p);return json_string(&p,out,cap);}
static int parse_algorithm(const char*v,Algorithm*a){if(!strcmp(v,"FCFS"))*a=ALG_FCFS;else if(!strcmp(v,"SJF"))*a=ALG_SJF;else if(!strcmp(v,"SRTF"))*a=ALG_SRTF;else if(!strcmp(v,"Priority"))*a=ALG_PRIORITY;else if(!strcmp(v,"Round Robin"))*a=ALG_ROUND_ROBIN;else return 0;return 1;}
static int parse_processes(const char*body,ProcessSpec*out,size_t*count){const char*p=json_find_value(body,"processes");size_t n=0;int total_burst=0;if(!p||*p!='[')return 0;++p;for(;;){const char*end;char obj[1024];size_t len;p=skip_ws(p);if(*p==']')break;if(*p==','){++p;continue;}if(*p!='{')return 0;end=skip_value(p,0);if(!end)return 0;len=(size_t)(end-p);if(len>=sizeof(obj)||n>=PROCESS_MAX)return 0;memcpy(obj,p,len);obj[len]=0;if(!get_string(obj,"name",out[n].name,sizeof(out[n].name)))return 0;out[n].pid=get_int(obj,"pid",-1);out[n].arrival_time=get_int(obj,"arrival",-1);out[n].burst_time=get_int(obj,"burst",-1);out[n].priority=get_int(obj,"priority",0);out[n].io_after=get_int(obj,"ioAfter",0);out[n].io_burst=get_int(obj,"ioBurst",0);if(!process_spec_valid(&out[n])||out[n].arrival_time>1000000||out[n].burst_time>1000||out[n].io_burst>1000||total_burst>1000-out[n].burst_time)return 0;total_burst+=out[n].burst_time;++n;p=end;}*count=n;return n>0;}
static const char *state_name(int state) {
    static const char *names[]={"NEW","READY","RUNNING","WAITING","TERMINATED"};
    return state>=0&&state<=4?names[state]:"NEW";
}
static void escape_json_string(const char *src,char *dst,size_t cap) {
    size_t i=0,j=0;
    while(src[i]&&j+2<cap){unsigned char c=(unsigned char)src[i++];if(c=='"'||c=='\\'){dst[j++]='\\';dst[j++]=(char)c;}else if(c<32){dst[j++]=' ';}else dst[j++]=(char)c;}
    dst[j]='\0';
}
static int pid_running_at(int t) {
    size_t i; for(i=0;i<sim.timeline_count;++i) if(sim.timeline[i].start_time<=t&&t<sim.timeline[i].end_time) return sim.timeline[i].pid;
    return -1;
}
static int cpu_used_at(int pid,int t) {
    size_t i; int used=0;
    for(i=0;i<sim.timeline_count;++i) {
        const ExecutionSegment *x=&sim.timeline[i];
        if(x->pid==pid&&x->start_time<t) { int end=x->end_time<t?x->end_time:t; if(end>x->start_time) used+=end-x->start_time; }
    }
    return used;
}
static int io_blocked_at(int pid,int t) {
    size_t i;int used=0;
    for(i=0;i<sim.io_timeline_count;++i){IoSegment*x=&sim.io_timeline[i];if(x->pid==pid&&x->request_time<t){int end=x->end_time<t?x->end_time:t;if(x->end_time<0||end>t)end=t;if(end>x->request_time)used+=end-x->request_time;}}
    return used;
}
static void state_json(char *out,size_t cap) {
    size_t used=0,i; int running=pid_running_at(sim_time),io_active=-1;
    for(i=0;i<sim.io_timeline_count;++i){IoSegment*x=&sim.io_timeline[i];if(x->request_time<=sim_time&&x->start_time>=0&&x->start_time<=sim_time&&x->end_time>sim_time){io_active=x->pid;break;}}
    used+=(size_t)snprintf(out+used,cap-used,"{\"time\":%d,\"totalTime\":%d,\"algorithm\":\"%s\",\"paused\":%s,\"complete\":%s,\"runningPid\":%d,\"ioActivePid\":%d,\"processes\":[",sim_time,sim.total_time,scheduler_algorithm_name(sim_cfg.algorithm),sim_paused?"true":"false",sim_time>=sim.total_time?"true":"false",running,io_active);
    for(i=0;i<sim.process_count&&used<cap;++i) {
        Process *p=&sim.processes[i]; int st, cpu, wt, ta, rt, is_waiting=0; size_t k; char safe_name[PROCESS_NAME_MAX*2+1];
        for(k=0;k<sim.io_timeline_count;++k)if(sim.io_timeline[k].pid==p->pid&&sim.io_timeline[k].request_time<=sim_time&&sim.io_timeline[k].end_time>sim_time){is_waiting=1;break;}
        if(p->arrival_time>sim_time) st=PROCESS_NEW;
        else if(p->completion_time<=sim_time) st=PROCESS_TERMINATED;
        else if(is_waiting) st=PROCESS_WAITING;
        else if(p->pid==running) st=PROCESS_RUNNING;
        else st=PROCESS_READY;
        cpu=cpu_used_at(p->pid,sim_time); wt=st==PROCESS_TERMINATED?p->waiting_time:(sim_time>p->arrival_time?sim_time-p->arrival_time-cpu-io_blocked_at(p->pid,sim_time):0); ta=st==PROCESS_TERMINATED?p->turnaround_time:(sim_time>p->arrival_time?sim_time-p->arrival_time:0); rt=p->start_time>=0&&p->start_time<=sim_time?p->response_time:0; escape_json_string(p->name,safe_name,sizeof(safe_name));
        used+=(size_t)snprintf(out+used,cap-used,"%s{\"pid\":%d,\"name\":\"%s\",\"arrival\":%d,\"burst\":%d,\"remaining\":%d,\"priority\":%d,\"startTime\":%d,\"completionTime\":%d,\"state\":\"%s\",\"waiting\":%d,\"turnaround\":%d,\"response\":%d}",i?",":"",p->pid,safe_name,p->arrival_time,p->burst_time,p->burst_time-cpu,p->priority,p->start_time,p->completion_time,state_name(st),wt,ta,rt);
    }
    used+=(size_t)snprintf(out+used,cap-used,"],\"waitingQueue\":[");
    {int comma=0;for(i=0;i<sim.io_timeline_count&&used<cap;++i){IoSegment*x=&sim.io_timeline[i];if(x->request_time<=sim_time&&x->start_time>sim_time&&x->end_time>sim_time)used+=(size_t)snprintf(out+used,cap-used,"%s%d",comma++?",":"",x->pid);}}
    used+=(size_t)snprintf(out+used,cap-used,"],\"ioTimeline\":[");
    {int comma=0;for(i=0;i<sim.io_timeline_count&&used<cap;++i){IoSegment*x=&sim.io_timeline[i];if(x->request_time<=sim_time)used+=(size_t)snprintf(out+used,cap-used,"%s{\"pid\":%d,\"request\":%d,\"start\":%d,\"end\":%d}",comma++?",":"",x->pid,x->request_time,x->start_time<=sim_time?x->start_time:-1,x->end_time<=sim_time?x->end_time:-1);}}
    used+=(size_t)snprintf(out+used,cap-used,"],\"readyProcesses\":[");
    { int comma=0; for(i=0;i<sim.process_count&&used<cap;++i) { Process *p=&sim.processes[i];size_t k;int waiting=0;for(k=0;k<sim.io_timeline_count;++k)if(sim.io_timeline[k].pid==p->pid&&sim.io_timeline[k].request_time<=sim_time&&sim.io_timeline[k].end_time>sim_time){waiting=1;break;}if(p->arrival_time<=sim_time&&p->completion_time>sim_time&&p->pid!=running&&!waiting) used+=(size_t)snprintf(out+used,cap-used,"%s%d",comma++?",":"",p->pid); } }
    used+=(size_t)snprintf(out+used,cap-used,"],\"timeline\":[");
    for(i=0;i<sim.timeline_count&&used<cap;++i) { ExecutionSegment *x=&sim.timeline[i]; if(x->start_time>=sim_time) break; used+=(size_t)snprintf(out+used,cap-used,"%s{\"pid\":%d,\"start\":%d,\"end\":%d}",i?",":"",x->pid,x->start_time,x->end_time<sim_time?x->end_time:sim_time); }
    { int busy=0, switches=0, prev=-1, completed=0, arrived=0, responded=0; double wait=0,turn=0,resp=0; int until=sim_time<sim.total_time?sim_time:sim.total_time;
      for(i=0;i<sim.timeline_count;++i){ExecutionSegment*x=&sim.timeline[i];if(x->start_time>=until)break;int end=x->end_time<until?x->end_time:until;if(x->pid>=0&&end>x->start_time){busy+=end-x->start_time;if(prev>=0&&prev!=x->pid)++switches;prev=x->pid;}}
      for(i=0;i<sim.process_count;++i){Process*p=&sim.processes[i];if(p->arrival_time>sim_time)continue;++arrived;int used=cpu_used_at(p->pid,sim_time);if(p->completion_time<=sim_time){wait+=p->waiting_time;turn+=p->turnaround_time;resp+=p->response_time;++completed;++responded;}else{wait+=(sim_time-p->arrival_time-used-io_blocked_at(p->pid,sim_time));if(p->start_time>=0&&p->start_time<=sim_time){resp+=(p->start_time-p->arrival_time);++responded;}}}
      used+=(size_t)snprintf(out+used,cap-used,"],\"metrics\":{\"utilization\":%.2f,\"throughput\":%.3f,\"contextSwitches\":%d,\"preemptions\":%d,\"averageWaiting\":%.2f,\"averageTurnaround\":%.2f,\"averageResponse\":%.2f}}",sim_time?100.0*busy/sim_time:0.0,sim_time?(double)completed/sim_time:0.0,switches,sim_time>=sim.total_time?sim.preemptions:0,arrived?wait/arrived:0.0,completed?turn/completed:0.0,responded?resp/responded:0.0);
    }
}
static const char *scenarios="["
"{\"name\":\"Mixed workload\",\"processes\":[{\"pid\":1,\"name\":\"Compiler\",\"arrival\":0,\"burst\":7,\"priority\":2},{\"pid\":2,\"name\":\"Browser\",\"arrival\":1,\"burst\":4,\"priority\":1},{\"pid\":3,\"name\":\"Indexer\",\"arrival\":3,\"burst\":2,\"priority\":3}]},"
"{\"name\":\"Short jobs vs long jobs\",\"processes\":[{\"pid\":1,\"name\":\"Long compile\",\"arrival\":0,\"burst\":12,\"priority\":3},{\"pid\":2,\"name\":\"Quick search\",\"arrival\":1,\"burst\":2,\"priority\":2},{\"pid\":3,\"name\":\"Quick save\",\"arrival\":2,\"burst\":3,\"priority\":2}]},"
"{\"name\":\"Priority aging\",\"processes\":[{\"pid\":1,\"name\":\"Background task\",\"arrival\":0,\"burst\":9,\"priority\":5},{\"pid\":2,\"name\":\"Urgent task A\",\"arrival\":1,\"burst\":2,\"priority\":1},{\"pid\":3,\"name\":\"Urgent task B\",\"arrival\":3,\"burst\":2,\"priority\":1},{\"pid\":4,\"name\":\"Urgent task C\",\"arrival\":5,\"burst\":2,\"priority\":1}]},"
"{\"name\":\"Round Robin rotation\",\"processes\":[{\"pid\":1,\"name\":\"Editor\",\"arrival\":0,\"burst\":7,\"priority\":2},{\"pid\":2,\"name\":\"Terminal\",\"arrival\":0,\"burst\":5,\"priority\":2},{\"pid\":3,\"name\":\"Sync\",\"arrival\":1,\"burst\":3,\"priority\":3}]},"
"{\"name\":\"Late arrival and idle CPU\",\"processes\":[{\"pid\":1,\"name\":\"Startup\",\"arrival\":4,\"burst\":3,\"priority\":2},{\"pid\":2,\"name\":\"Later job\",\"arrival\":11,\"burst\":2,\"priority\":1}]},"
"{\"name\":\"Emergency priority\",\"processes\":[{\"pid\":1,\"name\":\"Normal task\",\"arrival\":0,\"burst\":10,\"priority\":4},{\"pid\":2,\"name\":\"Emergency\",\"arrival\":3,\"burst\":2,\"priority\":0},{\"pid\":3,\"name\":\"Log writer\",\"arrival\":2,\"burst\":3,\"priority\":2}]},"
"{\"name\":\"I/O intensive\",\"processes\":[{\"pid\":1,\"name\":\"File reader\",\"arrival\":0,\"burst\":7,\"priority\":2,\"ioAfter\":2,\"ioBurst\":4},{\"pid\":2,\"name\":\"Network sync\",\"arrival\":1,\"burst\":6,\"priority\":1,\"ioAfter\":1,\"ioBurst\":3},{\"pid\":3,\"name\":\"Logger\",\"arrival\":2,\"burst\":4,\"priority\":3,\"ioAfter\":2,\"ioBurst\":2}]}]";
static void handle(sock_t s,const char *method,const char *path,const char *body,const char *root) {
    char json[BODY_MAX];
    if(!strcmp(method,"OPTIONS")) { response(s,200,"text/plain","ok"); return; }
    if(!strcmp(path,"/api/status")) { response(s,200,"application/json","{\"ok\":true,\"phase\":\"simulation\"}"); return; }
    if(!strcmp(path,"/api/scenarios")) { response(s,200,"application/json",scenarios); return; }
    if(!strcmp(path,"/api/dsa/start")&& !strcmp(method,"POST")) { char kind_name[48];DsaKind kind;int capacity=get_int(body,"capacity",32);if(!get_string(body,"kind",kind_name,sizeof(kind_name))||!dsa_kind_from_name(kind_name,&kind)||!dsa_init(&dsa_state,kind,capacity)){response(s,400,"application/json","{\"error\":\"Invalid DSA experiment or capacity.\"}");return;}dsa_history_count=0;dsa_ready=1;dsa_state_json(&dsa_state,json,sizeof(json));response(s,200,"application/json",json);return; }
    if(!strcmp(path,"/api/dsa/state")) { if(!dsa_ready){response(s,400,"application/json","{\"error\":\"Start a DSA experiment first.\"}");return;}dsa_state_json(&dsa_state,json,sizeof(json));response(s,200,"application/json",json);return; }
    if(!strcmp(path,"/api/dsa/operation")&& !strcmp(method,"POST")) { char op[40];if(!dsa_ready){response(s,400,"application/json","{\"error\":\"Start a DSA experiment first.\"}");return;}if(!get_string(body,"operation",op,sizeof(op))){response(s,400,"application/json","{\"error\":\"Operation name is required.\"}");return;}if(dsa_history_count==DSA_HISTORY){memmove(dsa_history,dsa_history+1,(DSA_HISTORY-1)*sizeof(dsa_history[0]));--dsa_history_count;}dsa_history[dsa_history_count++]=dsa_state;dsa_apply(&dsa_state,op,get_int(body,"value",0),get_int(body,"position",0));dsa_state_json(&dsa_state,json,sizeof(json));response(s,200,"application/json",json);return; }
    if(!strcmp(path,"/api/dsa/previous")&& !strcmp(method,"POST")) {if(!dsa_ready||!dsa_history_count){response(s,400,"application/json","{\"error\":\"No previous DSA state is available.\"}");return;}dsa_state=dsa_history[--dsa_history_count];dsa_state_json(&dsa_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/dsa/reset")&& !strcmp(method,"POST")) {dsa_ready=0;dsa_history_count=0;memset(&dsa_state,0,sizeof(dsa_state));response(s,200,"application/json","{\"reset\":true}");return;}
    if(!strcmp(path,"/api/memory/state")) {memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/allocate")&& !strcmp(method,"POST")) {char strategy[32],name[MEMORY_NAME];if(!get_string(body,"strategy",strategy,sizeof(strategy))||!get_string(body,"name",name,sizeof(name))){response(s,400,"application/json","{\"error\":\"Allocation name and strategy are required.\"}");return;}memory_allocate(&memory_state,get_int(body,"size",0),strategy,name);memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/calloc")&& !strcmp(method,"POST")) {char strategy[32],name[MEMORY_NAME];if(!get_string(body,"strategy",strategy,sizeof(strategy))||!get_string(body,"name",name,sizeof(name))){response(s,400,"application/json","{\"error\":\"Allocation name and strategy are required.\"}");return;}memory_calloc(&memory_state,get_int(body,"count",0),get_int(body,"size",0),strategy,name);memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/realloc")&& !strcmp(method,"POST")) {memory_reallocate(&memory_state,get_int(body,"id",0),get_int(body,"size",0));memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/free")&& !strcmp(method,"POST")) {memory_free(&memory_state,get_int(body,"id",0));memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/compact")&& !strcmp(method,"POST")) {memory_compact(&memory_state);memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/reset")&& !strcmp(method,"POST")) {memory_init(&memory_state);memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/memory/demo")&& !strcmp(method,"POST")) {memory_init(&memory_state);memory_allocate(&memory_state,80,"First Fit","Compiler");memory_allocate(&memory_state,32,"First Fit","Browser");memory_allocate(&memory_state,64,"First Fit","Indexer");memory_allocate(&memory_state,48,"First Fit","Terminal");memory_allocate(&memory_state,16,"First Fit","System cache");memory_free(&memory_state,2);memory_free(&memory_state,4);memory_state_json(&memory_state,json,sizeof(json));response(s,200,"application/json",json);return;}
    if(!strcmp(path,"/api/simulation/state")) { if(!sim_ready){response(s,400,"application/json","{\"error\":\"No simulation has been started.\"}");return;} state_json(json,sizeof(json)); response(s,200,"application/json",json); return; }
    if(!strcmp(path,"/api/simulation/start")) {
        char alg[32];
        if(!parse_processes(body,workload,&workload_count)||!get_string(body,"algorithm",alg,sizeof(alg))||!parse_algorithm(alg,&sim_cfg.algorithm)) { response(s,400,"application/json","{\"error\":\"Provide valid processes and an algorithm.\"}"); return; }
        sim_cfg.time_quantum=get_int(body,"quantum",2); sim_cfg.priority_preemptive=get_int(body,"preemptive",0); sim_cfg.aging_interval=get_int(body,"aging",0);
        if(sim_ready) scheduler_result_destroy(&sim);
        if(!scheduler_run(workload,workload_count,&sim_cfg,&sim,json,sizeof(json))) { char error[256]; snprintf(error,sizeof(error),"%s",json); snprintf(json,sizeof(json),"{\"error\":\"%s\"}",error); response(s,400,"application/json",json); return; }
        sim_ready=1; sim_time=0; sim_paused=1; state_json(json,sizeof(json)); response(s,200,"application/json",json); return;
    }
    if(!strcmp(path,"/api/simulation/step")) { if(!sim_ready){response(s,400,"application/json","{\"error\":\"Start a simulation first.\"}");return;} if(sim_time<sim.total_time) ++sim_time; state_json(json,sizeof(json)); response(s,200,"application/json",json); return; }
    if(!strcmp(path,"/api/simulation/tick")) { if(!sim_ready){response(s,400,"application/json","{\"error\":\"Start a simulation first.\"}");return;} if(!sim_paused&&sim_time<sim.total_time) ++sim_time; state_json(json,sizeof(json)); response(s,200,"application/json",json); return; }
    if(!strcmp(path,"/api/simulation/seek")) { int target=get_int(body,"time",-1);if(!sim_ready){response(s,400,"application/json","{\"error\":\"Start a simulation first.\"}");return;}if(target<0||target>sim.total_time){response(s,400,"application/json","{\"error\":\"Seek time is outside the simulation.\"}");return;}sim_time=target;sim_paused=1;state_json(json,sizeof(json));response(s,200,"application/json",json);return; }
    if(!strcmp(path,"/api/simulation/pause")) { sim_paused=1; response(s,200,"application/json","{\"paused\":true}"); return; }
    if(!strcmp(path,"/api/simulation/resume")) { sim_paused=0; response(s,200,"application/json","{\"paused\":false}"); return; }
    if(!strcmp(path,"/api/simulation/reset")) { if(sim_ready){scheduler_result_destroy(&sim);sim_ready=0;} sim_time=0;sim_paused=1; response(s,200,"application/json","{\"reset\":true}"); return; }
    if(!strcmp(path,"/api/compare")) {
        const char *algs[]={"FCFS","SJF","SRTF","Priority","Round Robin"}; size_t j; ProcessSpec local[PROCESS_MAX];size_t n;
        if(!parse_processes(body,local,&n)){response(s,400,"application/json","{\"error\":\"Invalid process workload.\"}");return;}
        { size_t u=(size_t)snprintf(json,sizeof(json),"{\"results\":["); for(j=0;j<5;++j){Algorithm a;SchedulerConfig c={0, get_int(body,"quantum",2),0,0};ScheduleResult r;char er[256];parse_algorithm(algs[j],&a);c.algorithm=a;if(!scheduler_run(local,n,&c,&r,er,sizeof(er)))continue;u+=(size_t)snprintf(json+u,sizeof(json)-u,"%s{\"algorithm\":\"%s\",\"waiting\":%.2f,\"turnaround\":%.2f,\"response\":%.2f,\"utilization\":%.2f,\"throughput\":%.3f,\"contextSwitches\":%d,\"preemptions\":%d,\"totalTime\":%d}",j?",":"",algs[j],r.average_waiting_time,r.average_turnaround_time,r.average_response_time,r.cpu_utilization,r.throughput,r.context_switches,r.preemptions,r.total_time);scheduler_result_destroy(&r);}snprintf(json+u,sizeof(json)-u,"]}"); }
        response(s,200,"application/json",json); return;
    }
    if(!strncmp(path,"/api/",5)){response(s,404,"application/json","{\"error\":\"Unknown API endpoint.\"}");return;}
    { char full[1024]; const char *rel=path[0]=='/'?path+1:path; FILE *f; long size; char *data; const char *type="text/html; charset=utf-8";
      if(!*rel||strstr(rel,"..")){rel="index.html";} snprintf(full,sizeof(full),"%s/%s",root,rel); f=fopen(full,"rb"); if(!f){response(s,404,"text/plain","Not found");return;}fseek(f,0,SEEK_END);size=ftell(f);rewind(f);data=(char*)malloc((size_t)size+1);if(!data){fclose(f);response(s,500,"text/plain","Out of memory");return;}fread(data,1,(size_t)size,f);fclose(f);data[size]=0;if(strstr(rel,".css"))type="text/css";else if(strstr(rel,".js"))type="application/javascript";else if(strstr(rel,".json"))type="application/json";
      {char h[256];int n=snprintf(h,sizeof(h),"HTTP/1.1 200 OK\r\nContent-Type: %s\r\nConnection: close\r\nContent-Length: %ld\r\n\r\n",type,size);send_all(s,h,(size_t)n);send_all(s,data,(size_t)size);}free(data); }
}
int server_run(unsigned short port,const char *root) {
    sock_t listen_fd,client;struct sockaddr_in addr;
    memory_init(&memory_state);
#ifdef _WIN32
    WSADATA wsa;if(WSAStartup(MAKEWORD(2,2),&wsa)!=0){fprintf(stderr,"Winsock initialization failed.\n");return 1;}
#endif
    listen_fd=socket(AF_INET,SOCK_STREAM,0);if(listen_fd==INVALID_SOCKET){fprintf(stderr,"Could not create socket.\n");return 1;}
    memset(&addr,0,sizeof(addr));addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=htons(port);
    if(bind(listen_fd,(struct sockaddr*)&addr,sizeof(addr))==SOCKET_ERROR||listen(listen_fd,16)==SOCKET_ERROR){fprintf(stderr,"Port %u is unavailable.\n",port);CLOSESOCK(listen_fd);return 1;}
    for(;;){char req[REQUEST_MAX+1];int got,total=0;char method[8],path[512];char *body,*header_end;int content_length=0;
        client=accept(listen_fd,NULL,NULL);if(client==INVALID_SOCKET)continue;
        while(total<REQUEST_MAX&&(got=(int)recv(client,req+total,REQUEST_MAX-total,0))>0){total+=got;req[total]='\0';header_end=strstr(req,"\r\n\r\n");if(header_end){char *cl=strstr(req,"Content-Length:");if(cl)content_length=atoi(cl+15);if((int)(req+total-(header_end+4))>=content_length)break;}}
        if(total>0){req[total]='\0';method[0]=path[0]='\0';sscanf(req,"%7s %511s",method,path);header_end=strstr(req,"\r\n\r\n");body=header_end?header_end+4:(char*)"";handle(client,method,path,body,root);}CLOSESOCK(client);
    }
    return 0;
}
