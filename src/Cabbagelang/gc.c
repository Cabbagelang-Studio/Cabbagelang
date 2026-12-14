// MIT License
//
// Copyright (c) 2027 Cabbagelang Studio
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void (*__cabbagelang_visit_fn)(void *child, void *ctx);
typedef void (*__cabbagelang_trace_fn)(void *obj, size_t size, __cabbagelang_visit_fn visit, void *ctx);
typedef void (*__cabbagelang_finalizer_fn)(void *obj);

typedef enum __cabbagelang_kind {
    __CABBAGELANG_KIND_RAW = 0,
    __CABBAGELANG_KIND_PTRMAP,
    __CABBAGELANG_KIND_PTRARRAY,
    __CABBAGELANG_KIND_CUSTOM
} __cabbagelang_kind_t;

typedef struct __cabbagelang_type {
    const char *name;
    size_t size;
    __cabbagelang_kind_t kind;
    const size_t *ptr_offsets;
    size_t n_ptr_offsets;
    __cabbagelang_trace_fn trace;
    __cabbagelang_finalizer_fn finalizer;
} __cabbagelang_type_t;

typedef struct __cabbagelang_gc_config {
    size_t young_threshold;
    size_t old_min_trigger;
    unsigned old_growth_percent;
    unsigned promote_age;
} __cabbagelang_gc_config_t;

typedef struct __cabbagelang_gc_stats {
    uint64_t minor_collections;
    uint64_t major_collections;
    uint64_t objects_allocated;
    uint64_t objects_freed;
    uint64_t finalizers_run;
    size_t old_bytes;
    size_t young_bytes_since_gc;
    size_t pending_finalizers;
} __cabbagelang_gc_stats_t;

extern const __cabbagelang_type_t __cabbagelang_type_raw;
extern const __cabbagelang_type_t __cabbagelang_type_ptr_array;

int   __cabbagelang_gc_init(const __cabbagelang_gc_config_t *cfg);
void  __cabbagelang_gc_shutdown(int run_pending_finalizers);

int   __cabbagelang_gc_register_thread(void);
void  __cabbagelang_gc_unregister_thread(void);
int   __cabbagelang_gc_thread_create(pthread_t *th, void *(*fn)(void *), void *arg);
int   __cabbagelang_gc_thread_join(pthread_t th, void **ret);

void *__cabbagelang_gc_alloc(const __cabbagelang_type_t *type, size_t size);
void *__cabbagelang_gc_new_raw(size_t size);
void *__cabbagelang_gc_new_array(size_t count);

void  __cabbagelang_gc_write_field(void *obj, void **slot, void *value);

void  __cabbagelang_gc_barrier(void *obj, void *value);
void  __cabbagelang_gc_barrier_span(void *obj);
static inline void *__cabbagelang_gc_read_field(void **slot)
{
    return __atomic_load_n(slot, __ATOMIC_ACQUIRE);
}

void   __cabbagelang_gc_push_root(void **slot);
size_t __cabbagelang_gc_root_depth(void);
void   __cabbagelang_gc_set_root_depth(size_t depth);
void   __cabbagelang_gc_add_global_root(void **slot);
void   __cabbagelang_gc_remove_global_root(void **slot);

void  __cabbagelang_gc_safepoint(void);
void  __cabbagelang_gc_enter_safe(void);
void  __cabbagelang_gc_leave_safe(void);
int   __cabbagelang_gc_mutex_lock(pthread_mutex_t *m);
int   __cabbagelang_gc_cond_wait(pthread_cond_t *cv, pthread_mutex_t *m);

void  __cabbagelang_gc_collect(int full);
void  __cabbagelang_gc_get_stats(__cabbagelang_gc_stats_t *out);

typedef struct __cabbagelang_gc_header {
    struct __cabbagelang_gc_header *next;
    const __cabbagelang_type_t *type;
    size_t size;
    _Atomic uint32_t flags;
    uint32_t age;
} __cabbagelang_gc_header_t;

_Static_assert(sizeof(__cabbagelang_gc_header_t) % 16 == 0, "header must keep 16-byte payload alignment");

_Static_assert(sizeof(__cabbagelang_gc_header_t) == 32, "write barrier hard-codes a 32-byte header");
_Static_assert(offsetof(__cabbagelang_gc_header_t, flags) == 24, "write barrier hard-codes flags at +24");

enum {
    __CABBAGELANG_GC_F_MARK        = 1u << 0,
    __CABBAGELANG_GC_F_YMARK       = 1u << 1,
    __CABBAGELANG_GC_F_OLD         = 1u << 2,
    __CABBAGELANG_GC_F_REMEMBERED  = 1u << 3,
    __CABBAGELANG_GC_F_FINALIZABLE = 1u << 4
};

enum {
    __CABBAGELANG_GC_MODE_MAJOR = 0,
    __CABBAGELANG_GC_MODE_MINOR = 1,
    __CABBAGELANG_GC_MODE_YOUNG_CHECK = 2
};

#define __CABBAGELANG_GC_LOCAL_FLUSH_BYTES ((size_t)32 * 1024)
#define __CABBAGELANG_GC_SATB_FLUSH_LEN    ((size_t)1024)

typedef struct __cabbagelang_gc_vec {
    void **data;
    size_t len;
    size_t cap;
} __cabbagelang_gc_vec_t;

typedef struct __cabbagelang_gc_visit_ctx {
    int mode;
    int found;
} __cabbagelang_gc_visit_ctx_t;

typedef struct __cabbagelang_gc_thread {
    struct __cabbagelang_gc_thread *prev, *next;
    unsigned safe_depth;
    __cabbagelang_gc_vec_t roots;
    __cabbagelang_gc_header_t *young_head;
    size_t local_bytes;
    __cabbagelang_gc_vec_t satb;
    __cabbagelang_gc_vec_t remset;
    _Atomic uint64_t allocated;

    char *stack_lo, *stack_hi;
    char *park_sp;
    jmp_buf park_regs;
} __cabbagelang_gc_thread_t;

typedef struct __cabbagelang_gc_objset {
    void **slots;
    size_t cap;
    size_t used;
    size_t dead;
} __cabbagelang_gc_objset_t;

typedef struct __cabbagelang_gc_satb_chunk {
    struct __cabbagelang_gc_satb_chunk *next;
    void **data;
    size_t len;
} __cabbagelang_gc_satb_chunk_t;

typedef struct __cabbagelang_gc_fin_node {
    struct __cabbagelang_gc_fin_node *next;
    __cabbagelang_gc_header_t *obj;
} __cabbagelang_gc_fin_node_t;

typedef struct __cabbagelang_gc_state {
    int initialized;
    __cabbagelang_gc_config_t cfg;

    pthread_mutex_t sync_lock;
    pthread_cond_t resume_cv, stopped_cv;
    atomic_int stw;
    size_t running;
    __cabbagelang_gc_thread_t *threads;

    pthread_mutex_t gc_mutex;
    atomic_int marking;
    __cabbagelang_gc_vec_t mark_stack;
    __cabbagelang_gc_vec_t minor_stack;
    __cabbagelang_gc_vec_t remset;
    __cabbagelang_gc_header_t *orphan_young;
    __cabbagelang_gc_header_t *old_head;
    __cabbagelang_gc_header_t *sweep_head;
    _Atomic size_t old_bytes;
    _Atomic size_t old_trigger;
    _Atomic size_t young_alloc;
    __cabbagelang_gc_objset_t objset;
    pthread_mutex_t objset_lock;

    pthread_mutex_t satb_lock;
    __cabbagelang_gc_satb_chunk_t *satb_chunks;

    pthread_mutex_t roots_lock;
    __cabbagelang_gc_vec_t global_roots;

    pthread_mutex_t fin_lock;
    pthread_cond_t fin_cv;
    __cabbagelang_gc_fin_node_t *fin_young, *fin_old, *q_head, *q_tail, *fin_running;
    int fin_shutdown;
    pthread_t fin_thread;

    pthread_mutex_t cycle_lock;
    pthread_cond_t cycle_cv, done_cv;
    int cycle_requested, gc_shutdown, gc_thread_alive;
    uint64_t started, done;
    atomic_int major_pending;
    pthread_t gc_thread;

    _Atomic uint64_t minor_count, major_count, freed_objects, finalized, retired_allocated;
} __cabbagelang_gc_state_t;

static __cabbagelang_gc_state_t __cabbagelang_gc_g;
static _Thread_local __cabbagelang_gc_thread_t *__cabbagelang_gc_tls;

static int __cabbagelang_gc_trace_on;

static int __cabbagelang_gc_scan_all_old;

static double __cabbagelang_gc_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

const __cabbagelang_type_t __cabbagelang_type_raw =
    { "raw", 0, __CABBAGELANG_KIND_RAW, NULL, 0, NULL, NULL };
const __cabbagelang_type_t __cabbagelang_type_ptr_array =
    { "ptr_array", 0, __CABBAGELANG_KIND_PTRARRAY, NULL, 0, NULL, NULL };

static void __cabbagelang_gc_fatal(const char *msg)
{
    fprintf(stderr, "__cabbagelang_gc: fatal: %s\n", msg);
    abort();
}

