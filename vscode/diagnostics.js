function parseSeCheckOutput(output) {
  const text=String(output||'').replace(/\x1b\[[0-9;]*m/g,'').replace(/\r\n/g,'\n').trim();
  if(!text)return null;
  const header=text.match(/Error on line\s+(\d+)(?:,\s*column\s+(\d+))?(?:\s*\[(SE\d+)\])?/i);
  const line=header?Math.max(0,Number(header[1])-1):0;
  const parts=text.split(/\n\s*\n/).map(part=>part.trim()).filter(Boolean);
  const message=parts.find(part=>!/^Error on line\b/i.test(part)&&!/^\d+\s*\|/.test(part)&&!/^Try:|^Did you mean:/i.test(part))||text.split('\n').find(part=>part.trim()&&!/^Error on line\b/i.test(part.trim()))||'SE check failed.';
  const caret=text.match(/\n\s*\|([ \t]*)\^(~*)/);
  const column=header?.[2]?Math.max(0,Number(header[2])-1):Math.max(0,(caret?caret[1].replace(/\t/g,'    ').length:0)-1);
  const hint=text.match(/(?:^|\n)Try:\s*(.+)$/im)?.[1]?.trim()||'';
  const suggestion=text.match(/(?:^|\n)Did you mean: '([A-Za-z_]\w*)'\?/m)?.[1]||'';
  return {line,column,length:caret?1+caret[2].length:1,code:header?.[3]||'',message:message.trim(),hint,suggestion,raw:text};
}
module.exports={parseSeCheckOutput};
