function parseSymbols(text){
  return String(text||'').split(/\r?\n/).flatMap(line=>{
    const [row,col,name,type,result,...params]=line.split('\t');
    if(!/^\d+$/.test(row)||!/^\d+$/.test(col)||!name||!type)return [];
    return [{line:Number(row)-1,column:Number(col)-1,name,type,result,params}];
  });
}
function symbolAt(entries,line,column,name){
  return entries.filter(e=>e.line===line&&e.name===name&&e.column<=column).sort((a,b)=>b.column-a.column)[0];
}
function resolvedFunction(fn,entry){
  if(!entry||entry.type!=='Function')return fn;
  return {...fn,returnType:entry.result==='value'?'Unknown':entry.result||fn.returnType,params:fn.params.map((p,i)=>({...p,type:entry.params[i]==='value'?'Unknown':entry.params[i]||p.type}))};
}
module.exports={parseSymbols,symbolAt,resolvedFunction};
