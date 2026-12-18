"""System Python: swing windows from swings.json (peak tip speed, plane by Newell normal, mean height, sweep yaw)."""
import json, math, sys
R = json.load(open(sys.argv[1] if len(sys.argv) > 1 else "swings.json"))
sub=lambda a,b:(a[0]-b[0],a[1]-b[1],a[2]-b[2]); cross=lambda a,b:(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
norm=lambda a:math.sqrt(sum(x*x for x in a)); unit=lambda a:tuple(x/max(1e-9,norm(a)) for x in a)
for r in R:
    S=r["samples"]; key=sys.argv[2] if len(sys.argv)>2 else "tip"
    sp=[0.0]+[norm(sub(S[i][key],S[i-1][key]))/max(1e-6,S[i]["t"]-S[i-1]["t"]) for i in range(1,len(S))]
    # smooth
    sm=[sum(sp[max(0,i-2):i+3])/len(sp[max(0,i-2):i+3]) for i in range(len(sp))]
    peaks=[i for i in range(2,len(sm)-2) if sm[i]>=max(sm[i-2:i+3]) and sm[i]>0.35*max(sm)]
    # merge close peaks
    P=[]
    for i in peaks:
        if P and S[i]["t"]-S[P[-1]]["t"]<0.08:
            if sm[i]>sm[P[-1]]: P[-1]=i
        else: P.append(i)
    print("== %s %s %s hit %.3f len %.2f  notifies %s"%(r["hero"],r["slot"],r["clip"],r["hit"],r["len"],r["notifies"]))
    for i in P:
        lo=i
        while lo>0 and sm[lo-1]>0.5*sm[i]: lo-=1
        hi=i
        while hi<len(sm)-1 and sm[hi+1]>0.5*sm[i]: hi+=1
        pts=[S[k][key] for k in range(lo,hi+1)]
        c=tuple(sum(p[j] for p in pts)/len(pts) for j in range(3))
        n=(0,0,0)
        for a,b in zip(pts,pts[1:]): n=tuple(x+y for x,y in zip(n,cross(sub(a,c),sub(b,c))))
        nn=unit(n)
        arc=sum(norm(sub(b,a)) for a,b in zip(pts,pts[1:]))
        tilt=math.degrees(math.acos(min(1,abs(nn[2]))))   # 0 = horizontal swing plane
        d=sub(pts[-1],pts[0]); yaw=math.degrees(math.atan2(d[1],d[0]))
        p=S[i][key]
        print("  swing t %.3f [%.3f-%.3f] speed %5.0f cm/s arc %4.0f cm  tip@peak (%.0f,%.0f,%.0f) meanZ %.0f  normal (%.2f,%.2f,%.2f) tilt %.0f deg  chord yaw %.0f  %s"%(
            S[i]["t"],S[lo]["t"],S[hi]["t"],sm[i],arc,p[0],p[1],p[2],c[2],nn[0],nn[1],nn[2],tilt,yaw,"CCW(top view)" if nn[2]>0 else "CW(top view)"))
