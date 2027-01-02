/*
** 2007 August 28
**
** The author disclaims copyright to this source code.  In place of
** a legal notice, here is a blessing:
**
**    May you do good and not evil.
**    May you find forgiveness for yourself and forgive others.
**    May you share freely, never taking more than you give.
**
*************************************************************************
** This file contains the C functions that implement mutexes for pthreads
*/
#include "sqliteInt.h"

/*
** The code in this file is only used if we are compiling threadsafe
** under unix with pthreads.
**
** Note that this implementation requires a version of pthreads that
** supports recursive mutexes.
*/
#ifdef SQLITE_MUTEX_PTHREADS

#include <pthread.h>
#if !defined(_WIN32)
# include <sys/mman.h>
#endif

/*
** The sqlite3_mutex.id, sqlite3_mutex.nRef, and sqlite3_mutex.owner fields
** are necessary under two conditions:  (1) Debug builds and (2) using
** home-grown mutexes.  Encapsulate these conditions into a single #define.
*/
#if defined(SQLITE_DEBUG) || defined(SQLITE_HOMEGROWN_RECURSIVE_MUTEX)
# define SQLITE_MUTEX_NREF 1
#else
# define SQLITE_MUTEX_NREF 0
#endif

#if GCC_VERSION>0
# define ALIGN128 __attribute__((aligned(128)))
#else
# define ALIGN128
#endif

/*
** Each SQLite mutex is an instance of the following structure.
**
*/
#ifdef SQLITE_DANGER
# ifdef __linux__
#  include <sys/syscall.h>
#  include <linux/membarrier.h>
extern long syscall(long, ...);
# elif defined(__APPLE__)
#  include <mach/mach.h>
# endif
struct sqlite3_mutex {
  u64 owner_waiters;         /* offset 0:  AtomicU64 (mode==2 shared 3-state CAS) */
  u64 bias_owner;            /* offset 8:  AtomicU64 (0=unclaimed, tid>=2=owner) */
  u32 bias_depth;            /* offset 16: AtomicU32 (owner-local recursion depth) */
  u32 mode;                  /* offset 20: AtomicU32 (0=BIASED, 1=REVOKING, 2=SHARED) */
  u32 depth;                 /* offset 24: shared-mode recursion depth */
  u32 kind;                  /* offset 28: 0=FAST, 1=RECURSIVE */
  u32 n_waiters;             /* offset 32: guarded by wait_mtx */
  u32 _pad;                  /* offset 36 */
  pthread_mutex_t wait_mtx;  /* offset 40: cold-path contention/revocation mutex */
  pthread_cond_t  wait_cv;   /* cold-path contention condvar */
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
  int id;
#endif
};
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
# define SQLITE3_MUTEX_INITIALIZER(id) \
     {0, 0, 0, 0, 0, 0, 0, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, id}
#else
# define SQLITE3_MUTEX_INITIALIZER(id) \
     {0, 0, 0, 0, 0, 0, 0, 0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER}
#endif

