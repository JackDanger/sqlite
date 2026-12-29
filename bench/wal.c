#include <pthread.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static char path[] = "/tmp/danger-wal-XXXXXX";
static sqlite3 *open_db(void){
  sqlite3 *db;
  if(sqlite3_open(path,&db)) abort();
  sqlite3_busy_timeout(db,5000);
  return db;
}
static void exec_sql(sqlite3 *db,const char *sql){
  if(sqlite3_exec(db,sql,0,0,0)){
    fprintf(stderr,"%s: %s\n",sql,sqlite3_errmsg(db));
    abort();
  }
}
static int value(sqlite3 *db){
  sqlite3_stmt *s;
  if(sqlite3_prepare_v2(db,"SELECT v FROM t",-1,&s,0) ||
     sqlite3_step(s)!=SQLITE_ROW) abort();
  int v=sqlite3_column_int(s,0);
  if(sqlite3_finalize(s)) abort();
  return v;
}
static void *writer(void *arg){
  sqlite3 *db=open_db();
  exec_sql(db,"PRAGMA synchronous=NORMAL; PRAGMA wal_autocheckpoint=0");
  for(int i=0;i<2000;i++) exec_sql(db,"UPDATE t SET v=v+1");
  if(sqlite3_close(db)) abort();
  return NULL;
}
int main(void){
  int fd=mkstemp(path);
  if(fd<0 || close(fd)) return 1;
  sqlite3 *db=open_db();
  exec_sql(db,"PRAGMA journal_mode=WAL; CREATE TABLE t(v); INSERT INTO t VALUES(0); BEGIN");
  if(value(db)!=0) abort();
  pthread_t threads[2];
  for(int i=0;i<2;i++) if(pthread_create(&threads[i],0,writer,0)) abort();
  for(int i=0;i<2000;i++) if(value(db)!=0) abort();
  for(int i=0;i<2;i++) if(pthread_join(threads[i],0)) abort();
  sqlite3 *ck=open_db();
  int log,done;
  if(value(ck)!=4000 || sqlite3_wal_checkpoint_v2(ck,"main",SQLITE_CHECKPOINT_PASSIVE,&log,&done)
     || done<0 || done>=log || value(db)!=0) abort();
  exec_sql(db,"COMMIT");
  if(sqlite3_wal_checkpoint_v2(ck,"main",SQLITE_CHECKPOINT_TRUNCATE,&log,&done)
     || log || done || value(db)!=4000) abort();
  return sqlite3_close(ck) || sqlite3_close(db) || unlink(path);
}
