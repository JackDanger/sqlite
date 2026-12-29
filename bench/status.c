#include <pthread.h>
#include <sqlite3.h>
#include <stdlib.h>

static sqlite3_int64 snapshot(int reset){
  sqlite3_int64 now, peak;
  if( sqlite3_status64(SQLITE_STATUS_MEMORY_USED,&now,&peak,reset)
      || now<0 || peak<now ) abort();
  return now;
}
static void *worker(void *arg){
  for(int i=0; i<50000; i++){
    void *p = sqlite3_malloc(128);
    if( !p ) abort();
    snapshot(i%16==0);
    sqlite3_free(p);
  }
  return NULL;
}
int main(void){
  pthread_t threads[4];
  if( sqlite3_initialize() ) abort();
  sqlite3_int64 initial = snapshot(1);
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,worker,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  if( snapshot(1)!=initial ) abort();
  sqlite3_int64 now, peak;
  if( sqlite3_status64(SQLITE_STATUS_MEMORY_USED,&now,&peak,0)
      || now!=initial || peak!=initial ) abort();
  return 0;
}
