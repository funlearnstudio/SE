const vscode = require('vscode');
const fs = require('fs/promises');
const path = require('path');
const { execFile } = require('child_process');
const { BUILTIN_MODULES, MODULES, MODULE_DESCRIPTIONS, MODULE_MEMBERS } = require('./language-data');
const { parseSeCheckOutput } = require('./diagnostics');
const { REFERENCE,referenceMarkdown,functionMarkdown,moduleMarkdown } = require('./keyword-help');
const {parseSymbols,symbolAt,resolvedFunction}=require('./compiler-symbols');
const compilerCache=new Map();
const zhHelp=()=>vscode.env.language.toLowerCase().startsWith('zh');

let seTerminal;
let diagnosticCollection;
let executableWarningShown = false;
const diagnosticTimers = new Map();
const diagnosticGenerations = new Map();

const SE_COMPLETIONS = [
  ['say', 'keyword', 'Output a value.'],
  ['ask', 'keyword', 'Read user input.'],
  ['read', 'keyword', 'Read typed standard input.'],
  ['make', 'keyword', 'Define a function.'],
  ['give', 'keyword', 'Return a value.'],
  ['if', 'keyword', 'Start a conditional branch.'],
  ['else', 'keyword', 'Start an alternative branch.'],
  ['repeat', 'keyword', 'Repeat a block a fixed number of times.'],
  ['for', 'keyword', 'Loop over values.'],
  ['while', 'keyword', 'Repeat while a condition is true.'],
  ['break', 'keyword', 'Exit the innermost loop.'],
  ['continue', 'keyword', 'Skip to the next iteration of the innermost loop.'],
  ['in', 'keyword', 'Used for iteration and membership.'],
  ['use', 'keyword', 'Import an SE module.'],
  ['type', 'keyword', 'Define a user type.'],
  ['match', 'keyword', 'Match a value.'],
  ['case', 'keyword', 'Define a match case.'],
  ['try', 'keyword', 'Handle or propagate a recoverable failure.'],
  ['fail', 'keyword', 'Create a recoverable failure.'],
  ['await', 'keyword', 'Wait for asynchronous work where supported.'],
  ['wait', 'keyword', 'Pause for a Duration.'],
  ['and', 'keyword', 'Logical AND.'],
  ['or', 'keyword', 'Logical OR.'],
  ['not', 'keyword', 'Logical NOT.'],
  ['true', 'value', 'Boolean true.'],
  ['false', 'value', 'Boolean false.'],
  ['none', 'value', 'Empty/none literal where accepted.'],
  ...MODULES.map(([name, description]) => [name, 'module', description]),

  ['webui', 'module', 'Built-in SE Web namespace; no use required.'],
  ['browser', 'module', 'Existing Web browser runtime.'],
  ['html', 'web', 'HTML structure inside an SE Web component.'],
  ['css', 'web', 'CSS styles inside an SE Web component.'],
  ['style', 'web', 'Component styling.'],
  ['js', 'web', 'Browser behavior.'],
  ['page', 'web', 'Define a web page.'],
  ['when', 'web', 'Handle an event.'],
  ['native', 'web', 'Embed native browser content in SE Web.']
];

const TYPE_MEMBERS = {
  Text: [
    ['len', 'property', 'Text length.'],
    ['upper', 'method', 'Uppercase Text.'],
    ['lower', 'method', 'Lowercase Text.']
  ],
  List: [
    ['len', 'property', 'List length.']
  ],
  Map: [
    ['len', 'property', 'Map size.']
  ],
  Set: [
    ['len', 'property', 'Set size.']
  ],
  Error: [
    ['message', 'property', 'Human-readable error message.']
  ]
};

function quote(value) {
  return `"${String(value).replace(/"/g, '\\"')}"`;
}

function terminalForRun() {
  const config = vscode.workspace.getConfiguration('se');
  const reuse = config.get('reuseTerminal', true);
  if (reuse) {
    if (!seTerminal || seTerminal.exitStatus) {
      seTerminal = vscode.window.createTerminal('SE');
    }
    return seTerminal;
  }
  return vscode.window.createTerminal('SE');
}

