// The generated source is produced by the independent SE-written compiler.
// Rename its initializer entry; reset its AST arena before every compilation.
#include <emscripten.h>
#define SE_BOOTSTRAP_WEB_ONLY 1
#define main se_web_bootstrap_init
#include "selfhost_web_generated.cpp"
#undef main
extern "C" EMSCRIPTEN_KEEPALIVE const char* se_web_compile(const char* input) {
  static std::string result;
  try {
    std::string source=input?input:"";
    if(source.size()>128*1024)throw std::runtime_error("Web source exceeds 128 KiB.");
    if(se_web_bootstrap_init()!=0)throw std::runtime_error("Selfhost initialization failed.");
    auto bundle=se_user_wasmZucompile(source);
    if(bundle.size()!=4)throw std::runtime_error("Invalid Web bundle.");
    result="{\"html\":"+se_json_stringify(bundle[0])+",\"css\":"+se_json_stringify(bundle[1])+",\"js\":"+se_json_stringify(bundle[2])+",\"ts\":"+se_json_stringify(bundle[3])+"}";
  }catch(const std::exception& e){
    result="{\"error\":"+se_json_stringify(std::string(e.what()))+"}";
  }
  return result.c_str();
}
