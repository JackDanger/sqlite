#include <sqlite3.h>
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
static int calls;
static int init(sqlite3 *db, char **msg, const sqlite3_api_routines *api){
  calls++;
  return SQLITE_OK;
}
static void *worker(void *unused){
  for(int i=0; i<10000; i++){
    sqlite3 *db;
    if(sqlite3_open(":memory:", &db) || sqlite3_close(db)) abort();
  }
  return NULL;
}
int main(void){
  pthread_t threads[4];
  if(sqlite3_auto_extension((void(*)(void))init)) abort();
  sqlite3 *db;
  if(sqlite3_open(":memory:", &db) || sqlite3_close(db) || calls!=1) abort();
  if(!sqlite3_cancel_auto_extension((void(*)(void))init)) abort();
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,worker,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  return calls!=1;
}
