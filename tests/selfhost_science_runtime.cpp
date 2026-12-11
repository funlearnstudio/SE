#include "se_bootstrap_runtime.hpp"
#include <cassert>
// The standalone GPU implementation must not reserve the SE identifier s.
SEGlobal<std::int64_t> s;
int main(){
  s=std::int64_t{10};
  assert(se_implicit_call(s)==10);
  const SEList<std::int64_t> a{1,2,3},b{2,4,6};
  assert(se_science_call<double>("numeric","dot",a,b)==28.0);
  auto c=se_science_call<SEAny>("numeric","add",a,b);
  assert(se_num(se_index(c,SEAny(std::int64_t{2})))==9.0);
  se_test_equal(c,SEList<double>{3,6,9});
  auto x=se_science_call<SEAny>("autograd","variable",std::int64_t{3});
  auto y=se_science_call<SEAny>("autograd","multiply",x,x);
  se_science_call<void>("autograd","backward",y);
  assert(se_science_call<double>("autograd","grad",x)==6.0);
  auto dims=SEList<std::int64_t>{2,2};
  auto matrix=se_science_call<SEAny>("tensor","ones",dims);
  auto product=se_science_call<SEAny>("tensor","tensor_matmul",matrix,matrix);
  assert(se_science_call<double>("tensor","sum",product)==8.0);
  auto array=se_sized_list<std::int64_t>(std::array<std::int64_t,2>{2,3});
  array[0][1]=7;
  assert(array[1][1]==0);
  assert(se_science_call<std::int64_t>("algorithm","gcd",std::int64_t{48},std::int64_t{18})==6);
  // Reproduce the emitted finite-difference expression from AI training:
  // both gradient and finite difference may come through the dynamic adapter.
  auto qgrad=SEAny(SEList<double>{-0.25});
  auto fd=SEAny(-0.25001);
  assert(std::abs(se_math_abs(fd-se_index(qgrad,std::int64_t{0}))-0.00001)<1e-12);
  assert(se_math_abs(SEAny(std::int64_t{-3}))==3.0);
  assert(se_math_pow(SEAny(2.0),3.0)==8.0);
  assert(se_math_pow(2.0,SEAny(std::int64_t{3}))==8.0);
  assert(se_math_clamp(SEAny(2.0),0.0,SEAny(1.0))==1.0);
  assert(se_math_hypot(SEAny(3.0),4.0)==5.0);
  assert(se_math_min(SEAny(3.0),2.0)==2.0);
  assert(se_math_max(3.0,SEAny(2.0))==3.0);
  assert(se_math_gcd(SEAny(std::int64_t{12}),std::int64_t{8})==4);
  assert(se_math_factorial(SEAny(std::int64_t{5}))==120);
  assert(se_math_isfinite(fd));
  for(auto bad:{SEAny(std::string("3")),SEAny(true),SEAny(SEList<double>{3.0})}){
    bool rejected=false;
    try{(void)se_math_abs(bad);}catch(const std::runtime_error& e){rejected=std::string(e.what())=="math.abs needs a number.";}
    assert(rejected);
  }
  bool rejected_num=false;
  try{(void)se_math_factorial(SEAny(3.0));}catch(const std::runtime_error&){rejected_num=true;}
  assert(rejected_num);
  // GPU availability must reflect a real backend. No assertion that hardware exists.
  for(const std::string device:{"metal","cuda"}){
    if(!se_science_call<bool>("device","available",device))continue;
    auto gpu=se_science_call<SEAny>("device","open",device);
    auto buffer=se_science_call<SEAny>("device","upload",gpu,a);
    auto values=se_science_call<SEAny>("device","download",buffer);
    assert(se_num(se_index(values,SEAny(std::int64_t{2})))==3.0);
    se_science_call<void>("device","free",buffer);
    bool failed=false;
    try{se_science_call<SEAny>("device","download",buffer);}catch(const std::exception&){failed=true;}
    assert(failed);
  }
  std::cout<<"Selfhost standalone scientific runtime tests passed.\n";
}