static void __cabbagelang_gc_vec_push(__cabbagelang_gc_vec_t *v, void *x)
{
    if (v->len == v->cap) {
        size_t ncap = v->cap ? v->cap * 2 : 64;
        void **nd = (void **)realloc(v->data, ncap * sizeof(void *));
        if (!nd) __cabbagelang_gc_fatal("out of memory (vector)");
        v->data = nd;
        v->cap = ncap;
    }
    v->data[v->len++] = x;
}

static void __cabbagelang_gc_vec_release(__cabbagelang_gc_vec_t *v)
{
    free(v->data);
    v->data = NULL;
    v->len = v->cap = 0;
}

static inline __cabbagelang_gc_header_t *__cabbagelang_gc_hdr(void *payload)
{
    return (__cabbagelang_gc_header_t *)((char *)payload - sizeof(__cabbagelang_gc_header_t));
}

static inline void *__cabbagelang_gc_payload(__cabbagelang_gc_header_t *h)
{
    return (void *)(h + 1);
}

static inline uint32_t __cabbagelang_gc_flags(__cabbagelang_gc_header_t *h)
{
    return atomic_load_explicit(&h->flags, memory_order_relaxed);
}

static inline int __cabbagelang_gc_is_heap_ptr(void *p);

static inline size_t __cabbagelang_gc_obj_bytes(__cabbagelang_gc_header_t *h)
{
    return sizeof(__cabbagelang_gc_header_t) + h->size;
}

#define __CABBAGELANG_GC_LIVE_SPAN_SHIFT 16u
#define __CABBAGELANG_GC_LIVE_SPAN_COUNT ((size_t)1 << 16)

static _Atomic unsigned char __cabbagelang_gc_live_bits[__CABBAGELANG_GC_LIVE_SPAN_COUNT / 8];

static inline size_t __cabbagelang_gc_live_index(const void *p)
{
    return ((size_t)((uintptr_t)p >> __CABBAGELANG_GC_LIVE_SPAN_SHIFT)) & (__CABBAGELANG_GC_LIVE_SPAN_COUNT - 1);
}

static inline void __cabbagelang_gc_live_mark(void *p)
{
    size_t i = __cabbagelang_gc_live_index(p);
    __atomic_fetch_or(&__cabbagelang_gc_live_bits[i >> 3], (unsigned char)(1u << (i & 7u)),
                      __ATOMIC_RELAXED);
}

static inline int __cabbagelang_gc_live_maybe(const void *p)
{
    size_t i = __cabbagelang_gc_live_index(p);
    return (int)((__atomic_load_n(&__cabbagelang_gc_live_bits[i >> 3], __ATOMIC_RELAXED) >> (i & 7u)) & 1u);
}

#define __CABBAGELANG_GC_TOMB ((void *)(uintptr_t)1)

static inline size_t __cabbagelang_gc_obj_hash(void *h, size_t cap)
{
    uintptr_t x = (uintptr_t)h >> 4;
    x *= (uintptr_t)0x9E3779B97F4A7C15ull;
    x ^= x >> 29;
    return (size_t)(x & (uintptr_t)(cap - 1));
}

static void __cabbagelang_gc_objset_place(__cabbagelang_gc_objset_t *s, void *h)
{
    size_t mask = s->cap - 1;
    size_t i = __cabbagelang_gc_obj_hash(h, s->cap);
    size_t tomb = SIZE_MAX;

    for (;;) {
        void *cur = s->slots[i];
        if (cur == NULL) {
            if (tomb != SIZE_MAX) { s->slots[tomb] = h; s->dead--; }
            else s->slots[i] = h;
            s->used++;
            return;
        }
        if (cur == __CABBAGELANG_GC_TOMB) { if (tomb == SIZE_MAX) tomb = i; }
        else if (cur == h) return;
        i = (i + 1) & mask;
    }
}

static int __cabbagelang_gc_objset_grow(__cabbagelang_gc_objset_t *s)
{
    size_t oldcap = s->cap, i;
    void **old = s->slots;
    void **slots;
    size_t newcap = oldcap ? oldcap * 2 : 4096;

    slots = (void **)calloc(newcap, sizeof(void *));
    if (!slots) return 0;
    s->slots = slots;
    s->cap = newcap;
    s->used = 0;
    s->dead = 0;
    for (i = 0; i < oldcap; i++)
        if (old[i] && old[i] != __CABBAGELANG_GC_TOMB) __cabbagelang_gc_objset_place(s, old[i]);
    free(old);
    return 1;
}

static int __cabbagelang_gc_objset_add(void *h)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    int ok = 1;

    pthread_mutex_lock(&g->objset_lock);
    if (!g->objset.cap || (g->objset.used + g->objset.dead + 1) * 2 >= g->objset.cap)
        ok = __cabbagelang_gc_objset_grow(&g->objset);
    if (ok) __cabbagelang_gc_objset_place(&g->objset, h);
    pthread_mutex_unlock(&g->objset_lock);
    return ok;
}

static void __cabbagelang_gc_objset_remove(void *h)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    size_t mask, i;

    pthread_mutex_lock(&g->objset_lock);
    if (g->objset.cap) {
        mask = g->objset.cap - 1;
        i = __cabbagelang_gc_obj_hash(h, g->objset.cap);
        for (;;) {
            void *cur = g->objset.slots[i];
            if (cur == NULL) break;
            if (cur == h) {
                g->objset.slots[i] = __CABBAGELANG_GC_TOMB;
                g->objset.used--;
                g->objset.dead++;
                break;
            }
            i = (i + 1) & mask;
        }
    }
    pthread_mutex_unlock(&g->objset_lock);
}

static __cabbagelang_gc_header_t *__cabbagelang_gc_lookup_unlocked(void *payload)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_header_t *want;
    size_t mask, i;

    if (payload == NULL || (((uintptr_t)payload) & 15u) != 0) return NULL;
    if (!__cabbagelang_gc_live_maybe(payload)) return NULL;

    want = __cabbagelang_gc_hdr(payload);
    if (!g->objset.cap) return NULL;
    mask = g->objset.cap - 1;
    i = __cabbagelang_gc_obj_hash(want, g->objset.cap);
    for (;;) {
        void *cur = g->objset.slots[i];
        if (cur == NULL) return NULL;
        if (cur == (void *)want) return want;
        i = (i + 1) & mask;
    }
}

static __cabbagelang_gc_header_t *__cabbagelang_gc_lookup(void *payload)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_header_t *found;

    pthread_mutex_lock(&g->objset_lock);
    found = __cabbagelang_gc_lookup_unlocked(payload);
    pthread_mutex_unlock(&g->objset_lock);
    return found;
}

static inline int __cabbagelang_gc_is_heap_ptr(void *p)
{
    return __cabbagelang_gc_lookup(p) != NULL;
}

static inline void __cabbagelang_gc_visit_ptr(__cabbagelang_gc_visit_ctx_t *c, void *p)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_header_t *h;
    uint32_t f;

    h = __cabbagelang_gc_lookup_unlocked(p);
    if (!h) return;
    f = __cabbagelang_gc_flags(h);
    switch (c->mode) {
    case __CABBAGELANG_GC_MODE_MAJOR:
        if (!(f & __CABBAGELANG_GC_F_MARK)) {
            atomic_fetch_or_explicit(&h->flags, __CABBAGELANG_GC_F_MARK, memory_order_relaxed);
            __cabbagelang_gc_vec_push(&g->mark_stack, h);
        }
        break;
    case __CABBAGELANG_GC_MODE_MINOR:
        if (!(f & (__CABBAGELANG_GC_F_OLD | __CABBAGELANG_GC_F_YMARK))) {
            atomic_fetch_or_explicit(&h->flags, __CABBAGELANG_GC_F_YMARK, memory_order_relaxed);
            __cabbagelang_gc_vec_push(&g->minor_stack, h);
        }
        break;
    default:
        if (!(f & __CABBAGELANG_GC_F_OLD)) c->found = 1;
        break;
    }
}

static void __cabbagelang_gc_visit_cb(void *child, void *ctx)
{
    __cabbagelang_gc_visit_ptr((__cabbagelang_gc_visit_ctx_t *)ctx, child);
}

static void __cabbagelang_gc_scan_object(__cabbagelang_gc_header_t *h, __cabbagelang_gc_visit_ctx_t *c)
{
    const __cabbagelang_type_t *ty = h->type;
    char *payload = (char *)__cabbagelang_gc_payload(h);
    size_t i, n;

    switch (ty->kind) {
    case __CABBAGELANG_KIND_RAW:

        n = h->size / sizeof(void *);
        for (i = 0; i < n; i++) {
            void **slot = (void **)payload + i;
            __cabbagelang_gc_visit_ptr(c, __atomic_load_n(slot, __ATOMIC_ACQUIRE));
        }
        break;
    case __CABBAGELANG_KIND_PTRMAP:
        for (i = 0; i < ty->n_ptr_offsets; i++) {
            void **slot = (void **)(payload + ty->ptr_offsets[i]);
            __cabbagelang_gc_visit_ptr(c, __atomic_load_n(slot, __ATOMIC_ACQUIRE));
        }
        break;
    case __CABBAGELANG_KIND_PTRARRAY:
        n = h->size / sizeof(void *);
        for (i = 0; i < n; i++) {
            void **slot = (void **)payload + i;
            __cabbagelang_gc_visit_ptr(c, __atomic_load_n(slot, __ATOMIC_ACQUIRE));
        }
        break;
    case __CABBAGELANG_KIND_CUSTOM:
        if (ty->trace) ty->trace(payload, h->size, __cabbagelang_gc_visit_cb, c);
        break;
    }
}

