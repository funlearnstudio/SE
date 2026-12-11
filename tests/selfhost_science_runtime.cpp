#include "se_bootstrap_runtime.hpp"
#include <cassert>
int main(){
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
