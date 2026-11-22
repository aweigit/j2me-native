#define _POSIX_C_SOURCE 200809L
#include "../../port/pm_frame_pacer.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>

static volatile sig_atomic_t interrupts;
static void tick(int signal) { (void)signal;interrupts++; }
int main(void) {
    PMFramePacer p;uint64_t start,elapsed;
    assert(pm_frame_limit_parse(NULL)==60);
    assert(pm_frame_limit_parse("0")==0);
    assert(pm_frame_limit_parse("30")==30);
    assert(pm_frame_limit_parse("120")==120);
    assert(pm_frame_limit_parse("-1")==60);
    assert(pm_frame_limit_parse("121")==60);
    assert(pm_frame_limit_parse("30oops")==60);
    assert(pm_frame_limit_parse("99999999999999999999999")==60);
    pm_frame_pacer_init(&p,60);start=pm_frame_clock();
    for(int i=0;i<13;i++)pm_frame_pacer_wait(&p);
    elapsed=pm_frame_clock()-start;assert(elapsed>=199000000u);
    printf("FRAME_PACING_60 elapsed_ms=%llu\n",(unsigned long long)(elapsed/1000000));
    // A very late frame must reset the schedule instead of catching up.
    p.next=pm_frame_clock()-100000000u;start=pm_frame_clock();
    pm_frame_pacer_wait(&p);assert(p.next>=start+p.interval);
    pm_frame_pacer_init(&p,0);
    for(int i=0;i<10000;i++)pm_frame_pacer_wait(&p);
    assert(!p.interval&&!p.next);
    // The VM ticker interrupts sleeps. EINTR must not bypass the frame cap.
    struct sigaction action={0};action.sa_handler=tick;sigemptyset(&action.sa_mask);
    assert(!sigaction(SIGALRM,&action,NULL));
    struct itimerval timer={{0,2000},{0,2000}},off={{0,0},{0,0}};
    assert(!setitimer(ITIMER_REAL,&timer,NULL));
    pm_frame_pacer_init(&p,30);start=pm_frame_clock();
    for(int i=0;i<7;i++)pm_frame_pacer_wait(&p);
    elapsed=pm_frame_clock()-start;
    assert(!setitimer(ITIMER_REAL,&off,NULL));assert(interrupts>10);
    assert(elapsed>=199000000u);
    printf("FRAME_PACING_30 elapsed_ms=%llu interrupts=%d\n",(unsigned long long)(elapsed/1000000),(int)interrupts);
    puts("FRAME_PACING_OK defaults off slow-frames interrupted-sleep");return 0;
}
