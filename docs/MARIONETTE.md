# Marionette — independent dense constraint solver (v0.1)

Single header: `marionette.h`, C11, MIT, link `-lm` where required. No Charade dependency, heap, globals, VLAs, or implicit ownership. All arrays supplied by caller, naturally aligned and nonoverlapping. Calls on the same solver are single-threaded and nonreentrant. Independent solver instances can be used on different threads with disjoint backing arrays.

## Formulation

Each row specifies `coeff · x relation rhs`, where x is unrestricted, and relation is EQ/LE/GE. Required rows must be feasible; soft rows minimize weighted absolute equality error or one-sided inequality violation. Objective is lexicographic: phase-I artificial feasibility, strong, medium, weak. No giant scalar strength constants. Numerically this uses absolute 1e-9 tolerances for pivoting, lex comparisons, and feasibility; scale coefficients, RHS and weights appropriately. Do not interpret it as exact rational optimization or a guarantee on ill-conditioned constraints. Artificial phase-I objective is checked before commit. `marionette_residuals` optionally evaluates original required-row residuals and lexicographic soft costs independently of the tableau. Supply the original constraint definitions with current RHS values and n-double scratch. Output commits only on success; reported residuals are floating-point diagnostics rather than a feasibility proof. Finite input and intermediate checks, deterministic pivot order and caller-configured iteration limit provide bounded failure paths. Reject nonfinite coefficients/RHS and soft weights <= 1e-9. No claim of convergence for all ill-conditioned floating-point problems.

`marionette_storage(n,m,&words,&basis)` computes the required capacities of **each** of two double buffers and **each** of two uint32 basis arrays. With c = 2n + 3m, words = m(c+1) + 4c + 2m. Storage is quadratic for m proportional to n. `marionette_init` binds disjoint storage, sets pivot budget; `marionette_build` cold-builds exactly m rows and copies coefficients/costs into staging, so input rows can expire after the call. `marionette_value` queries an unrestricted variable. `marionette_edit_rhs` and `marionette_edit_rhs_many` reuse the prior basis and dual simplex; batches are transactional, duplicate indices last-wins. Original artificial columns retain B^-1 and the normalized sign of each input row is stored. RHS changes update b by B^-1 Δb before dual reoptimization. Build/edit commits by swapping buffers only after successful optimization and phase-I check; failure leaves previously committed values and RHS intact, but scratch may change. `last_pivots` reports successful operation pivots. Caller may discard solver after failure or continue with last good state.

Cold topology changes (including add/remove) require rebuilding or rebinding a solver with the new dimensions. This is not the sparse incremental add/remove algorithm in the original Cassowary work. For a fixed small UI constraint island, repeated resize/edit RHS changes are already incremental. For large systems use sparse storage and incremental constraint lifecycle in the next implementation.

```c
#include "marionette.h"
#include <stdio.h>
int main(void) {
    double x[] = {1,0}, y[] = {0,1}, sum[] = {1,1};
    marionette_constraint rows[] = {
        {x,16,MARIONETTE_GE,MARIONETTE_REQUIRED,0}, {x,40,MARIONETTE_LE,MARIONETTE_REQUIRED,0},
        {y,24,MARIONETTE_GE,MARIONETTE_REQUIRED,0}, {sum,99,MARIONETTE_EQ,MARIONETTE_REQUIRED,0},
        {x,28,MARIONETTE_EQ,MARIONETTE_STRONG,1}
    };
    double a[500], b[500], sidebar;
    uint32_t basis[5], staging[5];
    marionette_solver solver;
    if (marionette_init(&solver,2,5,a,b,500,basis,staging,5,1000)!=MARIONETTE_OK ||
        marionette_build(&solver,rows,5)!=MARIONETTE_OK ||
        marionette_edit_rhs(&solver,3,44)!=MARIONETTE_OK ||
        marionette_value(&solver,0,&sidebar)!=MARIONETTE_OK) return 1;
    printf("sidebar %.0f\n",sidebar); /* 20 */
    return 0;
}
```

Independent oracle: `cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -Iinclude research/marionette_oracle_driver.c -lm -o marionette_oracle_driver` then `python research/check_marionette_scipy.py ./marionette_oracle_driver` (optional NumPy/SciPy, no runtime dependency). Random small bounded systems (mixed equality, inequality, required and soft priorities) and sequential RHS changes compared with SciPy HiGHS using sequential objectives. 960 comparisons matched, including 133 infeasible cases. This is not exhaustive numerical conformance. Standalone C API is intentionally experimental.

## Independent development roadmap

The dense engine is the reference backend (C0). Next: C1 sparse sorted-row tableau with capacity-aware storage and differential tests; C2 incremental constraint insertion/removal; C3 stable variable/constraint handles, edit variables and stays; C4 column incidence indexing; C5 scaling, adversarial numerical tests, and residual/conditioning diagnostics; C6 matched comparisons against Kiwi; C7 adapters for Charade and Ambrosia. These are independent milestones, not blockers for Charade P4.
