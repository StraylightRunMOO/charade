/* Independent LP comparison driver. Input n m edits, then constraints
 * relation strength weight rhs coefficients, then edit index rhs pairs. */
#include "marionette.h"
#include <stdio.h>
#include <stdlib.h>
#define N 8
#define M 24
static double data[8192],stage[8192],coeff[M][N];
static uint32_t b[M],sb[M];
static marionette_constraint rows[M];
static void output(marionette_solver *s,marionette_status st)
{
    printf("%d",(int)st);
    if(st==MARIONETTE_OK)for(size_t i=0;i<s->n;++i){double v;if(marionette_value(s,i,&v)!=MARIONETTE_OK)exit(2);printf(" %.17g",v);}
    putchar('\n');
}
int main(void)
{
    size_t n,m,edits;
    while(scanf("%zu %zu %zu",&n,&m,&edits)==3){if(!n||n>N||!m||m>M)return 2;
        for(size_t i=0;i<m;++i){int rel,str;double w,rhs;if(scanf("%d %d %lf %lf",&rel,&str,&w,&rhs)!=4)return 2;
            for(size_t j=0;j<n;++j)if(scanf("%lf",&coeff[i][j])!=1)return 2;
            rows[i]=(marionette_constraint){coeff[i],rhs,(marionette_relation)rel,(marionette_strength)str,w};}
        marionette_solver s;marionette_status st=marionette_init(&s,n,m,data,stage,sizeof data/sizeof *data,b,sb,M,20000);if(st!=MARIONETTE_OK)return 2;
        output(&s,marionette_build(&s,rows,m));for(size_t k=0;k<edits;++k){size_t i;double v;if(scanf("%zu %lf",&i,&v)!=2)return 2;output(&s,marionette_edit_rhs(&s,i,v));}
    }return 0;
}