static void __cabbagelang_gc_park(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *self = __cabbagelang_gc_tls;

    if (self) {

        self->park_sp = (char *)&g;
        setjmp(self->park_regs);
    }

    pthread_mutex_lock(&g->sync_lock);
    if (atomic_load_explicit(&g->stw, memory_order_relaxed)) {
        g->running--;
        if (g->running == 0) pthread_cond_broadcast(&g->stopped_cv);
        while (atomic_load_explicit(&g->stw, memory_order_relaxed))
            pthread_cond_wait(&g->resume_cv, &g->sync_lock);
        g->running++;
    }
    pthread_mutex_unlock(&g->sync_lock);
}

void __cabbagelang_gc_safepoint(void)
{
    if (atomic_load_explicit(&__cabbagelang_gc_g.stw, memory_order_relaxed) && __cabbagelang_gc_tls)
        __cabbagelang_gc_park();
}

void __cabbagelang_gc_enter_safe(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;

    if (!t) return;
    if (t->safe_depth++ == 0) {
        pthread_mutex_lock(&g->sync_lock);
        g->running--;
        if (g->running == 0) pthread_cond_broadcast(&g->stopped_cv);
        pthread_mutex_unlock(&g->sync_lock);
    }
}

void __cabbagelang_gc_leave_safe(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;

    if (!t || t->safe_depth == 0) return;
    if (--t->safe_depth == 0) {
        pthread_mutex_lock(&g->sync_lock);
        while (atomic_load_explicit(&g->stw, memory_order_relaxed))
            pthread_cond_wait(&g->resume_cv, &g->sync_lock);
        g->running++;
        pthread_mutex_unlock(&g->sync_lock);
    }
}

int __cabbagelang_gc_mutex_lock(pthread_mutex_t *m)
{
    int rc = pthread_mutex_trylock(m);
    if (rc != 0) {
        __cabbagelang_gc_enter_safe();
        rc = pthread_mutex_lock(m);
        __cabbagelang_gc_leave_safe();
    }
    return rc;
}

int __cabbagelang_gc_cond_wait(pthread_cond_t *cv, pthread_mutex_t *m)
{
    int rc;
    __cabbagelang_gc_enter_safe();
    rc = pthread_cond_wait(cv, m);
    __cabbagelang_gc_leave_safe();
    return rc;
}

static void __cabbagelang_gc_stw_begin(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;

    pthread_mutex_lock(&g->sync_lock);
    atomic_store_explicit(&g->stw, 1, memory_order_seq_cst);
    while (g->running > 0) pthread_cond_wait(&g->stopped_cv, &g->sync_lock);
    pthread_mutex_unlock(&g->sync_lock);
}

static void __cabbagelang_gc_stw_end(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;

    pthread_mutex_lock(&g->sync_lock);
    atomic_store_explicit(&g->stw, 0, memory_order_seq_cst);
    pthread_cond_broadcast(&g->resume_cv);
    pthread_mutex_unlock(&g->sync_lock);
}

#if defined(_WIN32)
static int __cabbagelang_gc_current_stack(void **addr, size_t *size)
{
#if defined(__x86_64__) || defined(_M_X64)
    char *base, *limit;
    __asm__ __volatile__ ("movq %%gs:0x08, %0" : "=r"(base));
    __asm__ __volatile__ ("movq %%gs:0x10, %0" : "=r"(limit));
    if (!base || !limit || base <= limit) return -1;
    *addr = limit;
    *size = (size_t)(base - limit);
    return 0;
#else
    (void)addr; (void)size;
    return -1;
#endif
}
#else
static int __cabbagelang_gc_current_stack(void **addr, size_t *size)
{
    pthread_attr_t attr;
    int rc;

    *addr = NULL;
    *size = 0;
    if (pthread_getattr_np(pthread_self(), &attr) != 0) return -1;
    rc = pthread_attr_getstack(&attr, addr, size);
    pthread_attr_destroy(&attr);
    if (rc != 0 || !*addr || !*size) {
        *addr = NULL;
        *size = 0;
        return -1;
    }
    return 0;
}
#endif

int __cabbagelang_gc_register_thread(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t;

    if (!g->initialized) return -1;
    if (__cabbagelang_gc_tls) return 0;
    t = (__cabbagelang_gc_thread_t *)calloc(1, sizeof *t);
    if (!t) return -1;

    {
        void *addr = NULL;
        size_t size = 0;

        if (__cabbagelang_gc_current_stack(&addr, &size) == 0 && addr && size) {
            t->stack_lo = (char *)addr;
            t->stack_hi = (char *)addr + size;
        }
        if (!t->stack_hi) {
            char here;
            t->stack_hi = &here;
            t->stack_lo = (char *)((uintptr_t)&here - ((uintptr_t)8 << 20));
        }
    }

    pthread_mutex_lock(&g->sync_lock);
    while (atomic_load_explicit(&g->stw, memory_order_relaxed))
        pthread_cond_wait(&g->resume_cv, &g->sync_lock);
    t->next = g->threads;
    if (g->threads) g->threads->prev = t;
    g->threads = t;
    g->running++;
    pthread_mutex_unlock(&g->sync_lock);

    __cabbagelang_gc_tls = t;
    return 0;
}

void __cabbagelang_gc_unregister_thread(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    __cabbagelang_gc_header_t *h, *nx;
    size_t i;

    if (!t) return;

    pthread_mutex_lock(&g->sync_lock);
    if (t->safe_depth == 0) {
        g->running--;
        if (g->running == 0) pthread_cond_broadcast(&g->stopped_cv);
    }
    while (atomic_load_explicit(&g->stw, memory_order_relaxed))
        pthread_cond_wait(&g->resume_cv, &g->sync_lock);

    if (t->prev) t->prev->next = t->next; else g->threads = t->next;
    if (t->next) t->next->prev = t->prev;

    for (h = t->young_head; h; h = nx) {
        nx = h->next;
        h->next = g->orphan_young;
        g->orphan_young = h;
    }
    for (i = 0; i < t->remset.len; i++) __cabbagelang_gc_vec_push(&g->remset, t->remset.data[i]);

    if (t->satb.len > 0) {
        __cabbagelang_gc_satb_chunk_t *ch = (__cabbagelang_gc_satb_chunk_t *)malloc(sizeof *ch);
        if (!ch) __cabbagelang_gc_fatal("out of memory (satb chunk)");
        ch->data = t->satb.data;
        ch->len = t->satb.len;
        t->satb.data = NULL;
        pthread_mutex_lock(&g->satb_lock);
        ch->next = g->satb_chunks;
        g->satb_chunks = ch;
        pthread_mutex_unlock(&g->satb_lock);
    }
    atomic_fetch_add_explicit(&g->retired_allocated,
                              atomic_load_explicit(&t->allocated, memory_order_relaxed),
                              memory_order_relaxed);
    pthread_mutex_unlock(&g->sync_lock);

    __cabbagelang_gc_vec_release(&t->roots);
    __cabbagelang_gc_vec_release(&t->satb);
    __cabbagelang_gc_vec_release(&t->remset);
    free(t);
    __cabbagelang_gc_tls = NULL;
}

typedef struct __cabbagelang_gc_start {
    void *(*fn)(void *);
    void *arg;
    pthread_mutex_t m;
    pthread_cond_t cv;
    int started;
} __cabbagelang_gc_start_t;

static void *__cabbagelang_gc_thread_tramp(void *p)
{
    __cabbagelang_gc_start_t *s = (__cabbagelang_gc_start_t *)p;
    void *(*fn)(void *) = s->fn;
    void *arg = s->arg;
    void *ret;

    __cabbagelang_gc_register_thread();
    pthread_mutex_lock(&s->m);
    s->started = 1;
    pthread_cond_broadcast(&s->cv);
    pthread_mutex_unlock(&s->m);

    ret = fn(arg);
    __cabbagelang_gc_unregister_thread();
    return ret;
}

int __cabbagelang_gc_thread_create(pthread_t *th, void *(*fn)(void *), void *arg)
{
    __cabbagelang_gc_start_t *s = (__cabbagelang_gc_start_t *)calloc(1, sizeof *s);
    int rc;

    if (!s) return -1;
    s->fn = fn;
    s->arg = arg;
    pthread_mutex_init(&s->m, NULL);
    pthread_cond_init(&s->cv, NULL);
    rc = pthread_create(th, NULL, __cabbagelang_gc_thread_tramp, s);
    if (rc != 0) {
        pthread_mutex_destroy(&s->m);
        pthread_cond_destroy(&s->cv);
        free(s);
        return rc;
    }

    __cabbagelang_gc_enter_safe();
    pthread_mutex_lock(&s->m);
    while (!s->started) pthread_cond_wait(&s->cv, &s->m);
    pthread_mutex_unlock(&s->m);
    __cabbagelang_gc_leave_safe();
    pthread_mutex_destroy(&s->m);
    pthread_cond_destroy(&s->cv);
    free(s);
    return 0;
}