/* Monotonic per-thread ID (>= 2), never reused after thread exit. */
static _Thread_local __attribute__((tls_model("initial-exec"))) u64 danger_tls_tid_val = 0;
static volatile u64 danger_next_tid_val = 2;
static SQLITE_NOINLINE u64 danger_current_tid_slow(void){
  u64 t = __atomic_fetch_add(&danger_next_tid_val, 1, __ATOMIC_RELAXED);
  danger_tls_tid_val = t;
  return t;
}
u64 danger_current_tid(void){
  u64 t = danger_tls_tid_val;
  if( unlikely(t==0) ) t = danger_current_tid_slow();
  return t;
}
void danger_compiler_barrier(void){
  __asm__ volatile("" ::: "memory");
}
#ifdef __linux__
static int danger_bias_supported = 0;
static int danger_membarrier_cmd = 0;
static void danger_probe_membarrier(void){
  long cmds = syscall(__NR_membarrier, MEMBARRIER_CMD_QUERY, 0);
  if( cmds > 0 ){
    if( (cmds & MEMBARRIER_CMD_PRIVATE_EXPEDITED)
     && syscall(__NR_membarrier, MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED, 0)==0 ){
      danger_membarrier_cmd = MEMBARRIER_CMD_PRIVATE_EXPEDITED;
      danger_bias_supported = 1;
      return;
    }
    if( cmds & MEMBARRIER_CMD_GLOBAL ){
      danger_membarrier_cmd = MEMBARRIER_CMD_GLOBAL;
      danger_bias_supported = 1;
      return;
    }
  }
  danger_bias_supported = 0;
}
void danger_global_membarrier(void){
  if( danger_membarrier_cmd==0 || syscall(__NR_membarrier, danger_membarrier_cmd, 0)!=0 ){
    abort();
  }
}
#elif defined(__APPLE__)
static int danger_bias_supported = 1;
static void danger_probe_membarrier(void){ danger_bias_supported = 1; }
/* Process-wide barrier on Darwin (same mechanism as CoreCLR FlushProcessWriteBuffers):
** querying each peer thread's register state forces a kernel sync / IPI on remote cores. */
void danger_global_membarrier(void){
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  thread_act_array_t threads = 0;
  mach_msg_type_number_t count = 0;
  mach_port_t self_task = mach_task_self();
  mach_port_t self_thread = mach_thread_self();
  if( task_threads(self_task, &threads, &count)==KERN_SUCCESS ){
    mach_msg_type_number_t i;
    for(i=0; i<count; i++){
      if( threads[i]!=self_thread ){
# if defined(__aarch64__)
        arm_thread_state64_t state;
        mach_msg_type_number_t sc = ARM_THREAD_STATE64_COUNT;
        (void)thread_get_state(threads[i], ARM_THREAD_STATE64, (thread_state_t)&state, &sc);
# elif defined(__x86_64__)
        x86_thread_state64_t state;
        mach_msg_type_number_t sc = x86_THREAD_STATE64_COUNT;
        (void)thread_get_state(threads[i], x86_THREAD_STATE64, (thread_state_t)&state, &sc);
# endif
      }
      mach_port_deallocate(self_task, threads[i]);
    }
    vm_deallocate(self_task, (vm_address_t)threads, count * sizeof(thread_act_t));
  }
  mach_port_deallocate(self_task, self_thread);
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
}
#else
static int danger_bias_supported = 0;
static void danger_probe_membarrier(void){ danger_bias_supported = 0; }
void danger_global_membarrier(void){
  abort();
}
#endif
void danger_mutex_wait_lock(sqlite3_mutex *p){
  pthread_mutex_lock(&p->wait_mtx);
}
void danger_mutex_wait_unlock(sqlite3_mutex *p){
  pthread_mutex_unlock(&p->wait_mtx);
}
void danger_mutex_cond_wait(sqlite3_mutex *p){
  pthread_cond_wait(&p->wait_cv, &p->wait_mtx);
}
void danger_mutex_cond_signal(sqlite3_mutex *p){
  pthread_cond_signal(&p->wait_cv);
}
extern void danger_mutex_enter(sqlite3_mutex *p);
extern int  danger_mutex_try(sqlite3_mutex *p);
extern void danger_mutex_leave(sqlite3_mutex *p);
#else
struct sqlite3_mutex {
  pthread_mutex_t mutex;     /* Mutex controlling the lock */
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
  int id;                    /* Mutex type */
#endif
#if SQLITE_MUTEX_NREF
  volatile int nRef;         /* Number of entrances */
  volatile pthread_t owner;  /* Thread that is within this mutex */
  int trace;                 /* True to trace changes */
#endif
};
#if SQLITE_MUTEX_NREF
# define SQLITE3_MUTEX_INITIALIZER(id) \
     {PTHREAD_MUTEX_INITIALIZER,id,0,(pthread_t)0,0}
#elif defined(SQLITE_ENABLE_API_ARMOR)
# define SQLITE3_MUTEX_INITIALIZER(id) { PTHREAD_MUTEX_INITIALIZER, id }
#else
#define SQLITE3_MUTEX_INITIALIZER(id) { PTHREAD_MUTEX_INITIALIZER }
#endif
#endif

