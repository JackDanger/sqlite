#include <sqlite3.h>
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>
#include <unistd.h>
#include <stdlib.h>

static void run(sqlite3 *db, const char *sql, int expected){
  int rc = sqlite3_exec(db,sql,0,0,0);
  if( rc!=expected ){
    fprintf(stderr,"%s returned %d, expected %d: %s\n",sql,rc,expected,sqlite3_errmsg(db));
    exit(1);
  }
}
static atomic_int ready;
static void *opposite(void *arg){
  sqlite3 *db=arg;
  atomic_fetch_add(&ready,1);
  while(atomic_load(&ready)!=2) sqlite3_sleep(1);
  for(int i=0;i<10000;i++){
    sqlite3_stmt *stmt;
    if(sqlite3_prepare_v2(db,"SELECT a.v+b.v FROM main.t a, aux.t b",-1,&stmt,0)
       || sqlite3_step(stmt)!=SQLITE_ROW || sqlite3_column_int(stmt,0)!=42
       || sqlite3_finalize(stmt)) abort();
  }
  return NULL;
}
static int attached(void){
  sqlite3 *db[2];
  pthread_t threads[2];
  const char *names[]={"file:lo?mode=memory&cache=shared","file:hi?mode=memory&cache=shared"};
  for(int i=0;i<2;i++){
    if(sqlite3_open_v2(names[i],&db[i],SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_URI,0)) abort();
    run(db[i],"CREATE TABLE t(v); INSERT INTO t VALUES(21)",0);
  }
  alarm(30);
  for(int i=0;i<2;i++){
    char *sql=sqlite3_mprintf("ATTACH %Q AS aux",names[1-i]);
    run(db[i],sql,0);
    sqlite3_free(sql);
    if(pthread_create(&threads[i],0,opposite,db[i])) abort();
  }
  for(int i=0;i<2;i++) if(pthread_join(threads[i],0)) abort();
  alarm(0);
  return sqlite3_close(db[0]) || sqlite3_close(db[1]);
}
int main(int argc, char **argv){
  if(argc>1) return attached();
  sqlite3 *db[2];
  for(int i=0;i<2;i++){
    if(sqlite3_open_v2("file:locks?mode=memory&cache=shared",&db[i],
      SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_URI,0)) return 1;
    sqlite3_extended_result_codes(db[i],1);
  }
  run(db[0],"CREATE TABLE t(v); INSERT INTO t VALUES(0); CREATE TABLE u(v)",0);
  for(int i=0;i<10000;i++){
    run(db[0],"BEGIN; SELECT * FROM t",0);
    run(db[1],"BEGIN; SELECT * FROM t; INSERT INTO u VALUES(1)",0);
    run(db[1],"UPDATE t SET v=v+1",SQLITE_LOCKED_SHAREDCACHE);
    run(db[0],"COMMIT",0);
    run(db[1],"UPDATE t SET v=v+1; SELECT * FROM t",0);
    run(db[0],"SELECT * FROM t",SQLITE_LOCKED_SHAREDCACHE);
    run(db[1],"COMMIT",0);
  }
  run(db[0],"PRAGMA read_uncommitted=1; BEGIN; SELECT * FROM t",0);
  run(db[1],"UPDATE t SET v=v+1",0);
  run(db[0],"COMMIT",0);
  sqlite3_stmt *stmt;
  if(sqlite3_prepare_v2(db[0],"SELECT v FROM t",-1,&stmt,0) ||
     sqlite3_step(stmt)!=SQLITE_ROW || sqlite3_column_int(stmt,0)!=10001) return 1;
  return sqlite3_finalize(stmt) || sqlite3_close(db[0]) || sqlite3_close(db[1]);
}
