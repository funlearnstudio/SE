#include "s/checker.hpp"
#include "s/error.hpp"
#include "s/platform.hpp"
#include <algorithm>
#include <unordered_map>

namespace s {
namespace {
bool numeric(const TypeInfo& t){return t.kind==TypeKind::Int||t.kind==TypeKind::Num;}
TypeInfo list_of(TypeInfo e){TypeInfo t(TypeKind::List);t.element=std::make_shared<TypeInfo>(std::move(e));return t;}
TypeInfo set_of(TypeInfo e){TypeInfo t(TypeKind::Set);t.element=std::make_shared<TypeInfo>(std::move(e));return t;}
TypeInfo map_of(TypeInfo k,TypeInfo v){TypeInfo t(TypeKind::Map);t.key=std::make_shared<TypeInfo>(std::move(k));t.value=std::make_shared<TypeInfo>(std::move(v));return t;}
TypeInfo fn(std::vector<TypeInfo> p,TypeInfo r,bool fallible=false,bool variadic=false,std::size_t min=0){
  TypeInfo t(TypeKind::Function);t.callable=std::make_shared<FunctionSig>();t.callable->params=std::move(p);t.callable->result=std::move(r);t.callable->fallible=fallible;t.callable->variadic=variadic;t.callable->min_args=min;return t;
}
void no_type_args(const ast::TypeRef& ref,SourcePos p){if(!ref.args.empty())throw Error(p,"Type '"+ref.name+"' does not take type arguments.");}
std::shared_ptr<FunctionSig> substitute_sig(const std::shared_ptr<FunctionSig>& sig,const std::unordered_map<std::string,TypeInfo>& bindings);
TypeInfo substitute(const TypeInfo& t,const std::unordered_map<std::string,TypeInfo>& bindings){
  if(t.kind==TypeKind::Generic){auto i=bindings.find(t.name);return i==bindings.end()?t:i->second;}
  TypeInfo out=t;
  for(auto& a:out.type_args)a=substitute(a,bindings);
  if(t.element)out.element=std::make_shared<TypeInfo>(substitute(*t.element,bindings));
  if(t.key)out.key=std::make_shared<TypeInfo>(substitute(*t.key,bindings));
  if(t.value)out.value=std::make_shared<TypeInfo>(substitute(*t.value,bindings));
  if(t.callable)out.callable=substitute_sig(t.callable,bindings);
  if(t.kind==TypeKind::Object&&t.object&&!t.type_args.empty()){
    auto copy=std::make_shared<UserTypeInfo>(*t.object);
    for(auto&[name,field]:copy->fields){(void)name;field=substitute(field,bindings);}
    for(auto&[name,method]:copy->methods){(void)name;method=substitute_sig(method,bindings);}
    out.object=std::move(copy);
  }
  return out;
}
std::shared_ptr<FunctionSig> substitute_sig(const std::shared_ptr<FunctionSig>& sig,const std::unordered_map<std::string,TypeInfo>& bindings){
  auto out=std::make_shared<FunctionSig>(*sig);
  for(auto& p:out->params)p=substitute(p,bindings);
  out->result=substitute(out->result,bindings);
  out->generic_params.erase(std::remove_if(out->generic_params.begin(),out->generic_params.end(),[&](const std::string& n){return bindings.contains(n);}),out->generic_params.end());
  return out;
}
void bind_generics(const TypeInfo& expected,const TypeInfo& got,std::unordered_map<std::string,TypeInfo>& bindings,SourcePos p){
  if(expected.kind==TypeKind::Generic){
    if(got.kind==TypeKind::Unknown)return;auto i=bindings.find(expected.name);if(i==bindings.end()||i->second.kind==TypeKind::Unknown){bindings[expected.name]=got;return;}
    if(!Checker::compatible(i->second,got))throw Error(p,"Generic type '"+expected.name+"' was already inferred as "+Checker::type_text(i->second)+", but this value is "+Checker::type_text(got)+".");return;
  }
  if(expected.kind!=got.kind)return;
  if((expected.kind==TypeKind::List||expected.kind==TypeKind::Set)&&expected.element&&got.element)bind_generics(*expected.element,*got.element,bindings,p);
  if(expected.kind==TypeKind::Map){if(expected.key&&got.key)bind_generics(*expected.key,*got.key,bindings,p);if(expected.value&&got.value)bind_generics(*expected.value,*got.value,bindings,p);}
  if(expected.kind==TypeKind::Object&&expected.name==got.name&&expected.type_args.size()==got.type_args.size())for(std::size_t i=0;i<expected.type_args.size();++i)bind_generics(expected.type_args[i],got.type_args[i],bindings,p);
}
bool conversion_builtin_type(const std::string& name,TypeInfo& out){
  if(name=="text"||name=="string"){out=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Text));return true;}
  if(name=="int"||name=="integer"){out=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Int));return true;}
  if(name=="num"||name=="double"||name=="float"){out=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Num));return true;}
  if(name=="bool"||name=="boolean"){out=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Bool));return true;}
  if(name=="char"){out=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Text));return true;}return false;
}
}

std::string Checker::type_text(const TypeInfo& t){
  switch(t.kind){
    case TypeKind::Unknown:return "value";case TypeKind::Generic:return t.name.empty()?"generic":t.name;case TypeKind::None:return "None";case TypeKind::Int:return "Int";case TypeKind::Num:return "Num";case TypeKind::Text:return "Text";case TypeKind::Bool:return "Bool";case TypeKind::Bytes:return "Bytes";
    case TypeKind::List:return "List["+(t.element?type_text(*t.element):std::string("value"))+"]";
    case TypeKind::Map:return "Map["+(t.key?type_text(*t.key):std::string("value"))+", "+(t.value?type_text(*t.value):std::string("value"))+"]";
    case TypeKind::Set:return "Set["+(t.element?type_text(*t.element):std::string("value"))+"]";
    case TypeKind::Function:return "Function";
    case TypeKind::Object:{std::string base=!t.name.empty()?t.name:(t.object?t.object->name:"Object");if(t.type_args.empty())return base;std::string r=base+"[";for(std::size_t i=0;i<t.type_args.size();++i){if(i)r+=", ";r+=type_text(t.type_args[i]);}return r+"]";}
    case TypeKind::Module:return "Module";case TypeKind::Error:return "Error";case TypeKind::Duration:return "Duration";case TypeKind::Time:return "Time";case TypeKind::Path:return "Path";case TypeKind::File:return "File";case TypeKind::NativeHandle:return t.name.empty()?"NativeHandle":t.name;
  }return "value";
}

