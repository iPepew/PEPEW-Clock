#!/usr/bin/env python3
"""Model the fixed 30s ring calculation. Test window rollover and a 30s stall."""
class Meter:
    def __init__(self):
        self.h=[0]*30;self.d=[0]*30;self.i=0;self.n=0;self.ht=0;self.dt=0
    def sample(self,count,dt=1000):
        if self.n==30:
            self.ht-=self.h[self.i];self.dt-=self.d[self.i]
        else:self.n+=1
        self.h[self.i]=count;self.d[self.i]=dt
        self.ht+=count;self.dt+=dt;self.i=(self.i+1)%30
        return self.ht*1000/self.dt
m=Meter()
assert 19.99 < m.sample(20) < 20.01
for _ in range(29):assert abs(m.sample(20)-20)<1e-9
assert 19.99<m.sample(20)<20.01
for _ in range(15):value=m.sample(0)
assert 9.99<value<10.01,value
for _ in range(15):value=m.sample(0)
assert value==0,value
m=Meter()
for _ in range(30):value=m.sample(20,1250)
assert abs(value-16)<1e-9,value
print('PASS: sliding 30-second rate; smooth decay and time-weighted samples')