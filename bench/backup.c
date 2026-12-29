#include <sqlite3.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

static void run(sqlite3 *db, const char *sql){
  if(sqlite3_exec(db,sql,0,0,0)){
    fprintf(stderr,"%s\n",sqlite3_errmsg(db));
    abort();
  }
}
static void verify(sqlite3 *db, int expected){
  sqlite3_stmt *s;
  if(sqlite3_prepare_v2(db,"SELECT v FROM counter",-1,&s,0)
      || sqlite3_step(s)!=SQLITE_ROW || sqlite3_column_int(s,0)!=expected
      || sqlite3_finalize(s)) abort();
}
int main(void){
  char path[]="/tmp/danger-backup-XXXXXX";
  int fd=mkstemp(path);
  sqlite3 *src,*other,*dst[2];
  if(fd<0 || close(fd) || sqlite3_open(path,&src) || sqlite3_open(path,&other)) abort();
  run(src,"PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;"
          "CREATE TABLE counter(v); INSERT INTO counter VALUES(0);"
          "CREATE TABLE filler(b); INSERT INTO filler VALUES(zeroblob(131072))");
  run(other,"PRAGMA synchronous=NORMAL");
  for(int j=0;j<2;j++) if(sqlite3_open(":memory:",&dst[j])) abort();
  for(int i=0;i<400;i++){
    sqlite3_backup *b[2];
    for(int j=0;j<2;j++){
      b[j]=sqlite3_backup_init(dst[j],"main",src,"main");
      if(!b[j] || sqlite3_backup_step(b[j],4)!=SQLITE_OK) abort();
    }
    run(i%2 ? other : src,"UPDATE counter SET v=v+1");
    for(int j=0;j<2;j++){
      if(sqlite3_backup_step(b[j],-1)!=SQLITE_DONE || sqlite3_backup_finish(b[j])) abort();
      verify(dst[j],2*i+j+1);
      if(!j) run(src,"UPDATE counter SET v=v+1");
    }
  }
  return sqlite3_close(dst[0]) || sqlite3_close(dst[1]) || sqlite3_close(other)
      || sqlite3_close(src) || unlink(path);
}