/*
** The sqlite3_mutex_held() and sqlite3_mutex_notheld() routine are
** intended for use only inside assert() statements.  On some platforms,
** there might be race conditions that can cause these routines to
** deliver incorrect results.  In particular, if pthread_equal() is
** not an atomic operation, then these routines might delivery
** incorrect results.  On most platforms, pthread_equal() is a
** comparison of two integers and is therefore atomic.  But we are
** told that HPUX is not such a platform.  If so, then these routines
** will not always work correctly on HPUX.
**
** On those platforms where pthread_equal() is not atomic, SQLite
** should be compiled without -DSQLITE_DEBUG and with -DNDEBUG to
** make sure no assert() statements are evaluated and hence these
** routines are never called.
*/
#if !defined(NDEBUG) || defined(SQLITE_DEBUG)
static int pthreadMutexHeld(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  if( __atomic_load_n(&p->mode, __ATOMIC_RELAXED)!=2 ){
    return __atomic_load_n(&p->bias_owner, __ATOMIC_RELAXED)==danger_current_tid()
        && __atomic_load_n(&p->bias_depth, __ATOMIC_RELAXED)>0;
  }
  u64 cur = __atomic_load_n(&p->owner_waiters, __ATOMIC_RELAXED);
  if( p->kind==0 ) return (cur >> 1) == 1;
  return (cur >> 1) == danger_current_tid();
#else
  return (p->nRef!=0 && pthread_equal(p->owner, pthread_self()));
#endif
}
static int pthreadMutexNotheld(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  return !pthreadMutexHeld(p);
#else
  return p->nRef==0 || pthread_equal(p->owner, pthread_self())==0;
#endif
}
#endif

/*
** Try to provide a memory barrier operation, needed for initialization
** and also for the implementation of xShmBarrier in the VFS in cases
** where SQLite is compiled without mutexes.
*/
void sqlite3MemoryBarrier(void){
#if defined(SQLITE_MEMORY_BARRIER)
  SQLITE_MEMORY_BARRIER;
#elif defined(__GNUC__) && GCC_VERSION>=4001000
  __sync_synchronize();
#endif
}

/*
** Initialize and deinitialize the mutex subsystem.
*/
static int pthreadMutexInit(void){
#ifdef SQLITE_DANGER
  danger_probe_membarrier();
#endif
  return SQLITE_OK;
}
static int pthreadMutexEnd(void){ return SQLITE_OK; }

