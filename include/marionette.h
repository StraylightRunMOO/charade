/* SPDX-License-Identifier: MIT
 * Marionette v0.1: independent dense linear constraint solver, Cassowary research baseline.
 * Unrestricted variables, hard constraints and lexicographic L1 soft costs.
 * Cold topology changes; incremental RHS edits reuse the feasible basis and
 * dual simplex. NOT a complete sparse incremental Cassowary implementation.
 * C11; no Charade dependency, heap, globals, VLAs or hidden allocation.
 */
#ifndef MARIONETTE_H_INCLUDED
#define MARIONETTE_H_INCLUDED
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

typedef enum marionette_status { MARIONETTE_OK, MARIONETTE_INVALID, MARIONETTE_CAPACITY, MARIONETTE_INFEASIBLE,
    MARIONETTE_NUMERIC, MARIONETTE_ITERATION_LIMIT, MARIONETTE_STATE } marionette_status;
typedef enum marionette_relation { MARIONETTE_EQ,MARIONETTE_LE,MARIONETTE_GE } marionette_relation;
typedef enum marionette_strength { MARIONETTE_REQUIRED,MARIONETTE_STRONG,MARIONETTE_MEDIUM,MARIONETTE_WEAK } marionette_strength;
typedef struct marionette_constraint {
    const double *coeff; /* n finite coefficients; borrowed during build only */
    double rhs;
    marionette_relation relation;
    marionette_strength strength;
    double weight; /* positive finite for soft; ignored for required */
} marionette_constraint;
typedef struct marionette_solver {
    size_t n,m,cols,stride,words;
    double *data,*stage;
    uint32_t *basis,*stage_basis;
    size_t pivot_limit,last_pivots;
    bool ready;
} marionette_solver;
/* Storage contains dense rows [A|b], 4 cost planes, original RHS and sign.
 * Query per-buffer doubles and basis entries; two disjoint buffers of each
 * size required. Bounded sizes avoid arithmetic overflow and uint32 sentinel.
 * Capacities are counts, not bytes. */
static inline bool marionette_storage(size_t n,size_t m,size_t *words,size_t *basis)
{
    if(!words||!basis||!n||!m||m>(UINT32_MAX-1u)/3u||n>(UINT32_MAX-1u-3u*m)/2u)return false;
    size_t cols=2u*n+3u*m,stride=cols+1u;
    if(m>SIZE_MAX/stride)return false;
    size_t r=m*stride;
    if(cols>(SIZE_MAX-r)/4u)return false;
    r+=4u*cols;
    if(m>(SIZE_MAX-r)/2u||r+2u*m>SIZE_MAX/sizeof(double)||m>SIZE_MAX/sizeof(uint32_t))return false;
    *words=r+2u*m;*basis=m;return true;
}
/* All arrays naturally aligned, caller-owned, mutually disjoint, live until
 * solver retirement; same-thread exclusive use. Failure leaves descriptor
 * unchanged. Build/edits may overwrite scratch but never committed state on
 * failure. pivot_limit bounds each solve/edit; no zero limit accepted. */
static inline marionette_status marionette_init(marionette_solver *s,size_t n,size_t m,double *data,double *stage,size_t cap,
    uint32_t *basis,uint32_t *stage_basis,size_t bcap,size_t pivot_limit)
{
    size_t words,bn;
    if(!s||!data||!stage||!basis||!stage_basis||data==stage||basis==stage_basis||!pivot_limit)return MARIONETTE_INVALID;
    if(!marionette_storage(n,m,&words,&bn)||cap<words||bcap<bn)return MARIONETTE_CAPACITY;
    *s=(marionette_solver){n,m,2u*n+3u*m,2u*n+3u*m+1u,words,data,stage,basis,stage_basis,pivot_limit,0,false};return MARIONETTE_OK;
}
#define MARIONETTE_EPS 1e-9
static inline double *marionette_row(const marionette_solver *s,double *d,size_t i){return d+i*s->stride;}
static inline const double *marionette_crow(const marionette_solver *s,const double *d,size_t i){return d+i*s->stride;}
static inline double *marionette_cost(const marionette_solver *s,double *d,size_t k){return d+s->m*s->stride+k*s->cols;}
static inline const double *marionette_ccost(const marionette_solver *s,const double *d,size_t k){return d+s->m*s->stride+k*s->cols;}
static inline double *marionette_rhs(const marionette_solver *s,double *d){return d+s->m*s->stride+4u*s->cols;}
/* Reduced cost recomputation avoids storing drifted objective rows; lex
 * compare phase I artificial cost then strong, medium, weak. Tolerance
 * is absolute; callers must scale constraints/weights sensibly. */
