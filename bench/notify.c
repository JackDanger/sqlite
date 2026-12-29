#include <sqlite3.h>
#include <stdlib.h>
#include <stdio.h>

static int batches, hits[21];
static void notify(void **args, int n){
  batches++;
  for(int i=0;i<n;i++) (*(int*)args[i])++;
}
static void sql(sqlite3 *db,const char *stmt,int expected){
  int rc=sqlite3_exec(db,stmt,0,0,0);
  if(rc!=expected){
    fprintf(stderr,"%s returned %d, expected %d\n",stmt,rc,expected);
    abort();
  }
}
int main(void){
  sqlite3 *db[21];
  for(int i=0;i<21;i++){
    if(sqlite3_open_v2("file:notify?mode=memory&cache=shared",&db[i],
          SQLITE_OPEN_URI|SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,0)) abort();
  }
  sql(db[0],"CREATE TABLE t(x); INSERT INTO t VALUES(0); CREATE TABLE u(y)",0);
  sql(db[1],"BEGIN; SELECT * FROM u",0);
  sql(db[0],"BEGIN; UPDATE t SET x=1",0);
  sql(db[0],"INSERT INTO u VALUES(1)",SQLITE_LOCKED);
  if(sqlite3_unlock_notify(db[0],notify,&hits[0])) abort();
  sql(db[1],"SELECT * FROM t",SQLITE_LOCKED);
  if(sqlite3_unlock_notify(db[1],notify,&hits[1])!=SQLITE_LOCKED) abort();
  sql(db[1],"ROLLBACK",0);
  sql(db[0],"ROLLBACK",0);
  if(hits[0]!=1 || hits[1]!=0) abort();
  for(int round=1;round<=1000;round++){
    sql(db[0],"BEGIN; UPDATE t SET x=x+1",0);
    for(int i=1;i<=20;i++){
      sql(db[i],"SELECT * FROM t",SQLITE_LOCKED);
      if(sqlite3_unlock_notify(db[i],notify,&hits[i])) abort();
    }
    if(sqlite3_unlock_notify(db[20],0,0)) abort();
    batches=0;
    sql(db[0],"COMMIT",0);
    if(batches!=1 || hits[20]!=0) abort();
    for(int i=1;i<20;i++) if(hits[i]!=round) abort();
  }
  for(int i=0;i<21;i++) if(sqlite3_close(db[i])) abort();
  return 0;
}
