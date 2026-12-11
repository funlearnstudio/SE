// Included by main.cpp inside its private namespace. Shared commands retain
// their public output; compiler-sensitive operations call only Selfhost.
namespace fs=std::filesystem;
struct SelfhostTemp {
  fs::path path;
  SelfhostTemp(){
    auto base=fs::temp_directory_path();
    std::random_device random;
    for(int i=0;i<32;++i){
      path=base/("se-selfhost-"+std::to_string(random())+"-"+std::to_string(random()));
      std::error_code error;
      if(fs::create_directory(path,error))return;
    }
    throw std::runtime_error("Could not create a Selfhost temporary directory.");
  }
  ~SelfhostTemp(){std::error_code error;fs::remove_all(path,error);}
};
struct SelfhostEnvironment {
  std::map<std::string,std::optional<std::string>> saved;
  void set(const std::string& name,const std::string& value){
    if(!saved.count(name)){
      const char* old=std::getenv(name.c_str());
      saved.emplace(name,old?std::optional<std::string>(old):std::nullopt);
    }
#ifdef _WIN32
    if(_putenv_s(name.c_str(),value.c_str())!=0)throw std::runtime_error("Could not set "+name);
#else
    if(setenv(name.c_str(),value.c_str(),1)!=0)throw std::runtime_error("Could not set "+name);
#endif
  }
  ~SelfhostEnvironment(){
    for(const auto& [name,old]:saved){
#ifdef _WIN32
      _putenv_s(name.c_str(),old?old->c_str():"");
#else
      if(old)setenv(name.c_str(),old->c_str(),1);else unsetenv(name.c_str());
#endif
    }
  }
};
int selfhost_child(const std::vector<std::string>& args,const fs::path& captured={},bool empty_input=false){
  std::vector<const char*> argv;
  for(const auto& arg:args)argv.push_back(arg.c_str());
  argv.push_back(nullptr);
  std::cout.flush();std::cerr.flush();
#ifdef _WIN32
  int old_output=-1,old_input=-1;
  if(!captured.empty()){
    old_output=_dup(1);
    if(!std::freopen(captured.string().c_str(),"wb",stdout)){if(old_output>=0)_close(old_output);throw std::runtime_error("Cannot capture child output.");}
  }
  if(empty_input){old_input=_dup(0);if(!std::freopen("NUL","rb",stdin))throw std::runtime_error("Cannot open empty input.");}
  auto code=_spawnvp(_P_WAIT,args[0].c_str(),argv.data());
  if(old_output>=0){std::fflush(stdout);_dup2(old_output,1);_close(old_output);}
  if(old_input>=0){_dup2(old_input,0);_close(old_input);}
  return code<0?1:static_cast<int>(code);
#else
  const auto pid=fork();
  if(pid<0)throw std::runtime_error("Could not start child process.");
  if(pid==0){
    if(!captured.empty()){
      int fd=open(captured.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
      if(fd<0||dup2(fd,STDOUT_FILENO)<0)_exit(126);
      close(fd);
    }
    if(empty_input){int fd=open("/dev/null",O_RDONLY);if(fd<0||dup2(fd,STDIN_FILENO)<0)_exit(126);close(fd);}
    std::vector<char*> mutable_argv;
    for(auto a:argv)mutable_argv.push_back(const_cast<char*>(a));
    execvp(mutable_argv[0],mutable_argv.data());
    _exit(errno==ENOENT?127:126);
  }
  int status=0;
  while(waitpid(pid,&status,0)<0){if(errno!=EINTR)throw std::runtime_error("Could not wait for child process.");}
  if(WIFEXITED(status))return WEXITSTATUS(status);
  return WIFSIGNALED(status)?128+WTERMSIG(status):1;
#endif
}
fs::path selfhost_binary(){
  if(const char* setting=std::getenv("SE_SELFHOST_COMPILER");setting&&*setting){
    auto file=fs::absolute(setting);if(fs::is_regular_file(file))return file;
    throw std::runtime_error("SE_SELFHOST_COMPILER does not name a regular file: "+file.string());
  }
#ifdef _WIN32
  const auto name="se-selfhost.exe";
#else
  const auto name="se-selfhost";
#endif
  auto file=executable_path().parent_path()/name;
  if(fs::is_regular_file(file))return file;
  throw std::runtime_error("Independent SE Selfhost compiler is not installed. Build and verify it with tests/selfhost_stage2.py first, or set SE_SELFHOST_COMPILER.");
}
fs::path selfhost_headers(){
  if(const char* setting=std::getenv("SE_SELFHOST_RUNTIME");setting&&*setting){
    auto root=fs::absolute(setting);
    if(fs::is_regular_file(root/"se_bootstrap_runtime.hpp"))return root;
    throw std::runtime_error("SE_SELFHOST_RUNTIME does not contain se_bootstrap_runtime.hpp.");
  }
  auto root=executable_path().parent_path().parent_path()/"share/se/selfhost";
  if(fs::is_regular_file(root/"se_bootstrap_runtime.hpp"))return root;
#ifdef S_SOURCE_ROOT
  root=fs::path(S_SOURCE_ROOT)/"selfhost";
  if(fs::is_regular_file(root/"se_bootstrap_runtime.hpp"))return root;
#endif
  throw std::runtime_error("SE Selfhost runtime headers are missing. Reinstall the complete package.");
}
int selfhost_emit(const fs::path& source,const fs::path& output,const std::string& target){
  (void)read_file(source);
  SelfhostEnvironment environment;
  environment.set("SE_SELFHOST_SOURCE",fs::absolute(source).string());
  environment.set("SE_SELFHOST_OUTPUT",fs::absolute(output).string());
  environment.set("SE_SELFHOST_TARGET",target);
  environment.set("SE_SELFHOST_QUIET","1");
  const int code=selfhost_child({selfhost_binary().string()});
  return code;
}
int selfhost_file(const std::string& cmd,const fs::path& source,const fs::path& captured={},bool empty_input=false){
  SelfhostTemp temp;
  if(cmd=="check"||cmd=="parse"||cmd=="symbols"||cmd=="webcheck"){
    auto output=temp.path/"result.txt";
    int code=selfhost_emit(source,output,cmd);
    if(code)return code;
    if(cmd=="check")std::cout<<source.string()<<" is valid SE.\n";
    if(cmd=="webcheck")std::cout<<source.string()<<" is valid SE Web.\n";
    if(cmd=="symbols")std::cout<<read_file(output);
    return 0;
  }
  auto cpp=cmd=="build"?source:temp.path/"program.se.cpp";
  if(cmd=="build")cpp.replace_extension(".se.cpp");
  auto exe=cmd=="build"?source:temp.path/"program";
  if(cmd=="build")exe.replace_extension();
#ifdef _WIN32
  exe+=L".exe";
#endif
  int code=selfhost_emit(source,cpp,"native");
  if(code)return code;
  if(!fs::is_regular_file(cpp))throw std::runtime_error("Selfhost did not emit C++.");
  const auto level=std::getenv("SE_NATIVE_OPT")?std::string(std::getenv("SE_NATIVE_OPT")):"2";
  if(level!="0"&&level!="1"&&level!="2"&&level!="3"&&level!="s"&&level!="g")
    throw std::runtime_error("Invalid SE_NATIVE_OPT; choose 0, 1, 2, 3, s or g.");
  std::vector<std::string> args{std::getenv("CXX")?std::getenv("CXX"):"c++","-std=c++20","-O"+level,"-g0","-I",selfhost_headers().string(),cpp.string(),"-o",exe.string()};
#ifndef _WIN32
  args.push_back("-pthread");
#endif
#ifdef __linux__
  args.push_back("-ldl");
#endif
  code=selfhost_child(args);
  if(code)throw std::runtime_error("Native C++ compilation failed. Generated source kept at "+cpp.string()+". Check that a C++20 compiler is installed and that SE's native runtime bundle is complete.");
  if(cmd=="build"){fs::remove(cpp);std::cout<<"Built "<<exe.string()<<'\n';return 0;}
  return selfhost_child({fs::absolute(exe).string()},captured,empty_input);
}
std::optional<int> selfhost_dispatch(int argc,char** argv,bool selected){
  if(argc==1){
    if(selected){std::cerr<<"Selfhost REPL is not implemented yet.\n";return 1;}
    return std::nullopt;
  }
  std::string cmd=argv[1];
  if(cmd=="crun"||cmd=="cbuild"||cmd=="ccheck")return std::nullopt;
  if(cmd=="srun"||cmd=="sbuild"||cmd=="scheck"){
    selected=true;cmd=cmd.substr(1);
  }
  if(!selected)return std::nullopt;
  if((cmd=="run"||cmd=="build"||cmd=="check"||cmd=="symbols")&&argc==3)return selfhost_file(cmd,argv[2]);
  if(cmd=="web"){
    if(argc==4&&std::string(argv[2])=="check")return selfhost_file("webcheck",argv[3]);
    if((argc==4||argc==5)&&std::string(argv[2])=="build"){
      const fs::path output=argc==5?argv[4]:"dist";
      int code=selfhost_emit(argv[3],output,"web");
      if(code)return code;
      std::cout<<"Built SE website in "<<output.string()<<"\n  index.html\n  style.css\n  app.js\n  app.ts\n";return 0;
    }
  }
  if(cmd=="fmt"&&(argc==3||(argc==4&&std::string(argv[2])=="--check"))){
    const fs::path source=argv[argc-1];
    int code=selfhost_file("parse",source);if(code)return code;
    return fmt_command(source,argc==4,true);
  }
  if((cmd=="check-all"||cmd=="test")&&(argc==2||argc==3)){
    const fs::path root=argc==3?argv[2]:".";
    auto files=source_files(root);
    const bool test=cmd=="test";
    if(test)files.erase(std::remove_if(files.begin(),files.end(),[](const auto& p){return !is_test_file(p);}),files.end());
    if(files.empty()){std::cout<<(test?"No *_test.se files found under ":"No SE source files found under ")<<root.string()<<'\n';return 0;}
    std::size_t passed=0,failed=0;
    for(const auto& file:files){
      SelfhostTemp temp;
      try{
        // Avoid per-file success text; the public aggregate interface owns it.
        int code=test?selfhost_file("run",file,temp.path/"stdout",true):selfhost_emit(file,temp.path/"checked","check");
        if(code){++failed;std::cerr<<"FAIL "<<file.string()<<'\n';continue;}
        ++passed;std::cout<<"PASS "<<file.string()<<'\n';
        if(test)std::cout<<read_file(temp.path/"stdout");
      }catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<file.string()<<": "<<e.what()<<'\n';}
    }
    if(test)std::cout<<"Tests: ";else std::cout<<"Checked "<<files.size()<<" file(s): ";
    std::cout<<passed<<" passed, "<<failed<<" failed.\n";return failed?1:0;
  }
  if(cmd=="trace"||cmd=="debug"){std::cerr<<"Selfhost source-level "<<cmd<<" is not implemented yet.\n";return 1;}
  // Pure tooling is intentionally shared, not a hidden backend fallback.
  if(cmd=="lsp"){
    SelfhostEnvironment environment;environment.set("SE_BACKEND","selfhost");
    return lsp_command();
  }
  if(cmd=="--version"||cmd=="help"||cmd=="--help"||cmd=="-h"||cmd=="doctor"||cmd=="explain"||cmd=="pkg"||cmd=="new"||cmd=="bind")return std::nullopt;
  if(cmd=="srun"||cmd=="scheck"||cmd=="sbuild"||cmd=="run"||cmd=="build"||cmd=="check"||cmd=="symbols"||cmd=="web"||cmd=="fmt"||cmd=="check-all"||cmd=="test"){
    print_help();return 2;
  }
  std::cerr<<"Unknown command '"<<cmd<<"'.\n\n";print_help();return 2;
}
