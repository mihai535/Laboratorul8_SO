#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define W 5
#define K 4
#define P 2

typedef struct {
    int  id;
    char sens;
    int  g;
    int  sosire_ms;
    int  traversare_ms;

    int  bon;
    int  asteapta;
    int  depasiri_opus;
    int  depasiri_acelasi;
} Masina;

SRWLOCK            m = SRWLOCK_INIT;
CONDITION_VARIABLE c = CONDITION_VARIABLE_INIT;

int  pe_pod = 0;
int  greutate_pod = 0;
char sens_pod = 'N';
int  urmatorul_bon = 0;

Masina *v;
int n;

FILE *flog;
LARGE_INTEGER frecventa, t0;

long long acum_us(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (t.QuadPart - t0.QuadPart) * 1000000LL / frecventa.QuadPart;
}

void scrie_log(Masina *x, const char *ev)
{
    long long t = acum_us();
    fprintf(flog, "%lld %d %c %d NORM %s %d\n", t, x->id, x->sens, x->g, ev, greutate_pod);
    printf("%lld %d %c %d NORM %s %d\n", t, x->id, x->sens, x->g, ev, greutate_pod);
}

int poate_intra(Masina *x)
{
    if (pe_pod > 0 && sens_pod != x->sens) return 0;
    if (greutate_pod + x->g > W) return 0;

    for (int i = 0; i < n; i++) {
        Masina *y = &v[i];
        if (!y->asteapta || y->bon >= x->bon) continue;
        if (y->sens != x->sens && y->depasiri_opus >= K) return 0;
        if (y->sens == x->sens && y->depasiri_acelasi >= P) return 0;
    }
    return 1;
}

void numara_depasirile(Masina *x)
{
    for (int i = 0; i < n; i++) {
        Masina *y = &v[i];
        if (!y->asteapta || y->bon >= x->bon) continue;
        if (y->sens != x->sens) y->depasiri_opus++;
        else                    y->depasiri_acelasi++;
    }
}

void intra(Masina *x)
{
    AcquireSRWLockExclusive(&m);

    x->bon = urmatorul_bon++;
    x->asteapta = 1;
    x->depasiri_opus = 0;
    x->depasiri_acelasi = 0;
    scrie_log(x, "REQ");

    while (!poate_intra(x))
        SleepConditionVariableSRW(&c, &m, INFINITE, 0);

    numara_depasirile(x);
    x->asteapta = 0;
    pe_pod++;
    greutate_pod += x->g;
    sens_pod = x->sens;
    scrie_log(x, "ENTER");

    WakeAllConditionVariable(&c);
    ReleaseSRWLockExclusive(&m);
}

void iese(Masina *x)
{
    AcquireSRWLockExclusive(&m);

    pe_pod--;
    greutate_pod -= x->g;
    scrie_log(x, "EXIT");

    WakeAllConditionVariable(&c);
    ReleaseSRWLockExclusive(&m);
}

DWORD WINAPI fir(LPVOID p)
{
    Masina *x = p;
    Sleep(x->sosire_ms);
    intra(x);
    Sleep(x->traversare_ms);
    iese(x);
    return 0;
}

void adauga(Masina *w, int *k, char sens, int g, int sosire, int trav)
{
    w[*k].id = *k;
    w[*k].sens = sens;
    w[*k].g = g;
    w[*k].sosire_ms = sosire;
    w[*k].traversare_ms = trav;
    (*k)++;
}

int scenariu_opus(Masina *w)
{
    int k = 0;
    adauga(w, &k, 'N', 1, 0, 300);
    adauga(w, &k, 'S', 2, 50, 200);
    for (int i = 1; i <= 12; i++)
        adauga(w, &k, 'N', 1, i * 100, 300);
    return k;
}

int scenariu_greu(Masina *w)
{
    int k = 0;
    for (int i = 0; i < 4; i++)
        adauga(w, &k, 'N', 1, i * 10, 400);
    adauga(w, &k, 'N', 3, 50, 200);
    for (int i = 1; i <= 15; i++)
        adauga(w, &k, 'N', 1, 50 + i * 100, 400);
    return k;
}

void scenariu_aleator(Masina *w, int k)
{
    for (int i = 0; i < k; i++) {
        w[i].id = i;
        w[i].sens = (rand() % 2) ? 'N' : 'S';
        w[i].g = 1 + rand() % 3;
        w[i].sosire_ms = rand() % 1000;
        w[i].traversare_ms = 100 + rand() % 200;
    }
}

int main(int argc, char **argv)
{
    const char *numelog;

    srand((unsigned)time(NULL));

    if (argc > 1 && strcmp(argv[1], "opus") == 0) {
        v = calloc(64, sizeof(Masina));
        n = scenariu_opus(v);
        numelog = "log_opus.txt";
    } else if (argc > 1 && strcmp(argv[1], "greu") == 0) {
        v = calloc(64, sizeof(Masina));
        n = scenariu_greu(v);
        numelog = "log_greu.txt";
    } else {
        n = (argc > 1) ? atoi(argv[1]) : 50;
        if (n < 1) n = 50;
        v = calloc(n, sizeof(Masina));
        scenariu_aleator(v, n);
        numelog = "log_aleator.txt";
    }

    flog = fopen(numelog, "w");
    if (!flog) { perror("fopen"); return 1; }

    HANDLE *t = malloc(n * sizeof(HANDLE));
    QueryPerformanceFrequency(&frecventa);
    QueryPerformanceCounter(&t0);

    for (int i = 0; i < n; i++)
        t[i] = CreateThread(NULL, 0, fir, &v[i], 0, NULL);

    for (int i = 0; i < n; i++) {
        WaitForSingleObject(t[i], INFINITE);
        CloseHandle(t[i]);
    }

    fclose(flog);
    fprintf(stderr, "Toate cele %d masini au traversat. Log: %s\n", n, numelog);
    free(t);
    free(v);
    return 0;
}
