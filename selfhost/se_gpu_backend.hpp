#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace se_science_gpu {
struct Library {
#if defined(_WIN32)
 HMODULE handle=nullptr;
 explicit Library(const char* n):handle(LoadLibraryA(n)){}
 ~Library(){if(handle)FreeLibrary(handle);}
 template<class F> F symbol(const char* n){return reinterpret_cast<F>(handle?GetProcAddress(handle,n):nullptr);}
#else
 void* handle=nullptr;
 explicit Library(const char* n):handle(dlopen(n,RTLD_LAZY|RTLD_LOCAL)){}
 ~Library(){if(handle)dlclose(handle);}
 template<class F> F symbol(const char* n){return reinterpret_cast<F>(handle?dlsym(handle,n):nullptr);}
#endif
 Library(const Library&)=delete;
 Library& operator=(const Library&)=delete;
 template<class F> F need(const char* n){auto f=symbol<F>(n);if(!f)throw std::runtime_error(std::string("GPU symbol unavailable: ")+n);return f;}
};
struct Buffer {std::size_t count;explicit Buffer(std::size_t n):count(n){}virtual ~Buffer()=default;};
struct Backend {
 virtual ~Backend()=default;
 virtual std::string name() const=0;
 virtual std::shared_ptr<Buffer> allocate(std::size_t)=0;
 virtual void upload(Buffer&,const std::vector<float>&)=0;
 virtual std::vector<float> download(Buffer&)=0;
 virtual void matmul(Buffer&,Buffer&,Buffer&,std::uint32_t,std::uint32_t,std::uint32_t)=0;
};
inline void validate_size(std::size_t n){if(!n||n>10000000)throw std::runtime_error("GPU buffer size must be 1..10000000 elements.");}
#if defined(_WIN32)
#define SE_CUDA_CALL __stdcall
#else
#define SE_CUDA_CALL
#endif
#if !defined(__APPLE__)
class CUDA final:public Backend {
 using P=std::uint64_t;using H=void*;using U=unsigned int;
#if defined(_WIN32)
 Library lib{"nvcuda.dll"};
#else
 Library lib{"libcuda.so.1"};
#endif
 template<class... A> using Fn=int(SE_CUDA_CALL *)(A...);
 H ctx=nullptr,mod=nullptr,kernel=nullptr;
 Fn<H> destroy=nullptr,unload=nullptr;
 Fn<H> current=nullptr;
 Fn<P*,std::size_t> alloc=nullptr;
 Fn<P> free_mem=nullptr;
 Fn<P,const void*,std::size_t> write=nullptr;
 Fn<void*,P,std::size_t> read=nullptr;
 Fn<H,U,U,U,U,U,U,U,H,void**,void**> launch=nullptr;
 Fn<> sync=nullptr;
 static void check(int e){if(e)throw std::runtime_error("CUDA driver error "+std::to_string(e));}
 static constexpr const char* ptx=R"PTX(.version 6.0
.target sm_50
.address_size 64
.visible .entry mm(.param .u64 a,.param .u64 b,.param .u64 c,.param .u32 m,.param .u32 n,.param .u32 k){
 .reg .pred %p; .reg .b32 %r<12>; .reg .b64 %rd<12>; .reg .f32 %f<5>;
 ld.param.u64 %rd0,[a]; ld.param.u64 %rd1,[b]; ld.param.u64 %rd2,[c];
 ld.param.u32 %r0,[m]; ld.param.u32 %r1,[n]; ld.param.u32 %r2,[k];
 mov.u32 %r3,%ctaid.x; mov.u32 %r4,%ntid.x; mov.u32 %r5,%tid.x;
 mad.lo.u32 %r6,%r3,%r4,%r5; mul.lo.u32 %r7,%r0,%r1;
 setp.ge.u32 %p,%r6,%r7; @%p bra DONE;
 div.u32 %r8,%r6,%r1; rem.u32 %r9,%r6,%r1;
 mov.u32 %r10,0; mov.f32 %f0,0f00000000;
 LOOP: setp.ge.u32 %p,%r10,%r2; @%p bra STORE;
 mad.lo.u32 %r11,%r8,%r2,%r10; mul.wide.u32 %rd3,%r11,4; add.u64 %rd4,%rd0,%rd3; ld.global.f32 %f1,[%rd4];
 mad.lo.u32 %r11,%r10,%r1,%r9; mul.wide.u32 %rd5,%r11,4; add.u64 %rd6,%rd1,%rd5; ld.global.f32 %f2,[%rd6];
 fma.rn.f32 %f0,%f1,%f2,%f0; add.u32 %r10,%r10,1; bra LOOP;
 STORE: mul.wide.u32 %rd7,%r6,4; add.u64 %rd8,%rd2,%rd7; st.global.f32 [%rd8],%f0;
 DONE: ret;
})PTX";
 struct Mem:Buffer {CUDA& owner;P ptr=0;Mem(CUDA& o,std::size_t n):Buffer(n),owner(o){check(owner.current(owner.ctx));check(owner.alloc(&ptr,n*sizeof(float)));}~Mem() override{if(ptr&&owner.current(owner.ctx)==0)owner.free_mem(ptr);}};
 void cleanup() noexcept{if(ctx&&current)current(ctx);if(mod&&unload)unload(mod);if(ctx&&destroy)destroy(ctx);}