/*
** The sqlite3_mutex_alloc() routine allocates a new
** mutex and returns a pointer to it.  If it returns NULL
** that means that a mutex could not be allocated.  SQLite
** will unwind its stack and return an error.  The argument
** to sqlite3_mutex_alloc() is one of these integer constants:
**
** <ul>
** <li>  SQLITE_MUTEX_FAST
** <li>  SQLITE_MUTEX_RECURSIVE
** <li>  SQLITE_MUTEX_STATIC_MAIN
** <li>  SQLITE_MUTEX_STATIC_MEM
** <li>  SQLITE_MUTEX_STATIC_OPEN
** <li>  SQLITE_MUTEX_STATIC_PRNG
** <li>  SQLITE_MUTEX_STATIC_LRU
** <li>  SQLITE_MUTEX_STATIC_PMEM
** <li>  SQLITE_MUTEX_STATIC_APP1
** <li>  SQLITE_MUTEX_STATIC_APP2
** <li>  SQLITE_MUTEX_STATIC_APP3
** <li>  SQLITE_MUTEX_STATIC_VFS1
** <li>  SQLITE_MUTEX_STATIC_VFS2
** <li>  SQLITE_MUTEX_STATIC_VFS3
** </ul>
**
** The first two constants cause sqlite3_mutex_alloc() to create
** a new mutex.  The new mutex is recursive when SQLITE_MUTEX_RECURSIVE
** is used but not necessarily so when SQLITE_MUTEX_FAST is used.
** The mutex implementation does not need to make a distinction
** between SQLITE_MUTEX_RECURSIVE and SQLITE_MUTEX_FAST if it does
** not want to.  But SQLite will only request a recursive mutex in
** cases where it really needs one.  If a faster non-recursive mutex
** implementation is available on the host platform, the mutex subsystem
** might return such a mutex in response to SQLITE_MUTEX_FAST.
**
** The other allowed parameters to sqlite3_mutex_alloc() each return
** a pointer to a static preexisting mutex.  Six static mutexes are
** used by the current version of SQLite.  Future versions of SQLite
** may add additional static mutexes.  Static mutexes are for internal
** use by SQLite only.  Applications that use SQLite mutexes should
** use only the dynamic mutexes returned by SQLITE_MUTEX_FAST or
** SQLITE_MUTEX_RECURSIVE.
**
** Note that if one of the dynamic mutex parameters (SQLITE_MUTEX_FAST
** or SQLITE_MUTEX_RECURSIVE) is used then sqlite3_mutex_alloc()
** returns a different mutex on every call.  But for the static
** mutex types, the same mutex is returned on every call that has
** the same type number.
*/
static sqlite3_mutex *pthreadMutexAlloc(int iType){
  /* Static mutexes - those with IDs of 2 or more...
  **
  ** The ALIGN128 macro attempts to force 128-byte alignment on mutexes,
  ** so that adjacent mutex objects are always on different cache lines
  ** in the CPU.  This is CPU-dependent, of course, but 128-byte alignment
  ** seems to work well for all contemporary processors.  Experiments show
  ** that 64 works just as well most of the time, but the internet says
  ** that 128-byte alignment works better.
  */
  static ALIGN128 union staticMutex {
     sqlite3_mutex m;
     char aSpacer[128];
  } aMutex[] = {
    { .m = SQLITE3_MUTEX_INITIALIZER(2) },
    { .m = SQLITE3_MUTEX_INITIALIZER(3) },
    { .m = SQLITE3_MUTEX_INITIALIZER(4) },
    { .m = SQLITE3_MUTEX_INITIALIZER(5) },
    { .m = SQLITE3_MUTEX_INITIALIZER(6) },
    { .m = SQLITE3_MUTEX_INITIALIZER(7) },
    { .m = SQLITE3_MUTEX_INITIALIZER(8) },
    { .m = SQLITE3_MUTEX_INITIALIZER(9) },
    { .m = SQLITE3_MUTEX_INITIALIZER(10) },
    { .m = SQLITE3_MUTEX_INITIALIZER(11) },
    { .m = SQLITE3_MUTEX_INITIALIZER(12) },
    { .m = SQLITE3_MUTEX_INITIALIZER(13) },
  };
  sqlite3_mutex *p;
  switch( iType ){
    case SQLITE_MUTEX_RECURSIVE: {
      p = sqlite3MallocZero( sizeof(*p) );
      if( p ){
#ifdef SQLITE_DANGER
        if( danger_bias_supported ){
          p->bias_owner = danger_current_tid();
        }else{
          p->mode = 2; /* SHARED: no kernel membarrier available */
        }
        p->kind = 1;
        pthread_mutex_init(&p->wait_mtx, 0);
        pthread_cond_init(&p->wait_cv, 0);
#elif defined(SQLITE_HOMEGROWN_RECURSIVE_MUTEX)
        /* If recursive mutexes are not available, we will have to
        ** build our own.  See below. */
        pthread_mutex_init(&p->mutex, 0);
#else
        /* Use a recursive mutex if it is available */
        pthread_mutexattr_t recursiveAttr;
        pthread_mutexattr_init(&recursiveAttr);
        pthread_mutexattr_settype(&recursiveAttr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&p->mutex, &recursiveAttr);
        pthread_mutexattr_destroy(&recursiveAttr);
#endif
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
        p->id = SQLITE_MUTEX_RECURSIVE;
#endif
      }
      break;
    }
    case SQLITE_MUTEX_FAST: {
      p = sqlite3MallocZero( sizeof(*p) );
      if( p ){
#ifdef SQLITE_DANGER
        if( danger_bias_supported ){
          p->bias_owner = danger_current_tid();
        }else{
          p->mode = 2; /* SHARED: no kernel membarrier available */
        }
        p->kind = 0;
        pthread_mutex_init(&p->wait_mtx, 0);
        pthread_cond_init(&p->wait_cv, 0);
#else
        pthread_mutex_init(&p->mutex, 0);
#endif
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
        p->id = SQLITE_MUTEX_FAST;
#endif
      }
      break;
    }
    default: {
#ifdef SQLITE_ENABLE_API_ARMOR
      if( iType-2<0 || iType-2>=ArraySize(aMutex) ){
        (void)SQLITE_MISUSE_BKPT;
        return 0;
      }
#endif
      p = &aMutex[iType-2].m;
#ifdef SQLITE_DANGER
      if( !danger_bias_supported ){
        __atomic_store_n(&p->mode, 2, __ATOMIC_RELEASE);
      }
#endif
      break;
    }
  }
#if SQLITE_MUTEX_NREF || defined(SQLITE_ENABLE_API_ARMOR)
  assert( p==0 || p->id==iType );
#endif
  return p;
}


