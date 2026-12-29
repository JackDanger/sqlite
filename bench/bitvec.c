/* Bitvec correctness (SQLite builtin test) and throughput benchmark. */
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>

int main(void){
  int sizes[] = {100, 3968, 4000, 50000, 500000, 0};
  int round, i;
  if( sqlite3_initialize() ) abort();
  for(round=0; round<6; round++){
    for(i=0; sizes[i]; i++){
      int sz = sizes[i];
      int ops[] = {
        1, sz/10 + 1, 1, 7,
        2, sz/20 + 1, 1, 14,
        3, 2500,
        4, 600,
        3, 1500,
        0
      };
      int rc = sqlite3_test_control(SQLITE_TESTCTRL_BITVEC_TEST, sz, ops);
      if( rc!=0 ){
        fprintf(stderr, "BITVEC FAIL round=%d sz=%d rc=%d\n", round, sz, rc);
        return 1;
      }
    }
  }
  return 0;
}
