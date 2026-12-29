#include <sqlite3.h>
#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>
static _Atomic int calls;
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
static void *writer(void *unused){
  for(int i=0;i<10000;i++){
    if(sqlite3_auto_extension((void(*)(void))init)) abort();
    if(i%2) sqlite3_reset_auto_extension();
    else if(!sqlite3_cancel_auto_extension((void(*)(void))init)) abort();
  }
  return NULL;
}
int main(int argc, char **argv){
  pthread_t updater;
  pthread_t threads[4];
  if(sqlite3_auto_extension((void(*)(void))init)) abort();
  if(sqlite3_auto_extension((void(*)(void))init)) abort();
  sqlite3 *db;
  if(sqlite3_open(":memory:", &db) || sqlite3_close(db) || calls!=1) abort();
  if(!sqlite3_cancel_auto_extension((void(*)(void))init)) abort();
  if(sqlite3_cancel_auto_extension((void(*)(void))init)) abort();
  if(argc>1 && pthread_create(&updater,0,writer,0)) abort();
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,worker,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  if(argc>1){
    if(pthread_join(updater,0)) abort();
    if(sqlite3_cancel_auto_extension((void(*)(void))init)) abort();
    return calls>40001;
  }
  return calls!=1;
}
