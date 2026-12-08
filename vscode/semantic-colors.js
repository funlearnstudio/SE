// Lightweight, conservative editor analysis; not a substitute for the SE parser.
const tokenTypes=['namespace','type','class','typeParameter','function','method','parameter','variable','property'];
const reserved=new Set('say ask read set bytes make give if else repeat for while break continue in use type match case try fail await wait and or not true false none html css js style page when native int integer num double float text string bool boolean char'.split(' '));
const coreTypes=new Set('Int Num Text Bool Bytes List Map Set Function Unknown Option Result Task None Path File Duration Time Error'.split(' '));
const id=/[A-Za-z_][A-Za-z0-9_]*/g;
function mask(line) {
  return line.replace(/"(?:\\.|[^"\\])*"?|#.*$/g,s=>' '.repeat(s.length));
}
function indent(line){return (line.match(/^[ \t]*/)||[''])[0].replace(/\t/g,'    ').length;}
function collectTokens(source, modules={}) {
  const lines=source.split(/\r?\n/).map(mask);
  const globals=new Map(), imports=new Set(['webui','browser']), declarations=new Map(), frames=[], stack=[];
  function mark(line,start,name,type){declarations.set(line+':'+start,{line,start,length:name.length,type});}
  function def(line,match,name,type,scope) {
    const start=match.index+match[0].lastIndexOf(name);
    mark(line,start,name,type); scope.set(name,type);
  }
  const current=()=>stack[stack.length-1];
  for(let i=0;i<lines.length;i++){
    const line=lines[i], depth=indent(line);
    if(!line.trim()){frames[i]=stack.slice();continue;}
    while(stack.length&&depth<=current().depth)stack.pop();
    frames[i]=stack.slice();
    let m;
    if((m=line.match(/^\s*use\s+([A-Za-z_][A-Za-z0-9_]*)/))){
      imports.add(m[1]); def(i,m,m[1],'namespace',globals); continue;
    }
    if((m=line.match(/^\s*type\s+([A-Za-z_][A-Za-z0-9_]*)/))){
      def(i,m,m[1],'class',current()?.symbols||globals);
      const frame={depth,symbols:new Map(),kind:'type'}; stack.push(frame); continue;
    }
    if((m=line.match(/^\s*make\s+([A-Za-z_][A-Za-z0-9_]*)(?:\[[^\]]+\])?/))){
      def(i,m,m[1],current()?.kind==='type'?'method':'function',current()?.symbols||globals);
      const frame={depth,symbols:new Map(),kind:'function'};
      const tail=line.slice(m[0].length).split(/->/)[0];
      for(const p of tail.matchAll(/(?:^|\s)([A-Za-z_][A-Za-z0-9_]*)(?=[:\s]|$)/g)){
        const name=p[1]; if(reserved.has(name)||coreTypes.has(name))continue;
        const start=m[0].length+p.index+p[0].lastIndexOf(name);
        // Ignore a token after ':' (type annotation).
        if(/:\s*$/.test(line.slice(0,start)))continue;
        frame.symbols.set(name,'parameter'); mark(i,start,name,'parameter');
      }
      stack.push(frame);continue;
    }
    if((m=line.match(/^\s*(?:read\s+|for\s+)?([A-Za-z_][A-Za-z0-9_]*)(?=\s*(?:\[[^\n]*\]\s*(?::\s*[A-Z]\w*)?\s*=\s*\[\s*\]|=(?!=)|:\s*[A-Z]|\bin\b))/))){
      const name=m[1];
      if(!reserved.has(name)&&!coreTypes.has(name)){
        const scope=current()?.symbols||globals;
        def(i,m,name,scope.get(name)|| (current()?.kind==='type'?'property':'variable'),scope);
      }
    }
  }
  const result=[];
  for(let i=0;i<lines.length;i++){
    const line=lines[i];
    for(const match of line.matchAll(id)){
      const name=match[0], start=match.index;
      const decl=declarations.get(i+':'+start);
      if(decl){result.push(decl);continue;}
      // Member names may overlap language keywords; resolve members before filtering.
      const prefix=line.slice(0,start);
      const owner=prefix.match(/([A-Za-z_][A-Za-z0-9_]*)\s*\.\s*$/)?.[1];
      let type;
      if(owner&&imports.has(owner)){
        const member=(modules[owner]||[]).find(m=>m[0]===name);
        if(member)type=member[3]==='property'?'property':'function';
      } else if(!owner){
        if(imports.has(name)&&['webui','browser'].includes(name))type='namespace';
        else if(coreTypes.has(name))type='type';
        else if(!reserved.has(name)){
          for(const frame of [...(frames[i]||[])].reverse()){
            if(frame.symbols.has(name)){type=frame.symbols.get(name);break;}
          }
          type ||= globals.get(name);
        }
      }
      if(type)result.push({line:i,start,length:name.length,type});
    }
  }
  return result;
}
module.exports={collectTokens,tokenTypes};
