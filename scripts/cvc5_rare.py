#!/usr/bin/env python3
# cvc5 RARE rewrite files (define-rule, define-cond-rule) -> Carcara declare-rare-rule (TASK.md 10.6).
# Usage: scripts/cvc5_rare.py cvc5/src/theory/{arith,booleans,builtin,uf,arrays}/rewrites > certify/cvc5-<version>.rare
# (prepend the header of certify/cvc5-1.3.1.rare). Not used by the gate.
import sys,re
def tok(s):
    s=re.sub(r';[^\n]*','',s)
    return re.findall(r'\(|\)|[^\s()]+',s)
def parse(ts):
    out=[];st=[out]
    for t in ts:
        if t=='(':
            n=[];st[-1].append(n);st.append(n)
        elif t==')': st.pop()
        else: st[-1].append(t)
    return out
def show(x):
    return x if isinstance(x,str) else '('+' '.join(show(y) for y in x)+')'
def subst(x,m):
    if isinstance(x,str): return m.get(x,x)
    return [subst(y,m) for y in x]
rules=[];skipped=[]
for f in sys.argv[1:]:
    for d in parse(tok(open(f).read())):
        if not d or d[0] not in ('define-rule','define-cond-rule'): 
            if d and d[0]=='define-rule*': skipped.append(d[1])
            continue
        name=d[1]; params=d[2]; rest=d[3:]
        defs={}
        if rest and isinstance(rest[0],list) and rest[0] and rest[0][0]=='def':
            for b in rest[0][1:]:
                defs[b[0]]=subst(b[1],defs)
            rest=rest[1:]
        rest=[subst(r,defs) for r in rest]
        if d[0]=='define-cond-rule': cond,lhs,rhs=rest
        else: cond=None; lhs,rhs=rest
        ps=[];bad=False
        for p in params:
            srt=p[1]
            if srt=='?': srt='Int'
            if isinstance(srt,str) and srt.startswith('?'): bad=True
            if not isinstance(srt,str) and any(isinstance(z,str) and z.startswith('?') for z in srt): bad=True
            ps.append([p[0],srt]+p[2:])
        s=show(lhs)+show(rhs)+(show(cond) if cond else '')
        if 'Real' in show(params) or '/' in s or 'to_real' in s or 'to_int' in s: bad=True
        if bad or '_total' in s or '@' in s.replace('@list',''): skipped.append(name); continue
        r='(declare-rare-rule %s %s\n  :args (%s)\n'%(name,show(ps),' '.join(p[0] for p in params))
        if cond:
            cs=cond[1:] if isinstance(cond,list) and cond[0]=='and' else [cond]
            pr=[]
            for c in cs:
                if isinstance(c,list) and (c[0]=='=' and len(c)==3 or c[0]=='not' and isinstance(c[1],list) and c[1][0]=='=' and len(c[1])==3): pr.append(show(c))
                else: pr.append('(= %s true)'%show(c))
            r+='  :premises (%s)\n'%' '.join(pr)
        r+='  :conclusion (= %s %s)\n)\n'%(show(lhs),show(rhs))
        rules.append(r)
sys.stdout.write(''.join(rules))
sys.stderr.write('rules %d skipped %d\n'%(len(rules),len(skipped)))