/*
** This routine deallocates a previously
** allocated mutex.  SQLite is careful to deallocate every
** mutex that it allocates.
*/
static void pthreadMutexFree(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  assert( p->owner_waiters==0 );
# ifdef SQLITE_ENABLE_API_ARMOR
  if( p->id==SQLITE_MUTEX_FAST || p->id==SQLITE_MUTEX_RECURSIVE )
# endif
  {
    pthread_cond_destroy(&p->wait_cv);
    pthread_mutex_destroy(&p->wait_mtx);
    sqlite3_free(p);
  }
# ifdef SQLITE_ENABLE_API_ARMOR
  else{
    (void)SQLITE_MISUSE_BKPT;
  }
# endif
#else
  assert( p->nRef==0 );
#ifdef SQLITE_ENABLE_API_ARMOR
  if( p->id==SQLITE_MUTEX_FAST || p->id==SQLITE_MUTEX_RECURSIVE )
#endif
  {
    pthread_mutex_destroy(&p->mutex);
    sqlite3_free(p);
  }
#ifdef SQLITE_ENABLE_API_ARMOR
  else{
    (void)SQLITE_MISUSE_BKPT;
  }
#endif
#endif
}

/*
** The sqlite3_mutex_enter() and sqlite3_mutex_try() routines attempt
** to enter a mutex.  If another thread is already within the mutex,
** sqlite3_mutex_enter() will block and sqlite3_mutex_try() will return
** SQLITE_BUSY.  The sqlite3_mutex_try() interface returns SQLITE_OK
** upon successful entry.  Mutexes created using SQLITE_MUTEX_RECURSIVE can
** be entered multiple times by the same thread.  In such cases the,
** mutex must be exited an equal number of times before another thread
** can enter.  If the same thread tries to enter any other kind of mutex
** more than once, the behavior is undefined.
*/
static void pthreadMutexEnter(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  danger_mutex_enter(p);
#else
  assert( p->id==SQLITE_MUTEX_RECURSIVE || pthreadMutexNotheld(p) );

#ifdef SQLITE_HOMEGROWN_RECURSIVE_MUTEX
  /* If recursive mutexes are not available, then we have to grow
  ** our own.  This implementation assumes that pthread_equal()
  ** is atomic - that it cannot be deceived into thinking self
  ** and p->owner are equal if p->owner changes between two values
  ** that are not equal to self while the comparison is taking place.
  ** This implementation also assumes a coherent cache - that
  ** separate processes cannot read different values from the same
  ** address at the same time.  If either of these two conditions
  ** are not met, then the mutexes will fail and problems will result.
  */
  {
    pthread_t self = pthread_self();
    if( p->nRef>0 && pthread_equal(p->owner, self) ){
      p->nRef++;
    }else{
      pthread_mutex_lock(&p->mutex);
      assert( p->nRef==0 );
      p->owner = self;
      p->nRef = 1;
    }
  }
#else
  /* Use the built-in recursive mutexes if they are available.
  */
  pthread_mutex_lock(&p->mutex);
#if SQLITE_MUTEX_NREF
  assert( p->nRef>0 || p->owner==0 );
  p->owner = pthread_self();
  p->nRef++;
#endif
#endif

#ifdef SQLITE_DEBUG
  if( p->trace ){
    printf("enter mutex %p (%d) with nRef=%d\n", p, p->trace, p->nRef);
  }
#endif
#endif /* SQLITE_DANGER */
}
static int pthreadMutexTry(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  return danger_mutex_try(p);
#else
  int rc;
  assert( p->id==SQLITE_MUTEX_RECURSIVE || pthreadMutexNotheld(p) );

#ifdef SQLITE_HOMEGROWN_RECURSIVE_MUTEX
  /* If recursive mutexes are not available, then we have to grow
  ** our own.  This implementation assumes that pthread_equal()
  ** is atomic - that it cannot be deceived into thinking self
  ** and p->owner are equal if p->owner changes between two values
  ** that are not equal to self while the comparison is taking place.
  ** This implementation also assumes a coherent cache - that
  ** separate processes cannot read different values from the same
  ** address at the same time.  If either of these two conditions
  ** are not met, then the mutexes will fail and problems will result.
  */
  {
    pthread_t self = pthread_self();
    if( p->nRef>0 && pthread_equal(p->owner, self) ){
      p->nRef++;
      rc = SQLITE_OK;
    }else if( pthread_mutex_trylock(&p->mutex)==0 ){
      assert( p->nRef==0 );
      p->owner = self;
      p->nRef = 1;
      rc = SQLITE_OK;
    }else{
      rc = SQLITE_BUSY;
    }
  }
#else
  /* Use the built-in recursive mutexes if they are available.
  */
  if( pthread_mutex_trylock(&p->mutex)==0 ){
#if SQLITE_MUTEX_NREF
    p->owner = pthread_self();
    p->nRef++;
#endif
    rc = SQLITE_OK;
  }else{
    rc = SQLITE_BUSY;
  }
#endif

#ifdef SQLITE_DEBUG
  if( rc==SQLITE_OK && p->trace ){
    printf("enter mutex %p (%d) with nRef=%d\n", p, p->trace, p->nRef);
  }
#endif
  return rc;
#endif /* SQLITE_DANGER */
}