int __cabbagelang_gc_thread_join(pthread_t th, void **ret)
{
    int rc;
    __cabbagelang_gc_enter_safe();
    rc = pthread_join(th, ret);
    __cabbagelang_gc_leave_safe();
    return rc;
}

void __cabbagelang_gc_push_root(void **slot)
{
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    if (!t) __cabbagelang_gc_fatal("push_root on unregistered thread");
    __cabbagelang_gc_vec_push(&t->roots, (void *)slot);
}

size_t __cabbagelang_gc_root_depth(void)
{
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    return t ? t->roots.len : 0;
}

void __cabbagelang_gc_set_root_depth(size_t depth)
{
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    if (t && depth <= t->roots.len) t->roots.len = depth;
}

void __cabbagelang_gc_add_global_root(void **slot)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    pthread_mutex_lock(&g->roots_lock);
    __cabbagelang_gc_vec_push(&g->global_roots, (void *)slot);
    pthread_mutex_unlock(&g->roots_lock);
}

void __cabbagelang_gc_remove_global_root(void **slot)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    size_t i;

    pthread_mutex_lock(&g->roots_lock);
    for (i = 0; i < g->global_roots.len; i++) {
        if (g->global_roots.data[i] == (void *)slot) {
            g->global_roots.data[i] = g->global_roots.data[--g->global_roots.len];
            break;
        }
    }
    pthread_mutex_unlock(&g->roots_lock);
}

static void __cabbagelang_gc_scan_words(void **from, void **to, __cabbagelang_gc_visit_ctx_t *c)
{
    void **p;

    for (p = from; p < to; p++) __cabbagelang_gc_visit_ptr(c, __atomic_load_n(p, __ATOMIC_RELAXED));
}

static void __cabbagelang_gc_scan_stack(__cabbagelang_gc_thread_t *t, __cabbagelang_gc_visit_ctx_t *c)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    char *from;
    uintptr_t lo;

    if (!t->stack_hi) return;

    if (t == __cabbagelang_gc_tls) {

        char here;
        jmp_buf regs;

        setjmp(regs);
        __cabbagelang_gc_scan_words((void **)&regs, (void **)((char *)&regs + sizeof regs), c);
        from = &here;
    } else {
        from = t->park_sp;
        if (from)
            __cabbagelang_gc_scan_words((void **)&t->park_regs,
                                        (void **)((char *)&t->park_regs + sizeof t->park_regs), c);
    }
    (void)g;
    if (!from || from >= t->stack_hi) return;
    lo = ((uintptr_t)from + sizeof(void *) - 1) & ~(uintptr_t)(sizeof(void *) - 1);
    if (lo >= (uintptr_t)t->stack_hi) return;
    __cabbagelang_gc_scan_words((void **)lo, (void **)t->stack_hi, c);
}

static void __cabbagelang_gc_scan_roots(__cabbagelang_gc_visit_ctx_t *c)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t;
    __cabbagelang_gc_fin_node_t *n;
    size_t i;

    pthread_mutex_lock(&g->roots_lock);
    for (i = 0; i < g->global_roots.len; i++)
        __cabbagelang_gc_visit_ptr(c, __atomic_load_n((void **)g->global_roots.data[i], __ATOMIC_RELAXED));
    pthread_mutex_unlock(&g->roots_lock);

    for (t = g->threads; t; t = t->next) {
        for (i = 0; i < t->roots.len; i++)
            __cabbagelang_gc_visit_ptr(c, __atomic_load_n((void **)t->roots.data[i], __ATOMIC_RELAXED));
        __cabbagelang_gc_scan_stack(t, c);
    }

    pthread_mutex_lock(&g->fin_lock);
    for (n = g->q_head; n; n = n->next) __cabbagelang_gc_visit_ptr(c, __cabbagelang_gc_payload(n->obj));
    if (g->fin_running) __cabbagelang_gc_visit_ptr(c, __cabbagelang_gc_payload(g->fin_running->obj));
    pthread_mutex_unlock(&g->fin_lock);
}

static void __cabbagelang_gc_satb_flush(__cabbagelang_gc_thread_t *t)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_satb_chunk_t *ch;

    if (t->satb.len == 0) return;
    ch = (__cabbagelang_gc_satb_chunk_t *)malloc(sizeof *ch);
    if (!ch) __cabbagelang_gc_fatal("out of memory (satb chunk)");
    ch->data = t->satb.data;
    ch->len = t->satb.len;
    t->satb.data = NULL;
    t->satb.len = t->satb.cap = 0;
    pthread_mutex_lock(&g->satb_lock);
    ch->next = g->satb_chunks;
    g->satb_chunks = ch;
    pthread_mutex_unlock(&g->satb_lock);
}

void __cabbagelang_gc_write_field(void *obj, void **slot, void *value)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;

    if (!t) __cabbagelang_gc_fatal("write_field on unregistered thread");

    if (atomic_load_explicit(&g->marking, memory_order_relaxed)) {
        void *old = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
        if (__cabbagelang_gc_is_heap_ptr(old) &&
            !(__cabbagelang_gc_flags(__cabbagelang_gc_hdr(old)) & __CABBAGELANG_GC_F_MARK)) {
            __cabbagelang_gc_vec_push(&t->satb, old);
            if (t->satb.len >= __CABBAGELANG_GC_SATB_FLUSH_LEN) __cabbagelang_gc_satb_flush(t);
        }
    }

    __atomic_store_n(slot, value, __ATOMIC_RELEASE);

    if (obj && __cabbagelang_gc_is_heap_ptr(value)) {
        __cabbagelang_gc_header_t *oh = __cabbagelang_gc_hdr(obj);
        uint32_t of = __cabbagelang_gc_flags(oh);
        if ((of & __CABBAGELANG_GC_F_OLD) && !(of & __CABBAGELANG_GC_F_REMEMBERED) &&
            !(__cabbagelang_gc_flags(__cabbagelang_gc_hdr(value)) & __CABBAGELANG_GC_F_OLD)) {
            uint32_t prev = atomic_fetch_or_explicit(&oh->flags, __CABBAGELANG_GC_F_REMEMBERED,
                                                     memory_order_relaxed);
            if (!(prev & __CABBAGELANG_GC_F_REMEMBERED)) __cabbagelang_gc_vec_push(&t->remset, oh);
        }
    }
}

static void __cabbagelang_gc_remember(__cabbagelang_gc_header_t *oh)
{
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    uint32_t prev;

    prev = atomic_fetch_or_explicit(&oh->flags, __CABBAGELANG_GC_F_REMEMBERED, memory_order_relaxed);
    if (!(prev & __CABBAGELANG_GC_F_REMEMBERED)) __cabbagelang_gc_vec_push(&t->remset, oh);
}

void __cabbagelang_gc_barrier(void *obj, void *value)
{
    __cabbagelang_gc_header_t *oh, *vh;
    uint32_t of;

    if (!obj || !__cabbagelang_gc_tls) return;

    if (value == NULL || !__cabbagelang_gc_is_heap_ptr(value)) return;
    vh = __cabbagelang_gc_hdr(value);
    if (__cabbagelang_gc_flags(vh) & __CABBAGELANG_GC_F_OLD) return;

    if (!__cabbagelang_gc_live_maybe(obj)) return;
    oh = __cabbagelang_gc_hdr(obj);
    of = __cabbagelang_gc_flags(oh);
    if (!(of & __CABBAGELANG_GC_F_OLD) || (of & __CABBAGELANG_GC_F_REMEMBERED)) return;
    __cabbagelang_gc_remember(oh);
}

void __cabbagelang_gc_barrier_span(void *obj)
{
    __cabbagelang_gc_header_t *oh;
    uint32_t of;

    if (!obj || !__cabbagelang_gc_tls) return;
    if (!__cabbagelang_gc_live_maybe(obj)) return;
    oh = __cabbagelang_gc_hdr(obj);
    of = __cabbagelang_gc_flags(oh);
    if (!(of & __CABBAGELANG_GC_F_OLD) || (of & __CABBAGELANG_GC_F_REMEMBERED)) return;
    __cabbagelang_gc_remember(oh);
}

static size_t __cabbagelang_gc_drain_major(size_t budget)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_visit_ctx_t c = { __CABBAGELANG_GC_MODE_MAJOR, 0 };
    size_t n = 0;

    while (g->mark_stack.len > 0 && n < budget) {
        __cabbagelang_gc_header_t *h = (__cabbagelang_gc_header_t *)g->mark_stack.data[--g->mark_stack.len];
        __cabbagelang_gc_scan_object(h, &c);
        n++;
    }
    return n;
}

static void __cabbagelang_gc_drain_minor(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_visit_ctx_t c = { __CABBAGELANG_GC_MODE_MINOR, 0 };

    while (g->minor_stack.len > 0) {
        __cabbagelang_gc_header_t *h = (__cabbagelang_gc_header_t *)g->minor_stack.data[--g->minor_stack.len];
        __cabbagelang_gc_scan_object(h, &c);
    }
}