bool Checker::compatible(const TypeInfo& a,const TypeInfo& b){
  if(a.kind==TypeKind::Unknown||b.kind==TypeKind::Unknown||a.kind==TypeKind::Generic||b.kind==TypeKind::Generic)return true;
  if(a.kind==b.kind){
    if(a.kind==TypeKind::Object){std::string an=!a.name.empty()?a.name:(a.object?a.object->name:"");std::string bn=!b.name.empty()?b.name:(b.object?b.object->name:"");if(!an.empty()&&!bn.empty()&&an!=bn)return false;if(!a.type_args.empty()&&!b.type_args.empty()){if(a.type_args.size()!=b.type_args.size())return false;for(std::size_t i=0;i<a.type_args.size();++i)if(!compatible(a.type_args[i],b.type_args[i]))return false;}return true;}
    if((a.kind==TypeKind::List||a.kind==TypeKind::Set)&&a.element&&b.element)return compatible(*a.element,*b.element);
    if(a.kind==TypeKind::Map&&a.key&&b.key&&a.value&&b.value)return compatible(*a.key,*b.key)&&compatible(*a.value,*b.value);
    if(a.kind==TypeKind::NativeHandle&&!a.name.empty()&&!b.name.empty())return a.name==b.name;return true;
  }return numeric(a)&&numeric(b);
}

TypeInfo Checker::find(const std::string& n,SourcePos p) const{
  std::vector<std::string> names;
  for(auto i=scopes_.rbegin();i!=scopes_.rend();++i){
    if(auto x=i->find(n);x!=i->end())return x->second;
    for(const auto& entry:*i)names.push_back(entry.first);
  }
  TypeInfo conversion;if(conversion_builtin_type(n,conversion))return conversion;
  for(const char* builtin:{"int","integer","num","double","float","text","string","bool","boolean","char"})names.push_back(builtin);
  throw unknown_name(p,n,names);
}
void Checker::put(const std::string& n,TypeInfo t,SourcePos p){for(auto i=scopes_.rbegin();i!=scopes_.rend();++i)if(auto x=i->find(n);x!=i->end()){if(!compatible(x->second,t))throw Error(p,"Type mismatch: '"+n+"' expects "+type_text(x->second)+", but the new value is "+type_text(t)+".","Assign a compatible value, convert it explicitly when valid, or use a different variable.","SE2101",n);if(x->second.kind==TypeKind::Unknown&&t.kind!=TypeKind::Unknown)x->second=std::move(t);return;}scopes_.back()[n]=std::move(t);}
void Checker::constrain(const ast::ExprPtr& e,const TypeInfo& t){if(auto v=std::dynamic_pointer_cast<ast::Variable>(e))put(v->name,t,v->pos);}

TypeInfo Checker::specialize_user_type(const std::shared_ptr<UserTypeInfo>& info,const std::vector<TypeInfo>& args,SourcePos p) const{
  if(!info)throw Error(p,"This is not a user-defined type.");if(args.size()!=info->generic_params.size())throw Error(p,"Type '"+info->name+"' needs "+std::to_string(info->generic_params.size())+" type argument(s), but got "+std::to_string(args.size())+".");
  if(args.empty()){TypeInfo out(TypeKind::Object);out.name=info->name;out.object=info;return out;}
  std::unordered_map<std::string,TypeInfo> bindings;for(std::size_t i=0;i<args.size();++i)bindings[info->generic_params[i]]=args[i];
  auto copy=std::make_shared<UserTypeInfo>(*info);for(auto&[name,field]:copy->fields){(void)name;field=substitute(field,bindings);}for(auto&[name,method]:copy->methods){(void)name;method=substitute_sig(method,bindings);}
  TypeInfo out(TypeKind::Object);out.name=info->name;out.type_args=args;out.object=std::move(copy);return out;
}

