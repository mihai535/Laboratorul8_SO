/*
 * Podul cu greutate limitata - VERSIUNEA 1 (fara protectie la infometare)
 * Linux: pthread_mutex + pthread_cond
 * W = 5
 *
 * Reguli respectate: a) un singur sens pe pod, b) greutate <= W.
 * NU sunt respectate f) si g): o masina poate astepta oricat.
 *
 * Utilizare:
 *   ./podul_v1           -> 50 de masini aleatoare, log in log_aleator.txt
 *   ./podul_v1 80        -> 80 de masini aleatoare
 *   ./podul_v1 opus      -> scenariu: o masina S asteapta din cauza sirului de masini N
 *   ./podul_v1 greu      -> scenariu: o masina grea e depasita repetat de masini usoare
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define W 5

typedef struct {
    int  id;
    char sens;       /* 'N' sau 'S' */
    int  g;          /* greutate 1..3 */
    int  sosire_ms;  /* dupa cat timp de la start cere accesul */
    int  traversare_ms;
} Masina;

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  c = PTHREAD_COND_INITIALIZER;

int  pe_pod = 0;        /* cate masini sunt pe pod */
int  greutate_pod = 0;  /* suma greutatilor de pe pod */
char sens_pod = 'N';    /* conteaza doar daca pe_pod > 0 */

FILE *flog;
struct timespec t0;

long long acum_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) * 1000000LL + (t.tv_nsec - t0.tv_nsec) / 1000;
}

/* se apeleaza DOAR cu mutexul luat, ca greutate_pod sa fie corecta */
void scrie_log(Masina *x, const char *ev)
{
    fprintf(flog, "%lld %d %c %d NORM %s %d\n",
            acum_us(), x->id, x->sens, x->g, ev, greutate_pod);
    printf("%lld %d %c %d NORM %s %d\n",
           acum_us(), x->id, x->sens, x->g, ev, greutate_pod);
}

void intra(Masina *x)
{
    pthread_mutex_lock(&m);
    scrie_log(x, "REQ");

    /* asteapta cat timp: sunt masini din sens opus SAU nu incape */
    while ((pe_pod > 0 && sens_pod != x->sens) || greutate_pod + x->g > W)
        pthread_cond_wait(&c, &m);

    pe_pod++;
    greutate_pod += x->g;
    sens_pod = x->sens;
    scrie_log(x, "ENTER");

    pthread_mutex_unlock(&m);
}

void iese(Masina *x)
{
    pthread_mutex_lock(&m);

    pe_pod--;
    greutate_pod -= x->g;
    scrie_log(x, "EXIT");

    /* s-a eliberat greutate (si poate podul) -> trezim pe toti */
    pthread_cond_broadcast(&c);
    pthread_mutex_unlock(&m);
}

void *fir(void *p)
{
    Masina *x = p;
    usleep(x->sosire_ms * 1000);
    intra(x);
    usleep(x->traversare_ms * 1000);
    iese(x);
    return NULL;
}

/* ---------- scenarii ---------- */

void adauga(Masina *v, int *n, char sens, int g, int sosire, int trav)
{
    v[*n].id = *n;
    v[*n].sens = sens;
    v[*n].g = g;
    v[*n].sosire_ms = sosire;
    v[*n].traversare_ms = trav;
    (*n)++;
}

/* O masina S cere accesul cand pe pod e o masina N. Masini N noi tot vin
 * si intra (acelasi sens, incap), deci podul nu se goleste si S asteapta. */
int scenariu_opus(Masina *v)
{
    int n = 0;
    adauga(v, &n, 'N', 1, 0, 300);
    adauga(v, &n, 'S', 2, 50, 200);          /* masina care va astepta */
    for (int i = 1; i <= 12; i++)
        adauga(v, &n, 'N', 1, i * 100, 300);
    return n;
}

/* 4 masini usoare N umplu podul (4 t). O masina grea N (3 t) nu incape.
 * Masini usoare N vin des; la fiecare iesire pe pod raman >= 3 t, deci
 * grea tot nu incape, dar una usoara da -> grea e depasita mereu. */
int scenariu_greu(Masina *v)
{
    int n = 0;
    for (int i = 0; i < 4; i++)
        adauga(v, &n, 'N', 1, i * 10, 400);
    adauga(v, &n, 'N', 3, 50, 200);          /* masina grea */
    for (int i = 1; i <= 15; i++)
        adauga(v, &n, 'N', 1, 50 + i * 100, 400);
    return n;
}

int scenariu_aleator(Masina *v, int n)
{
    for (int i = 0; i < n; i++) {
        v[i].id = i;
        v[i].sens = (rand() % 2) ? 'N' : 'S';
        v[i].g = 1 + rand() % 3;
        v[i].sosire_ms = rand() % 1000;
        v[i].traversare_ms = 100 + rand() % 200;
    }
    return n;
}

int main(int argc, char **argv)
{
    const char *numelog;
    Masina *v;
    int n;

    srand((unsigned)time(NULL));

    if (argc > 1 && strcmp(argv[1], "opus") == 0) {
        v = malloc(64 * sizeof(Masina));
        n = scenariu_opus(v);
        numelog = "log_opus.txt";
    } else if (argc > 1 && strcmp(argv[1], "greu") == 0) {
        v = malloc(64 * sizeof(Masina));
        n = scenariu_greu(v);
        numelog = "log_greu.txt";
    } else {
        n = (argc > 1) ? atoi(argv[1]) : 50;
        if (n < 1) n = 50;
        v = malloc(n * sizeof(Masina));
        scenariu_aleator(v, n);
        numelog = "log_aleator.txt";
    }

    flog = fopen(numelog, "w");
    if (!flog) { perror("fopen"); return 1; }

    pthread_t *t = malloc(n * sizeof(pthread_t));
    clock_gettime(CLOCK_MONOTONIC, &t0);

    for (int i = 0; i < n; i++)
        pthread_create(&t[i], NULL, fir, &v[i]);
    for (int i = 0; i < n; i++)
        pthread_join(t[i], NULL);

    fclose(flog);
    fprintf(stderr, "Toate cele %d masini au traversat. Log: %s\n", n, numelog);
    free(t);
    free(v);
    return 0;
}