__attribute__((unused))
static void __cabbagelang_gc_take_satb_chunks(__cabbagelang_gc_visit_ctx_t *c)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_satb_chunk_t *ch, *nx;
    size_t i;

    pthread_mutex_lock(&g->satb_lock);
    ch = g->satb_chunks;
    g->satb_chunks = NULL;
    pthread_mutex_unlock(&g->satb_lock);
    for (; ch; ch = nx) {
        nx = ch->next;
        for (i = 0; i < ch->len; i++) __cabbagelang_gc_visit_ptr(c, ch->data[i]);
        free(ch->data);
        free(ch);
    }
}

static __cabbagelang_gc_fin_node_t *
__cabbagelang_gc_detach_unmarked(__cabbagelang_gc_fin_node_t **list, uint32_t markbit,
                                 __cabbagelang_gc_fin_node_t *dead)
{
    __cabbagelang_gc_fin_node_t **pp = list, *n;

    while ((n = *pp) != NULL) {
        if (__cabbagelang_gc_flags(n->obj) & markbit) {
            pp = &n->next;
        } else {
            *pp = n->next;
            n->next = dead;
            dead = n;
        }
    }
    return dead;
}

static void __cabbagelang_gc_enqueue_dead(__cabbagelang_gc_fin_node_t *dead)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_fin_node_t *n, *nx;

    for (n = dead; n; n = nx) {
        nx = n->next;
        atomic_fetch_and_explicit(&n->obj->flags, (uint32_t)~__CABBAGELANG_GC_F_FINALIZABLE,
                                  memory_order_relaxed);
        n->next = NULL;
        if (g->q_tail) g->q_tail->next = n; else g->q_head = n;
        g->q_tail = n;
    }
    if (dead) pthread_cond_signal(&g->fin_cv);
}

static void __cabbagelang_gc_sweep_young_list(__cabbagelang_gc_header_t **headp,
                                              __cabbagelang_gc_header_t **promoted,
                                              unsigned promote_age)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_header_t *h = *headp, *keep = NULL, *nx;
    uint64_t freed = 0;

    while (h) {
        uint32_t f = __cabbagelang_gc_flags(h);
        nx = h->next;
        if (f & __CABBAGELANG_GC_F_YMARK) {
            f &= (uint32_t)~__CABBAGELANG_GC_F_YMARK;
            h->age++;
            if (h->age >= promote_age) {
                f |= __CABBAGELANG_GC_F_OLD;
                atomic_store_explicit(&h->flags, f, memory_order_relaxed);
                h->next = *promoted;
                *promoted = h;
            } else {
                atomic_store_explicit(&h->flags, f, memory_order_relaxed);
                h->next = keep;
                keep = h;
            }
        } else {
            __cabbagelang_gc_objset_remove(h);
            free(h);
            freed++;
        }
        h = nx;
    }
    *headp = keep;
    if (freed) atomic_fetch_add_explicit(&g->freed_objects, freed, memory_order_relaxed);
}

static void __cabbagelang_gc_minor_collect_locked(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_visit_ctx_t c = { __CABBAGELANG_GC_MODE_MINOR, 0 };
    __cabbagelang_gc_visit_ctx_t cmaj = { __CABBAGELANG_GC_MODE_MAJOR, 0 };
    __cabbagelang_gc_visit_ctx_t cc = { __CABBAGELANG_GC_MODE_YOUNG_CHECK, 0 };
    __cabbagelang_gc_thread_t *t;
    __cabbagelang_gc_header_t *promoted = NULL, *p, *pn;
    __cabbagelang_gc_fin_node_t *dead, *n, **pp;
    __cabbagelang_gc_vec_t nr = { NULL, 0, 0 };
    size_t i;
    int marking = atomic_load_explicit(&g->marking, memory_order_relaxed);

    for (t = g->threads; t; t = t->next) {
        for (i = 0; i < t->remset.len; i++) __cabbagelang_gc_vec_push(&g->remset, t->remset.data[i]);
        t->remset.len = 0;
    }

    __cabbagelang_gc_scan_roots(&c);
    if (__cabbagelang_gc_scan_all_old)
        for (p = g->old_head; p; p = p->next)
            __cabbagelang_gc_scan_object(p, &c);
    for (i = 0; i < g->remset.len; i++)
        __cabbagelang_gc_scan_object((__cabbagelang_gc_header_t *)g->remset.data[i], &c);

    if (marking) {
        __cabbagelang_gc_satb_chunk_t *ch;
        for (i = 0; i < g->mark_stack.len; i++)
            __cabbagelang_gc_visit_ptr(&c, __cabbagelang_gc_payload((__cabbagelang_gc_header_t *)g->mark_stack.data[i]));
        pthread_mutex_lock(&g->satb_lock);
        for (ch = g->satb_chunks; ch; ch = ch->next)
            for (i = 0; i < ch->len; i++) __cabbagelang_gc_visit_ptr(&c, ch->data[i]);
        pthread_mutex_unlock(&g->satb_lock);
        for (t = g->threads; t; t = t->next)
            for (i = 0; i < t->satb.len; i++) __cabbagelang_gc_visit_ptr(&c, t->satb.data[i]);
    }
    __cabbagelang_gc_drain_minor();

    pthread_mutex_lock(&g->fin_lock);
    dead = __cabbagelang_gc_detach_unmarked(&g->fin_young, __CABBAGELANG_GC_F_YMARK, NULL);
    if (dead) {
        for (n = dead; n; n = n->next) {
            void *pl = __cabbagelang_gc_payload(n->obj);
            __cabbagelang_gc_visit_ptr(&c, pl);
            if (marking) __cabbagelang_gc_visit_ptr(&cmaj, pl);
        }
        __cabbagelang_gc_drain_minor();
        __cabbagelang_gc_enqueue_dead(dead);
    }
    pthread_mutex_unlock(&g->fin_lock);

    {
        unsigned age = g->cfg.promote_age ? g->cfg.promote_age : 1;
        for (t = g->threads; t; t = t->next)
            __cabbagelang_gc_sweep_young_list(&t->young_head, &promoted, age);
        __cabbagelang_gc_sweep_young_list(&g->orphan_young, &promoted, age);
    }

    for (i = 0; i < g->remset.len; i++) {
        __cabbagelang_gc_header_t *o = (__cabbagelang_gc_header_t *)g->remset.data[i];
        cc.found = 0;
        __cabbagelang_gc_scan_object(o, &cc);
        if (cc.found) {
            __cabbagelang_gc_vec_push(&nr, o);
        } else {
            atomic_fetch_and_explicit(&o->flags, (uint32_t)~__CABBAGELANG_GC_F_REMEMBERED,
                                      memory_order_relaxed);
        }
    }
    for (p = promoted; p; p = pn) {
        pn = p->next;
        p->next = g->old_head;
        g->old_head = p;
        atomic_fetch_add_explicit(&g->old_bytes, __cabbagelang_gc_obj_bytes(p), memory_order_relaxed);
        cc.found = 0;
        __cabbagelang_gc_scan_object(p, &cc);
        if (cc.found) {
            atomic_fetch_or_explicit(&p->flags, __CABBAGELANG_GC_F_REMEMBERED, memory_order_relaxed);
            __cabbagelang_gc_vec_push(&nr, p);
        }
    }
    __cabbagelang_gc_vec_release(&g->remset);
    g->remset = nr;

    pthread_mutex_lock(&g->fin_lock);
    pp = &g->fin_young;
    while ((n = *pp) != NULL) {
        if (__cabbagelang_gc_flags(n->obj) & __CABBAGELANG_GC_F_OLD) {
            *pp = n->next;
            n->next = g->fin_old;
            g->fin_old = n;
        } else {
            pp = &n->next;
        }
    }
    pthread_mutex_unlock(&g->fin_lock);

    atomic_store_explicit(&g->young_alloc, 0, memory_order_relaxed);
    for (t = g->threads; t; t = t->next) t->local_bytes = 0;
    atomic_fetch_add_explicit(&g->minor_count, 1, memory_order_relaxed);
}

static void __cabbagelang_gc_major_request(int wait)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    uint64_t target;

    if (wait) __cabbagelang_gc_enter_safe();
    pthread_mutex_lock(&g->cycle_lock);
    target = g->started + 1;
    g->cycle_requested = 1;
    atomic_store_explicit(&g->major_pending, 1, memory_order_relaxed);
    pthread_cond_signal(&g->cycle_cv);
    if (wait)
        while (g->done < target && g->gc_thread_alive) pthread_cond_wait(&g->done_cv, &g->cycle_lock);
    pthread_mutex_unlock(&g->cycle_lock);
    if (wait) __cabbagelang_gc_leave_safe();
}

static void __cabbagelang_gc_major_throttle(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    uint64_t target;

    __cabbagelang_gc_enter_safe();
    pthread_mutex_lock(&g->cycle_lock);
    target = g->cycle_requested ? g->started + 1 : g->started;
    while (g->done < target && g->gc_thread_alive) pthread_cond_wait(&g->done_cv, &g->cycle_lock);
    pthread_mutex_unlock(&g->cycle_lock);
    __cabbagelang_gc_leave_safe();
}