static inline bool marionette_reduced(const marionette_solver *s,const double *d,const uint32_t *b,size_t col,double r[4])
{
    for(size_t k=0;k<4;++k){const double *cost=marionette_ccost(s,d,k);double v=cost[col];
        for(size_t i=0;i<s->m;++i)v-=cost[b[i]]*marionette_crow(s,d,i)[col];
        if(!isfinite(v))return false;
        r[k]=fabs(v)<=MARIONETTE_EPS?0.0:v;
    }return true;
}
static inline int marionette_lex(const double a[4],const double b[4])
{for(size_t k=0;k<4;++k){double v=a[k]-b[k];if(v < -MARIONETTE_EPS)return -1;if(v>MARIONETTE_EPS)return 1;}return 0;}
static inline bool marionette_basic(const marionette_solver *s,const uint32_t *b,size_t c){for(size_t i=0;i<s->m;++i)if(b[i]==c)return true;return false;}
static inline marionette_status marionette_pivot(const marionette_solver *s,double *d,uint32_t *b,size_t row,size_t col)
{
    double *p=marionette_row(s,d,row),v=p[col];if(!isfinite(v)||fabs(v)<=MARIONETTE_EPS)return MARIONETTE_NUMERIC;
    for(size_t j=0;j<s->stride;++j){p[j]/=v;if(!isfinite(p[j]))return MARIONETTE_NUMERIC;}p[col]=1.0;
    for(size_t i=0;i<s->m;++i)if(i!=row){double *r=marionette_row(s,d,i),f=r[col];
        if(f!=0.0){for(size_t j=0;j<s->stride;++j){r[j]-=f*p[j];if(!isfinite(r[j]))return MARIONETTE_NUMERIC;}r[col]=0.0;}}
    b[row]=(uint32_t)col;return MARIONETTE_OK;
}
/* Bland-style deterministic entering and leaving tie-breaks. Tolerance and
 * iteration cap prevent an unbounded numerical/cycling failure. */
static inline marionette_status marionette_optimize(const marionette_solver *s,double *d,uint32_t *b,bool dual,size_t *pivots)
{
    const double zero[4]={0,0,0,0};*pivots=0;
    for(;;){size_t row=SIZE_MAX,col=SIZE_MAX;double best=0.0,ratio[4]={0,0,0,0};
        if(dual){
            for(size_t i=0;i<s->m;++i)if(marionette_row(s,d,i)[s->cols]<-MARIONETTE_EPS&&(row==SIZE_MAX||b[i]<b[row]))row=i;
            if(row==SIZE_MAX)return MARIONETTE_OK;
            for(size_t j=0;j<s->cols;++j){double a=marionette_row(s,d,row)[j];if(a>=-MARIONETTE_EPS||marionette_basic(s,b,j))continue;
                double r[4];if(!marionette_reduced(s,d,b,j,r)||marionette_lex(r,zero)<0)return MARIONETTE_NUMERIC;
                for(size_t k=0;k<4;++k){r[k]/=-a;if(!isfinite(r[k]))return MARIONETTE_NUMERIC;}
                if(col==SIZE_MAX||marionette_lex(r,ratio)<0){col=j;memcpy(ratio,r,sizeof ratio);}}
            if(col==SIZE_MAX)return MARIONETTE_INFEASIBLE;
        }else{
            for(size_t j=0;j<s->cols;++j){if(marionette_basic(s,b,j))continue;double r[4];if(!marionette_reduced(s,d,b,j,r))return MARIONETTE_NUMERIC;
                if(marionette_lex(r,zero)<0){col=j;break;}}
            if(col==SIZE_MAX)return MARIONETTE_OK;
            for(size_t i=0;i<s->m;++i){double *r=marionette_row(s,d,i);if(r[col]<=MARIONETTE_EPS)continue;
                double q=fmax(0.0,r[s->cols])/r[col];if(!isfinite(q))return MARIONETTE_NUMERIC;
                if(row==SIZE_MAX||q<best-MARIONETTE_EPS||(fabs(q-best)<=MARIONETTE_EPS&&b[i]<b[row])){row=i;best=q;}}
            if(row==SIZE_MAX)return MARIONETTE_NUMERIC; /* lex L1 objective cannot be unbounded below */
        }
        if(*pivots>=s->pivot_limit)return MARIONETTE_ITERATION_LIMIT;
        marionette_status st=marionette_pivot(s,d,b,row,col);if(st!=MARIONETTE_OK)return st;++*pivots;
    }
}
static inline marionette_status marionette_check(const marionette_solver *s,const double *d,const uint32_t *b)
{
    double phase=0.0;
    for(size_t i=0;i<s->m;++i){double rhs=marionette_crow(s,d,i)[s->cols];if(!isfinite(rhs)||rhs< -MARIONETTE_EPS)return MARIONETTE_NUMERIC;
        if(b[i]>=2u*s->n+2u*s->m)phase+=fmax(0.0,rhs);}
    if(!isfinite(phase))return MARIONETTE_NUMERIC;
    return phase>MARIONETTE_EPS?MARIONETTE_INFEASIBLE:MARIONETTE_OK;
}
static inline void marionette_commit(marionette_solver *s,size_t pivots)
{double *d=s->data;s->data=s->stage;s->stage=d;uint32_t *b=s->basis;s->basis=s->stage_basis;s->stage_basis=b;s->ready=true;s->last_pivots=pivots;}
/* Cold build/rebuild with exactly m constraints. Constraints and coeffs
 * borrowed only during call, need not outlive solver. Soft residuals minimize
 * weighted absolute (EQ) or one-sided violation (LE/GE), lex by strength.
 * Required equalities/inequalities use artificial Phase I feasibility cost.
 * Add/remove topology via a fresh solver/build; edit_rhs reuses the basis. */
