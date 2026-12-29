#include <sqlite3.h>
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

static char path[]="/tmp/danger-cache-XXXXXX";
static void *reader(void *arg){
  sqlite3 *db;
  sqlite3_stmt *stmt;
  if(sqlite3_open_v2(path,&db,SQLITE_OPEN_READONLY,0)
     || sqlite3_exec(db,"PRAGMA mmap_size=0; PRAGMA cache_size=8",0,0,0)
     || sqlite3_prepare_v2(db,"SELECT sum(id),sum(length(payload)) FROM t",-1,&stmt,0)) abort();
  for(int i=0;i<32;i++){
    if(sqlite3_step(stmt)!=SQLITE_ROW || sqlite3_column_int(stmt,0)!=524800
       || sqlite3_column_int(stmt,1)!=819200 || sqlite3_reset(stmt)) abort();
    if(i%8==0 && sqlite3_db_release_memory(db)) abort();
  }
  int misses,unused;
  if(sqlite3_db_status(db,SQLITE_DBSTATUS_CACHE_MISS,&misses,&unused,0)
     || misses<32000 || sqlite3_finalize(stmt) || sqlite3_close(db)) abort();
  return NULL;
}
int main(void){
  int fd=mkstemp(path);
  sqlite3 *db;
  if(fd<0 || close(fd) || sqlite3_open(path,&db)
     || sqlite3_exec(db,"PRAGMA page_size=1024; CREATE TABLE t(id INTEGER PRIMARY KEY,payload);"
       "WITH RECURSIVE r(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM r WHERE i<1024)"
       " INSERT INTO t SELECT i,zeroblob(800) FROM r",0,0,0) || sqlite3_close(db)) abort();
  pthread_t threads[4];
  for(int i=0;i<4;i++) if(pthread_create(&threads[i],0,reader,0)) abort();
  for(int i=0;i<4;i++) if(pthread_join(threads[i],0)) abort();
  return unlink(path);
}
