#pragma once

#include <utility>
#include <stdexcept>
#include <string>
#include <vector>

namespace se_diagnostic {
struct SourcePos { int line=1; int column=1; };

class Error : public std::runtime_error {
public:
  Error(SourcePos pos, std::string message, std::string hint = {},
        std::string code = "SE000", std::string subject = {}, std::string suggestion = {})
      : std::runtime_error(std::move(message)), pos_(pos), hint_(std::move(hint)),
        code_(std::move(code)), subject_(std::move(subject)), suggestion_(std::move(suggestion)) {}
  SourcePos pos() const { return pos_; }
  const std::string& hint() const { return hint_; }
  const std::string& code() const { return code_; }
  const std::string& subject() const { return subject_; }
  const std::string& suggestion() const { return suggestion_; }
private:
  SourcePos pos_;
  std::string hint_, code_, subject_, suggestion_;
};

// Scope-aware, conservative spelling suggestions (including transpositions).
std::vector<std::string> similar_names(const std::string& name, const std::vector<std::string>& candidates);
Error unknown_name(SourcePos pos, const std::string& name, const std::vector<std::string>& candidates);
Error unknown_member(SourcePos pos, const std::string& owner, const std::string& name,
                     const std::vector<std::string>& candidates, bool method=false);
std::string format_error(const Error& error, const std::string& source);
std::string format_error(const Error& error, const std::string& source, bool color);

} // namespace se_diagnostic


#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>
#include <utility>
#if !defined(__EMSCRIPTEN__)
# ifdef _WIN32
#  ifndef NOMINMAX
#   define NOMINMAX
#  endif
#  include <windows.h>
# else
#  include <unistd.h>
# endif
#endif

