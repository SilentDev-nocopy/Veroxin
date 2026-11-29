// Lightweight structural validation of the Veroxin VS Code extension.
// Runs in CI with plain Node.js; no npm install is required.

const fs = require('fs');
const path = require('path');

const root = __dirname;
const failures = [];

function fail(message) {
    failures.push(message);
}

function readJson(relativePath) {
    const file = path.join(root, relativePath);
    if (!fs.existsSync(file)) {
        fail(`missing file: ${relativePath}`);
        return null;
    }
    try {
        return JSON.parse(fs.readFileSync(file, 'utf8'));
    } catch (error) {
        fail(`invalid JSON in ${relativePath}: ${error.message}`);
        return null;
    }
}

function walk(dir) {
    return fs.readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
        const full = path.join(dir, entry.name);
        return entry.isDirectory() ? walk(full) : [full];
    });
}

for (const file of walk(root).filter((name) => name.endsWith('.json'))) {
    try {
        JSON.parse(fs.readFileSync(file, 'utf8'));
    } catch (error) {
        fail(`invalid JSON in ${path.relative(root, file)}: ${error.message}`);
    }
}

const manifest = readJson('package.json');
if (manifest) {
    if (manifest.name !== 'veroxin' || !manifest.contributes) {
        fail('package.json must declare the veroxin extension and contributions');
    }
    if (manifest.icon && !fs.existsSync(path.join(root, manifest.icon))) {
        fail(`package.json references missing icon: ${manifest.icon}`);
    }
    const declared = new Set();
    for (const language of manifest.contributes.languages || []) {
        for (const file of [language.configuration]
            .concat((manifest.contributes.snippets || [])
                .filter((snippet) => snippet.language === language.id)
                .map((snippet) => snippet.path))) {
            if (file) declared.add(file.replace(/^\.\//, ''));
        }
    }
    for (const grammar of manifest.contributes.grammars || []) {
        declared.add(grammar.path.replace(/^\.\//, ''));
        const grammarFile = path.join(root, grammar.path);
        if (fs.existsSync(grammarFile)) {
            const parsed = JSON.parse(fs.readFileSync(grammarFile, 'utf8'));
            if (parsed.scopeName !== grammar.scopeName) {
                fail(`scopeName mismatch for ${grammar.path}`);
            }
            for (const [name, rule] of Object.entries(parsed.repository || {})) {
                if (!Object.prototype.hasOwnProperty.call(rule, 'match') &&
                    !Object.prototype.hasOwnProperty.call(rule, 'begin') &&
                    !Array.isArray(rule.patterns)) {
                    fail(`grammar rule ${name} in ${grammar.path} has no match/begin/patterns`);
                }
            }
        }
    }
    for (const theme of manifest.contributes.iconThemes || []) {
        const themePath = theme.path.replace(/^\.\//, '');
        declared.add(themePath);
        const themeFile = path.join(root, themePath);
        if (!fs.existsSync(themeFile)) continue;
        const themeData = JSON.parse(fs.readFileSync(themeFile, 'utf8'));
        // VS Code's file icon theme loader ignores an "extends" property, so the
        // built-in Seti base must be vendored into the theme file itself.
        if ('extends' in themeData) {
            fail(`icon theme ${themePath} must be self-contained; 'extends' is ignored by VS Code`);
        }
        if (themeData.fonts?.[0]?.id !== 'seti') {
            fail(`icon theme ${themePath} must be derived from the built-in Seti theme`);
        }
        const font = themeData.fonts?.[0]?.src?.[0]?.path;
        if (!font || !fs.existsSync(path.resolve(path.dirname(themeFile), font))) {
            fail(`icon theme ${themePath} references missing font: ${font}`);
        }
        const definitions = themeData.iconDefinitions || {};
        for (const [name, definition] of Object.entries(definitions)) {
            if (definition.iconPath) {
                const icon = path.resolve(path.dirname(themeFile), definition.iconPath);
                if (!fs.existsSync(icon)) {
                    fail(`icon theme ${themePath} has a missing image for '${name}'`);
                }
            } else if (!definition.fontCharacter && !definition.fontColor) {
                fail(`icon theme ${themePath} has an empty definition for '${name}'`);
            }
        }
        for (const key of ['fileExtensions', 'fileNames', 'languageIds']) {
            for (const definition of Object.values(themeData[key] || {})) {
                if (!definitions[definition]) {
                    fail(`icon theme ${themePath} references undefined '${definition}' in ${key}`);
                }
            }
        }
        for (const key of ['file', 'folder', 'folderExpanded']) {
            if (themeData[key] && !definitions[themeData[key]]) {
                fail(`icon theme ${themePath} references undefined '${themeData[key]}' in ${key}`);
            }
        }
    }
    for (const colorTheme of manifest.contributes.themes || []) {
        const themePath = colorTheme.path.replace(/^\.\//, '');
        declared.add(themePath);
        const themeFile = path.join(root, themePath);
        if (!fs.existsSync(themeFile)) continue;
        const themeData = JSON.parse(fs.readFileSync(themeFile, 'utf8'));
        if (themeData.type !== 'dark' || !Array.isArray(themeData.tokenColors)) {
            fail(`color theme ${themePath} must be a dark theme with tokenColors`);
        }
        const expected = {
            'entity.name.function': '#f9e2af',
            'keyword.control.condition': '#fab387',
            'keyword.control.directive': '#d198b7',
            'keyword.other.edit': '#f38ba8',
            'storage.type': '#f5b8d0',
            'constant.language.boolean': '#94e2d5',
            'keyword.operator': '#89dceb',
            'constant.language.special': '#f38ba8'
        };
        for (const [scope, foreground] of Object.entries(expected)) {
            const rule = (themeData.tokenColors || []).find((entry) =>
                [].concat(entry.scope || []).includes(scope));
            if (!rule || rule.settings?.foreground !== foreground) {
                fail(`color theme ${themePath} is missing the ${scope} color ${foreground}`);
            }
        }
    }
    for (const snippet of manifest.contributes.snippets || []) {
        declared.add(snippet.path.replace(/^\.\//, ''));
    }
    for (const file of declared) {
        if (!fs.existsSync(path.join(root, file))) {
            fail(`package.json references missing file: ${file}`);
        }
    }
    const commands = (manifest.contributes.commands || []).map((command) => command.command);
    const source = fs.readFileSync(path.join(root, 'extension.js'), 'utf8');
    for (const command of commands) {
        if (!source.includes(`'${command}'`)) {
            fail(`extension.js does not register ${command}`);
        }
    }
}

if (failures.length > 0) {
    for (const message of failures) {
        console.error(`error: ${message}`);
    }
    process.exit(1);
}
console.log('VS Code extension: OK');
