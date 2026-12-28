#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>

#define NSTATES 18
#define EMPTY -2
#define HALT  -1
#define ENC(w, r, q) (((q) << 2) | ((r) << 1) | (w))

typedef struct {
    int p, q, tp, tq, max_steps;
} TestCase;

static TestCase tests[] = {
    {4, 2, 3, 3, 250},
    {2, 4, 1, 5, 350},
    {4, 3, 3, 4, 400},
    {3, 4, 2, 5, 500},
    {6, 2, 5, 3, 600},
    {2, 2, 4, 2, 350},
    {3, 2, 5, 2, 450},
    {2, 3, 5, 2, 450},
    {3, 5, 8, 2, 800},
    {5, 4, 4, 5, 900},
    {9, 2, 8, 3, 1500},
    {5, 7, 12, 2, 2000},
    {4, 6, 3, 7, 1000},
};
#define NTESTS (int)(sizeof(tests)/sizeof(tests[0]))

// Allowed target states from outer cells: outer {15,16,17,14,10,9,4,3,2} + Core9 entries {8,0,13}
static const int ALLOWED[12] = {16, 17, 15, 14, 10, 9, 4, 3, 8, 0, 2, 13};
#define NALLOWED 12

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

static int run_test(Worker *w, int ti) {
    int p = tests[ti].p, q = tests[ti].q;
    int tp = tests[ti].tp, tq = tests[ti].tq;
    int maxs = tests[ti].max_steps;
    init_pair(w->tape, p, q);
    int st = 14, pos = ORIGIN;
    for (int step = 1; step <= maxs; step++) {
        int b = w->tape[pos];
        int tr = w->tbl[2 * st + b];
        if (tr == EMPTY) return -(2 * st + b + 1);
        if (tr == HALT) return 0;
        w->tape[pos] = tr & 1;
        pos += (tr & 2) ? 1 : -1;
        st = tr >> 2;
        if (pos < 4 || pos >= TAPE_SZ - 4) return 0;
        if (st == 14 && check_pair(w->tape, pos, tp, tq)) return 1;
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
            if (st == 14 && check_pair(w->tape, pos, 2, 2)) return init_st;
        }
    }
    return -1;
}

