const fs = require('fs');
const os = require('os');
const path = require('path');
const vscode = require('vscode');

let runnerTerminal = null;
let statusBarItem = null;

function resolveGravionExecutable(filePath) {
  const config = vscode.workspace.getConfiguration('gravion');
  const configured = (config.get('executablePath') || 'gravion').trim();
  const isWin = process.platform === 'win32';
  const exeName = isWin ? 'gravion.exe' : 'gravion';

  const candidates = [];

  if (configured && configured !== 'gravion' && configured !== 'gravion.exe') {
    candidates.push(configured);
  }

  const workspaceFolders = vscode.workspace.workspaceFolders || [];
  for (const folder of workspaceFolders) {
    candidates.push(path.join(folder.uri.fsPath, 'build', exeName));
    candidates.push(path.join(folder.uri.fsPath, 'build', 'Release', exeName));
  }

  if (filePath) {
    let dir = path.dirname(filePath);
    for (let i = 0; i < 4; i++) {
      candidates.push(path.join(dir, 'build', exeName));
      candidates.push(path.join(dir, 'build', 'Release', exeName));
      dir = path.dirname(dir);
    }
  }

  if (isWin) {
    const localAppData = process.env.LOCALAPPDATA || path.join(os.homedir(), 'AppData', 'Local');
    candidates.push(path.join(localAppData, 'Gravion', 'bin', exeName));
  } else {
    candidates.push(path.join(os.homedir(), '.local', 'bin', exeName));
    candidates.push('/usr/local/bin/' + exeName);
  }

  for (const candidate of candidates) {
    if (fs.existsSync(candidate)) {
      return candidate;
    }
  }

  return configured || exeName;
}

function getOrCreateTerminal(cwd) {
  if (runnerTerminal && runnerTerminal.exitStatus === undefined) {
    return runnerTerminal;
  }
  runnerTerminal = vscode.window.createTerminal({
    name: 'Gravion Simulation',
    cwd: cwd || undefined,
  });
  return runnerTerminal;
}

async function runActiveGravionFile(headless) {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'gravion') {
    vscode.window.showWarningMessage('Open a .grv Gravion file first to run it.');
    return;
  }

  if (editor.document.isDirty) {
    await editor.document.save();
  }

  const filePath = editor.document.uri.fsPath;
  const exe = resolveGravionExecutable(filePath);
  const quote = (p) => `"${p.replace(/"/g, '\\"')}"`;
  const args = headless ? `${quote(filePath)} --headless 180` : quote(filePath);

  const terminal = getOrCreateTerminal(path.dirname(filePath));
  terminal.show(true);
  terminal.sendText(`${exe.includes(' ') ? quote(exe) : exe} ${args}`);
}

function updateStatusBar() {
  if (!statusBarItem) return;
  const editor = vscode.window.activeTextEditor;
  if (editor && editor.document.languageId === 'gravion') {
    statusBarItem.show();
  } else {
    statusBarItem.hide();
  }
}

function activate(context) {
  statusBarItem = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 100);
  statusBarItem.command = 'gravion.runFile';
  statusBarItem.text = '$(play) Run Gravion';
  statusBarItem.tooltip = 'Run the active .grv physics simulation';
  context.subscriptions.push(statusBarItem);

  context.subscriptions.push(
    vscode.commands.registerCommand('gravion.runFile', () => runActiveGravionFile(false)),
    vscode.commands.registerCommand('gravion.runHeadless', () => runActiveGravionFile(true)),
    vscode.window.onDidChangeActiveTextEditor(updateStatusBar),
    vscode.window.onDidCloseTerminal((term) => {
      if (term === runnerTerminal) runnerTerminal = null;
    })
  );

  updateStatusBar();
}

function deactivate() {}

module.exports = { activate, deactivate };