TypeInfo Checker::type_from_ref(const ast::TypeRef& ref,const std::vector<std::string>& generics,SourcePos p) const{
  const auto& n=ref.name;if(n.empty())return TypeInfo{};
  if(std::find(generics.begin(),generics.end(),n)!=generics.end()){no_type_args(ref,p);TypeInfo t(TypeKind::Generic);t.name=n;return t;}
  if(n=="List"){if(ref.args.size()>1)throw Error(p,"List takes one type argument, like List[Int].");return list_of(ref.args.empty()?TypeInfo{}:type_from_ref(ref.args[0],generics,p));}
  if(n=="Set"){if(ref.args.size()>1)throw Error(p,"Set takes one type argument, like Set[Text].");return set_of(ref.args.empty()?TypeInfo{}:type_from_ref(ref.args[0],generics,p));}
  if(n=="Map"){if(ref.args.empty())return map_of(TypeInfo(TypeKind::Text),TypeInfo{});if(ref.args.size()!=2)throw Error(p,"Map takes two type arguments, like Map[Text, Int].");auto key=type_from_ref(ref.args[0],generics,p);if(key.kind!=TypeKind::Text)throw Error(p,"Map keys are Text in SE, so use Map[Text, ValueType].");return map_of(std::move(key),type_from_ref(ref.args[1],generics,p));}
  if(n=="None"){no_type_args(ref,p);return TypeInfo(TypeKind::None);}if(n=="Int"){no_type_args(ref,p);return TypeInfo(TypeKind::Int);}if(n=="Num"){no_type_args(ref,p);return TypeInfo(TypeKind::Num);}if(n=="Text"){no_type_args(ref,p);return TypeInfo(TypeKind::Text);}if(n=="Bool"){no_type_args(ref,p);return TypeInfo(TypeKind::Bool);}if(n=="Bytes"){no_type_args(ref,p);return TypeInfo(TypeKind::Bytes);}if(n=="Path"){no_type_args(ref,p);return TypeInfo(TypeKind::Path);}if(n=="File"){no_type_args(ref,p);return TypeInfo(TypeKind::File);}if(n=="Duration"){no_type_args(ref,p);return TypeInfo(TypeKind::Duration);}if(n=="Time"){no_type_args(ref,p);return TypeInfo(TypeKind::Time);}
  auto base=find(n,p);if(base.kind!=TypeKind::Object||!base.object)throw Error(p,"'"+n+"' is not a type.");if(base.object->generic_params.empty()){if(!ref.args.empty())throw Error(p,"Type '"+n+"' does not take type arguments.");base.name=n;return base;}if(ref.args.empty())throw Error(p,"Generic type '"+n+"' needs type arguments, like "+n+"[Int].");std::vector<TypeInfo> args;for(auto& a:ref.args)args.push_back(type_from_ref(a,generics,p));return specialize_user_type(base.object,args,p);
}

void Checker::configure_signature(const ast::Function& f,const std::shared_ptr<FunctionSig>& sig,const std::vector<std::string>& extra_generics) const{
  std::vector<std::string> generics=extra_generics;for(auto& g:f.generic_params){if(std::find(generics.begin(),generics.end(),g)!=generics.end())throw Error(f.pos,"Generic type name '"+g+"' is duplicated.");generics.push_back(g);}sig->generic_params=generics;sig->params.clear();for(std::size_t i=0;i<f.params.size();++i){const ast::TypeRef annotation=i<f.param_types.size()?f.param_types[i]:ast::TypeRef{};sig->params.push_back(type_from_ref(annotation,generics,f.pos));}sig->result=type_from_ref(f.result_type,generics,f.pos);
}

void Checker::prepare_type(const std::shared_ptr<ast::Type>& x){
  auto type=find(x->name,x->pos);auto info=type.object;if(!info)throw Error(x->pos,"Internal type registration error.");info->generic_params=x->generic_params;info->required_fields.clear();
  for(std::size_t i=0;i<x->generic_params.size();++i)if(std::find(x->generic_params.begin()+static_cast<std::ptrdiff_t>(i+1),x->generic_params.end(),x->generic_params[i])!=x->generic_params.end())throw Error(x->pos,"Generic type name '"+x->generic_params[i]+"' is duplicated.");
  for(auto& f:x->fields){if(!f.type.empty())info->fields[f.name]=type_from_ref(f.type,x->generic_params,f.pos);else if(!info->fields.contains(f.name))info->fields[f.name]=TypeInfo{};if(!f.has_default)info->required_fields.push_back(f.name);}
  for(auto& m:x->methods){auto sig=std::make_shared<FunctionSig>();configure_signature(*m,sig,x->generic_params);info->methods[m->name]=sig;}
}

