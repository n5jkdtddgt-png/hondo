import numpy as np
from scipy.optimize import least_squares, minimize
lo,hi=16.,640.
f=np.geomspace(lo,hi,600)
ph=lambda p:sum(-2*np.arctan(f/abs(x)) for x in p)
for n in (3,4,5):
    x0=np.log(np.geomspace(lo/6,hi*6,2*n))
    def err(x):
        p=np.exp(np.sort(x)); return np.degrees(ph(p[0::2])-ph(p[1::2]))+90
    x=x0
    for P in (2,8,40):
        x=minimize(lambda x:np.sum(np.abs(err(x))**P)**(1/P),x,method='Nelder-Mead',options=dict(maxiter=60000,maxfev=60000,xatol=1e-9,fatol=1e-9)).x
    p=np.exp(np.sort(x)); e=np.max(np.abs(err(x)))
    print(n,'max err deg',e,'image dB',20*np.log10(np.tan(np.radians(e/2))))
    print(' A',p[0::2],'\n B',p[1::2])
    w=lambda ps,ff:sum(2*(1/q)/(1+(ff/q)**2)/(2*np.pi) for q in ps)*1e3
    print(' group delay ms @40,60,100,200', [round(w(p[0::2],q),2) for q in (40,60,100,200)])
# crest factor of harmonic sum vs phases
a=np.array([1.0,.85,.55,.32,.18]); a/=np.sqrt((a**2).sum()); print('weights',a)
t=np.arange(4096)/4096*2*np.pi
def crest(ph): return np.max(np.abs(sum(ai*np.cos((k+2)*t+p) for k,(ai,p) in enumerate(zip(a,ph)))))
rng=np.random.default_rng(1); best=min((minimize(crest,rng.uniform(0,2*np.pi,5),method='Nelder-Mead') for _ in range(40)),key=lambda r:r.fun)
print('aligned peak',crest(np.zeros(5)),'best',best.fun,np.mod(best.x,2*np.pi))
