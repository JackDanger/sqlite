#include <sqlite3.h>
#include <stdlib.h>
#include <pthread.h>

static sqlite3 *connect_store(void){
  sqlite3 *db;
  if(sqlite3_open_v2("/bench",&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,"memdb")) abort();
  return db;
}
static void sql(sqlite3 *db,const char *stmt,int rc){
  if(sqlite3_exec(db,stmt,0,0,0)!=rc) abort();
}
static void *reader(void *arg){
  for(int i=0;i<1000;i++){
    sqlite3 *db=connect_store();
    sqlite3_stmt *s;
    if(sqlite3_prepare_v2(db,"SELECT v FROM t",-1,&s,0)
       || sqlite3_step(s)!=SQLITE_ROW || sqlite3_column_int(s,0)!=1000
       || sqlite3_finalize(s) || sqlite3_close(db)) abort();
  }
  return NULL;
}
int main(void){
  sqlite3 *a=connect_store(), *b=connect_store();
  sql(a,"CREATE TABLE t(v); INSERT INTO t VALUES(0)",0);
  for(int i=0;i<1000;i++){
    sql(a,"BEGIN; SELECT * FROM t",0);
    sql(b,"BEGIN IMMEDIATE; UPDATE t SET v=v+1",0);
    sql(b,"COMMIT",SQLITE_BUSY);
    sql(a,"COMMIT",0);
    sql(b,"COMMIT",0);
  }
  if(sqlite3_close(b)) abort();
  pthread_t threads[4];
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,reader,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  if(sqlite3_close(a)) abort();
  a=connect_store();
  sql(a,"CREATE TABLE t(v)",0);
  return sqlite3_close(a);
}
