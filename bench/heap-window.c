// Deterministic scheduling diagnostic. Run separately from timing.
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
static sqlite3_mutex_methods native;
static sqlite3_mutex *memory;
static pthread_mutex_t gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed=PTHREAD_COND_INITIALIZER;
static _Thread_local int armed;
static int phase;
static void *other;

static void leave(sqlite3_mutex *m){
  native.xMutexLeave(m);
  if(armed && m==memory){
    armed=0;
    pthread_mutex_lock(&gate);
    phase=1;
    pthread_cond_signal(&changed);
    while(phase!=2) pthread_cond_wait(&changed,&gate);
    pthread_mutex_unlock(&gate);
  }
}
static void *allocate(void *arg){
  pthread_mutex_lock(&gate);
  while(!phase) pthread_cond_wait(&changed,&gate);
  pthread_mutex_unlock(&gate);
  other=sqlite3_malloc(4096);
  pthread_mutex_lock(&gate);
  phase=2;
  pthread_cond_signal(&changed);
  pthread_mutex_unlock(&gate);
  return NULL;
}
int main(void){
  pthread_t worker;
  alarm(10);
  if(sqlite3_initialize() || sqlite3_shutdown() ||
     sqlite3_config(SQLITE_CONFIG_GETMUTEX,&native)) abort();
  sqlite3_mutex_methods wrapped=native;
  wrapped.xMutexLeave=leave;
  if(sqlite3_config(SQLITE_CONFIG_MUTEX,&wrapped) || sqlite3_initialize()) abort();
  memory=sqlite3_mutex_alloc(SQLITE_MUTEX_STATIC_MEM);
  void *p=sqlite3_malloc(1024);
  if(!p) abort();
  sqlite3_int64 base=sqlite3_memory_used(), limit=base+6144;
  sqlite3_hard_heap_limit64(limit);
  sqlite3_soft_heap_limit64(base+2048);
  if(pthread_create(&worker,0,allocate,0)) abort();
  armed=1;
  void *grown=sqlite3_realloc(p,5120);
  if(pthread_join(worker,0) || !other || armed) abort();
  sqlite3_int64 used=sqlite3_memory_used();
  printf("base=%lld limit=%lld used=%lld grew=%d\n",base,limit,used,grown!=0);
  sqlite3_free(grown?grown:p);
  sqlite3_free(other);
  return used>limit;
}