namespace se_diagnostic {
namespace {
std::size_t distance(const std::string& a,const std::string& b) {
  std::vector<std::size_t> previous(b.size()+1), current(b.size()+1), older(b.size()+1);
  for(std::size_t j=0;j<=b.size();++j)previous[j]=j;
  for(std::size_t i=1;i<=a.size();++i){
    current[0]=i;
    for(std::size_t j=1;j<=b.size();++j){
      const bool same=std::tolower(static_cast<unsigned char>(a[i-1]))==std::tolower(static_cast<unsigned char>(b[j-1]));
      current[j]=std::min({previous[j]+1,current[j-1]+1,previous[j-1]+(same?0:1)});
      if(i>1&&j>1&&a[i-1]==b[j-2]&&a[i-2]==b[j-1])current[j]=std::min(current[j],older[j-2]+1);
    }
    older.swap(previous);previous.swap(current);
  }
  return previous.back();
}
bool identifier(char c){return std::isalnum(static_cast<unsigned char>(c))||c=='_';}
bool terminal_color(){
#ifdef __EMSCRIPTEN__
  return false;
#else
  if(std::getenv("NO_COLOR"))return false;
  if(const char* mode=std::getenv("SE_COLOR")){
    if(std::string(mode)=="never")return false;
    if(std::string(mode)=="always")return true;
  }
# ifdef _WIN32
  auto handle=GetStdHandle(STD_ERROR_HANDLE);
  DWORD mode=0;
  return GetConsoleMode(handle,&mode)&&SetConsoleMode(handle,mode|ENABLE_VIRTUAL_TERMINAL_PROCESSING);
# else
  if(const char* term=std::getenv("TERM");term&&std::string(term)=="dumb")return false;
  return isatty(STDERR_FILENO)!=0;
# endif
#endif
}
std::string fallback_hint(const std::string& message) {
  if(message.find("closing quote")!=std::string::npos)return "Close the Text literal with a double quote, for example: say \"Hello\".";
  if(message.find("bracket")!=std::string::npos)return "Match every opening '(' or '[' with its corresponding ')' or ']'.";
  if(message.find("indent")!=std::string::npos||message.find("Indent")!=std::string::npos)return "Use four spaces for each block level and align statements in the same block.";
  if(message.find("Bool condition")!=std::string::npos||message.find("condition needs Bool")!=std::string::npos)return "Write a comparison such as x != 0, or use true/false.";
  if(message.find("index needs Int")!=std::string::npos)return "Use an integer position, such as items[0]. List indexes start at zero.";
  if(message.find("Map key")!=std::string::npos)return "Use a Text key, for example values[\"name\"].";
  if(message.find("sized List")!=std::string::npos)return "Use integer dimensions, for example items[10]:Int = [].";
  return {};
}
}
inline std::vector<std::string> similar_names(const std::string& name,const std::vector<std::string>& candidates){
  if(name.empty()||name.size()>128)return {};
  const std::size_t limit=name.size()<=2?0:name.size()<=5?1:name.size()<=9?2:3;
  std::vector<std::pair<std::size_t,std::string>> ranked;
  for(const auto& candidate:candidates){
    if(candidate==name||candidate.empty()||candidate.size()>128)continue;
    const auto delta=candidate.size()>name.size()?candidate.size()-name.size():name.size()-candidate.size();
    if(delta>limit)continue;
    auto d=distance(name,candidate);
    if(d<=limit)ranked.emplace_back(d,candidate);
  }
  std::sort(ranked.begin(),ranked.end());
  std::vector<std::string> out;
  for(const auto& entry:ranked){
    if(!ranked.empty()&&entry.first!=ranked.front().first)break;
    if(std::find(out.begin(),out.end(),entry.second)==out.end())out.push_back(entry.second);
    if(out.size()==3)break;
  }
  return out;
}
inline Error unknown_name(SourcePos pos,const std::string& name,const std::vector<std::string>& candidates){
  auto matches=similar_names(name,candidates);
  std::string hint="Define the name before using it, check its spelling and capitalization, or check whether it is in the current scope.";
  if(matches.size()>1){hint+=" Possible matches:";for(auto& m:matches)hint+=" "+m;hint+=".";}
  return Error(pos,"Unknown name '"+name+"'. No variable, function, type or imported module with this name is visible here.",hint,"SE2001",name,matches.size()==1?matches.front():"");
}
inline Error unknown_member(SourcePos pos,const std::string& owner,const std::string& name,const std::vector<std::string>& candidates,bool method){
  auto matches=similar_names(name,candidates);
  std::string hint="Check the spelling and use value.help to inspect available members.";
  if(matches.size()>1){hint+=" Possible matches:";for(auto& m:matches)hint+=" "+m;hint+=".";}
  return Error(pos,owner+" has no "+(method?"method":"member")+" named '"+name+"'.",hint,"SE2002",name,matches.size()==1?matches.front():"");
}
inline std::string format_error(const Error& e,const std::string& source){return format_error(e,source,terminal_color());}
inline std::string format_error(const Error& e,const std::string& source,bool color){
  auto paint=[&](const std::string& text,const char* style){return color?std::string(style)+text+"\033[0m":text;};
  std::istringstream in(source);std::string line;int n=1;
  while(n<e.pos().line&&std::getline(in,line))++n;
  if(!std::getline(in,line))line.clear();
  if(!line.empty()&&line.back()=='\r')line.pop_back();
  std::size_t offset=std::min<std::size_t>(line.size(),static_cast<std::size_t>(std::max(0,e.pos().column-1))), width=1;
  if(!e.subject().empty()){
    auto at=line.find(e.subject(),offset);
    while(at!=std::string::npos&&((at>0&&identifier(line[at-1]))||(at+e.subject().size()<line.size()&&identifier(line[at+e.subject().size()]))))at=line.find(e.subject(),at+1);
    if(at!=std::string::npos){offset=at;width=e.subject().size();}
  } else if(offset<line.size()&&identifier(line[offset])){
    while(offset+width<line.size()&&identifier(line[offset+width]))++width;
  }
  auto visual=[](const std::string& s){std::string out;for(char c:s){if(c=='\t')out+="    ";else out+=c;}return out;};
  const auto prefix=visual(line.substr(0,offset));
  const auto marked=visual(line.substr(offset,width));
  const auto number=std::to_string(e.pos().line);
  const auto indent=std::string(number.size(),' ');
  std::ostringstream out;
  out<<paint("Error on line "+number+", column "+std::to_string(prefix.size()+1)+" ["+e.code()+"]","\033[1;31m")<<"\n\n";
  out<<paint(e.what(),"\033[1m")<<"\n\n";
  if(!line.empty()){
    out<<paint(number+" | ","\033[90m")<<prefix<<paint(marked,"\033[1;31m")<<visual(line.substr(std::min(line.size(),offset+width)))<<"\n";
    out<<paint(indent+" | ","\033[90m")<<std::string(prefix.size(),' ')<<paint("^"+std::string(std::max<std::size_t>(1,marked.size())-1,'~'),"\033[1;31m")<<"\n";
  }
  if(!e.suggestion().empty())out<<"\n"<<paint("Did you mean: ","\033[1;33m")<<"'"<<e.suggestion()<<"'?\n";
  const auto hint=e.hint().empty()?fallback_hint(e.what()):e.hint();
  if(!hint.empty())out<<"\n"<<paint("Try: ","\033[1;36m")<<hint<<"\n";
  return out.str();
}
}

// The SE lexer/parser/checker emits a structured record. Reuse the reference
// renderer and spelling algorithm without linking the production compiler.
inline void se_report_exception(const std::exception& exception) {
    const std::string message=exception.what();
    const std::string marker="@SE-DIAG:";
    if(message.starts_with(marker)&&!se_getenv("SE_SELFHOST_SOURCE").empty()){
        try {
            auto fields=se_json_parse(message.substr(marker.size()));
            if(fields.size()<6)throw std::runtime_error("Invalid diagnostic record.");
            se_diagnostic::SourcePos position{std::stoi(fields[0]),std::stoi(fields[1])};
            std::vector<std::string> candidates;
            for(std::size_t i=6;i<fields.size();++i)candidates.push_back(fields[i]);
            const auto error=fields[2]=="SE2001"
                ?se_diagnostic::unknown_name(position,fields[5],candidates)
                :se_diagnostic::Error(position,fields[3],fields[4],fields[2],fields[5]);
            std::cerr<<se_diagnostic::format_error(error,se_read(se_getenv("SE_SELFHOST_SOURCE")));
            return;
        }catch(const std::exception&){ /* Preserve original error below. */ }
    }
    std::cerr<<message<<'\n';
}