void Checker::install_builtins(){auto& g=scopes_.front();if(g.contains("read"))return;TypeInfo pathish(TypeKind::Unknown);g["read"]=fn({pathish},TypeInfo(TypeKind::Text),true);g["write"]=fn({pathish,TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::None),true);g["append"]=fn({pathish,TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::None),true);g["open"]=fn({pathish},TypeInfo(TypeKind::File),true);g["wait"]=fn({TypeInfo(TypeKind::Duration)},TypeInfo(TypeKind::None));g["bytes"]=fn({TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::Bytes));}
TypeInfo Checker::builtin_module(const std::string& name) const{
  if(combined_platform_builtin(name))return combined_platform_builtin_type(name);TypeInfo m(TypeKind::Module);m.name=name;
  if(name=="path"){m.members["join"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Path),false,true,1);m.members["name"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Text));m.members["ext"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Text));m.members["parent"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Path));m.members["exists"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Bool));m.members["is_file"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Bool));m.members["is_dir"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Bool));}
  else if(name=="time"){m.members["now"]=fn({},TypeInfo(TypeKind::Time));m.members["unix"]=fn({TypeInfo(TypeKind::Time)},TypeInfo(TypeKind::Int));m.members["from_unix"]=fn({TypeInfo(TypeKind::Int)},TypeInfo(TypeKind::Time));m.members["iso"]=fn({TypeInfo(TypeKind::Time)},TypeInfo(TypeKind::Text));auto clock=combined_platform_builtin_type("clock");for(auto& [key,value]:clock.members)m.members[key]=value;auto calendar=combined_platform_builtin_type("datetime");for(auto& [key,value]:calendar.members)m.members[key=="now"?"now_iso":key]=value;m.members["unix_precise"]=fn({TypeInfo(TypeKind::Time)},TypeInfo(TypeKind::Num));}
  else if(name=="file"){m.members["read"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::Text),true);m.members["write"]=fn({TypeInfo(TypeKind::Unknown),TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::None),true);m.members["append"]=fn({TypeInfo(TypeKind::Unknown),TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::None),true);m.members["open"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::File),true);m.members["copy"]=fn({TypeInfo(TypeKind::Unknown),TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::None),true);m.members["move"]=fn({TypeInfo(TypeKind::Unknown),TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::None),true);m.members["copytree"]=fn({TypeInfo(TypeKind::Unknown),TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::None),true);m.members["remove"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::None),true);m.members["mkdir"]=fn({TypeInfo(TypeKind::Unknown)},TypeInfo(TypeKind::None),true);}
  else if(name=="math"){m.members["pi"]=TypeInfo(TypeKind::Num);m.members["sqrt"]=fn({TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["abs"]=fn({TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["floor"]=fn({TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["ceil"]=fn({TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["round"]=fn({TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["pow"]=fn({TypeInfo(TypeKind::Num),TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["min"]=fn({TypeInfo(TypeKind::Num),TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));m.members["max"]=fn({TypeInfo(TypeKind::Num),TypeInfo(TypeKind::Num)},TypeInfo(TypeKind::Num));}
  else if(name=="random"){m.members["int"]=fn({TypeInfo(TypeKind::Int),TypeInfo(TypeKind::Int)},TypeInfo(TypeKind::Int));m.members["num"]=fn({},TypeInfo(TypeKind::Num));}
  else if(name=="os"){m.members["platform"]=TypeInfo(TypeKind::Text);m.members["cwd"]=fn({},TypeInfo(TypeKind::Path));m.members["getenv"]=fn({TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::Text));m.members["has_env"]=fn({TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::Bool));}return m;
}
TypeInfo Checker::from_native_name(const std::string& n){if(n=="Int")return TypeInfo(TypeKind::Int);if(n=="Num")return TypeInfo(TypeKind::Num);if(n=="Bool")return TypeInfo(TypeKind::Bool);if(n=="Text")return TypeInfo(TypeKind::Text);if(n=="Bytes")return TypeInfo(TypeKind::Bytes);if(n=="None")return TypeInfo(TypeKind::None);if(n.rfind("Handle:",0)==0){TypeInfo t(TypeKind::NativeHandle);t.name=n.substr(7);return t;}return TypeInfo(TypeKind::Unknown);}
static std::vector<std::string> member_names(const TypeInfo& t){
  std::vector<std::string> names;
  if(t.kind==TypeKind::Module)for(const auto& entry:t.members)names.push_back(entry.first);
  if(t.kind==TypeKind::Object&&t.object){for(const auto& entry:t.object->fields)names.push_back(entry.first);for(const auto& entry:t.object->methods)names.push_back(entry.first);}
  if(t.kind==TypeKind::Text){names.push_back("upper");names.push_back("lower");}
  if(t.kind==TypeKind::File){names.push_back("read");names.push_back("write");names.push_back("close");}
  if(t.kind==TypeKind::List||t.kind==TypeKind::Set||t.kind==TypeKind::Map)names.push_back("remove");
  if(t.kind==TypeKind::List||t.kind==TypeKind::Set)names.push_back("add");
  if(t.kind==TypeKind::Text||t.kind==TypeKind::Bytes||t.kind==TypeKind::List||t.kind==TypeKind::Map||t.kind==TypeKind::Set)names.push_back("len");
  names.push_back("help");return names;
}
std::shared_ptr<FunctionSig> Checker::member_call(const TypeInfo& t,const std::string& name,SourcePos p) const{if(t.kind==TypeKind::Object&&t.object){if(auto i=t.object->methods.find(name);i!=t.object->methods.end())return i->second;}if(t.kind==TypeKind::Module){if(auto i=t.members.find(name);i!=t.members.end()&&i->second.callable)return i->second.callable;}if(t.kind==TypeKind::List||t.kind==TypeKind::Set){TypeInfo elem=t.element?*t.element:TypeInfo{};if(name=="add")return fn({elem},TypeInfo(TypeKind::None)).callable;if(name=="remove")return fn({elem},TypeInfo(TypeKind::Bool)).callable;}if(t.kind==TypeKind::Map&&name=="remove")return fn({TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::Bool)).callable;if(t.kind==TypeKind::File){if(name=="read")return fn({},TypeInfo(TypeKind::Text),true).callable;if(name=="close")return fn({},TypeInfo(TypeKind::None)).callable;if(name=="write")return fn({TypeInfo(TypeKind::Text)},TypeInfo(TypeKind::None),true).callable;}throw unknown_member(p,type_text(t),name,member_names(t),true);}

TypeInfo Checker::expr(const ast::ExprPtr& e){
  if(auto x=std::dynamic_pointer_cast<ast::Literal>(e)){switch(x->value.index()){case 0:return TypeInfo(TypeKind::Int);case 1:return TypeInfo(TypeKind::Num);case 2:return TypeInfo(TypeKind::Text);default:return TypeInfo(TypeKind::Bool);}}
  if(std::dynamic_pointer_cast<ast::Duration>(e))return TypeInfo(TypeKind::Duration);
  if(auto x=std::dynamic_pointer_cast<ast::Variable>(e)){auto base=find(x->name,x->pos);record(x->pos,x->name,base);if(x->type_args.empty()){if(base.kind==TypeKind::Object&&base.object&&!base.object->generic_params.empty()&&base.type_args.empty())throw Error(x->pos,"Generic type '"+x->name+"' needs type arguments, like "+x->name+"[Int].");return base;}if(base.kind!=TypeKind::Object||!base.object)throw Error(x->pos,"Only a generic user type can use type arguments here.");std::vector<std::string> generics=current_function_?current_function_->generic_params:std::vector<std::string>{};std::vector<TypeInfo> args;for(auto& a:x->type_args)args.push_back(type_from_ref(a,generics,x->pos));return specialize_user_type(base.object,args,x->pos);}
  if(auto x=std::dynamic_pointer_cast<ast::SizedList>(e)){
    if(expr(x->count).kind!=TypeKind::Int)throw Error(x->pos,"A sized List needs an Int length.");
    for(const auto& length:x->other_counts)if(expr(length).kind!=TypeKind::Int)
      throw Error(x->pos,"Every sized List dimension needs Int.");
    TypeInfo result(x->element_type=="Text"?TypeKind::Text:x->element_type=="Bool"?TypeKind::Bool:
                    x->element_type=="Num"?TypeKind::Num:TypeKind::Int);
    for(std::size_t dimension=0;dimension<1+x->other_counts.size();++dimension)result=list_of(result);
    return result;
  }
  if(auto x=std::dynamic_pointer_cast<ast::List>(e)){TypeInfo elem;for(auto& i:x->items){auto t=expr(i);if(elem.kind==TypeKind::Unknown)elem=t;else if(!compatible(elem,t))throw Error(i->pos,"A List keeps one value type. It already has "+type_text(elem)+", but this is "+type_text(t)+".");}return list_of(elem);}
  if(auto x=std::dynamic_pointer_cast<ast::Set>(e)){TypeInfo elem;for(auto& i:x->items){auto t=expr(i);if(elem.kind==TypeKind::Unknown)elem=t;else if(!compatible(elem,t))throw Error(i->pos,"A Set keeps one value type. It already has "+type_text(elem)+", but this is "+type_text(t)+".");}return set_of(elem);}
  if(auto x=std::dynamic_pointer_cast<ast::Map>(e)){TypeInfo value;for(auto& i:x->items){auto k=expr(i.first);if(k.kind!=TypeKind::Text)throw Error(i.first->pos,"Map keys are Text in SE.");auto v=expr(i.second);if(value.kind==TypeKind::Unknown)value=v;else if(!compatible(value,v))throw Error(i.second->pos,"A Map keeps one value type. It already has "+type_text(value)+", but this is "+type_text(v)+".");}return map_of(TypeInfo(TypeKind::Text),value);}
  if(auto x=std::dynamic_pointer_cast<ast::Ask>(e)){if(expr(x->question).kind!=TypeKind::Text)throw Error(x->pos,"ask needs Text.");return TypeInfo(TypeKind::Text);}if(auto x=std::dynamic_pointer_cast<ast::TryExpr>(e)){++propagate_depth_;auto t=expr(x->value);--propagate_depth_;if(current_function_)current_function_->fallible=true;return t;}if(auto x=std::dynamic_pointer_cast<ast::Range>(e)){if(expr(x->start).kind!=TypeKind::Int||expr(x->end).kind!=TypeKind::Int)throw Error(x->pos,"A range needs two Int values.");return list_of(TypeInfo(TypeKind::Int));}
  if(auto x=std::dynamic_pointer_cast<ast::Index>(e)){auto v=expr(x->value);auto i=expr(x->index);if(v.kind==TypeKind::Unknown){if(i.kind!=TypeKind::Int&&i.kind!=TypeKind::Text&&i.kind!=TypeKind::Unknown)throw Error(x->pos,"An index needs Int or Text.");return TypeInfo{};}if(v.kind==TypeKind::List){if(i.kind!=TypeKind::Int&&i.kind!=TypeKind::Unknown)throw Error(x->pos,"A List index needs Int.");return v.element?*v.element:TypeInfo{};}if(v.kind==TypeKind::Map){if(i.kind!=TypeKind::Text&&i.kind!=TypeKind::Unknown)throw Error(x->pos,"A Map key needs Text.");return v.value?*v.value:TypeInfo{};}throw Error(x->pos,"Only List and Map can use [index].");}
  if(auto x=std::dynamic_pointer_cast<ast::Member>(e)){auto t=expr(x->value);if(x->name=="help")return TypeInfo(TypeKind::Text);if(x->name=="len"&&(t.kind==TypeKind::Text||t.kind==TypeKind::Bytes||t.kind==TypeKind::List||t.kind==TypeKind::Map||t.kind==TypeKind::Set))return TypeInfo(TypeKind::Int);if((x->name=="upper"||x->name=="lower")&&t.kind==TypeKind::Text)return TypeInfo(TypeKind::Text);if(t.kind==TypeKind::Object&&t.object){if(auto f=t.object->fields.find(x->name);f!=t.object->fields.end())return f->second;if(auto m=t.object->methods.find(x->name);m!=t.object->methods.end()){if(m->second->params.empty())return m->second->result;TypeInfo r(TypeKind::Function);r.callable=m->second;return r;}}if(t.kind==TypeKind::Module){if(auto m=t.members.find(x->name);m!=t.members.end()){if(m->second.callable&&m->second.callable->params.empty())return m->second.callable->result;return m->second;}}if(t.kind==TypeKind::File){auto sig=member_call(t,x->name,x->pos);if(sig->params.empty())return sig->result;TypeInfo r(TypeKind::Function);r.callable=sig;return r;}throw unknown_member(x->pos,type_text(t),x->name,member_names(t));}
  if(auto x=std::dynamic_pointer_cast<ast::Unary>(e)){auto t=expr(x->value);if(x->op==TokenKind::Not&&t.kind==TypeKind::Bool)return TypeInfo(TypeKind::Bool);if(x->op==TokenKind::Minus&&numeric(t))return t;throw Error(x->pos,"This unary operation does not work with "+type_text(t)+".");}
  if(auto x=std::dynamic_pointer_cast<ast::Binary>(e)){auto a=expr(x->left),b=expr(x->right);if(x->op==TokenKind::And||x->op==TokenKind::Or){if(a.kind!=TypeKind::Unknown&&a.kind!=TypeKind::Bool)throw Error(x->pos,"'and' and 'or' need Bool values.");if(b.kind!=TypeKind::Unknown&&b.kind!=TypeKind::Bool)throw Error(x->pos,"'and' and 'or' need Bool values.");return TypeInfo(TypeKind::Bool);}if(x->op==TokenKind::EqualEqual||x->op==TokenKind::BangEqual||x->op==TokenKind::In)return TypeInfo(TypeKind::Bool);if(x->op==TokenKind::Greater||x->op==TokenKind::Less||x->op==TokenKind::GreaterEqual||x->op==TokenKind::LessEqual){if(a.kind==TypeKind::Unknown&&numeric(b))constrain(x->left,b);if(b.kind==TypeKind::Unknown&&numeric(a))constrain(x->right,a);if((a.kind!=TypeKind::Unknown&&!numeric(a))||(b.kind!=TypeKind::Unknown&&!numeric(b)))throw Error(x->pos,"Comparisons need numbers.");return TypeInfo(TypeKind::Bool);}if(x->op==TokenKind::Plus&&(a.kind==TypeKind::Text||b.kind==TypeKind::Text))return TypeInfo(TypeKind::Text);if(a.kind==TypeKind::Unknown&&numeric(b)){constrain(x->left,b);a=b;}if(b.kind==TypeKind::Unknown&&numeric(a)){constrain(x->right,a);b=a;}if(a.kind==TypeKind::Unknown||b.kind==TypeKind::Unknown)return TypeInfo{};if(!numeric(a)||!numeric(b))throw Error(x->pos,"This math operation cannot combine "+type_text(a)+" and "+type_text(b)+".");return (a.kind==TypeKind::Num||b.kind==TypeKind::Num||x->op==TokenKind::Slash||x->op==TokenKind::Power)?TypeInfo(TypeKind::Num):TypeInfo(TypeKind::Int);}
  if(auto x=std::dynamic_pointer_cast<ast::Call>(e)){std::shared_ptr<FunctionSig> sig;if(auto m=std::dynamic_pointer_cast<ast::Member>(x->callee)){sig=member_call(expr(m->value),m->name,m->pos);TypeInfo info(TypeKind::Function);info.callable=sig;record(m->pos,m->name,info);}else{auto c=expr(x->callee);if(c.kind!=TypeKind::Function)throw Error(x->pos,"Only a function or method can be called.");if(!c.callable){for(auto& arg:x->args)(void)expr(arg);return TypeInfo{};}sig=c.callable;}if((!sig->variadic&&x->args.size()!=sig->params.size())||(sig->variadic&&x->args.size()<sig->min_args))throw Error(x->pos,"This call needs "+std::to_string(sig->variadic?sig->min_args:sig->params.size())+(sig->variadic?" or more":"")+" values, but got "+std::to_string(x->args.size())+".","Compare the call with its make declaration or module signature; add missing arguments or remove extra arguments.","SE2102");std::unordered_map<std::string,TypeInfo> generic_bindings;for(std::size_t i=0;i<x->args.size();++i){auto got=expr(x->args[i]);if(sig->variadic||i>=sig->params.size())continue;auto expected=sig->params[i];bind_generics(expected,got,generic_bindings,x->args[i]->pos);auto resolved=substitute(expected,generic_bindings);if(!compatible(resolved,got))throw Error(x->args[i]->pos,"Argument "+std::to_string(i+1)+" expects "+type_text(resolved)+", but received "+type_text(got)+".","Pass a compatible value or explicitly convert it if the conversion is valid.","SE2103");}if(sig->fallible&&error_depth_==0&&propagate_depth_==0)throw Error(x->pos,"This operation can fail.","Handle it with a try block, or propagate it with 'try '+expression.");if(sig->fallible&&propagate_depth_>0&&current_function_)current_function_->fallible=true;return substitute(sig->result,generic_bindings);}return TypeInfo{};
}

void Checker::block(const ast::Block& b){scopes_.push_back({});for(auto& s:b)stmt(s);scopes_.pop_back();}
void Checker::stmt(const ast::StmtPtr& s){
  if(std::dynamic_pointer_cast<ast::Use>(s))return;if(auto x=std::dynamic_pointer_cast<ast::Say>(s)){expr(x->value);return;}if(auto x=std::dynamic_pointer_cast<ast::ExprStmt>(s)){expr(x->value);return;}
  if(auto x=std::dynamic_pointer_cast<ast::Read>(s)){
    TypeInfo result(x->type=="Int"?TypeKind::Int:x->type=="Num"?TypeKind::Num:
                    x->type=="Bool"?TypeKind::Bool:TypeKind::Text);
    if(x->count){
      if(expr(x->count).kind!=TypeKind::Int)throw Error(x->pos,"read array length needs Int.");
      result=list_of(result);
    }
    put(x->name,result,x->pos);
    return;
  }
  if(auto x=std::dynamic_pointer_cast<ast::MultiAsk>(s)){
    for(std::size_t i=0;i<x->names.size();++i){
      const auto& type=x->types[i];
      put(x->names[i],TypeInfo(type=="Int"?TypeKind::Int:type=="Num"?TypeKind::Num:TypeKind::Text),x->pos);
    }
    return;
  }
  if(auto x=std::dynamic_pointer_cast<ast::Assign>(s)){auto t=expr(x->value);if(auto n=std::dynamic_pointer_cast<ast::Variable>(x->target)){put(n->name,t,x->pos);record(n->pos,n->name,find(n->name,n->pos));if(t.kind==TypeKind::Object&&t.object&&!t.object->required_fields.empty()&&x->init.empty())throw Error(x->pos,type_text(t)+" needs initialization for field '"+t.object->required_fields.front()+"'.");if(!x->init.empty()){if(t.kind!=TypeKind::Object||!t.object)throw Error(x->pos,"Indented initialization needs a user-defined type.");std::vector<std::string> initialized;for(auto& i:x->init){auto a=std::dynamic_pointer_cast<ast::Assign>(i);auto f=a?std::dynamic_pointer_cast<ast::Variable>(a->target):nullptr;if(!a||!f)throw Error(i->pos,"Object initialization only contains field assignments.");auto field=t.object->fields.find(f->name);if(field==t.object->fields.end())throw Error(f->pos,"'"+t.object->name+"' has no field named '"+f->name+"'.");auto got=expr(a->value);if(!compatible(field->second,got))throw Error(a->pos,"'"+f->name+"' needs "+type_text(field->second)+", but you gave it "+type_text(got)+".");initialized.push_back(f->name);}for(auto& required:t.object->required_fields)if(std::find(initialized.begin(),initialized.end(),required)==initialized.end())throw Error(x->pos,type_text(t)+" needs initialization for field '"+required+"'.");}return;}if(auto m=std::dynamic_pointer_cast<ast::Member>(x->target)){auto o=expr(m->value);if(o.kind!=TypeKind::Object||!o.object)throw Error(x->pos,"Only an object field can be assigned with '.'.");auto f=o.object->fields.find(m->name);if(f==o.object->fields.end())throw Error(m->pos,"'"+o.object->name+"' has no field named '"+m->name+"'.");if(!compatible(f->second,t))throw Error(x->pos,"'"+m->name+"' needs "+type_text(f->second)+", but you gave it "+type_text(t)+".");return;}if(auto i=std::dynamic_pointer_cast<ast::Index>(x->target)){auto c=expr(i->value),k=expr(i->index);if(c.kind==TypeKind::List){if(k.kind!=TypeKind::Int)throw Error(i->pos,"A List index needs Int.");if(c.element&&!compatible(*c.element,t))throw Error(x->pos,"This List needs "+type_text(*c.element)+" values.");return;}if(c.kind==TypeKind::Map){if(k.kind!=TypeKind::Text)throw Error(i->pos,"A Map key needs Text.");if(c.value&&!compatible(*c.value,t))throw Error(x->pos,"This Map needs "+type_text(*c.value)+" values.");return;}throw Error(x->pos,"Only List or Map items can be assigned by index.");}throw Error(x->pos,"You can only assign to a name, field, or collection item.");}
  if(std::dynamic_pointer_cast<ast::Break>(s)||std::dynamic_pointer_cast<ast::Continue>(s))return;
  if(auto x=std::dynamic_pointer_cast<ast::If>(s)){auto t=expr(x->condition);if(t.kind!=TypeKind::Bool&&t.kind!=TypeKind::Unknown)throw Error(x->condition->pos,"if needs a Bool condition, but received "+type_text(t)+".","Use a comparison such as x != 0, or a Bool value.","SE2104");block(x->then_block);block(x->else_block);return;}if(auto x=std::dynamic_pointer_cast<ast::Match>(s)){auto subject=expr(x->value);for(auto& c:x->cases){auto pattern=expr(c.pattern);if(!compatible(subject,pattern))throw Error(c.pos,"This case has type "+type_text(pattern)+", but match value is "+type_text(subject)+".");block(c.body);}block(x->else_block);return;}if(auto x=std::dynamic_pointer_cast<ast::Repeat>(s)){if(expr(x->count).kind!=TypeKind::Int)throw Error(x->pos,"repeat needs an Int count.");block(x->body);return;}if(auto x=std::dynamic_pointer_cast<ast::For>(s)){auto c=expr(x->values);scopes_.push_back({});if(c.kind==TypeKind::Map){if(x->names.size()>2)throw Error(x->pos,"A Map loop uses at most key and value.");scopes_.back()[x->names[0]]=TypeInfo(TypeKind::Text);if(x->names.size()==2)scopes_.back()[x->names[1]]=c.value?*c.value:TypeInfo{};}else if(c.kind==TypeKind::List||c.kind==TypeKind::Set){if(x->names.size()!=1)throw Error(x->pos,"List and Set loops use one loop name.");scopes_.back()[x->names[0]]=c.element?*c.element:TypeInfo{};}else throw Error(x->pos,"for needs a List, Set, Map, or range after 'in'.");for(auto& i:x->body)stmt(i);scopes_.pop_back();return;}if(auto x=std::dynamic_pointer_cast<ast::While>(s)){auto t=expr(x->condition);if(t.kind!=TypeKind::Bool&&t.kind!=TypeKind::Unknown)throw Error(x->condition->pos,"while needs a Bool condition, but received "+type_text(t)+".","Use a comparison such as x != 0, or a Bool value.","SE2104");block(x->body);return;}
  if(auto x=std::dynamic_pointer_cast<ast::Function>(s)){if(!scopes_.back().contains(x->name)){auto nested=std::make_shared<FunctionSig>();configure_signature(*x,nested);TypeInfo ft(TypeKind::Function);ft.callable=nested;scopes_.back()[x->name]=ft;}auto f=find(x->name,x->pos);record(x->pos,x->name,f);auto sig=f.callable;if(!sig){sig=std::make_shared<FunctionSig>();configure_signature(*x,sig);}scopes_.push_back({});for(std::size_t i=0;i<x->params.size();++i)scopes_.back()[x->params[i]]=i<sig->params.size()?sig->params[i]:TypeInfo{};auto old=current_function_;current_function_=sig;++function_depth_;for(auto& i:x->body)stmt(i);--function_depth_;for(std::size_t i=0;i<x->params.size();++i)if(sig->params[i].kind==TypeKind::Unknown)sig->params[i]=scopes_.back()[x->params[i]];if(sig->result.kind==TypeKind::Unknown)sig->result=TypeInfo(TypeKind::None);current_function_=old;scopes_.pop_back();return;}
  if(auto x=std::dynamic_pointer_cast<ast::Type>(s)){auto type=find(x->name,x->pos);auto info=type.object;if(!info)throw Error(x->pos,"Internal type registration error.");for(auto& f:x->fields){if(f.has_default){auto got=expr(f.value);if(!f.type.empty()){auto expected=type_from_ref(f.type,x->generic_params,f.pos);if(!compatible(expected,got))throw Error(f.pos,"Field '"+f.name+"' needs "+type_text(expected)+", but its default is "+type_text(got)+".");info->fields[f.name]=expected;}else info->fields[f.name]=got;}else info->fields[f.name]=type_from_ref(f.type,x->generic_params,f.pos);}for(auto& m:x->methods){auto sig=info->methods[m->name];scopes_.push_back(info->fields);for(std::size_t i=0;i<m->params.size();++i)scopes_.back()[m->params[i]]=sig->params[i];auto old=current_function_;current_function_=sig;++function_depth_;for(auto& i:m->body)stmt(i);--function_depth_;for(std::size_t i=0;i<m->params.size();++i)if(sig->params[i].kind==TypeKind::Unknown)sig->params[i]=scopes_.back()[m->params[i]];for(auto& f:info->fields)if(auto q=scopes_.back().find(f.first);q!=scopes_.back().end())f.second=q->second;if(sig->result.kind==TypeKind::Unknown)sig->result=TypeInfo(TypeKind::None);current_function_=old;scopes_.pop_back();}return;}
  if(auto x=std::dynamic_pointer_cast<ast::Give>(s)){if(!function_depth_||!current_function_)throw Error(x->pos,"give can only be used inside a function or method.");auto t=expr(x->value);if(current_function_->result.kind==TypeKind::Unknown)current_function_->result=t;else if(!compatible(current_function_->result,t))throw Error(x->pos,"Return type mismatch: function expects "+type_text(current_function_->result)+", but give returns "+type_text(t)+".","Return a value matching the declared or inferred return type, or correct the function's -> type.","SE2105");return;}if(auto x=std::dynamic_pointer_cast<ast::Try>(s)){++error_depth_;block(x->body);--error_depth_;scopes_.push_back({{x->error_name,TypeInfo(TypeKind::Error)}});for(auto& i:x->else_block)stmt(i);scopes_.pop_back();return;}if(auto x=std::dynamic_pointer_cast<ast::Fail>(s)){if(expr(x->value).kind!=TypeKind::Text)throw Error(x->pos,"fail needs Text.");if(current_function_)current_function_->fallible=true;return;}
}

void Checker::check_module(const ast::Module& m){
  scopes_.clear();scopes_.push_back({});install_builtins();if(m.builtin){module_exports_[m.name]={{m.name,builtin_module(m.name)}};return;}if(m.native){Scope exports;for(auto& f:m.native_functions){std::vector<TypeInfo> args;for(auto& a:f.args)args.push_back(from_native_name(a));exports[f.name]=fn(std::move(args),from_native_name(f.result),f.fallible);}module_exports_[m.name]=std::move(exports);return;}
  for(auto& s:m.statements)if(auto u=std::dynamic_pointer_cast<ast::Use>(s)){auto found=module_exports_.find(u->name);if(found==module_exports_.end())throw Error(u->pos,"Module '"+u->name+"' was not loaded.");for(auto&[name,t]:found->second){if(scopes_.back().contains(name))throw Error(u->pos,"The name '"+name+"' is provided by more than one module.");scopes_.back()[name]=t;}}
  for(auto& s:m.statements)if(auto t=std::dynamic_pointer_cast<ast::Type>(s)){if(scopes_.back().contains(t->name))throw Error(t->pos,"The name '"+t->name+"' already exists.");auto info=std::make_shared<UserTypeInfo>();info->name=t->name;info->generic_params=t->generic_params;TypeInfo object(TypeKind::Object);object.name=t->name;object.object=info;scopes_.back()[t->name]=object;}
  for(auto& s:m.statements)if(auto t=std::dynamic_pointer_cast<ast::Type>(s))prepare_type(t);
  for(auto& s:m.statements)if(auto f=std::dynamic_pointer_cast<ast::Function>(s)){if(scopes_.back().contains(f->name))throw Error(f->pos,"The name '"+f->name+"' already exists.");auto sig=std::make_shared<FunctionSig>();configure_signature(*f,sig);TypeInfo ft(TypeKind::Function);ft.callable=sig;scopes_.back()[f->name]=ft;}
  for(auto& s:m.statements)stmt(s);Scope exports;for(auto& s:m.statements){std::string name;if(auto t=std::dynamic_pointer_cast<ast::Type>(s))name=t->name;else if(auto f=std::dynamic_pointer_cast<ast::Function>(s))name=f->name;else if(auto a=std::dynamic_pointer_cast<ast::Assign>(s))if(auto v=std::dynamic_pointer_cast<ast::Variable>(a->target))name=v->name;if(!name.empty()&&name[0]!='_')exports[name]=find(name,s->pos);}module_exports_[m.name]=std::move(exports);
}
void Checker::check_project(const ast::Program& p){module_exports_.clear();for(auto& m:p.modules){record_symbols_=inspecting_&&m.name==p.entry;check_module(m);}}
const std::vector<Checker::SymbolInfo>& Checker::inspect(const ast::Program& p){symbols_.clear();inspecting_=true;record_symbols_=true;check(p);record_symbols_=false;inspecting_=false;return symbols_;}
void Checker::check(const ast::Program& p){
  if(!p.modules.empty()){check_project(p);return;}if(scopes_.empty())scopes_.push_back({});install_builtins();
  for(auto& s:p.statements)if(auto t=std::dynamic_pointer_cast<ast::Type>(s))if(!scopes_.back().contains(t->name)){auto info=std::make_shared<UserTypeInfo>();info->name=t->name;info->generic_params=t->generic_params;TypeInfo obj(TypeKind::Object);obj.name=t->name;obj.object=info;scopes_.back()[t->name]=obj;}
  for(auto& s:p.statements)if(auto t=std::dynamic_pointer_cast<ast::Type>(s))prepare_type(t);
  for(auto& s:p.statements)if(auto f=std::dynamic_pointer_cast<ast::Function>(s))if(!scopes_.back().contains(f->name)){auto sig=std::make_shared<FunctionSig>();configure_signature(*f,sig);TypeInfo ft(TypeKind::Function);ft.callable=sig;scopes_.back()[f->name]=ft;}
  for(auto& s:p.statements)stmt(s);
}

} // namespace s