#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define W 5

typedef struct {
    int  id;
    char sens;
    int  g;
    int  sosire_ms;
    int  traversare_ms;
} Masina;

pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  c = PTHREAD_COND_INITIALIZER;

int  pe_pod = 0;
int  greutate_pod = 0;
char sens_pod = 'N';

FILE *flog;
struct timespec t0;

long long acum_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) * 1000000LL + (t.tv_nsec - t0.tv_nsec) / 1000;
}

void scrie_log(Masina *x, const char *ev)
{
    long long t = acum_us();
    fprintf(flog, "%lld %d %c %d NORM %s %d\n", t, x->id, x->sens, x->g, ev, greutate_pod);
    printf("%lld %d %c %d NORM %s %d\n", t, x->id, x->sens, x->g, ev, greutate_pod);
}

void intra(Masina *x)
{
    pthread_mutex_lock(&m);
    scrie_log(x, "REQ");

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

void adauga(Masina *v, int *n, char sens, int g, int sosire, int trav)
{
    v[*n].id = *n;
    v[*n].sens = sens;
    v[*n].g = g;
    v[*n].sosire_ms = sosire;
    v[*n].traversare_ms = trav;
    (*n)++;
}

int scenariu_opus(Masina *v)
{
    int n = 0;
    adauga(v, &n, 'N', 1, 0, 300);
    adauga(v, &n, 'S', 2, 50, 200);
    for (int i = 1; i <= 12; i++)
        adauga(v, &n, 'N', 1, i * 100, 300);
    return n;
}

int scenariu_greu(Masina *v)
{
    int n = 0;
    for (int i = 0; i < 4; i++)
        adauga(v, &n, 'N', 1, i * 10, 400);
    adauga(v, &n, 'N', 3, 50, 200);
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
