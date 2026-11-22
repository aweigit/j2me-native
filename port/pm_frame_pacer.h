#ifndef PM_FRAME_PACER_H
#define PM_FRAME_PACER_H
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#define PM_DEFAULT_FRAME_LIMIT 60
#define PM_MAX_FRAME_LIMIT 120
typedef struct { uint64_t interval,next; } PMFramePacer;

static inline int pm_frame_limit_parse(const char *value) {
    char *end;long fps;
    if(!value||!*value)return PM_DEFAULT_FRAME_LIMIT;
    errno=0;fps=strtol(value,&end,10);
    if(errno||end==value||*end||fps<0||fps>PM_MAX_FRAME_LIMIT)return PM_DEFAULT_FRAME_LIMIT;
    return (int)fps;
}
static inline uint64_t pm_frame_clock(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (uint64_t)t.tv_sec*1000000000u+t.tv_nsec;
}
static inline void pm_frame_pacer_init(PMFramePacer *p,int fps) {
    p->interval=fps>0&&fps<=PM_MAX_FRAME_LIMIT ? 1000000000u/(unsigned)fps : 0;
    p->next=0;
}
static inline void pm_frame_pacer_wait(PMFramePacer *p) {
    uint64_t now;
    if(!p->interval)return;
    now=pm_frame_clock();
    if(!now)return;
    /* First frame is immediate. A late/slow frame starts a new schedule,
     * rather than accumulating a backlog or issuing catch-up frames. */
    if(!p->next||now>=p->next){p->next=now+p->interval;return;}
    while(now<p->next) {
        uint64_t delay=p->next-now;
        struct timespec wait={(time_t)(delay/1000000000u),(long)(delay%1000000000u)};
        if(nanosleep(&wait,NULL)&&errno!=EINTR){p->next=now+p->interval;return;}
        now=pm_frame_clock();
        if(!now){p->next=0;return;}
    }
    p->next+=p->interval;
    if(p->next<=now)p->next=now+p->interval;
}
#endif
