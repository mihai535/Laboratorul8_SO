# Podul cu greutate limitată

**Varianta: W = 5, K = 4, P = 2** (fără ambulanțe).
Sincronizare: Linux – `pthread_mutex` + `pthread_cond`; Windows – `SRWLOCK` + `CONDITION_VARIABLE`.

| Fișier                                            | Conținut                                                             |
| -------------------------------------------------- | --------------------------------------------------------------------- |
| `Linux/podul_v1.c`, `Windows/podul_v1.c`       | prima versiune, fără protecție la înfometare (doar regulile a, b) |
| `Linux/podul_final.c`, `Windows/podul_final.c` | versiunea finală                                                     |

Rulare: `podul_final 50` (50 de mașini aleatoare, log în `log_aleator.txt`), `podul_final opus`, `podul_final greu` (scenariile pentru execuțiile versiunii 1).

## Cum sunt respectate regulile f) și g)

La `REQ`, fiecare mașină primește un **bon** (ordinea cererilor) și doi contori, pornind de la 0: `depasiri_opus` și `depasiri_acelasi`. Când o mașină X intră, toate mașinile care încă așteaptă și au bon mai mic decât X au fost depășite de X. Fiecăreia i se incrementează `depasiri_opus` (dacă e din sens opus) sau `depasiri_acelasi` (dacă e din același sens).

X are voie să intre numai dacă:

1. pe pod nu sunt mașini din sens opus (a);
2. `greutate_pod + g ≤ W` (b);
3. nicio mașină **din sens opus**, mai veche decât X și care așteaptă, nu are `depasiri_opus = K` (f);
4. nicio mașină **din același sens**, mai veche decât X și care așteaptă, nu are `depasiri_acelasi = P` (g).

Altfel X doarme pe variabila condiție (fără busy-waiting). La fiecare `ENTER` și `EXIT` se trezesc toate firele, care își reevaluează condiția. Din condițiile 3 și 4, un contor nu poate depăși niciodată K, respectiv P.

Regula f) este interpretată ca „cel mult K mașini din sens opus, care au cerut accesul după ea”, analog cu g). Interpretarea literală (orice mașină din sens opus) nu poate fi respectată când mai mult de K mașini așteaptă în fiecare sens. Ultima mașină care trece ar vedea intrând înaintea ei toate mașinile din sens opus.

**Fără blocaj și fără înfometare.** Mașina care așteaptă cu bonul cel mai mic nu are nicio mașină mai veche în față, deci condițiile 3 și 4 nu o opresc. Ea intră imediat ce podul nu mai are mașini din sens opus și greutatea ei încape. Dacă nu încape, mașinile din sensul ei care au venit după ea pot intra de cel mult P ori, iar cele din sens opus nu pot intra. Podul se golește, iar g ≤ 3 ≤ W, deci încape. Orice mașină poate fi depășită de cel mult K + P mașini mai noi. Prin urmare, în timp finit devine cea mai veche și intră.

## De ce f) și g) nu contrazic regula e)

Regula e) obligă intrarea doar când (1) pe pod nu sunt mașini din sens opus, (2) greutatea încape și (3) nu așteaptă nicio mașină din sens opus.

- **f)** poate opri o mașină doar dacă există o mașină din **sens opus** care așteaptă. Asta înseamnă că premisa (3) din e) e falsă, deci e) nu cere intrarea. Cele două reguli nu se aplică niciodată simultan.
- **g)** poate opri o mașină X doar când o mașină Y mai veche, din același sens, a fost deja depășită de P ori. Aici X nu este ținută „fără motiv”: dacă ar intra, ar încălca g). În această situație, Y nu încape doar din cauza greutății de pe pod. Mașinile din sens opus nu pot intra (pe pod e sensul lui X și Y), iar cele din sensul lor, venite după Y, sunt oprite. Deci podul se golește în timp finit, Y intră, iar X este deblocată imediat după. Oprirea lui X este temporară și are o cauză concretă, deci e) nu e încălcată în sensul ei.
- În orice altă situație (toate mașinile mai vechi încă au buget de depășiri), condițiile 3 și 4 sunt adevărate. O mașină care îndeplinește premisele lui e) intră, deci e) este respectată.
