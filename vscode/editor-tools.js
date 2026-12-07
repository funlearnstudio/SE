const vscode = require('vscode');
const path = require('path');
const { BUILTIN_MODULES, MODULE_DESCRIPTIONS, MODULE_MEMBERS } = require('./language-data');
const { collectTokens, tokenTypes } = require('./semantic-colors');

function activeSE() {
  const editor = vscode.window.activeTextEditor;
  return editor?.document.languageId === 'se' && editor.document.uri.scheme === 'file' ? editor : undefined;
}
async function runTask(mode) {
  if (!vscode.workspace.isTrusted) {
    vscode.window.showWarningMessage('Trust this workspace before running SE commands.');
    return;
  }
  const editor = activeSE();
  const folder = editor ? vscode.workspace.getWorkspaceFolder(editor.document.uri) : vscode.workspace.workspaceFolders?.[0];
  if (mode === 'web' && !editor) {
    vscode.window.showErrorMessage('Open a saved .se file first.');
    return;
  }
  if (mode === 'test' && !folder && !editor) {
    vscode.window.showErrorMessage('Open an SE project or saved .se file first.');
    return;
  }
  if (editor?.document.isDirty && !(await editor.document.save())) return;
  const cwd = folder?.uri.fsPath || (editor ? path.dirname(editor.document.uri.fsPath) : undefined);
  const config = vscode.workspace.getConfiguration('se', editor?.document.uri);
  const executable = config.get('executablePath', 'se');
  const args = mode === 'test' ? ['test', '.'] : mode === 'web' ? ['web', 'build', editor.document.uri.fsPath, config.get('web.outputDirectory', 'dist')] : ['--version'];
  const task = new vscode.Task({type:'se', mode}, folder || vscode.TaskScope.Workspace, 'SE: ' + mode, 'SE', new vscode.ProcessExecution(executable, args, cwd ? {cwd} : {}));
  task.presentationOptions = {reveal:vscode.TaskRevealKind.Always, panel:vscode.TaskPanelKind.Dedicated};
  await vscode.tasks.executeTask(task);
}
async function browseModules() {
  const module = await vscode.window.showQuickPick(BUILTIN_MODULES.map(name => ({label:name,description:MODULE_DESCRIPTIONS[name],name})), {placeHolder:'Search SE standard-library modules',matchOnDescription:true});
  if (!module) return;
  const members = MODULE_MEMBERS[module.name] || [];
  const choice = await vscode.window.showQuickPick(members.map(([name,signature,description]) => ({label:name,description:signature,detail:description,signature})), {placeHolder:module.name+' — search API signatures',matchOnDescription:true,matchOnDetail:true});
  if (!choice) return;
  const action = await vscode.window.showQuickPick(['Copy signature','Insert member name'],{placeHolder:choice.signature || module.name+'.'+choice.label});
  if (action === 'Copy signature') await vscode.env.clipboard.writeText(choice.signature || module.name+'.'+choice.label);
  if (action === 'Insert member name') {
    const editor=activeSE();
    if (editor) await editor.edit(edit=>edit.replace(editor.selection,module.name+'.'+choice.label));
  }
}
function activateEditorTools(context) {
  const legend = new vscode.SemanticTokensLegend(tokenTypes, []);
  const selector = {language:'se'};
  const changed = new vscode.EventEmitter();
  context.subscriptions.push(changed,
    vscode.workspace.onDidChangeConfiguration(e=>{if(e.affectsConfiguration('se.semanticHighlighting.enabled'))changed.fire();}),
    vscode.languages.registerDocumentSemanticTokensProvider(selector,{
      onDidChangeSemanticTokens:changed.event,
      provideDocumentSemanticTokens(document, cancellation) {
        const builder = new vscode.SemanticTokensBuilder(legend);
        if (!vscode.workspace.getConfiguration('se',document.uri).get('semanticHighlighting.enabled',true)) return builder.build();
        for (const t of collectTokens(document.getText(), MODULE_MEMBERS)) {
          if (cancellation.isCancellationRequested) return undefined;
          builder.push(t.line,t.start,t.length,tokenTypes.indexOf(t.type),0);
        }
        return builder.build();
      }
    },legend),
    vscode.commands.registerCommand('se.browseModules',browseModules),
    vscode.commands.registerCommand('se.testProject',()=>runTask('test')),
    vscode.commands.registerCommand('se.buildWeb',()=>runTask('web')),
    vscode.commands.registerCommand('se.showVersion',()=>runTask('version'))
  );
}
module.exports={activateEditorTools};