static void __cabbagelang_gc_major_cycle(void)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_visit_ctx_t c = { __CABBAGELANG_GC_MODE_MAJOR, 0 };
    __cabbagelang_gc_thread_t *t;
    __cabbagelang_gc_header_t *h, *kept = NULL, *kept_tail = NULL;
    __cabbagelang_gc_fin_node_t *dead, *n;
    double t0 = 0;
    size_t old_at_start;

    old_at_start = atomic_load_explicit(&g->old_bytes, memory_order_relaxed);
    if (__cabbagelang_gc_trace_on) t0 = __cabbagelang_gc_now_ms();
    pthread_mutex_lock(&g->gc_mutex);
    __cabbagelang_gc_stw_begin();
    __cabbagelang_gc_scan_roots(&c);
    atomic_store_explicit(&g->marking, 1, memory_order_seq_cst);

    __cabbagelang_gc_drain_major((size_t)-1);

    pthread_mutex_lock(&g->fin_lock);
    dead = __cabbagelang_gc_detach_unmarked(&g->fin_old, __CABBAGELANG_GC_F_MARK, NULL);
    dead = __cabbagelang_gc_detach_unmarked(&g->fin_young, __CABBAGELANG_GC_F_MARK, dead);
    if (dead) {
        for (n = dead; n; n = n->next) __cabbagelang_gc_visit_ptr(&c, __cabbagelang_gc_payload(n->obj));
        __cabbagelang_gc_drain_major((size_t)-1);
        __cabbagelang_gc_enqueue_dead(dead);
    }
    pthread_mutex_unlock(&g->fin_lock);

    atomic_store_explicit(&g->marking, 0, memory_order_seq_cst);

    for (t = g->threads; t; t = t->next)
        for (h = t->young_head; h; h = h->next)
            atomic_fetch_and_explicit(&h->flags, (uint32_t)~__CABBAGELANG_GC_F_MARK, memory_order_relaxed);
    for (h = g->orphan_young; h; h = h->next)
        atomic_fetch_and_explicit(&h->flags, (uint32_t)~__CABBAGELANG_GC_F_MARK, memory_order_relaxed);

    g->sweep_head = g->old_head;
    g->old_head = NULL;

    __cabbagelang_gc_stw_end();
    pthread_mutex_unlock(&g->gc_mutex);
    if (__cabbagelang_gc_trace_on)
        fprintf(stderr, "[gc] major mark %7.2f ms   old=%7.1f MiB\n",
                __cabbagelang_gc_now_ms() - t0, (double)old_at_start / (1024.0 * 1024.0));

    for (;;) {
        size_t budget = 2048;
        int finished;
        uint64_t freed = 0;

        pthread_mutex_lock(&g->gc_mutex);
        while (g->sweep_head && budget--) {
            uint32_t f;
            h = g->sweep_head;
            g->sweep_head = h->next;
            f = __cabbagelang_gc_flags(h);
            if (f & (__CABBAGELANG_GC_F_MARK | __CABBAGELANG_GC_F_REMEMBERED)) {
                atomic_fetch_and_explicit(&h->flags, (uint32_t)~__CABBAGELANG_GC_F_MARK,
                                          memory_order_relaxed);
                h->next = kept;
                kept = h;
                if (!kept_tail) kept_tail = h;
            } else {
                atomic_fetch_sub_explicit(&g->old_bytes, __cabbagelang_gc_obj_bytes(h), memory_order_relaxed);
                __cabbagelang_gc_objset_remove(h);
                free(h);
                freed++;
            }
        }
        if (freed) atomic_fetch_add_explicit(&g->freed_objects, freed, memory_order_relaxed);
        finished = (g->sweep_head == NULL);
        if (finished) {
            size_t live, trig;
            if (kept) {
                kept_tail->next = g->old_head;
                g->old_head = kept;
            }
            live = atomic_load_explicit(&g->old_bytes, memory_order_relaxed);
            trig = live / 100 * (g->cfg.old_growth_percent ? g->cfg.old_growth_percent : 200);
            if (trig < g->cfg.old_min_trigger) trig = g->cfg.old_min_trigger;
            atomic_store_explicit(&g->old_trigger, trig, memory_order_relaxed);
            atomic_fetch_add_explicit(&g->major_count, 1, memory_order_relaxed);
        }
        pthread_mutex_unlock(&g->gc_mutex);
        if (finished) break;
        sched_yield();
    }
}

static void *__cabbagelang_gc_thread_main(void *unused)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    (void)unused;

    for (;;) {
        pthread_mutex_lock(&g->cycle_lock);
        while (!g->cycle_requested && !g->gc_shutdown) pthread_cond_wait(&g->cycle_cv, &g->cycle_lock);
        if (g->gc_shutdown) {
            g->gc_thread_alive = 0;
            pthread_cond_broadcast(&g->done_cv);
            pthread_mutex_unlock(&g->cycle_lock);
            break;
        }
        g->cycle_requested = 0;
        g->started++;
        pthread_mutex_unlock(&g->cycle_lock);

        __cabbagelang_gc_major_cycle();

        pthread_mutex_lock(&g->cycle_lock);
        g->done++;
        atomic_store_explicit(&g->major_pending, g->cycle_requested, memory_order_relaxed);
        pthread_cond_broadcast(&g->done_cv);
        pthread_mutex_unlock(&g->cycle_lock);
    }
    return NULL;
}

static void __cabbagelang_gc_run_finalizer_node(__cabbagelang_gc_fin_node_t *n)
{
    __cabbagelang_gc_header_t *h = n->obj;
    __cabbagelang_finalizer_fn fn = h->type->finalizer;

    if (fn) fn(__cabbagelang_gc_payload(h));
    atomic_fetch_add_explicit(&__cabbagelang_gc_g.finalized, 1, memory_order_relaxed);
}

static void *__cabbagelang_gc_fin_thread_main(void *unused)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    (void)unused;

    __cabbagelang_gc_register_thread();
    for (;;) {
        __cabbagelang_gc_fin_node_t *n;

        __cabbagelang_gc_enter_safe();
        pthread_mutex_lock(&g->fin_lock);
        while (!g->q_head && !g->fin_shutdown) pthread_cond_wait(&g->fin_cv, &g->fin_lock);
        n = g->q_head;
        if (!n) {
            pthread_mutex_unlock(&g->fin_lock);
            __cabbagelang_gc_leave_safe();
            break;
        }
        g->q_head = n->next;
        if (!g->q_head) g->q_tail = NULL;
        g->fin_running = n;
        pthread_mutex_unlock(&g->fin_lock);
        __cabbagelang_gc_leave_safe();

        __cabbagelang_gc_run_finalizer_node(n);

        pthread_mutex_lock(&g->fin_lock);
        g->fin_running = NULL;
        pthread_mutex_unlock(&g->fin_lock);
        free(n);
    }
    __cabbagelang_gc_unregister_thread();
    return NULL;
}

static void __cabbagelang_gc_minor_collect_sync(int force)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;

    __cabbagelang_gc_enter_safe();
    pthread_mutex_lock(&g->gc_mutex);
    if (force || atomic_load_explicit(&g->young_alloc, memory_order_relaxed) >= g->cfg.young_threshold) {
        double t0 = 0;
        size_t young = atomic_load_explicit(&g->young_alloc, memory_order_relaxed);
        if (__cabbagelang_gc_trace_on) t0 = __cabbagelang_gc_now_ms();
        __cabbagelang_gc_stw_begin();
        __cabbagelang_gc_minor_collect_locked();
        __cabbagelang_gc_stw_end();
        if (__cabbagelang_gc_trace_on)
            fprintf(stderr, "[gc] minor %7.2f ms   old=%7.1f MiB  young=%6.1f MiB  dirty=%zu\n",
                    __cabbagelang_gc_now_ms() - t0,
                    (double)atomic_load_explicit(&g->old_bytes, memory_order_relaxed) / (1024.0 * 1024.0),
                    (double)young / (1024.0 * 1024.0),
                    g->remset.len);
    }
    pthread_mutex_unlock(&g->gc_mutex);
    __cabbagelang_gc_leave_safe();
}

