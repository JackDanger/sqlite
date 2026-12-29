#include <sqlite3.h>
#include <pthread.h>
#include <stdlib.h>
static void *worker(void *arg){
  for(int i=0;i<20000;i++){
    void *p=sqlite3_malloc(128);
    if(!p) abort();
    p=sqlite3_realloc(p,1024);
    if(!p) abort();
    sqlite3_free(p);
  }
  return NULL;
}
int main(void){
  pthread_t threads[4];
  if(sqlite3_initialize()) abort();
  sqlite3_int64 base=sqlite3_memory_used();
  sqlite3_hard_heap_limit64(base+65536);
  sqlite3_soft_heap_limit64(base+64);
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,worker,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  return sqlite3_memory_used()!=base;
}