static inline marionette_status marionette_build(marionette_solver *s,const marionette_constraint *constraints,size_t count)
{
    if(!s||!constraints||count!=s->m||!s->stage)return MARIONETTE_INVALID;
    double *d=s->stage;uint32_t *b=s->stage_basis;memset(d,0,s->words*sizeof(*d));double *rhs=marionette_rhs(s,d),*sign=rhs+s->m;
    for(size_t i=0;i<s->m;++i){const marionette_constraint *c=&constraints[i];
        if(!c->coeff||!isfinite(c->rhs)||c->relation<MARIONETTE_EQ||c->relation>MARIONETTE_GE||c->strength<MARIONETTE_REQUIRED||c->strength>MARIONETTE_WEAK||
            (c->strength!=MARIONETTE_REQUIRED&&(!isfinite(c->weight)||c->weight<=MARIONETTE_EPS)))return MARIONETTE_INVALID;
        double orient=c->relation==MARIONETTE_GE?-1.0:1.0;
        double norm=c->rhs*orient<0.0?-1.0:1.0;sign[i]=orient*norm;rhs[i]=c->rhs;
        double *r=marionette_row(s,d,i);r[s->cols]=c->rhs*sign[i];
        for(size_t j=0;j<s->n;++j){if(!isfinite(c->coeff[j]))return MARIONETTE_INVALID;r[2u*j]=sign[i]*c->coeff[j];r[2u*j+1u]=-r[2u*j];}
        size_t e=2u*s->n+2u*i,a=2u*s->n+2u*s->m+i;
        if(c->relation!=MARIONETTE_EQ)r[e]=norm; /* slack */
        if(c->strength!=MARIONETTE_REQUIRED){double *cost=marionette_cost(s,d,(size_t)c->strength);
            if(c->relation==MARIONETTE_EQ){r[e]=norm;cost[e]=c->weight;}
            r[e+1u]=-norm;cost[e+1u]=c->weight;}
        r[a]=1.0;marionette_cost(s,d,0)[a]=1.0;b[i]=(uint32_t)a;
    }
    size_t pivots;marionette_status st=marionette_optimize(s,d,b,false,&pivots);if(st!=MARIONETTE_OK)return st;st=marionette_check(s,d,b);if(st==MARIONETTE_OK)marionette_commit(s,pivots);return st;
}
/* Transactional single RHS edit. Original artificial columns store B^-1,
 * so the RHS update does not rebuild the tableau. Reduced costs are unchanged
 * by RHS changes; dual simplex restores feasibility at the prior optimum.
 * On failure committed RHS, basis and values remain intact. */
/* Batch edits are atomic; repeated indices use the last supplied value.
 * Arrays are borrowed, nonaliasing with solver storage. Zero edits are a
 * successful no-op. This avoids transient infeasibility between coupled edits. */
