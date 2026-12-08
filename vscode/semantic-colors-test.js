const assert=require('node:assert/strict');
const {collectTokens}=require('./semantic-colors');
const lines=['use math','make add x:Int -> Int','    y = x + 1','    give y','a = [1, 2]','say add a[0]','say "add x # comment" # add','say math.sqrt 4'];
const tokens=collectTokens(lines.join('\n'),{math:[['sqrt','sqrt n','Square root','function']]});
const has=(line,word,type)=>tokens.some(t=>t.line===line&&lines[line].slice(t.start,t.start+t.length)===word&&t.type===type);
assert(has(0,'math','namespace'));
assert(has(1,'add','function'));
assert(has(1,'x','parameter'));
assert(has(2,'x','parameter'));
assert(has(2,'y','variable'));
assert(has(5,'add','function'));
assert(has(7,'sqrt','function'));
assert(!tokens.some(t=>t.line===6));
console.log('SE semantic color tests passed');

const webTokens=collectTokens("page \"/\"\n    webui.heading \"SE\"",{webui:[["heading","heading title","Page heading"]]});
assert(webTokens.some(t=>t.type==="namespace"&&t.line===1));
assert(webTokens.some(t=>t.type==="function"&&t.line===1));