public:
 CUDA(){try{if(!lib.handle)throw std::runtime_error("NVIDIA CUDA driver not installed.");check(lib.need<Fn<U>>("cuInit")(0));int dev=0;check(lib.need<Fn<int*,int>>("cuDeviceGet")(&dev,0));destroy=lib.need<Fn<H>>("cuCtxDestroy_v2");current=lib.need<Fn<H>>("cuCtxSetCurrent");check(lib.need<Fn<H*,U,int>>("cuCtxCreate_v2")(&ctx,0,dev));unload=lib.need<Fn<H>>("cuModuleUnload");check(lib.need<Fn<H*,const void*>>("cuModuleLoadData")(&mod,ptx));check(lib.need<Fn<H*,H,const char*>>("cuModuleGetFunction")(&kernel,mod,"mm"));alloc=lib.need<Fn<P*,std::size_t>>("cuMemAlloc_v2");free_mem=lib.need<Fn<P>>("cuMemFree_v2");write=lib.need<Fn<P,const void*,std::size_t>>("cuMemcpyHtoD_v2");read=lib.need<Fn<void*,P,std::size_t>>("cuMemcpyDtoH_v2");launch=lib.need<Fn<H,U,U,U,U,U,U,U,H,void**,void**>>("cuLaunchKernel");sync=lib.need<Fn<>>("cuCtxSynchronize");}catch(...){cleanup();throw;}}
 ~CUDA() override{cleanup();}
 std::string name()const override{return "cuda";}
 std::shared_ptr<Buffer> allocate(std::size_t n)override{validate_size(n);return std::make_shared<Mem>(*this,n);}
 void upload(Buffer& x,const std::vector<float>& v)override{if(v.size()!=x.count)throw std::runtime_error("GPU upload length mismatch.");check(current(ctx));check(write(dynamic_cast<Mem&>(x).ptr,v.data(),v.size()*sizeof(float)));}
 std::vector<float> download(Buffer& x)override{std::vector<float> v(x.count);check(current(ctx));check(read(v.data(),dynamic_cast<Mem&>(x).ptr,v.size()*sizeof(float)));return v;}
 void matmul(Buffer& a,Buffer& b,Buffer& c,U m,U n,U k)override{check(current(ctx));auto x=dynamic_cast<Mem&>(a).ptr,y=dynamic_cast<Mem&>(b).ptr,z=dynamic_cast<Mem&>(c).ptr;void* args[]={&x,&y,&z,&m,&n,&k};check(launch(kernel,(m*n+255)/256,1,1,256,1,1,0,nullptr,args,nullptr));check(sync());}
};
#endif
#undef SE_CUDA_CALL
#if defined(__APPLE__)
class Metal final:public Backend {
 using H=void*;using U=std::size_t;
 struct Size{U width,height,depth;};
 Library objc{"/usr/lib/libobjc.A.dylib"};
 Library metal{"/System/Library/Frameworks/Metal.framework/Metal"};
 Library foundation{"/System/Library/Frameworks/Foundation.framework/Foundation"};
 H (*selector)(const char*)=nullptr;
 H (*cls)(const char*)=nullptr;
 H device=nullptr,pipeline=nullptr,queue=nullptr;
 template<class R,class... A> R send(H obj,const char* sel,A... args){return objc.need<R(*)(H,H,A...)>("objc_msgSend")(obj,selector(sel),args...);}
 struct Pool{Metal& o;H obj;explicit Pool(Metal& m):o(m),obj(m.send<H>(m.send<H>(m.cls("NSAutoreleasePool"),"alloc"),"init")){}~Pool(){o.send<void>(obj,"drain");}};
 struct Mem:Buffer{Metal& owner;H ptr;Mem(Metal& o,U n):Buffer(n),owner(o),ptr(o.send<H>(o.device,"newBufferWithLength:options:",n*sizeof(float),U{0})){if(!ptr)throw std::runtime_error("Metal allocation failed.");}~Mem()override{owner.send<void>(ptr,"release");}};
 void cleanup()noexcept{if(queue)send<void>(queue,"release");if(pipeline)send<void>(pipeline,"release");if(device)send<void>(device,"release");}
public:
 Metal(){try{selector=objc.need<H(*)(const char*)>("sel_registerName");cls=objc.need<H(*)(const char*)>("objc_getClass");Pool pool(*this);device=metal.need<H(*)()>("MTLCreateSystemDefaultDevice")();if(!device)throw std::runtime_error("Metal GPU unavailable.");const char* src=R"MSL(#include <metal_stdlib>
using namespace metal;
kernel void mm(device const float* a [[buffer(0)]],device const float* b [[buffer(1)]],device float* c [[buffer(2)]],constant uint* dims [[buffer(3)]],uint id [[thread_position_in_grid]]){uint m=dims[0],n=dims[1],k=dims[2];if(id>=m*n)return;uint row=id/n,col=id%n;float v=0;for(uint j=0;j<k;++j)v=fma(a[row*k+j],b[j*n+col],v);c[id]=v;})MSL";H error=nullptr;auto str=send<H>(cls("NSString"),"stringWithUTF8String:",src);auto lib=send<H>(device,"newLibraryWithSource:options:error:",str,H{},&error);if(!lib)throw std::runtime_error("Metal shader compilation failed.");auto fn=send<H>(lib,"newFunctionWithName:",send<H>(cls("NSString"),"stringWithUTF8String:","mm"));send<void>(lib,"release");if(!fn)throw std::runtime_error("Metal function missing.");pipeline=send<H>(device,"newComputePipelineStateWithFunction:error:",fn,&error);send<void>(fn,"release");if(!pipeline)throw std::runtime_error("Metal pipeline failed.");queue=send<H>(device,"newCommandQueue");if(!queue)throw std::runtime_error("Metal command queue failed.");}catch(...){cleanup();throw;}}
 ~Metal()override{cleanup();}
 std::string name()const override{return "metal";}
 std::shared_ptr<Buffer> allocate(U n)override{validate_size(n);return std::make_shared<Mem>(*this,n);}
 void upload(Buffer& x,const std::vector<float>& v)override{if(x.count!=v.size())throw std::runtime_error("GPU upload length mismatch.");std::memcpy(send<void*>(dynamic_cast<Mem&>(x).ptr,"contents"),v.data(),v.size()*sizeof(float));}
 std::vector<float> download(Buffer& x)override{std::vector<float> v(x.count);std::memcpy(v.data(),send<void*>(dynamic_cast<Mem&>(x).ptr,"contents"),v.size()*sizeof(float));return v;}
 void matmul(Buffer& a,Buffer& b,Buffer& c,std::uint32_t m,std::uint32_t n,std::uint32_t k)override{Pool pool(*this);auto cmd=send<H>(queue,"commandBuffer");if(!cmd)throw std::runtime_error("Metal command buffer failed.");auto enc=send<H>(cmd,"computeCommandEncoder");if(!enc)throw std::runtime_error("Metal compute encoder failed.");send<void>(enc,"setComputePipelineState:",pipeline);send<void>(enc,"setBuffer:offset:atIndex:",dynamic_cast<Mem&>(a).ptr,U{0},U{0});send<void>(enc,"setBuffer:offset:atIndex:",dynamic_cast<Mem&>(b).ptr,U{0},U{1});send<void>(enc,"setBuffer:offset:atIndex:",dynamic_cast<Mem&>(c).ptr,U{0},U{2});std::uint32_t dims[]={m,n,k};send<void>(enc,"setBytes:length:atIndex:",static_cast<const void*>(dims),sizeof(dims),U{3});auto width=send<U>(pipeline,"maxTotalThreadsPerThreadgroup");if(!width)throw std::runtime_error("Invalid Metal threadgroup size.");if(width>256)width=256;send<void>(enc,"dispatchThreads:threadsPerThreadgroup:",Size{U(m)*n,1,1},Size{width,1,1});send<void>(enc,"endEncoding");send<void>(cmd,"commit");send<void>(cmd,"waitUntilCompleted");if(send<U>(cmd,"status")!=4)throw std::runtime_error("Metal compute command failed.");}
};
#endif
inline std::shared_ptr<Backend> open(const std::string& name){
#if defined(__APPLE__)
 if(name=="metal")return std::make_shared<Metal>();
#else
 if(name=="cuda")return std::make_shared<CUDA>();
#endif
 throw std::runtime_error("Unsupported GPU backend: "+name);
}
struct Allocation{std::shared_ptr<Backend> owner;std::shared_ptr<Buffer> memory;};
} // namespace se_science_gpu