void *__cabbagelang_gc_alloc(const __cabbagelang_type_t *type, size_t size)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t = __cabbagelang_gc_tls;
    __cabbagelang_gc_header_t *h;
    __cabbagelang_gc_fin_node_t *node = NULL;
    size_t total, ob, trig;
    uint32_t flags;

    if (!t) __cabbagelang_gc_fatal("alloc on unregistered thread");
    if (!type) type = &__cabbagelang_type_raw;
    if (size == 0) size = type->size;
    if (size > SIZE_MAX - sizeof(__cabbagelang_gc_header_t)) return NULL;
    total = sizeof(__cabbagelang_gc_header_t) + size;

    if (atomic_load_explicit(&g->stw, memory_order_relaxed)) __cabbagelang_gc_park();
    if (atomic_load_explicit(&g->young_alloc, memory_order_relaxed) >= g->cfg.young_threshold)
        __cabbagelang_gc_minor_collect_sync(0);

    ob = atomic_load_explicit(&g->old_bytes, memory_order_relaxed);
    trig = atomic_load_explicit(&g->old_trigger, memory_order_relaxed);
    if (ob > trig) {
        if (!atomic_load_explicit(&g->major_pending, memory_order_relaxed)) __cabbagelang_gc_major_request(0);
        if (ob > trig + trig / 2) __cabbagelang_gc_major_throttle();
    }

    h = (__cabbagelang_gc_header_t *)calloc(1, total);
    if (!h) {
        __cabbagelang_gc_minor_collect_sync(1);
        h = (__cabbagelang_gc_header_t *)calloc(1, total);
        if (!h) {
            __cabbagelang_gc_major_request(1);
            h = (__cabbagelang_gc_header_t *)calloc(1, total);
            if (!h) return NULL;
        }
    }

    flags = atomic_load_explicit(&g->marking, memory_order_relaxed) ? __CABBAGELANG_GC_F_MARK : 0u;
    if (type->finalizer) {
        node = (__cabbagelang_gc_fin_node_t *)malloc(sizeof *node);
        if (!node) { __cabbagelang_gc_objset_remove(h); free(h); return NULL; }
        flags |= __CABBAGELANG_GC_F_FINALIZABLE;
    }
    h->type = type;
    h->size = size;
    atomic_store_explicit(&h->flags, flags, memory_order_relaxed);

    if (node) {
        node->obj = h;
        pthread_mutex_lock(&g->fin_lock);
        node->next = g->fin_young;
        g->fin_young = node;
        pthread_mutex_unlock(&g->fin_lock);
    }

    h->next = t->young_head;
    t->young_head = h;

    if (!__cabbagelang_gc_objset_add(h)) __cabbagelang_gc_fatal("out of memory (object table)");

    __cabbagelang_gc_live_mark(__cabbagelang_gc_payload(h));

    t->local_bytes += total;
    if (t->local_bytes >= __CABBAGELANG_GC_LOCAL_FLUSH_BYTES) {
        atomic_fetch_add_explicit(&g->young_alloc, t->local_bytes, memory_order_relaxed);
        t->local_bytes = 0;
    }
    atomic_store_explicit(&t->allocated, atomic_load_explicit(&t->allocated, memory_order_relaxed) + 1,
                          memory_order_relaxed);
    return __cabbagelang_gc_payload(h);
}

void *__cabbagelang_gc_new_raw(size_t size)
{
    return __cabbagelang_gc_alloc(&__cabbagelang_type_raw, size);
}

void *__cabbagelang_gc_new_array(size_t count)
{
    if (count > SIZE_MAX / sizeof(void *)) return NULL;
    return __cabbagelang_gc_alloc(&__cabbagelang_type_ptr_array, count * sizeof(void *));
}

void __cabbagelang_gc_collect(int full)
{
    if (!__cabbagelang_gc_g.initialized || !__cabbagelang_gc_tls) return;
    __cabbagelang_gc_minor_collect_sync(1);
    if (full) {
        __cabbagelang_gc_major_request(1);
        __cabbagelang_gc_minor_collect_sync(1);
    }
}

void __cabbagelang_gc_get_stats(__cabbagelang_gc_stats_t *out)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_thread_t *t;
    __cabbagelang_gc_fin_node_t *n;
    uint64_t alloc;

    memset(out, 0, sizeof *out);
    pthread_mutex_lock(&g->sync_lock);
    alloc = atomic_load_explicit(&g->retired_allocated, memory_order_relaxed);
    for (t = g->threads; t; t = t->next) alloc += atomic_load_explicit(&t->allocated, memory_order_relaxed);
    pthread_mutex_unlock(&g->sync_lock);
    out->objects_allocated = alloc;
    out->minor_collections = atomic_load_explicit(&g->minor_count, memory_order_relaxed);
    out->major_collections = atomic_load_explicit(&g->major_count, memory_order_relaxed);
    out->objects_freed = atomic_load_explicit(&g->freed_objects, memory_order_relaxed);
    out->finalizers_run = atomic_load_explicit(&g->finalized, memory_order_relaxed);
    out->old_bytes = atomic_load_explicit(&g->old_bytes, memory_order_relaxed);
    out->young_bytes_since_gc = atomic_load_explicit(&g->young_alloc, memory_order_relaxed);
    pthread_mutex_lock(&g->fin_lock);
    for (n = g->q_head; n; n = n->next) out->pending_finalizers++;
    pthread_mutex_unlock(&g->fin_lock);
}

int __cabbagelang_gc_init(const __cabbagelang_gc_config_t *cfg)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;

    if (g->initialized) return 0;
    memset(g, 0, sizeof *g);

    g->cfg.young_threshold = (size_t)4 << 20;
    g->cfg.old_min_trigger = (size_t)16 << 20;
    g->cfg.old_growth_percent = 200;
    g->cfg.promote_age = 2;
    if (cfg) {
        if (cfg->young_threshold) g->cfg.young_threshold = cfg->young_threshold;
        if (cfg->old_min_trigger) g->cfg.old_min_trigger = cfg->old_min_trigger;
        if (cfg->old_growth_percent >= 110) g->cfg.old_growth_percent = cfg->old_growth_percent;
        if (cfg->promote_age) g->cfg.promote_age = cfg->promote_age;
    }
    atomic_store(&g->old_trigger, g->cfg.old_min_trigger);

    {
        const char *trace = getenv("CABBAGELANG_GC_TRACE");
        __cabbagelang_gc_trace_on = trace && trace[0] && trace[0] != '0';
    }
    {
        const char *mode = getenv("CABBAGELANG_GC_BARRIER");
        __cabbagelang_gc_scan_all_old = mode && strcmp(mode, "conservative") == 0;
    }

    pthread_mutex_init(&g->sync_lock, NULL);
    pthread_cond_init(&g->resume_cv, NULL);
    pthread_cond_init(&g->stopped_cv, NULL);
    pthread_mutex_init(&g->gc_mutex, NULL);
    pthread_mutex_init(&g->satb_lock, NULL);
    pthread_mutex_init(&g->roots_lock, NULL);
    pthread_mutex_init(&g->objset_lock, NULL);
    pthread_mutex_init(&g->fin_lock, NULL);
    pthread_cond_init(&g->fin_cv, NULL);
    pthread_mutex_init(&g->cycle_lock, NULL);
    pthread_cond_init(&g->cycle_cv, NULL);
    pthread_cond_init(&g->done_cv, NULL);
    g->initialized = 1;

    if (__cabbagelang_gc_register_thread() != 0) return -1;

    g->gc_thread_alive = 1;
    if (pthread_create(&g->gc_thread, NULL, __cabbagelang_gc_thread_main, NULL) != 0) return -1;
    if (pthread_create(&g->fin_thread, NULL, __cabbagelang_gc_fin_thread_main, NULL) != 0) return -1;
    return 0;
}

static void __cabbagelang_gc_free_list(__cabbagelang_gc_header_t *h)
{
    while (h) {
        __cabbagelang_gc_header_t *nx = h->next;
        __cabbagelang_gc_objset_remove(h);
        free(h);
        h = nx;
    }
}

void __cabbagelang_gc_shutdown(int run_pending_finalizers)
{
    __cabbagelang_gc_state_t *g = &__cabbagelang_gc_g;
    __cabbagelang_gc_satb_chunk_t *ch, *cn;

    if (!g->initialized) return;

    pthread_mutex_lock(&g->cycle_lock);
    g->gc_shutdown = 1;
    pthread_cond_signal(&g->cycle_cv);
    pthread_mutex_unlock(&g->cycle_lock);
    __cabbagelang_gc_enter_safe();
    pthread_join(g->gc_thread, NULL);
    __cabbagelang_gc_leave_safe();

    pthread_mutex_lock(&g->fin_lock);
    g->fin_shutdown = 1;
    pthread_cond_broadcast(&g->fin_cv);
    pthread_mutex_unlock(&g->fin_lock);
    __cabbagelang_gc_enter_safe();
    pthread_join(g->fin_thread, NULL);
    __cabbagelang_gc_leave_safe();

    for (;;) {
        __cabbagelang_gc_fin_node_t *n;
        pthread_mutex_lock(&g->fin_lock);
        n = g->q_head;
        if (n) {
            g->q_head = n->next;
            if (!g->q_head) g->q_tail = NULL;
        } else if ((n = g->fin_young) != NULL) {
            g->fin_young = n->next;
        } else if ((n = g->fin_old) != NULL) {
            g->fin_old = n->next;
        }
        if (!n) { pthread_mutex_unlock(&g->fin_lock); break; }
        atomic_fetch_and_explicit(&n->obj->flags, (uint32_t)~__CABBAGELANG_GC_F_FINALIZABLE,
                                  memory_order_relaxed);
        g->fin_running = n;
        pthread_mutex_unlock(&g->fin_lock);

        if (run_pending_finalizers) __cabbagelang_gc_run_finalizer_node(n);

        pthread_mutex_lock(&g->fin_lock);
        g->fin_running = NULL;
        pthread_mutex_unlock(&g->fin_lock);
        free(n);
    }

    __cabbagelang_gc_unregister_thread();
    __cabbagelang_gc_free_list(g->orphan_young);
    __cabbagelang_gc_free_list(g->old_head);
    __cabbagelang_gc_free_list(g->sweep_head);
    for (ch = g->satb_chunks; ch; ch = cn) {
        cn = ch->next;
        free(ch->data);
        free(ch);
    }
    __cabbagelang_gc_vec_release(&g->mark_stack);
    __cabbagelang_gc_vec_release(&g->minor_stack);
    __cabbagelang_gc_vec_release(&g->remset);
    __cabbagelang_gc_vec_release(&g->global_roots);

    pthread_mutex_destroy(&g->sync_lock);
    pthread_cond_destroy(&g->resume_cv);
    pthread_cond_destroy(&g->stopped_cv);
    pthread_mutex_destroy(&g->gc_mutex);
    pthread_mutex_destroy(&g->satb_lock);
    pthread_mutex_destroy(&g->roots_lock);
    pthread_mutex_destroy(&g->fin_lock);
    pthread_cond_destroy(&g->fin_cv);
    pthread_mutex_destroy(&g->cycle_lock);
    pthread_cond_destroy(&g->cycle_cv);
    pthread_cond_destroy(&g->done_cv);
    g->initialized = 0;
}

