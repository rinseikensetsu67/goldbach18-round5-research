#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>

#define NSTATES 18
#define ENTRY   15
#define STOP    2
#define EMPTY   -2
#define HALT    -1
#define ENC(w, r, q) (((q) << 2) | ((r) << 1) | (w))

typedef struct {
    int kind;
    int p, q, tp, tq, max_steps;
} TestCase;

static TestCase tests[] = {
    {0, 1, 2, 0, 3, 60},
    {0, 1, 3, 0, 4, 60},
    {1, 4, 2, 3, 3, 350},
    {1, 2, 4, 1, 5, 450},
    {1, 4, 3, 3, 4, 500},
    {1, 3, 4, 2, 5, 600},
    {1, 2, 2, 4, 2, 450},
    {1, 3, 2, 5, 2, 550},
    {1, 2, 3, 5, 2, 550},
    {1, 3, 5, 8, 2, 1000},
    {1, 6, 2, 5, 3, 800},
    {1, 5, 4, 4, 5, 1000},
    {1, 9, 2, 8, 3, 1800},
    {1, 5, 7, 12, 2, 2200},
};
#define NTESTS (int)(sizeof(tests)/sizeof(tests[0]))

static const int ALLOWED[11] = {14, 16, 17, 15, 10, 9, 4, 3, 8, 0, 2};
#define NALLOWED 11

#define TAPE_SZ 256
#define ORIGIN  80

typedef struct {
    int tbl[36];
    uint8_t tape[TAPE_SZ];
    long long nodes;
    long long max_nodes;
    int comp_hits;
    int full_hits;
    int capped;
} Worker;

static inline void init_pair(uint8_t *tape, int p, int q) {
    memset(tape, 0, TAPE_SZ);
    for (int i = 0; i <= p; i++) tape[ORIGIN + i] = 1;
    for (int i = p + 2; i <= p + q + 2; i++) tape[ORIGIN + i] = 1;
}

static inline int check_pair(const uint8_t *tape, int pos, int tp, int tq) {
    int lo = pos, hi = pos + tp + tq + 2;
    if (lo < 2 || hi >= TAPE_SZ - 2) return 0;
    for (int i = 0; i < lo; i++) if (tape[i]) return 0;
    for (int i = lo; i <= pos + tp; i++) if (!tape[i]) return 0;
    if (tape[pos + tp + 1]) return 0;
    for (int i = pos + tp + 2; i <= hi; i++) if (!tape[i]) return 0;
    for (int i = hi + 1; i < TAPE_SZ; i++) if (tape[i]) return 0;
    return 1;
}

static inline int check_output(const uint8_t *tape, int pos, int n) {
    if (pos < 2 || pos + n >= TAPE_SZ - 2) return 0;
    for (int i = 0; i < pos - 1; i++) if (tape[i]) return 0;
    if (!tape[pos - 1]) return 0;
    if (tape[pos]) return 0;
    for (int i = pos + 1; i <= pos + n; i++) if (!tape[i]) return 0;
    for (int i = pos + n + 1; i < TAPE_SZ; i++) if (tape[i]) return 0;
    return 1;
}

static int run_test(Worker *w, int ti) {
    TestCase tc = tests[ti];
    init_pair(w->tape, tc.p, tc.q);
    int st = ENTRY, pos = ORIGIN;
    for (int step = 1; step <= tc.max_steps; step++) {
        int b = w->tape[pos];
        int tr = w->tbl[2 * st + b];
        if (tr == EMPTY) return -(2 * st + b + 1);
        if (tr == HALT) {
            if (tc.kind == 0 && st == STOP && check_output(w->tape, pos, tc.tq)) return 1;
            return 0;
        }
        w->tape[pos] = tr & 1;
        pos += (tr & 2) ? 1 : -1;
        st = tr >> 2;
        if (pos < 4 || pos >= TAPE_SZ - 4) return 0;
        if (tc.kind == 1 && st == ENTRY && check_pair(w->tape, pos, tc.tp, tc.tq)) return 1;
    }
    return 0;
}

static int check_blank(Worker *w) {
    for (int init_st = 0; init_st < NSTATES; init_st++) {
        memset(w->tape, 0, TAPE_SZ);
        int st = init_st, pos = ORIGIN;
        for (int step = 1; step <= 2000; step++) {
            int b = w->tape[pos];
            int tr = w->tbl[2 * st + b];
            if (tr < 0) break;
            w->tape[pos] = tr & 1;
            pos += (tr & 2) ? 1 : -1;
            st = tr >> 2;
            if (pos < 4 || pos >= TAPE_SZ - 4) break;
            if (st == ENTRY && check_pair(w->tape, pos, 2, 2)) return init_st;
        }
    }
    return -1;
}

static inline int anon_idx(int s) {
    if (s == 14) return 0;
    if (s == 16) return 1;
    if (s == 17) return 2;
    return -1;
}

static pthread_mutex_t print_mtx = PTHREAD_MUTEX_INITIALIZER;
static volatile int global_found = 0;

static void print_outer(const int *tbl, const char *tag, int extra) {
    printf("\n=== %s (extra=%d) ===\n", tag, extra);
    int out_st[] = {2, 3, 4, 9, 10, 14, 15, 16, 17};
    for (int i = 0; i < 9; i++) {
        int s = out_st[i];
        printf("%2d: ", s);
        for (int b = 0; b < 2; b++) {
            int tr = tbl[2*s + b];
            if (tr == EMPTY) printf("???  ");
            else if (tr == HALT) printf("---  ");
            else printf("%d%c%-2d ", tr & 1, (tr & 2) ? 'R' : 'L', tr >> 2);
        }
        printf("\n");
    }
    fflush(stdout);
}