static inline marionette_status marionette_edit_rhs_many(marionette_solver *s,const size_t *index,const double *value,size_t count)
{
    if(!s||!s->ready)return MARIONETTE_STATE;
    if(count&&(!index||!value))return MARIONETTE_INVALID;
    if(!count)return MARIONETTE_OK;
    for(size_t j=0;j<count;++j)if(index[j]>=s->m||!isfinite(value[j]))return MARIONETTE_INVALID;
    memcpy(s->stage,s->data,s->words*sizeof(*s->data));memcpy(s->stage_basis,s->basis,s->m*sizeof(*s->basis));
    double *d=s->stage,*rhs=marionette_rhs(s,d);
    for(size_t j=0;j<count;++j){size_t k=index[j];double delta=(value[j]-rhs[k])*rhs[s->m+k];if(!isfinite(delta))return MARIONETTE_NUMERIC;
        size_t a=2u*s->n+2u*s->m+k;
        for(size_t i=0;i<s->m;++i){double *r=marionette_row(s,d,i);r[s->cols]+=r[a]*delta;if(!isfinite(r[s->cols]))return MARIONETTE_NUMERIC;}
        rhs[k]=value[j];}
    size_t pivots;marionette_status st=marionette_optimize(s,d,s->stage_basis,true,&pivots);
    if(st!=MARIONETTE_OK)return st;
    st=marionette_check(s,d,s->stage_basis);if(st==MARIONETTE_OK)marionette_commit(s,pivots);return st;
}
static inline marionette_status marionette_edit_rhs(marionette_solver *s,size_t index,double value)
{return marionette_edit_rhs_many(s,&index,&value,1);}
/* Read one unrestricted variable. No allocation or solver mutation. */
static inline marionette_status marionette_value(const marionette_solver *s,size_t index,double *out)
{
    if(!s||!s->ready)return MARIONETTE_STATE;
    if(!out||index>=s->n)return MARIONETTE_INVALID;
    double v=0.0;
    for(size_t i=0;i<s->m;++i){double rhs=fmax(0.0,marionette_crow(s,s->data,i)[s->cols]);if(s->basis[i]==2u*index)v+=rhs;else if(s->basis[i]==2u*index+1u)v-=rhs;}
    if(!isfinite(v))return MARIONETTE_NUMERIC;
    *out=v;return MARIONETTE_OK;
}
/* Independent original-row residual diagnostics. Supply the same coefficient,
 * relation, strength and weight rows used to build the solver, with CURRENT
 * RHS values after edits. Borrowed rows and n-double scratch must be disjoint
 * from the solver and output. Output unchanged on error; scratch may change.
 * This measures floating-point residuals, not a proof of feasibility. */
typedef struct marionette_diagnostics {
    double max_required_abs,max_required_scaled;
    double soft_cost[3]; /* strong, medium, weak */
} marionette_diagnostics;
static inline marionette_status marionette_residuals(const marionette_solver *s,
    const marionette_constraint *rows,size_t count,double *values,size_t capacity,
    marionette_diagnostics *out)
{
    if(!s||!s->ready)return MARIONETTE_STATE;
    if(!rows||!values||!out||count!=s->m)return MARIONETTE_INVALID;
    if(capacity<s->n)return MARIONETTE_CAPACITY;
    for(size_t j=0;j<s->n;++j){marionette_status st=marionette_value(s,j,values+j);if(st!=MARIONETTE_OK)return st;}
    marionette_diagnostics d={0};
    const double *rhs=s->data+s->m*s->stride+4u*s->cols;
    for(size_t i=0;i<count;++i){const marionette_constraint *c=&rows[i];
        if(!c->coeff||!isfinite(c->rhs)||c->rhs!=rhs[i]||
           (unsigned)c->relation>MARIONETTE_GE||(unsigned)c->strength>MARIONETTE_WEAK||
           (c->strength!=MARIONETTE_REQUIRED&&(!isfinite(c->weight)||c->weight<=MARIONETTE_EPS)))return MARIONETTE_INVALID;
        double r=-c->rhs,scale=fabs(c->rhs);
        for(size_t j=0;j<s->n;++j){if(!isfinite(c->coeff[j]))return MARIONETTE_INVALID;
            double term=c->coeff[j]*values[j];r+=term;scale+=fabs(term);
            if(!isfinite(r)||!isfinite(scale))return MARIONETTE_NUMERIC;}
        double v=c->relation==MARIONETTE_EQ?fabs(r):fmax(0.0,c->relation==MARIONETTE_LE?r:-r);
        if(c->strength==MARIONETTE_REQUIRED){d.max_required_abs=fmax(d.max_required_abs,v);d.max_required_scaled=fmax(d.max_required_scaled,v/fmax(1.0,scale));}
        else{size_t k=(size_t)c->strength-1u;d.soft_cost[k]+=c->weight*v;if(!isfinite(d.soft_cost[k]))return MARIONETTE_NUMERIC;}
    }
    *out=d;return MARIONETTE_OK;
}
#undef MARIONETTE_EPS
#endif
