import * as vscode from 'vscode';
import * as path from 'path';

let activeTerminal: vscode.Terminal | undefined;

export function activate(context: vscode.ExtensionContext) {
  const runCmd = vscode.commands.registerCommand('nerw.runFile', async (uri?: vscode.Uri) => {
    const targetUri = uri ?? vscode.window.activeTextEditor?.document.uri;
    if (!targetUri) {
      vscode.window.showErrorMessage('NerW: no active .Nerw file to run.');
      return;
    }

    const doc = await vscode.workspace.openTextDocument(targetUri);
    if (doc.languageId !== 'nerw' && !targetUri.fsPath.toLowerCase().endsWith('.nerw')) {
      vscode.window.showWarningMessage('NerW: current file is not a .Nerw script.');
      return;
    }

    if (doc.isDirty) {
      await doc.save();
    }

    const config = vscode.workspace.getConfiguration('nerw');
    const binaryPath = config.get<string>('binaryPath') || '/home/alex64/projects/auto-lang/native-c/nerw';
    const cwd = path.dirname(targetUri.fsPath);

    if (!activeTerminal || activeTerminal.exitStatus !== undefined) {
      activeTerminal = vscode.window.createTerminal({
        name: 'NerW',
        cwd
      });
    }

    activeTerminal.show(true);
    const quotedBin = shellQuote(binaryPath);
    const quotedFile = shellQuote(targetUri.fsPath);
    activeTerminal.sendText(`${quotedBin} ${quotedFile}`, true);
  });

  context.subscriptions.push(runCmd);

  context.subscriptions.push(
    vscode.window.onDidCloseTerminal((term) => {
      if (term === activeTerminal) {
        activeTerminal = undefined;
      }
    })
  );
}

function shellQuote(value: string): string {
  return `'${value.replace(/'/g, `'\\''`)}'`;
}

export function deactivate() {
  activeTerminal = undefined;
}