async function run(command) {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'se') {
    vscode.window.showErrorMessage('Open an SE .se file first.');
    return;
  }

  if (editor.document.isUntitled) {
    vscode.window.showErrorMessage('Save the SE file before running it.');
    return;
  }

  if (editor.document.isDirty) {
    const saved = await editor.document.save();
    if (!saved) {
      vscode.window.showErrorMessage('Could not save the SE file.');
      return;
    }
  }

  const config = vscode.workspace.getConfiguration('se');
  const executable = config.get('executablePath', 'se');
  const file = editor.document.uri.fsPath;
  const cwd = vscode.workspace.getWorkspaceFolder(editor.document.uri)?.uri.fsPath
    || require('path').dirname(file);

  const terminal = terminalForRun();
  terminal.show(true);
  terminal.sendText(`cd ${quote(cwd)} && ${quote(executable)} ${command} ${quote(file)}`, true);
}

function completionKind(type) {
  switch (type) {
    case 'keyword': return vscode.CompletionItemKind.Keyword;
    case 'module': return vscode.CompletionItemKind.Module;
    case 'web': return vscode.CompletionItemKind.Property;
    case 'value': return vscode.CompletionItemKind.Value;
    case 'function': return vscode.CompletionItemKind.Function;
    case 'method': return vscode.CompletionItemKind.Method;
    case 'property': return vscode.CompletionItemKind.Property;
    case 'type': return vscode.CompletionItemKind.Class;
    case 'variable': return vscode.CompletionItemKind.Variable;
    default: return vscode.CompletionItemKind.Text;
  }
}

function indentOf(text) {
  const match = text.match(/^\s*/);
  return match ? match[0].replace(/\t/g, '    ').length : 0;
}

function stripComment(line) {
  let inString = false;
  let escaped = false;
  for (let i = 0; i < line.length; i++) {
    const ch = line[i];
    if (escaped) {
      escaped = false;
      continue;
    }
    if (ch === '\\' && inString) {
      escaped = true;
      continue;
    }
    if (ch === '"') {
      inString = !inString;
      continue;
    }
    if (ch === '#' && !inString) return line.slice(0, i);
  }
  return line;
}

function parseFunctionHeader(code) {
  const match = code.match(/^\s*make\s+([A-Za-z_][A-Za-z0-9_]*)(?:\[[^\]]+\])?\s*(.*)$/);
  if (!match) return null;
  const name = match[1];
  const tail = match[2].trim();
  const returnSplit = tail.split(/\s*->\s*/);
  const paramText = returnSplit[0] || '';
  const returnType = returnSplit.length > 1 ? returnSplit[1].trim() : undefined;
  const params = paramText
    ? paramText.split(/\s+/).filter(Boolean).map((token) => {
      const pair = token.split(':');
      return { name: pair[0], type: pair[1] };
    })
    : [];
  return { name, params, returnType };
}