static void dfs(Worker *w, int ti, int used_anon) {
    if (w->nodes >= w->max_nodes || global_found >= 10) { w->capped = 1; return; }
    w->nodes++;
    while (ti < NTESTS) {
        if (ti == 6) w->comp_hits++;
        int r = run_test(w, ti);
        if (r == 0) return;
        if (r == 1) { ti++; continue; }
        int cell = -(r + 1);
        for (int oi = 0; oi < NALLOWED; oi++) {
            int ns = ALLOWED[oi];
            int ai = anon_idx(ns);
            if (ai > used_anon) continue;
            int next_used = (ai == used_anon && used_anon < 3) ? used_anon + 1 : used_anon;
            for (int d = 0; d < 2; d++) {
                for (int wb = 0; wb < 2; wb++) {
                    w->tbl[cell] = ENC(wb, d, ns);
                    dfs(w, ti, next_used);
                    if (w->nodes >= w->max_nodes || global_found >= 10) { w->tbl[cell] = EMPTY; return; }
                }
            }
        }
        w->tbl[cell] = EMPTY;
        return;
    }
    int binit = check_blank(w);
    pthread_mutex_lock(&print_mtx);
    w->full_hits++;
    global_found++;
    print_outer(w->tbl, "!!! FULL 18-STATE HIT (NO14-DEEP) !!!", binit);
    pthread_mutex_unlock(&print_mtx);
}

static void init_base_tbl(int *tbl) {
    for (int i = 0; i < 36; i++) tbl[i] = EMPTY;
    tbl[0]  = ENC(1, 0, 10); tbl[1]  = ENC(1, 0, 0);
    tbl[2]  = ENC(0, 1, 12); tbl[3]  = ENC(0, 0, 1);
    tbl[10] = ENC(1, 1, 12); tbl[11] = ENC(0, 0, 5);
    tbl[12] = ENC(1, 1, 6);  tbl[13] = ENC(0, 1, 7);
    tbl[14] = ENC(1, 1, 8);  tbl[15] = ENC(1, 1, 7);
    tbl[16] = ENC(0, 0, 0);  tbl[17] = ENC(0, 0, 11);
    tbl[22] = ENC(1, 0, 5);  tbl[23] = ENC(1, 0, 11);
    tbl[24] = ENC(0, 1, 6);  tbl[25] = ENC(1, 0, 1);
    tbl[26] = ENC(0, 0, 1);  tbl[27] = ENC(0, 0, 13);
    tbl[4]  = HALT;          tbl[5]  = ENC(1, 1, 3);
    tbl[7]  = ENC(0, 0, 4);
    tbl[9]  = ENC(1, 0, 13);
    tbl[18] = ENC(1, 0, 15); tbl[19] = ENC(1, 1, 2);
    tbl[21] = ENC(1, 1, 9);
    tbl[31] = ENC(0, 0, 10);
}

// Split (10,0) = 1R14 (cell 20) and (14,0) (cell 28) at depth 2!
// Also check which root job was capped by running all 4 choices of (10,0)->*14!
typedef struct { int tr20, tr28, ua; } Job;
static Job jobs[256];
static int njobs = 0, next_job = 0;
static pthread_mutex_t job_mtx = PTHREAD_MUTEX_INITIALIZER;
static long long total_nodes = 0;
static int total_comp_hits = 0, total_capped = 0;

static void *worker_fn(void *arg) {
    (void)arg;
    Worker *w = (Worker *)malloc(sizeof(Worker));
    while (1) {
        pthread_mutex_lock(&job_mtx);
        int ji = next_job++;
        pthread_mutex_unlock(&job_mtx);
        if (ji >= njobs || global_found >= 10) break;
        init_base_tbl(w->tbl);
        w->tbl[20] = jobs[ji].tr20;
        w->tbl[28] = jobs[ji].tr28;
        w->nodes = 0;
        w->max_nodes = 10000000LL;
        w->comp_hits = 0;
        w->full_hits = 0;
        w->capped = 0;
        dfs(w, 0, jobs[ji].ua);
        pthread_mutex_lock(&job_mtx);
        total_nodes += w->nodes;
        total_comp_hits += w->comp_hits;
        total_capped += w->capped;
        pthread_mutex_unlock(&job_mtx);
    }
    free(w);
    return NULL;
}

int main(void) {
    // All 4 choices of (10,0)->*14 crossed with all 40 choices of (14,0)
    for (int d0 = 0; d0 < 2; d0++) {
        for (int w0 = 0; w0 < 2; w0++) {
            int tr20 = ENC(w0, d0, 14);
            for (int oi = 0; oi < NALLOWED; oi++) {
                int ns = ALLOWED[oi];
                int ai = anon_idx(ns);
                if (ai > 1) continue;
                int ua = (ai == 1) ? 2 : 1;
                for (int d = 0; d < 2; d++)
                    for (int wb = 0; wb < 2; wb++)
                        jobs[njobs++] = (Job){tr20, ENC(wb, d, ns), ua};
            }
        }
    }
    printf("Launching 16 threads across %d depth-2 jobs for (10,0)->*14...\n", njobs);
    fflush(stdout);
    pthread_t th[16];
    for (int i = 0; i < 16; i++) pthread_create(&th[i], NULL, worker_fn, NULL);
    for (int i = 0; i < 16; i++) pthread_join(th[i], NULL);
    printf("\nDONE! total_nodes=%lld, comp_hits=%d, capped=%d/%d, full_hits=%d\n",
           total_nodes, total_comp_hits, total_capped, njobs, global_found);
    return 0;
}