#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>

static void run(sqlite3 *db, const char *sql, int expected){
  int rc = sqlite3_exec(db,sql,0,0,0);
  if( rc!=expected ){
    fprintf(stderr,"%s returned %d, expected %d: %s\n",sql,rc,expected,sqlite3_errmsg(db));
    exit(1);
  }
}
int main(void){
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