#ifdef __CABBAGELANG_GC_SELFTEST

#include <unistd.h>

#define __CABBAGELANG_SELFTEST_MAGIC 0xC0FFEE1234567ULL

typedef struct __cabbagelang_selftest_node {
    struct __cabbagelang_selftest_node *next;
    struct __cabbagelang_selftest_node *other;
    uint64_t magic;
    uint64_t id;
} __cabbagelang_selftest_node_t;

typedef struct __cabbagelang_selftest_args {
    int id;
    size_t iters;
} __cabbagelang_selftest_args_t;

static void *__cabbagelang_selftest_shared;
static size_t __cabbagelang_selftest_shared_len = 4096;
static _Atomic uint64_t __cabbagelang_selftest_fin_created;
static _Atomic uint64_t __cabbagelang_selftest_fin_ran;

static void __cabbagelang_selftest_trace(void *obj, size_t size, __cabbagelang_visit_fn visit, void *ctx)
{
    __cabbagelang_selftest_node_t *n = (__cabbagelang_selftest_node_t *)obj;
    (void)size;
    visit(__cabbagelang_gc_read_field((void **)&n->next), ctx);
    visit(__cabbagelang_gc_read_field((void **)&n->other), ctx);
}

static void __cabbagelang_selftest_finalize(void *obj)
{
    __cabbagelang_selftest_node_t *n = (__cabbagelang_selftest_node_t *)obj;
    if (n->magic != __CABBAGELANG_SELFTEST_MAGIC) {
        fprintf(stderr, "selftest: finalizer saw corrupted object!\n");
        abort();
    }
    atomic_fetch_add(&__cabbagelang_selftest_fin_ran, 1);
}

static const __cabbagelang_type_t __cabbagelang_selftest_node_type =
    { "node", sizeof(__cabbagelang_selftest_node_t), __CABBAGELANG_KIND_CUSTOM, NULL, 0,
      __cabbagelang_selftest_trace, NULL };
static const __cabbagelang_type_t __cabbagelang_selftest_fin_type =
    { "fin_node", sizeof(__cabbagelang_selftest_node_t), __CABBAGELANG_KIND_CUSTOM, NULL, 0,
      __cabbagelang_selftest_trace, __cabbagelang_selftest_finalize };

static __cabbagelang_selftest_node_t *__cabbagelang_selftest_new(const __cabbagelang_type_t *ty, uint64_t id)
{
    __cabbagelang_selftest_node_t *n = (__cabbagelang_selftest_node_t *)__cabbagelang_gc_alloc(ty, 0);
    if (!n) { fprintf(stderr, "selftest: out of memory\n"); abort(); }
    n->magic = __CABBAGELANG_SELFTEST_MAGIC;
    n->id = id;
    return n;
}

static void __cabbagelang_selftest_check_chain(__cabbagelang_selftest_node_t *n, int use_other, size_t limit)
{
    size_t k = 0;
    while (n && k++ < limit) {
        if (n->magic != __CABBAGELANG_SELFTEST_MAGIC) {
            fprintf(stderr, "selftest: heap corruption detected (use after free)!\n");
            abort();
        }
        n = use_other ? n->other : n->next;
    }
}

static void *__cabbagelang_selftest_worker(void *p)
{
    __cabbagelang_selftest_args_t *a = (__cabbagelang_selftest_args_t *)p;
    __cabbagelang_selftest_node_t *keep = NULL, *tmp = NULL, *n;
    uint64_t rng = (uint64_t)a->id * 7919u + 12345u;
    size_t depth = __cabbagelang_gc_root_depth(), i, j;

    __cabbagelang_gc_push_root((void **)&keep);
    __cabbagelang_gc_push_root((void **)&tmp);

    for (i = 0; i < a->iters; i++) {
        tmp = __cabbagelang_selftest_new(&__cabbagelang_selftest_node_type, i);
        for (j = 0; j < 8; j++) {
            n = __cabbagelang_selftest_new(&__cabbagelang_selftest_node_type, i * 8 + j);
            __cabbagelang_gc_write_field(n, (void **)&n->next, tmp);
            tmp = n;
        }
        if (i % 8 == 0) {
            __cabbagelang_gc_write_field(tmp, (void **)&tmp->other, keep);
            keep = tmp;
        }
        if (i % 2000 == 1999) keep = NULL;

        rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
        {
            size_t idx = (size_t)(rng >> 33) % __cabbagelang_selftest_shared_len;
            void **slot = (void **)__cabbagelang_selftest_shared + idx;
            __cabbagelang_gc_write_field(__cabbagelang_selftest_shared, slot, tmp);
        }
        if (i % 50 == 0) {
            __cabbagelang_selftest_new(&__cabbagelang_selftest_fin_type, i);
            atomic_fetch_add(&__cabbagelang_selftest_fin_created, 1);
        }
        if (i % 4096 == 0) {
            __cabbagelang_selftest_check_chain(keep, 1, (size_t)-1);
            __cabbagelang_selftest_check_chain(tmp, 0, 16);
        }
        __cabbagelang_gc_safepoint();
    }
    __cabbagelang_selftest_check_chain(keep, 1, (size_t)-1);
    __cabbagelang_gc_set_root_depth(depth);
    return NULL;
}

int main(void)
{
    __cabbagelang_gc_config_t cfg;
    __cabbagelang_gc_stats_t st;
    const int nthreads = 6;
    __cabbagelang_selftest_args_t *args;
    pthread_t *ths;
    size_t i;
    int k;

    memset(&cfg, 0, sizeof cfg);
    cfg.young_threshold = (size_t)512 << 10;
    cfg.old_min_trigger = (size_t)2 << 20;
    if (__cabbagelang_gc_init(&cfg) != 0) { fprintf(stderr, "init failed\n"); return 1; }

    __cabbagelang_gc_add_global_root(&__cabbagelang_selftest_shared);
    __cabbagelang_selftest_shared = __cabbagelang_gc_new_array(__cabbagelang_selftest_shared_len);

    args = (__cabbagelang_selftest_args_t *)calloc((size_t)nthreads, sizeof *args);
    ths = (pthread_t *)calloc((size_t)nthreads, sizeof *ths);
    for (k = 0; k < nthreads; k++) {
        args[k].id = k;
        args[k].iters = 60000;
        __cabbagelang_gc_thread_create(&ths[k], __cabbagelang_selftest_worker, &args[k]);
    }
    for (k = 0; k < nthreads; k++) __cabbagelang_gc_thread_join(ths[k], NULL);

    for (i = 0; i < __cabbagelang_selftest_shared_len; i++) {
        void **slot = (void **)__cabbagelang_selftest_shared + i;
        __cabbagelang_selftest_check_chain((__cabbagelang_selftest_node_t *)__cabbagelang_gc_read_field(slot), 0, 16);
    }

    __cabbagelang_gc_collect(1);
    usleep(200 * 1000);
    __cabbagelang_gc_get_stats(&st);
    printf("minor=%llu major=%llu alloc=%llu freed=%llu finalizers_run=%llu old_bytes=%zu pending_fin=%zu\n",
           (unsigned long long)st.minor_collections, (unsigned long long)st.major_collections,
           (unsigned long long)st.objects_allocated, (unsigned long long)st.objects_freed,
           (unsigned long long)st.finalizers_run, st.old_bytes, st.pending_finalizers);

    __cabbagelang_gc_shutdown(1);
    free(args);
    free(ths);

    if (atomic_load(&__cabbagelang_selftest_fin_ran) != atomic_load(&__cabbagelang_selftest_fin_created)) {
        fprintf(stderr, "FAIL: finalizers ran=%llu created=%llu\n",
                (unsigned long long)atomic_load(&__cabbagelang_selftest_fin_ran),
                (unsigned long long)atomic_load(&__cabbagelang_selftest_fin_created));
        return 1;
    }
    if (st.minor_collections == 0 || st.major_collections == 0) { fprintf(stderr, "FAIL: no collections\n"); return 1; }
    printf("OK: all finalizers ran exactly once (%llu), no corruption\n",
           (unsigned long long)atomic_load(&__cabbagelang_selftest_fin_ran));
    return 0;
}
#endif
