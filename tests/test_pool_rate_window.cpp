#include "../PEPEWMiner/pool_rate_window.h"
#include <cassert>
#include <cmath>
#include <limits>
int main() {
  PoolRateWindow w;
  const double a=0.0015*4294967296.0/(300.0*1000000.0);
  assert(w.mhs(0)==0.0);
  w.credit(0,98.304);
  assert(std::abs(w.mhs(0)-a)<1e-12);
  w.credit(1,196.608);
  w.credit(1,98.304);
  assert(std::abs(w.mhs(299)-4*a)<1e-12);
  assert(std::abs(w.mhs(300)-3*a)<1e-12);
  assert(w.mhs(301)==0.0);
  w.credit(301,98.304);
  w.credit(301,-1);
  w.credit(301,std::numeric_limits<double>::infinity());
  assert(std::abs(w.mhs(301)-a)<1e-12);
  assert(w.mhs(601)==0.0);
  const uint64_t later=(1ULL<<32)+123;
  w.credit(later,98.304);
  assert(std::abs(w.mhs(later)-a)<1e-12);
  assert(w.mhs(later+300)==0.0);
  w.clear();
  w.credit(1000,0.65536);
  const double f=0.65536*65536.0/(180.0*1000000.0);
  assert(std::abs(w.mhs(1179,180)-f)<1e-12);
  assert(w.mhs(1180,180)==0.0);
  assert(w.mhs(1180,300)>0.0);
  assert(w.mhs(1000,0)==0.0);
  assert(w.mhs(1000,301)==0.0);
}
