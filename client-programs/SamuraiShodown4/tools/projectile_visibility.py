"""Keep Hadouken edges legible against stages sharing its pale blue shades."""
import numpy as np

def outline(a,dark=1):
 a=a.copy();mask=a!=0;edge=np.zeros_like(mask)
 edge[1:]|=mask[:-1];edge[:-1]|=mask[1:]
 edge[:,1:]|=mask[:,:-1];edge[:,:-1]|=mask[:,1:]
 a[edge&~mask]=dark
 return a
