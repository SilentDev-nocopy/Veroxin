// Veroxin VS Code integration. No build step is required for the declarative parts of
// this extension; this file only wires the three CLI commands into the integrated terminal.

const vscode = require('vscode');

let terminal;

function shellQuote(value) {
    return "'" + String(value).replace(/'/g, "'\\''") + "'";
}

function getTerminal() {
    if (!terminal || terminal.exitStatus !== undefined) {
        terminal = vscode.window.createTerminal('Veroxin');
    }
    return terminal;
}

async function run(command) {
    const editor = vscode.window.activeTextEditor;
    if (!editor || !editor.document.fileName.toLowerCase().endsWith('.vex')) {
        vscode.window.showErrorMessage('Veroxin: open a .vex file first');
        return;
    }
    if (editor.document.isDirty) {
        await editor.document.save();
    }
    const executable = vscode.workspace
        .getConfiguration('veroxin')
        .get('executablePath', 'veroxin');
    const file = editor.document.uri.fsPath;
    const term = getTerminal();
    term.show();
    term.sendText(shellQuote(executable) + ' ' + command + ' ' + shellQuote(file));
}

function activate(context) {
    context.subscriptions.push(
        vscode.commands.registerCommand('veroxin.check', () => run('check')),
        vscode.commands.registerCommand('veroxin.build', () => run('build')),
        vscode.commands.registerCommand('veroxin.clean', () => run('clean'))
    );
}

function deactivate() {
    if (terminal) {
        terminal.dispose();
        terminal = undefined;
    }
}

module.exports = { activate, deactivate };
