#include <sqlite3.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

static atomic_int attempts;
static int fallback;
static int fault(int point){
  if(point!=200) return 0;
  attempts++;
  return fallback;
}
int main(int argc, char **argv){
  sqlite3 *db;
  sqlite3_stmt *s;
  fallback=argc>1;
  if(sqlite3_config(SQLITE_CONFIG_PMASZ,16u) || sqlite3_open(":memory:",&db)) abort();
  sqlite3_test_control(SQLITE_TESTCTRL_FAULT_INSTALL,fault);
  if(sqlite3_exec(db,"PRAGMA threads=4; PRAGMA temp_store=FILE; PRAGMA cache_size=64;"
     "CREATE TABLE t(v); WITH RECURSIVE x(i) AS (VALUES(0) UNION ALL "
     "SELECT i+1 FROM x WHERE i<99999) INSERT INTO t SELECT (i*7919)%100000 FROM x",0,0,0)) abort();
  if(sqlite3_prepare_v2(db,"SELECT v,printf('%080d',v) FROM t ORDER BY v",-1,&s,0)) abort();
  for(int i=0;i<100000;i++){
    if(sqlite3_step(s)!=SQLITE_ROW || sqlite3_column_int(s,0)!=i
       || sqlite3_column_bytes(s,1)!=80) abort();
  }
  if(sqlite3_step(s)!=SQLITE_DONE || sqlite3_finalize(s) || sqlite3_close(db)) abort();
  if(!attempts){ fprintf(stderr,"No worker creation attempted\n"); return 1; }
  printf("%d worker attempts\n",(int)attempts);
  return 0;
}
