// Only the lexer, parser and Web generators are linked. No native SE execution.
#include "s/component_web.hpp"
#include "s/web_compiler.hpp"
#include "s/lexer.hpp"
#include "s/parser.hpp"
#include "s/error.hpp"
#include <emscripten.h>
#include <string>

namespace {
std::string quote(const std::string& value) {
  std::string out="\"";
  const char* hex="0123456789abcdef";
  for(unsigned char c:value) {
    if(c=='"' || c=='\\') { out+='\\'; out+=static_cast<char>(c); }
    else if(c<32) { out+="\\u00"; out+=hex[c>>4]; out+=hex[c&15]; }
    else out+=static_cast<char>(c);
  }
  return out+"\"";
}
}
extern "C" EMSCRIPTEN_KEEPALIVE const char* se_web_compile(const char* input) {
  static std::string result;
  const std::string source=input?input:"";
  try {
    if(source.size()>128*1024) throw s::Error({1,1},"Web source exceeds the browser compiler's 128 KiB limit.");
    s::Lexer lexer(source);
    s::Parser parser(lexer.scan());
    auto program=parser.parse();
    auto bundle=s::has_component_web(program)?s::ComponentWebCompiler{}.generate(program):s::WebCompiler{}.generate(program);
    result="{\"html\":"+quote(bundle.html)+",\"css\":"+quote(bundle.css)+",\"js\":"+quote(bundle.js)+",\"ts\":"+quote(bundle.ts)+"}";
  } catch(const s::Error& error) {
    result="{\"error\":"+quote(s::format_error(error,source))+"}";
  } catch(const std::exception& error) {
    result="{\"error\":"+quote(error.what())+"}";
  }
  return result.c_str();
}