function inferValueType(rhs, model) {
  const text = rhs.trim();
  if (/^"(?:[^"\\]|\\.)*"$/.test(text)) return 'Text';
  if (/^(true|false)$/.test(text)) return 'Bool';
  if (/^-?\d+$/.test(text)) return 'Int';
  if (/^-?(?:\d+\.\d*|\d*\.\d+)$/.test(text)) return 'Num';
  if (/^\[/.test(text)) return 'List';
  if (/^\{/.test(text)) return 'Map';
  const ctor = text.match(/^([A-Z][A-Za-z0-9_]*)\b/);
  if (ctor && model.types.has(ctor[1])) return ctor[1];
  const source = text.match(/^([A-Za-z_][A-Za-z0-9_]*)$/);
  if (source && model.variables.has(source[1])) return model.variables.get(source[1]).type;
  return undefined;
}

function analyzeDocument(document) {
  const model = {
    functions: new Map(),
    types: new Map(),
    variables: new Map(),
    modules: new Set(),
    symbols: []
  };

  let currentType = null;
  let currentTypeIndent = -1;

  for (let lineNumber = 0; lineNumber < document.lineCount; lineNumber++) {
    const raw = document.lineAt(lineNumber).text;
    const code = stripComment(raw);
    const trimmed = code.trim();
    const indent = indentOf(code);

    if (!trimmed) continue;

    if (currentType && indent <= currentTypeIndent) {
      currentType = null;
      currentTypeIndent = -1;
    }

    const useMatch = trimmed.match(/^use\s+([A-Za-z_][A-Za-z0-9_.]*)$/);
    if (useMatch) {
      model.modules.add(useMatch[1]);
      continue;
    }

    const typeMatch = trimmed.match(/^type\s+([A-Za-z_][A-Za-z0-9_]*)(?:\[[^\]]+\])?/);
    if (typeMatch) {
      const name = typeMatch[1];
      const info = {
        name,
        line: lineNumber,
        range: document.lineAt(lineNumber).range,
        fields: new Map(),
        methods: new Map()
      };
      model.types.set(name, info);
      model.symbols.push({ name, kind: vscode.SymbolKind.Class, line: lineNumber });
      currentType = info;
      currentTypeIndent = indent;
      continue;
    }

    const fn = parseFunctionHeader(code);
    if (fn) {
      const info = {
        ...fn,
        line: lineNumber,
        range: document.lineAt(lineNumber).range,
        signature: `${fn.name}${fn.params.length ? ' ' + fn.params.map((p) => p.type ? `${p.name}:${p.type}` : p.name).join(' ') : ''}${fn.returnType ? ` -> ${fn.returnType}` : ''}`
      };
      if (currentType && indent > currentTypeIndent) {
        currentType.methods.set(fn.name, info);
        model.symbols.push({ name: `${currentType.name}.${fn.name}`, kind: vscode.SymbolKind.Method, line: lineNumber });
      } else {
        model.functions.set(fn.name, info);
        model.symbols.push({ name: fn.name, kind: vscode.SymbolKind.Function, line: lineNumber });
      }
      continue;
    }

    const inputDeclaration = code.match(/^\s*read\s+([A-Za-z_][A-Za-z0-9_]*)\s*(\[[^\]\r\n]+\])?\s*:\s*(Int|Num|Text|Bool)\s*$/);
    if (inputDeclaration) {
      const name = inputDeclaration[1];
      const type = inputDeclaration[2] ? 'List' : inputDeclaration[3];
      model.variables.set(name, { name, type, line: lineNumber, range: document.lineAt(lineNumber).range });
      model.symbols.push({ name, kind: vscode.SymbolKind.Variable, line: lineNumber });
      continue;
    }

    // Sized declarations define a List variable, not an indexed assignment.
    const sizedList = code.match(/^\s*([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\r\n]*\])+\s*(?::\s*(?:Int|Num|Bool|Text))?\s*=\s*\[\s*\]\s*$/);
    const assignment = sizedList ? [null, sizedList[1], '[]'] : code.match(/^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.+)$/);
    if (assignment) {
      const name = assignment[1];
      const rhs = assignment[2];
      if (currentType && indent > currentTypeIndent) {
        currentType.fields.set(name, {
          name,
          type: inferValueType(rhs, model),
          line: lineNumber,
          range: document.lineAt(lineNumber).range
        });
        model.symbols.push({ name: `${currentType.name}.${name}`, kind: vscode.SymbolKind.Field, line: lineNumber });
      } else {
        model.variables.set(name, {
          name,
          type: inferValueType(rhs, model),
          line: lineNumber,
          range: document.lineAt(lineNumber).range
        });
        model.symbols.push({ name, kind: vscode.SymbolKind.Variable, line: lineNumber });
      }
    }
  }

  return model;
}

function makeCompletion(label, kind, detail, documentation, sortText) {
  const item = new vscode.CompletionItem(label, kind);
  item.detail = detail;
  item.sortText = sortText || `1-${label}`;
  if (documentation) item.documentation = new vscode.MarkdownString(documentation);
  return item;
}

function moduleMemberItems(moduleName) {
  return (MODULE_MEMBERS[moduleName] || []).map(([name, signature, description, kind = 'function']) => {
    const item = makeCompletion(
      name,
      completionKind(kind),
      `${moduleName}.${signature}`,
      moduleMarkdown(moduleName,[name,signature,description,kind],zhHelp()),
      `0-${name}`
    );
    item.insertText = name;
    return item;
  });
}

function typeMemberItems(typeName, model) {
  const items = [];

  for (const [name, kind, description] of TYPE_MEMBERS[typeName] || []) {
    items.push(makeCompletion(name, completionKind(kind), `${typeName} ${kind}`, description, `0-${name}`));
  }

  const userType = model.types.get(typeName);
  if (userType) {
    for (const [name, field] of userType.fields) {
      items.push(makeCompletion(
        name,
        vscode.CompletionItemKind.Field,
        field.type ? `${typeName}.${name}: ${field.type}` : `${typeName}.${name}`,
        'SE field',
        `0-${name}`
      ));
    }
    for (const [name, method] of userType.methods) {
      items.push(makeCompletion(
        name,
        vscode.CompletionItemKind.Method,
        `${typeName}.${method.signature}`,
        'SE method',
        `0-${name}`
      ));
    }
  }

  return items;
}