/*
** The sqlite3_mutex_leave() routine exits a mutex that was
** previously entered by the same thread.  The behavior
** is undefined if the mutex is not currently entered or
** is not currently allocated.  SQLite will never do either.
*/
static void pthreadMutexLeave(sqlite3_mutex *p){
#ifdef SQLITE_DANGER
  danger_mutex_leave(p);
#else
  assert( pthreadMutexHeld(p) );
#if SQLITE_MUTEX_NREF
  p->nRef--;
  if( p->nRef==0 ) p->owner = 0;
#endif
  assert( p->nRef==0 || p->id==SQLITE_MUTEX_RECURSIVE );

#ifdef SQLITE_HOMEGROWN_RECURSIVE_MUTEX
  if( p->nRef==0 ){
    pthread_mutex_unlock(&p->mutex);
  }
#else
  pthread_mutex_unlock(&p->mutex);
#endif

#ifdef SQLITE_DEBUG
  if( p->trace ){
    printf("leave mutex %p (%d) with nRef=%d\n", p, p->trace, p->nRef);
  }
#endif
#endif /* SQLITE_DANGER */
}

sqlite3_mutex_methods const *sqlite3DefaultMutex(void){
  static const sqlite3_mutex_methods sMutex = {
    pthreadMutexInit,
    pthreadMutexEnd,
    pthreadMutexAlloc,
    pthreadMutexFree,
    pthreadMutexEnter,
    pthreadMutexTry,
    pthreadMutexLeave,
#ifdef SQLITE_DEBUG
    pthreadMutexHeld,
    pthreadMutexNotheld
#else
    0,
    0
#endif
  };

  return &sMutex;
}

#endif /* SQLITE_MUTEX_PTHREADS */
