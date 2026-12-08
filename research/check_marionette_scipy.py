#!/usr/bin/env python3
"""Optional independent HiGHS oracle, not a library dependency.
Run: python research/check_marionette_scipy.py /path/to/marionette_oracle_driver
"""
import sys, subprocess
import numpy as np
from scipy.optimize import linprog
rng=np.random.default_rng(8123)

def solve(rows,n):
    soft=[i for i,r in enumerate(rows) if r[1]]; dim=n+len(soft)
    ub=[]; u=[]; eq=[]; e=[]; costs=np.zeros((3,dim))
    for i,(rel,strength,weight,rhs,coeff) in enumerate(rows):
        a=np.zeros(dim);a[:n]=coeff
        if strength:
            j=n+soft.index(i);costs[strength-1,j]=weight
            if rel in (0,1):
                v=a.copy();v[j]=-1;ub.append(v);u.append(rhs)
            if rel in (0,2):
                v=-a;v[j]=-1;ub.append(v);u.append(-rhs)
        elif rel==0: eq.append(a);e.append(rhs)
        else:
            sign=1 if rel==1 else -1;ub.append(sign*a);u.append(sign*rhs)
    opt=[]
    for c in costs:
        res=linprog(c,A_ub=ub or None,b_ub=u or None,A_eq=eq or None,b_eq=e or None,bounds=[(None,None)]*n+[(0,None)]*len(soft),method='highs')
        if res.status==2:return None
        if not res.success:raise RuntimeError(res.message)
        val=float(c@res.x);opt.append(val)
        if np.any(c):eq.append(c);e.append(val)
    return np.array(opt)

def verify(rows,n,line):
    fields=line.split();status=int(fields[0]);opt=solve(rows,n)
    if opt is None:
        assert status==3,(status,rows,line)
        return False
    assert status==0,(status,rows,line,opt)
    x=np.array(list(map(float,fields[1:])));assert len(x)==n
    cost=np.zeros(3)
    for rel,strength,weight,rhs,coeff in rows:
        r=float(np.dot(coeff,x)-rhs)
        violation=abs(r) if rel==0 else max(0,r if rel==1 else -r)
        if strength:cost[strength-1]+=weight*violation
        else:assert violation<=1e-6,(rows,x,violation)
    assert np.allclose(cost,opt,atol=1e-5,rtol=1e-7),(rows,x,cost,opt)
    return True

def main():
    cases=[];payload=[]
    for _ in range(160):
        n=int(rng.integers(1,5));m=2*n+6;rows=[]
        for i in range(n):
            a=np.eye(n,dtype=int)[i].tolist();rows += [(2,0,0,-10,a),(1,0,0,10,a)]
        for j in range(6):
            rel=int(rng.integers(0,3));strength=int(rng.integers(1,4));weight=int(rng.integers(1,5));rhs=int(rng.integers(-20,21));a=rng.integers(-3,4,n).tolist()
            if j==0: strength=0;rhs=0 # origin remains feasible initially
            rows.append((rel,strength,weight,rhs,a))
        edits=[(int(rng.integers(0,m)),int(rng.integers(-25,26))) for _ in range(5)]
        payload.append(f'{n} {m} {len(edits)}');payload += [' '.join(map(str,[*r[:4],*r[4]])) for r in rows];payload += [f'{i} {v}' for i,v in edits];cases.append((n,rows,edits))
    lines=iter(subprocess.run([sys.argv[1]],input='\n'.join(payload)+'\n',text=True,capture_output=True,check=True).stdout.splitlines());ok=bad=0
    for n,rows,edits in cases:
        assert verify(rows,n,next(lines));ok+=1
        for i,v in edits:
            candidate=rows.copy();r=rows[i];candidate[i]=(*r[:3],v,r[4]);success=verify(candidate,n,next(lines))
            if success:rows=candidate;ok+=1
            else:bad+=1
    assert next(lines,None) is None
    print(f'HiGHS oracle: {ok} feasible, {bad} infeasible, {ok+bad} total cases matched')
if __name__=='__main__':main()