static pthread_mutex_t print_mtx = PTHREAD_MUTEX_INITIALIZER;
static volatile int global_found = 0;
static volatile int comp_printed = 0;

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
        if (ti == 5) {
            w->comp_hits++;
            if (comp_printed < 5) {
                pthread_mutex_lock(&print_mtx);
                if (comp_printed < 5) {
                    comp_printed++;
                    int nfree = 0;
                    for (int i = 0; i < 36; i++) if (w->tbl[i] == EMPTY) nfree++;
                    print_outer(w->tbl, "COMP_HIT", nfree);
                }
                pthread_mutex_unlock(&print_mtx);
            }
        }
        int r = run_test(w, ti);
        if (r == 0) return;
        if (r == 1) { ti++; continue; }
        int cell = -(r + 1);
        int max_ns = 15 + used_anon;
        if (max_ns > 17) max_ns = 17;
        for (int oi = 0; oi < NALLOWED; oi++) {
            int ns = ALLOWED[oi];
            if (ns >= 15 && ns > max_ns) continue;
            int next_used = used_anon;
            if (ns == 15 + used_anon && used_anon < 3) next_used = used_anon + 1;
            for (int d = 0; d < 2; d++) {
                for (int wb = 0; wb < 2; wb++) {
                    w->tbl[cell] = ENC(wb, d, ns);
                    dfs(w, ti, next_used);
                    if (w->nodes >= w->max_nodes || global_found >= 10) { tbl_undo: w->tbl[cell] = EMPTY; return; }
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
    print_outer(w->tbl, "!!! FULL 18-STATE HIT !!!", binit);
    pthread_mutex_unlock(&print_mtx);
}

static void init_base_tbl(int *tbl) {
    for (int i = 0; i < 36; i++) tbl[i] = EMPTY;
    // Core9
    tbl[0]  = ENC(1, 0, 10); tbl[1]  = ENC(1, 0, 0);
    tbl[2]  = ENC(0, 1, 12); tbl[3]  = ENC(0, 0, 1);
    tbl[10] = ENC(1, 1, 12); tbl[11] = ENC(0, 0, 5);
    tbl[12] = ENC(1, 1, 6);  tbl[13] = ENC(0, 1, 7);
    tbl[14] = ENC(1, 1, 8);  tbl[15] = ENC(1, 1, 7);
    tbl[16] = ENC(0, 0, 0);  tbl[17] = ENC(0, 0, 11);
    tbl[22] = ENC(1, 0, 5);  tbl[23] = ENC(1, 0, 11);
    tbl[24] = ENC(0, 1, 6);  tbl[25] = ENC(1, 0, 1);
    tbl[26] = ENC(0, 0, 1);  tbl[27] = ENC(0, 0, 13);
    // Interface (entry=14, stop=2)
    tbl[4]  = HALT;          tbl[5]  = ENC(1, 1, 3);
    tbl[6]  = ENC(0, 1, 14); tbl[7]  = ENC(0, 0, 4);
    tbl[9]  = ENC(1, 0, 13);
    tbl[19] = ENC(1, 1, 2);
    tbl[21] = ENC(1, 1, 9);
    tbl[29] = ENC(0, 1, 9);
}

typedef struct {
    int dir15; // 1 for 1R15, 0 for 1L15
    int tr15_0;
    int used_anon;
} Job;

static Job jobs[128];
static int njobs = 0;
static int next_job = 0;
static pthread_mutex_t job_mtx = PTHREAD_MUTEX_INITIALIZER;
static long long total_nodes = 0;
static int total_comp_hits = 0;
static int total_capped = 0;

static void *worker_fn(void *arg) {
    (void)arg;
    Worker *w = (Worker *)malloc(sizeof(Worker));
    while (1) {
        pthread_mutex_lock(&job_mtx);
        int ji = next_job++;
        pthread_mutex_unlock(&job_mtx);
        if (ji >= njobs || global_found >= 10) break;
        init_base_tbl(w->tbl);
        w->tbl[20] = ENC(1, jobs[ji].dir15, 15); // (10, 0) -> 1R15 or 1L15
        w->tbl[31] = ENC(1, jobs[ji].dir15, 15); // (15, 1) -> 1R15 or 1L15
        w->tbl[30] = jobs[ji].tr15_0;            // (15, 0)
        w->nodes = 0;
        w->max_nodes = 15000000LL;
        w->comp_hits = 0;
        w->full_hits = 0;
        w->capped = 0;
        dfs(w, 0, jobs[ji].used_anon);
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
    for (int dir15 = 1; dir15 >= 0; dir15--) {
        for (int oi = 0; oi < NALLOWED; oi++) {
            int ns = ALLOWED[oi];
            if (ns > 16) continue; // symmetry: 15 used, so next anon is 16
            int ua = (ns == 16) ? 2 : 1;
            for (int d = 0; d < 2; d++) {
                for (int wb = 0; wb < 2; wb++) {
                    jobs[njobs++] = (Job){dir15, ENC(wb, d, ns), ua};
                }
            }
        }
    }
    printf("Launching 16 threads across %d jobs (dir15=R/L, all (15,0))...\n", njobs);
    fflush(stdout);
    pthread_t th[16];
    for (int i = 0; i < 16; i++) pthread_create(&th[i], NULL, worker_fn, NULL);
    for (int i = 0; i < 16; i++) pthread_join(th[i], NULL);
    printf("\nDONE! total_nodes=%lld, comp_hits=%d, capped=%d/%d, full_hits=%d\n",
           total_nodes, total_comp_hits, total_capped, njobs, global_found);
    return 0;
}