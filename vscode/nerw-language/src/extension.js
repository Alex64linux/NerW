const vscode = require("vscode");
const path = require("path");

function activate(context) {
  const disposable = vscode.commands.registerCommand("nerw.runFile", async () => {
    const editor = vscode.window.activeTextEditor;
    if (!editor) {
      return;
    }

    const doc = editor.document;
    if (doc.isUntitled) {
      vscode.window.showWarningMessage("Salva prima il file .Nerw prima di eseguirlo.");
      return;
    }

    if (doc.isDirty) {
      await doc.save();
    }

    const cfg = vscode.workspace.getConfiguration("nerw", doc.uri);
    const configuredBin = (cfg.get("binaryPath") || "").trim();
    const defaultBin = path.join(process.env.HOME || "", "projects", "auto-lang", "native-c", "nerw");
    const nerwBin = configuredBin || defaultBin;

    let term = vscode.window.terminals.find((t) => t.name === "NerW");
    if (!term) {
      term = vscode.window.createTerminal("NerW");
    }

    term.show(true);
    const esc = (s) => `"${s.replace(/(["\\$`])/g, "\\$1")}"`;
    term.sendText(`${esc(nerwBin)} ${esc(doc.fileName)}`);
  });

  context.subscriptions.push(disposable);
}

function deactivate() {}

module.exports = {
  activate,
  deactivate
};