function memberTarget(document, position) {
  const prefix = document.lineAt(position.line).text.slice(0, position.character);
  const match = prefix.match(/([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)?$/);
  return match ? match[1] : null;
}

function createCompletionProvider() {
  return {
    provideCompletionItems(document, position) {
      const model = analyzeDocument(document);
      const prefix = document.lineAt(position.line).text.slice(0, position.character);
      const useContext = prefix.match(/^\s*use\s+([A-Za-z_][A-Za-z0-9_.]*)?$/);

      if (useContext) {
        return MODULES.map(([name, description]) => {
          const item = makeCompletion(
            name,
            vscode.CompletionItemKind.Module,
            'SE built-in module',
            description,
            `0-${name}`
          );
          item.insertText = name;
          return item;
        });
      }

      const target = memberTarget(document, position);
      if (target) {
        if (model.modules.has(target) || MODULE_MEMBERS[target]) {
          return moduleMemberItems(target);
        }
        if (model.variables.has(target)) {
          const type = model.variables.get(target).type;
          if (type) return typeMemberItems(type, model);
        }
        if (model.types.has(target)) {
          return typeMemberItems(target, model);
        }
        return [];
      }

      const items = [];

      const documented=[...SE_COMPLETIONS,...Object.keys(REFERENCE).filter(word=>!SE_COMPLETIONS.some(item=>item[0]===word)).map(word=>[word,/^[A-Z]/.test(word)?'type':'function',REFERENCE[word].en])];
      for (const [word, type, description] of documented) {
        items.push(makeCompletion(
          word,
          completionKind(type),
          REFERENCE[word]?.syntax || `SE ${type}`,
          referenceMarkdown(word,zhHelp()) || description,
          `0-${word}`
        ));
      }

      for (const [name, info] of model.functions) {
        items.push(makeCompletion(
          name,
          vscode.CompletionItemKind.Function,
          info.signature,
          'Function defined in this SE file.',
          `1-${name}`
        ));
      }

      for (const [name] of model.types) {
        items.push(makeCompletion(
          name,
          vscode.CompletionItemKind.Class,
          `SE type ${name}`,
          'Type defined in this SE file.',
          `1-${name}`
        ));
      }

      for (const [name, info] of model.variables) {
        items.push(makeCompletion(
          name,
          vscode.CompletionItemKind.Variable,
          info.type ? `${name}: ${info.type}` : 'SE variable',
          'Variable defined in this SE file.',
          `2-${name}`
        ));
      }

      return items;
    }
  };
}

function wordAt(document, position) {
  const range = document.getWordRangeAtPosition(position, /[A-Za-z_][A-Za-z0-9_]*/);
  if (!range) return null;
  return { word: document.getText(range), range };
}

function visibleParameter(document, position, word) {
  let boundary=indentOf(document.lineAt(position.line).text);
  for(let i=position.line;i>=0;i--){
    const code=stripComment(document.lineAt(i).text);
    if(!code.trim())continue;
    const depth=indentOf(code);
    if(i!==position.line&&depth>=boundary)continue;
    const fn=parseFunctionHeader(code);
    if(fn)return fn.params.find(p=>p.name===word);
    boundary=Math.min(boundary,depth);
    if(boundary===0&&i!==position.line)break;
  }
  return null;
}
function createHoverProvider() {
  return {
    async provideHover(document, position) {
      const found=wordAt(document,position);
      if(!found)return null;
      const {word,range}=found;
      const model=analyzeDocument(document);
      const zh=zhHelp();
      const line=document.lineAt(position.line).text;
      const before=line.slice(0,range.start.character);
      const moduleName=before.match(/([A-Za-z_]\w*)\.$/)?.[1];
      const hover=markdown=>new vscode.Hover(new vscode.MarkdownString(markdown),range);
      const codeHover=(kind,signature,details)=>{
        const md=new vscode.MarkdownString();
        md.appendCodeblock('('+kind+') '+signature,'se');
        if(details)md.appendMarkdown('\n\n'+details);
        return new vscode.Hover(md,range);
      };
      if(!moduleName){
        const reference=referenceMarkdown(word,zh);
        if(reference)return hover(reference);
      }
      const version=document.version;
      const entryList=await loadCompilerSymbols(document);
      if(document.version!==version)return null;
      const entry=symbolAt(entryList,position.line,range.start.character,word);
      if(moduleName){
        const member=MODULE_MEMBERS[moduleName]?.find(m=>m[0]===word);
        if(member){
          const md=moduleMarkdown(moduleName,member,zh);
          if(entry?.result){
            const types=entry.params.map(t=>t==='value'?'Unknown':t);
            const rawNames=member[1].split(/\s+/).slice(1);
            const args=types.map((t,i)=>(/^[A-Za-z_]\w*$/.test(rawNames[i]||'')?rawNames[i]:'arg'+(i+1))+':'+t).join(' ');
            return codeHover('function',moduleName+'.'+word+(args?' '+args:'')+' -> '+(entry.result==='value'?'Unknown':entry.result),md);
          }
          return hover(md);
        }
      }
      const fn=model.functions.get(word);
      if(fn&&(!entry||entry.type==='Function'))return hover(functionMarkdown(resolvedFunction(fn,entry),zh));
      const param=visibleParameter(document,position,word);
      const type=model.types.get(word);
      if(type&&(!entry||entry.type===word))return codeHover('type','type '+word,[...type.fields.keys()].map(x=>'- '+x).join('\n'));
      if(entry&&entry.type!=='Function'&&entry.type!=='Module'){
        const resolved=entry.type==='value'?'Unknown':entry.type;
        const initializer=line.match(/^\s*([A-Za-z_]\w*)\s*=\s*(-?\d+(?:\.\d+)?|true|false|"(?:\\.|[^"\\])*")\s*(?:#.*)?$/);
        const literal=initializer&&initializer[1]===word?(zh?'初始值：':'Initializer: ')+initializer[2]:'';
        return codeHover(param?'parameter':'variable',word+': '+resolved,[zh?'由 SE 編譯器解析的型別。':'Type resolved by the SE compiler.',literal].filter(Boolean).join('\n\n'));
      }
      if(param)return codeHover('parameter',word+': '+(param.type||'Unknown'),zh?'函式參數（宣告資訊）。':'Function parameter (declaration information).');
      const variable=model.variables.get(word);
      if(variable&&variable.line===position.line)return codeHover('variable',word+': '+(variable.type||'Unknown'),zh?'編輯器暫時推斷；尚未經編譯器驗證。':'Editor estimate; not yet verified by the compiler.');
      if(MODULE_DESCRIPTIONS[word])return codeHover('module','use '+word,MODULE_DESCRIPTIONS[word]);
      const builtin=SE_COMPLETIONS.find(([name])=>name===word);
      return builtin?codeHover(builtin[1],word,builtin[2]):null;
    }
  };
}

function createDefinitionProvider() {
  return {
    provideDefinition(document, position) {
      const found = wordAt(document, position);
      if (!found) return null;
      const model = analyzeDocument(document);
      const { word } = found;
      const info = model.functions.get(word) || model.types.get(word) || model.variables.get(word);
      if (!info) return null;
      return new vscode.Location(document.uri, new vscode.Position(info.line, 0));
    }
  };
}

function createDocumentSymbolProvider() {
  return {
    provideDocumentSymbols(document) {
      const model = analyzeDocument(document);
      const result = [];

      for (const [name, type] of model.types) {
        const symbol = new vscode.DocumentSymbol(
          name,
          'SE type',
          vscode.SymbolKind.Class,
          type.range,
          type.range
        );

        for (const [fieldName, field] of type.fields) {
          symbol.children.push(new vscode.DocumentSymbol(
            fieldName,
            field.type || 'field',
            vscode.SymbolKind.Field,
            field.range,
            field.range
          ));
        }

        for (const [methodName, method] of type.methods) {
          symbol.children.push(new vscode.DocumentSymbol(
            methodName,
            method.signature,
            vscode.SymbolKind.Method,
            method.range,
            method.range
          ));
        }

        result.push(symbol);
      }

      for (const [name, fn] of model.functions) {
        result.push(new vscode.DocumentSymbol(
          name,
          fn.signature,
          vscode.SymbolKind.Function,
          fn.range,
          fn.range
        ));
      }

      for (const [name, variable] of model.variables) {
        result.push(new vscode.DocumentSymbol(
          name,
          variable.type || 'variable',
          vscode.SymbolKind.Variable,
          variable.range,
          variable.range
        ));
      }

      return result;
    }
  };
}

function memberSignatureHelp(line) {
  const match = line.match(/([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)\s+(.*)$/);
  if (!match) return null;
  const [, moduleName, memberName, argsText] = match;
  const member = (MODULE_MEMBERS[moduleName] || []).find(([name]) => name === memberName);
  if (!member) return null;
  const [, signature, description, kind = 'function'] = member;
  if (kind !== 'function') return null;

  const pieces = signature.split(/\s+/).slice(1);
  const params = pieces.filter((part) => part && part !== '|' && !part.includes('range'));
  if (!params.length) return null;

  const args = argsText.trim() ? argsText.trim().split(/\s+/) : [];
  const activeParameter = Math.max(0, Math.min(params.length - 1, args.length ? args.length - 1 : 0));
  const help = new vscode.SignatureHelp();
  const sig = new vscode.SignatureInformation(`${moduleName}.${signature}`, description);
  sig.parameters = params.map((param) => new vscode.ParameterInformation(param));
  help.signatures = [sig];
  help.activeSignature = 0;
  help.activeParameter = activeParameter;
  return help;
}

function createSignatureHelpProvider() {
  return {
    async provideSignatureHelp(document, position) {
      const line = document.lineAt(position.line).text.slice(0, position.character);
      const moduleHelp = memberSignatureHelp(line);
      if (moduleHelp) return moduleHelp;

      const model = analyzeDocument(document);
      let best = null;
      for (const [name, fn] of model.functions) {
        const index = line.lastIndexOf(name);
        if (index < 0) continue;
        const before = index === 0 ? '' : line[index - 1];
        if (before && /[A-Za-z0-9_]/.test(before)) continue;
        if (!best || index > best.index) best = { index, name, fn };
      }

      if (!best || !best.fn.params.length) return null;

      const afterName = line.slice(best.index + best.name.length).trimStart();
      const args = afterName ? afterName.split(/\s+/) : [];
      const activeParameter = Math.max(0, Math.min(best.fn.params.length - 1, args.length ? args.length - 1 : 0));

      const help = new vscode.SignatureHelp();
      const entries=await loadCompilerSymbols(document);
      const actual=resolvedFunction(best.fn,symbolAt(entries,position.line,best.index,best.name));
      const signature='make '+actual.name+actual.params.map(p=>' '+p.name+':'+(p.type||'Unknown')).join('')+' -> '+(actual.returnType||'Unknown');
      const sig = new vscode.SignatureInformation(signature, new vscode.MarkdownString(functionMarkdown(actual,zhHelp())));
      sig.parameters = actual.params.map((param) => new vscode.ParameterInformation(
        param.type ? `${param.name}:${param.type}` : param.name
      ));
      help.signatures = [sig];
      help.activeSignature = 0;
      help.activeParameter = activeParameter;
      return help;
    }
  };
}

function createReferenceProvider() {
  return {
    provideReferences(document, position, context) {
      const found = wordAt(document, position);
      if (!found) return [];
      const word = found.word;
      const refs = [];
      const regex = new RegExp(`\\b${word.replace(/[.*+?^${}()|[\\]\\\\]/g, '\\$&')}\\b`, 'g');

      for (let lineNumber = 0; lineNumber < document.lineCount; lineNumber++) {
        const text = stripComment(document.lineAt(lineNumber).text);
        let match;
        while ((match = regex.exec(text)) !== null) {
          const range = new vscode.Range(
            new vscode.Position(lineNumber, match.index),
            new vscode.Position(lineNumber, match.index + word.length)
          );
          if (!context.includeDeclaration) {
            const model = analyzeDocument(document);
            const declaration = model.functions.get(word) || model.types.get(word) || model.variables.get(word);
            if (declaration && declaration.line === lineNumber) continue;
          }
          refs.push(new vscode.Location(document.uri, range));
        }
      }
      return refs;
    }
  };
}

function execFileAsync(executable, args, options) {
  return new Promise((resolve, reject) => {
    execFile(executable, args, options, (error, stdout, stderr) => {
      if (error) {
        error.stdout = stdout;
        error.stderr = stderr;
        reject(error);
        return;
      }
      resolve({ stdout, stderr });
    });
  });
}

async function loadCompilerSymbols(document) {
  if(document.uri.scheme!=='file'||/^\s*(?:page\s+["']|(?:html|css|js|style)\s*$)/m.test(document.getText()))return [];
  const key=document.uri.toString(),version=document.version,source=document.getText();
  const cached=compilerCache.get(key);
  if(cached?.version===version)return cached.promise;
  const promise=(async()=>{
    const original=document.uri.fsPath,temporary=document.isDirty;
    const temp=temporary?path.join(path.dirname(original),'.se-hover-'+process.pid+'-'+Math.random().toString(16).slice(2)+'.se'):original;
    let created=false;
    try{
      if(temporary){await fs.writeFile(temp,source,{encoding:'utf8',flag:'wx'});created=true;}
      const result=await execFileAsync(vscode.workspace.getConfiguration('se').get('executablePath','se'),['symbols',temp],{cwd:path.dirname(original),timeout:8000,maxBuffer:2*1024*1024,windowsHide:true});
      return parseSymbols(result.stdout);
    }catch(_){return [];}finally{if(created)await fs.unlink(temp).catch(()=>{});}
  })();
  compilerCache.set(key,{version,promise});return promise;
}
function diagnosticRange(document, parsed) {
  const line = Math.max(0, Math.min(parsed.line, Math.max(0, document.lineCount - 1)));
  const text = document.lineAt(line).text;
  const start = Math.max(0, Math.min(parsed.column, text.length));
  const end = Math.min(text.length, start + Math.max(1,parsed.length || 1));
  return new vscode.Range(line, start, line, end);
}

async function compilerDiagnostics(document, generation) {
  if (!diagnosticCollection || document.languageId !== 'se' || document.uri.scheme !== 'file') return;

  const config = vscode.workspace.getConfiguration('se');
  if (!config.get('diagnostics.enabled', true)) {
    diagnosticCollection.delete(document.uri);
    return;
  }

  const executable = config.get('executablePath', 'se');
  const originalPath = document.uri.fsPath;
  const cwd = vscode.workspace.getWorkspaceFolder(document.uri)?.uri.fsPath || path.dirname(originalPath);
  const temporary = document.isDirty;
  const checkPath = temporary
    ? path.join(path.dirname(originalPath), `.${path.basename(originalPath)}.vscode-${process.pid}-${Date.now()}.se`)
    : originalPath;

  try {
    if (temporary) await fs.writeFile(checkPath, document.getText(), 'utf8');
    await execFileAsync(executable, /^\s*(?:page\s+["']|(?:html|css|js|style)\s*$)/m.test(document.getText()) ? ['web','check',checkPath] : ['check',checkPath], {
      cwd,
      windowsHide: true,
      timeout: 15000,
      maxBuffer: 1024 * 1024
    });

    if (diagnosticGenerations.get(document.uri.toString()) === generation) {
      diagnosticCollection.delete(document.uri);
    }
  } catch (error) {
    if (error && error.code === 'ENOENT') {
      diagnosticCollection.delete(document.uri);
      if (!executableWarningShown) {
        executableWarningShown = true;
        vscode.window.showWarningMessage(
          `SE diagnostics could not find '${executable}'. Install SE or set SE: Executable Path.`
        );
      }
      return;
    }

    const output = [error?.stderr, error?.stdout].filter(Boolean).join('\n');
    const parsed = parseSeCheckOutput(output);
    if (!parsed) return;
    if (diagnosticGenerations.get(document.uri.toString()) !== generation) return;

    const diagnostic = new vscode.Diagnostic(
      diagnosticRange(document, parsed),
      parsed.message,
      vscode.DiagnosticSeverity.Error
    );
    diagnostic.source = 'SE';
    diagnostic.code = parsed.code || 'se-check';
    if(parsed.suggestion)diagnostic.message += "\nDid you mean: '"+parsed.suggestion+"'?";
    if (parsed.hint) {
      diagnostic.message += `\nHint: ${parsed.hint}`;
    }
    diagnosticCollection.set(document.uri, [diagnostic]);
  } finally {
    if (temporary) {
      try { await fs.unlink(checkPath); } catch (_) { /* already removed */ }
    }
  }
}

function createDiagnosticFixes(){
  return {provideCodeActions(document,range,context){
    const fixes=[];
    for(const d of context.diagnostics){
      if(d.source!=='SE'||!['SE2001','SE2002'].includes(d.code))continue;
      const suggestion=d.message.match(/Did you mean: '([A-Za-z_]\w*)'\?/)?.[1];
      const old=document.getText(d.range);
      if(!suggestion||!/^[A-Za-z_]\w*$/.test(old)||!d.message.includes("'"+old+"'"))continue;
      const fix=new vscode.CodeAction('Replace '+old+' with '+suggestion,vscode.CodeActionKind.QuickFix);
      fix.edit=new vscode.WorkspaceEdit();fix.edit.replace(document.uri,d.range,suggestion);
      fix.diagnostics=[d];fix.isPreferred=true;fixes.push(fix);
    }
    return fixes;
  }};
}
function scheduleDiagnostics(document, immediate = false) {
  if (!document || document.languageId !== 'se' || document.uri.scheme !== 'file') return;
  const key = document.uri.toString();
  const previous = diagnosticTimers.get(key);
  if (previous) clearTimeout(previous);

  const generation = (diagnosticGenerations.get(key) || 0) + 1;
  diagnosticGenerations.set(key, generation);
  const delay = immediate ? 0 : Math.max(100, vscode.workspace.getConfiguration('se').get('diagnostics.delay', 450));
  const timer = setTimeout(() => {
    diagnosticTimers.delete(key);
    compilerDiagnostics(document, generation);
  }, delay);
  diagnosticTimers.set(key, timer);
}

async function checkProblems() {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'se') {
    vscode.window.showErrorMessage('Open an SE .se file first.');
    return;
  }
  scheduleDiagnostics(editor.document, true);
}

async function openSyntaxGuide(context) {
  const guide = vscode.Uri.joinPath(context.extensionUri, 'TUTORIAL-zh-TW.md');
  await vscode.commands.executeCommand('markdown.showPreview', guide);
}

function normalizeSeFormatting(text) {
  const lines = text.replace(/\r\n?/g, '\n').split('\n');
  const result = lines.map((line) => {
    const clean = line.replace(/[ \t]+$/g, '');
    if (!clean) return '';
    const indent = clean.match(/^[ \t]*/)[0];
    const columns = [...indent].reduce((n, ch) => n + (ch === '\t' ? 4 : 1), 0);
    return ' '.repeat(columns) + clean.slice(indent.length);
  }).join('\n');
  return result.endsWith('\n') ? result : result + '\n';
}

function createFormattingProvider() {
  return {
    provideDocumentFormattingEdits(document) {
      const source = document.getText();
      const formatted = normalizeSeFormatting(source);
      if (source === formatted) return [];
      return [vscode.TextEdit.replace(new vscode.Range(document.positionAt(0), document.positionAt(source.length)), formatted)];
    }
  };
}

function activate(context) {
  require('./editor-tools').activateEditorTools(context);
  const selector = { language: 'se', scheme: 'file' };
  diagnosticCollection = vscode.languages.createDiagnosticCollection('se');

  context.subscriptions.push(
    diagnosticCollection,
    vscode.languages.registerCompletionItemProvider(selector, createCompletionProvider(), '.'),
    vscode.languages.registerHoverProvider(selector, createHoverProvider()),
    vscode.languages.registerCodeActionsProvider(selector,createDiagnosticFixes(),{providedCodeActionKinds:[vscode.CodeActionKind.QuickFix]}),
    vscode.languages.registerDefinitionProvider(selector, createDefinitionProvider()),
    vscode.languages.registerDocumentSymbolProvider(selector, createDocumentSymbolProvider()),
    vscode.languages.registerSignatureHelpProvider(selector, createSignatureHelpProvider(), ' '),
    vscode.languages.registerReferenceProvider(selector, createReferenceProvider()),
    vscode.languages.registerDocumentFormattingEditProvider(selector, createFormattingProvider()),
    vscode.commands.registerCommand('se.run', () => run('run')),
    vscode.commands.registerCommand('se.check', () => run('check')),
    vscode.commands.registerCommand('se.checkProblems', checkProblems),
    vscode.commands.registerCommand('se.build', () => run('build')),
    vscode.commands.registerCommand('se.format', async () => vscode.commands.executeCommand('editor.action.formatDocument')),
    vscode.commands.registerCommand('se.openGuide', () => openSyntaxGuide(context)),
    vscode.workspace.onDidOpenTextDocument((document) => scheduleDiagnostics(document, true)),
    vscode.workspace.onDidSaveTextDocument((document) => scheduleDiagnostics(document, true)),
    vscode.workspace.onDidChangeTextDocument((event) => scheduleDiagnostics(event.document, false)),
    vscode.workspace.onDidCloseTextDocument((document) => {
      const key = document.uri.toString();
      const timer = diagnosticTimers.get(key);
      if (timer) clearTimeout(timer);
      diagnosticTimers.delete(key);
      diagnosticGenerations.delete(key);
      compilerCache.delete(key);
      diagnosticCollection.delete(document.uri);
    }),
    vscode.workspace.onDidChangeConfiguration((event) => {
      if (event.affectsConfiguration('se.executablePath')) {executableWarningShown = false;compilerCache.clear();}
      if (event.affectsConfiguration('se.diagnostics')) {
        for (const document of vscode.workspace.textDocuments) scheduleDiagnostics(document, true);
      }
    }),
    vscode.window.onDidCloseTerminal((terminal) => {
      if (terminal === seTerminal) seTerminal = undefined;
    })
  );

  for (const document of vscode.workspace.textDocuments) {
    scheduleDiagnostics(document, true);
  }
}

function deactivate() {
  for (const timer of diagnosticTimers.values()) clearTimeout(timer);
  diagnosticTimers.clear();
  if (diagnosticCollection) diagnosticCollection.dispose();
  if (seTerminal) seTerminal.dispose();
}

module.exports = { activate, deactivate };
