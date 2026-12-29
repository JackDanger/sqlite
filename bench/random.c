/* PRNG determinism check and multi-threaded throughput benchmark. */
#include <sqlite3.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fixed_seed(sqlite3_vfs *vfs, int nByte, char *zByte){
  int i;
  (void)vfs;
  for(i=0; i<nByte; i++){
    zByte[i] = (char)((i * 37 + 13) & 0xff);
  }
  return nByte;
}

static uint64_t fnv1a(uint64_t h, const unsigned char *p, int n){
  int i;
  for(i=0; i<n; i++){
    h ^= p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static void *worker(void *arg){
  unsigned char buf[128];
  uint64_t acc = 0;
  int i;
  int sizes[6] = {1, 7, 16, 63, 64, 100};
  (void)arg;
  for(i=0; i<60000; i++){
    int n = sizes[i % 6];
    sqlite3_randomness(n, buf);
    acc ^= buf[0] ^ buf[n - 1];
  }
  return (void*)(uintptr_t)acc;
}

int main(void){
  sqlite3_vfs *orig;
  sqlite3_vfs custom;
  unsigned char buf[256];
  int sizes[8] = {1, 3, 15, 45, 63, 64, 65, 200};
  uint64_t digest = 14695981039346656037ULL;
  pthread_t threads[4];
  int i;

  if( sqlite3_initialize() ) abort();
  orig = sqlite3_vfs_find(0);
  if( !orig ) abort();
  custom = *orig;
  custom.zName = "bench_fixed_seed";
  custom.xRandomness = fixed_seed;
  if( sqlite3_vfs_register(&custom, 1) ) abort();

  /* Reset PRNG and verify deterministic ChaCha20 output across mixed sizes. */
  sqlite3_randomness(0, 0);
  for(i=0; i<32; i++){
    int n = sizes[i % 8];
    sqlite3_randomness(n, buf);
    digest = fnv1a(digest, buf, n);
  }
  printf("digest=%016llx\n", (unsigned long long)digest);

  /* Restore default VFS and benchmark 4 threads drawing random bytes. */
  if( sqlite3_vfs_register(orig, 1) ) abort();
  sqlite3_randomness(0, 0);
  for(i=0; i<4; i++){
    if( pthread_create(&threads[i], 0, worker, 0) ) abort();
  }
  for(i=0; i<4; i++){
    if( pthread_join(threads[i], 0) ) abort();
  }
  return 0;
}
