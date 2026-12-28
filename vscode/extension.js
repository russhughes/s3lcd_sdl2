const vscode = require('vscode');
const path = require('path');
const { existsSync } = require('fs');
const { spawn } = require('child_process');
const { randomUUID } = require('crypto');
const { createInterface } = require('readline');

const portable = file => file.split(path.sep).join('/');

function selectInterpreter(folder, config) {
    const windows = process.platform === 'win32';
    const standard = windows ? 's3lcd-win64/micropython.exe' :
        `s3lcd-linux-${process.arch === 'arm64' ? 'aarch64' : 'x86_64'}/micropython`;
    const executable = path.resolve(folder, config.interpreter || 'builds/' + standard);
    if (!config.noDebug && config.debugInterpreter) {
        return path.resolve(folder, config.debugInterpreter);
    }
    // Existing workspaces point to runtime/micropython.exe. Select its sibling
    // for F5, but leave custom launch scripts and wrappers intact.
    const match = /^micropython(?:-debug)?(\.exe)?$/i.exec(path.basename(executable));
    if (!match) return executable;
    const name = config.noDebug ? 'micropython' : 'micropython-debug';
    return path.join(path.dirname(executable), name + (match[1] || ''));
}

// Split an assignment path at its final accessor. Leave index expressions to
// MicroPython, including quoted keys and nested subscripts.
function assignmentTarget(expression, consoleInput = false) {
    const identifier = /[_\p{ID_Start}][_\p{ID_Continue}]*/uy;
    const pairs = { '[': ']', '(': ')', '{': '}' };
    let i = 0;
    const skip = () => { while (/\s/.test(expression[i] || '')) i++; };
    const name = () => {
        skip();
        identifier.lastIndex = i;
        const match = identifier.exec(expression);
        if (!match) return;
        i = identifier.lastIndex;
        return match[0];
    };
    const root = name();
    if (!root || ['None', 'True', 'False'].includes(root)) return;
    let target = { name: root };
    for (;;) {
        skip();
        if (i === expression.length) return consoleInput ? undefined : target;
        const owner = expression.slice(0, i).trimEnd();
        // Only an operator directly following a complete path can assign.
        // Comparisons, keyword arguments and quoted '=' remain expressions.
        if (consoleInput && !'.['.includes(expression[i])) {
            const match = /^(\*\*|\/\/|<<|>>|[+\-*/%&|^])?=(?!=)/.exec(expression.slice(i));
            if (!match) return;
            return { ...target, operator: match[0], value: expression.slice(i + match[0].length).trim() };
        }
        const op = expression[i++];
        if (op === '.') {
            const attr = name();
            if (!attr) return;
            target = { owner, name: attr };
            continue;
        }
        if (op !== '[') return;
        const start = i;
        const stack = [']'];
        let quote = '';
        while (stack.length && i < expression.length) {
            const c = expression[i++];
            if (quote) {
                if (c === '\\') i++;
                else if (expression.startsWith(quote, i - 1)) {
                    i += quote.length - 1;
                    quote = '';
                }
            } else if (c === '"' || c === "'") {
                quote = expression.startsWith(c.repeat(3), i - 1) ? c.repeat(3) : c;
                i += quote.length - 1;
            } else if (pairs[c]) stack.push(pairs[c]);
            else if (')]}'.includes(c)) {
                if (stack.pop() !== c) return;
            } else if (c === '#' || (c === ':' && stack.length === 1)) return;
        }
        const index = expression.slice(start, i - 1).trim();
        if (stack.length || !index) return;
        target = { owner, index, name: expression.slice(0, i) };
    }
}

// Split once when the logpoint is set. Python strings and nested dictionary
// literals may contain braces that do not end the enclosing expression.
function parseLogMessage(message) {
    const parts = [];
    let text = '';
    for (let i = 0; i < message.length; i++) {
        const ch = message[i];
        if (ch !== '{' && ch !== '}') {
            text += ch;
            continue;
        }
        if (message[i + 1] === ch) {
            text += ch;
            i++;
            continue;
        }
        if (ch === '}') throw new Error('Unmatched } in logpoint. Use }} for a literal brace.');
        if (text) parts.push(text);
        text = '';
        const start = i + 1;
        let depth = 1;
        let quote = '';
        for (i = start; i < message.length; i++) {
            const c = message[i];
            if (quote) {
                if (c === '\\') i++;
                else if (message.startsWith(quote, i)) {
                    i += quote.length - 1;
                    quote = '';
                }
            } else if (c === '"' || c === "'") {
                quote = message.startsWith(c.repeat(3), i) ? c.repeat(3) : c;
                i += quote.length - 1;
            } else if (c === '{') depth++;
            else if (c === '}' && --depth === 0) break;
        }
        if (depth) throw new Error('Unclosed logpoint expression. Use {{ for a literal brace.');
        const expression = message.slice(start, i).trim();
        if (!expression) throw new Error('Empty logpoint expression.');
        parts.push({ expression });
    }
    if (text) parts.push(text);
    return parts;
}

class Adapter {
    constructor(folder, diagnostics) {
        this.diagnostics = diagnostics;
        this.folder = folder;
        this.events = new vscode.EventEmitter();
        this.onDidSendMessage = this.events.event;
        this.seq = 1;
        this.nextReference = 1;
        this.references = new Map();
        this.handles = new Map();
        this.breakpoints = new Map();
        this.filters = [];
        this.nextBreakpoint = 1;
        this.pending = new Map();
        this.frames = [];
    }

    event(event, body = {}) {
        this.events.fire({ seq: this.seq++, type: 'event', event, body });
    }

    reply(request, body = {}, message) {
        this.events.fire({
            seq: this.seq++, type: 'response', command: request.command,
            request_seq: request.seq, success: !message, message, body
        });
    }

    handleMessage(request) {
        const args = request.arguments || {};
        const respond = body => this.reply(request, body);
        switch (request.command) {
            case 'initialize':
                this.canInvalidate = args.supportsInvalidatedEvent;
                respond({
                    supportsSetVariable: true,
                    supportsSetExpression: true,
                    supportsConfigurationDoneRequest: true, supportsTerminateRequest: true,
                    supportsConditionalBreakpoints: true, supportsHitConditionalBreakpoints: true,
                    supportsExceptionInfoRequest: true, supportsLogPoints: true,
                    exceptionBreakpointFilters: [
                        { filter: 'raised', label: 'Raised Exceptions', default: false },
                        { filter: 'uncaught', label: 'Uncaught Exceptions', default: false }
                    ]
                });
                return;
            case 'launch':
                this.config = args;
                respond();
                this.event('initialized');
                return;
            case 'setBreakpoints':
                return respond({ breakpoints: this.setBreakpoints(args) });
            case 'configurationDone':
                respond();
                try {
                    this.start();
                } catch (error) {
                    this.diagnostics?.appendLine(error.message);
                    this.diagnostics?.show(true);
                    this.event('output', { category: 'stderr', output: error.message + '\n' });
                    this.event('terminated');
                }
                return;
            case 'threads':
                return respond({ threads: [{ id: 1, name: 'MicroPython' }] });
            case 'stackTrace': {
                const start = args.startFrame || 0;
                return respond({
                    stackFrames: this.frames.slice(start, args.levels ? start + args.levels : undefined),
                    totalFrames: this.frames.length
                });
            }
            case 'scopes': {
                const frame = this.frames[args.frameId - 1];
                if (!frame) return this.reply(request, {}, 'No paused frame');
                const scopes = [];
                if (this.hasLocals && frame.name !== '<module>') {
                    scopes.push({ name: 'Locals', presentationHint: 'locals',
                        variablesReference: this.reference("locals", frame.id - 1), expensive: false });
                }
                scopes.push({ name: 'Globals', presentationHint: 'globals',
                    variablesReference: this.reference("globals", frame.id - 1), expensive: false });
                return respond({ scopes });
            }
            case 'variables':
            case 'setVariable':
            case 'setExpression':
            case 'evaluate': {
                let target;
                if (request.command === 'variables' || request.command === 'setVariable') {
                    target = this.references.get(args.variablesReference);
                    if (!target) return this.reply(request, {}, 'Variable reference expired');
                    if (request.command === 'setVariable') {
                        const reason = this.readOnlyReason(target);
                        if (reason) return this.reply(request, {}, reason);
                        target = { ...target, name: args.name, value: args.value.trim() };
                    }
                } else {
                    const inspect = (args.frameId ?? 1) - 1;
                    if (!this.frames[inspect]) return this.reply(request, {}, 'No paused frame');
                    const expression = args.expression.trim();
                    const watch = request.command === 'setExpression';
                    const assignment = watch || args.context === 'repl'
                        ? assignmentTarget(expression, !watch) : undefined;
                    if (watch && !assignment) return this.reply(request, {}, 'Watch expression is not assignable');
                    if (assignment) {
                        target = { inspect, scope: 'assignment', ...assignment };
                        if (watch) target.value = args.value.trim();
                        const reason = this.readOnlyReason(target);
                        if (reason) return this.reply(request, {}, reason);
                    } else {
                        target = { inspect, scope: 'evaluate', context: args.context, expression };
                    }
                }
                this.pending.set(request.seq, { ...request, writesValue: target.value !== undefined });
                this.write({ ...target, id: request.seq, start: args.start, count: args.count,
                    filter: args.filter });
                return;
            }
            case 'pause':
                if (process.platform !== 'linux') return this.reply(request, {}, 'Pause requires Linux');
                if (!this.frames.length) this.write({ pause: true });
                return respond();
            case 'continue':
            case 'next':
            case 'stepIn':
            case 'stepOut':
                if (!this.frames.length) return this.reply(request, {}, 'Already running');
                this.resume(request.command);
                return respond({ allThreadsContinued: true });
            case 'disconnect':
            case 'terminate':
                this.stopping = true;
                clearTimeout(this.displayTimer);
                this.child?.kill('SIGKILL');
                return respond();
            case 'setExceptionBreakpoints':
                this.filters = args.filters || [];
                if (this.child && !this.frames.length && !this.config.noDebug && process.platform === 'linux') {
                    this.write({ update: this.lines(), filters: this.filters });
                }
                return respond();
            case 'exceptionInfo':
                if (!this.exception) return this.reply(request, {}, 'No exception at this stop');
                return respond(this.exception);
            default:
                this.reply(request, {}, 'Unsupported request: ' + request.command);
        }
    }

    start() {
        const config = this.config;
        const program = path.resolve(this.folder, config.program);
        this.program = program;
        this.cwd = path.resolve(this.folder, config.cwd || path.dirname(program));
        const interpreter = selectInterpreter(this.folder, config);
        this.marker = randomUUID();
        const launcher = config.noDebug ? [] : [portable(path.join(__dirname, 'runner.py')), this.marker];
        const log = this.diagnostics;
        log?.appendLine(`\nInterpreter: ${interpreter}\nProgram: ${program}\nWorking directory: ${this.cwd}`);
        log?.appendLine(config.noDebug ? 'Run without debugging' :
            `Runner: ${launcher[0]}\nStop on entry: ${config.stopOnEntry !== false}`);
        // windowsHide can suppress the first SDL window on Windows.
        const child = this.child = spawn(interpreter, [
            ...launcher, portable(program), ...(config.args || [])
        ], { cwd: this.cwd });
        const output = (category, output) => {
            log?.append(output);
            this.event('output', { category, output });
        };
        child.on('spawn', () => log?.appendLine('Interpreter started.'));
        child.stdout.setEncoding('utf8').on('data', data => output('stdout', data));
        createInterface({ input: child.stderr }).on('line', line => {
            const index = line.indexOf(this.marker);
            if (index < 0) return output('stderr', line + '\n');
            if (index) output('stderr', line.slice(0, index));
            try {
                this.record(JSON.parse(line.slice(index + this.marker.length)));
            } catch (error) {
                output('stderr', error.message + '\n');
                child.kill('SIGKILL');
            }
        });
        child.on('error', error => output('stderr', error.message + '\n'));
        child.stdin.on('error', error => {
            if (error.code !== 'EPIPE') output('stderr', error.message + '\n');
        });
        child.on('close', (code, signal) => {
            clearTimeout(this.displayTimer);
            const status = signal || (code > 255 ? `${code} (0x${code.toString(16)})` : String(code));
            log?.appendLine(`\nInterpreter exited: ${status}`);
            if (!this.stopping && (code !== 0 || (!config.noDebug && log && !this.ready))) {
                output('stderr', `S3LCD: interpreter exited (${status}).\n`);
                log?.show(true);
            }
            for (const request of this.pending.values()) this.reply(request, {}, 'Script exited');
            this.pending.clear();
            this.event('exited', { exitCode: code ?? 1 });
            this.event('terminated');
        });
        if (!config.noDebug) this.resume(config.stopOnEntry === false ? 'continue' : 'entry');
    }

    write(command) {
        this.child.stdin.write(JSON.stringify(command) + '\n');
    }

    sourcePath(file) {
        const source = path.resolve(this.cwd, file);
        if (path.isAbsolute(file) || existsSync(source)) return source;
        // Frozen modules report only their filename.
        for (const directory of ['lib', 'modules']) {
            const candidate = path.resolve(this.folder, directory, file);
            if (existsSync(candidate)) return candidate;
        }
        return source;
    }

    setBreakpoints(args) {
        const file = path.resolve(args.source.path);
        const previous = this.breakpoints.get(file) || [];
        const running = this.child && !this.frames.length && !this.config.noDebug;
        const active = [];
        const responses = (args.breakpoints || []).map(bp => {
            const line = bp.line;
            const condition = (bp.condition || '').trim();
            const logMessage = bp.logMessage || null;
            let log;
            if (logMessage !== null) {
                try {
                    log = parseLogMessage(logMessage);
                } catch (error) {
                    return { line, verified: false, message: error.message };
                }
            }
            const hit = (bp.hitCondition || '').trim();
            const match = /^(==|=|!=|>=|<=|>|<|%)?\s*(\d+)$/.exec(hit);
            const count = match ? Number(match[2]) : 0;
            if (hit && (!Number.isSafeInteger(count) || count < 1)) {
                return { line, verified: false,
                    message: 'Use a positive hit count such as 5, >= 5 or % 5.' };
            }
            const op = hit ? (match[1] || '==') : '';
            // VS Code replaces the entire file's list when one breakpoint changes.
            const old = previous.find(item => item.line === line && item.condition === condition &&
                item.op === op && item.count === count && item.logMessage === logMessage);
            const id = old?.id ?? this.nextBreakpoint++;
            active.push({ id, line, condition, op, count, logMessage, log });
            return { id, line, verified: true,
                message: running && process.platform !== 'linux' ? 'Applies on next resume' : undefined };
        });
        if (active.length) this.breakpoints.set(file, active);
        else this.breakpoints.delete(file);
        if (running && process.platform === 'linux') this.write({ update: this.lines() });
        return responses;
    }

    lines() {
        const breaks = Object.create(null);
        for (const [file, specs] of this.breakpoints) {
            const lines = specs.map(({ logMessage, ...spec }) => spec);
            breaks[portable(file)] = lines;
            // VS Code can send a different drive-letter case for a breakpoint.
            if (process.platform === 'win32' && file.toLowerCase() === this.program.toLowerCase()) {
                breaks[portable(this.program)] = lines;
            }
            const name = path.basename(file);
            if (this.sourcePath(name) === file) breaks[name] = lines;
            breaks[portable(path.relative(this.cwd, file))] = lines;
        }
        return breaks;
    }

    reference(scope, inspect, key, editable) {
        // Aliases share a handle within a frame. The frame determines which
        // locals are available to an expression entered via Set Value.
        const identity = `${scope}:${inspect}:${key ?? ''}`;
        if (this.handles.has(identity)) return this.handles.get(identity);
        const ref = this.nextReference++;
        this.handles.set(identity, ref);
        this.references.set(ref, { scope, inspect, key, editable });
        return ref;
    }

    readOnlyReason(target) {
        if (this.exception?.breakMode === 'unhandled') return 'Uncaught exception snapshots are read-only';
        if (target.scope === 'children' && !target.editable) return 'These entries are read-only';
        if (target.scope === 'locals' && !this.canSetLocal) return 'Rebuild the desktop interpreter to edit locals';
    }

    variable([name, value, key, style, count, editable, readOnly], inspect) {
        const variable = { name, value, variablesReference: 0 };
        if (readOnly) variable.presentationHint = { attributes: ['readOnly'] };
        if (key) {
            variable.variablesReference = this.reference('children', inspect, key, editable);
            if (style === 'indexed') variable.indexedVariables = count;
            else variable.namedVariables = count;
        }
        return variable;
    }

    scheduleDisplayPump() {
        if (!this.displayEnabled || !this.frames.length || this.stopping) return;
        // Wait for acknowledgement before scheduling another repaint. A slow
        // evaluation or a window drag must not fill the debugger input pipe.
        this.displayTimer = setTimeout(() => this.write({ pumpDisplay: true }), 50);
    }

    resume(mode) {
        clearTimeout(this.displayTimer);
        this.references.clear();
        this.handles.clear();
        this.frames = [];
        this.exception = undefined;
        this.write({ mode, breaks: this.lines(), filters: this.filters,
            keepDisplayResponsive: this.config.keepDisplayResponsive === true,
            reportStart: (!!this.diagnostics || this.config.keepDisplayResponsive === true) && !this.ready });
    }

    record(message) {
        if (message.displayPumped) {
            this.scheduleDisplayPump();
            return;
        }
        if (message.started) {
            this.displayEnabled = message.displayEnabled;
            if (this.config.keepDisplayResponsive && !this.displayEnabled) {
                const warning = 'keepDisplayResponsive requires an updated S3LCD desktop interpreter.\n';
                this.diagnostics?.append(warning);
                this.event('output', { category: 'stderr', output: warning });
            }
            this.ready = true;
            this.diagnostics?.appendLine('MicroPython compiled the script and received the launch settings.');
            return;
        }
        if (message.log !== undefined) {
            const file = this.sourcePath(message.file);
            this.event('output', {
                category: message.error ? 'stderr' : 'console',
                output: message.log + '\n',
                source: { name: path.basename(file), path: file }, line: message.line
            });
            return;
        }
        if (message.frames) {
            this.diagnostics?.appendLine(`Stopped (${message.reason}) at ${message.frames[0][0]}:${message.frames[0][1]}`);
            this.hasLocals = message.hasLocals;
            this.canSetLocal = message.canSetLocal;
            this.frames = message.frames.map(([file, line, name], index) => ({
                id: index + 1, name, line, column: 1,
                source: { name: path.basename(file), path: this.sourcePath(file) }
            }));
            const stop = { reason: message.reason, threadId: 1, allThreadsStopped: true };
            if (message.exception) {
                const { type, message: text, uncaught } = message.exception;
                stop.description = uncaught ? 'Uncaught exception' : 'Raised exception';
                stop.text = text;
                this.exception = {
                    exceptionId: type, description: text, breakMode: uncaught ? 'unhandled' : 'always',
                    details: {
                        typeName: type, message: text,
                        stackTrace: this.frames.map(f => `${f.name} (${f.source.path}:${f.line})`).join('\n')
                    }
                };
            }
            if (message.breakpoint) {
                const { id, hits, error } = message.breakpoint;
                stop.hitBreakpointIds = [id];
                stop.description = `Breakpoint (hit ${hits})`;
                if (error) {
                    const { path: file } = this.frames[0].source;
                    stop.description = 'Breakpoint condition failed';
                    stop.text = error;
                    this.event('output', { category: 'stderr',
                        output: `${file}:${this.frames[0].line} — ${stop.description}: ${error}\n` });
                }
            }
            this.scheduleDisplayPump();
            this.event('stopped', stop);
            return;
        }
        const request = this.pending.get(message.id);
        this.pending.delete(message.id);
        if (!this.frames.length) return this.reply(request, {}, 'Execution resumed');
        if (message.error) return this.reply(request, {}, message.error);
        const target = this.references.get(request.arguments.variablesReference);
        const inspect = target?.inspect ?? (request.arguments.frameId || 1) - 1;
        const variables = message.values.map(entry => this.variable(entry, inspect));
        if (request.command === 'evaluate') {
            if (!variables.length) {
                return this.reply(request, {}, 'Use Watch or the Debug Console to evaluate expressions.');
            }
            const { name, value, ...details } = variables[0];
            if (request.arguments.context === 'watch' &&
                (!assignmentTarget(name) || this.exception?.breakMode === 'unhandled')) {
                details.presentationHint = { attributes: ['readOnly'] };
            }
            this.reply(request, { result: value, ...details });
        } else if (request.command === 'setVariable' || request.command === 'setExpression') {
            const { name, ...updated } = variables[0];
            this.reply(request, updated);
        } else {
            if (this.readOnlyReason(target)) {
                for (const variable of variables) {
                    variable.presentationHint = { attributes: ['readOnly'] };
                }
            }
            this.reply(request, { variables });
        }
        if (request.writesValue && this.canInvalidate) this.event('invalidated', { areas: ['variables'] });
    }

    dispose() {
        this.stopping = true;
        clearTimeout(this.displayTimer);
        this.child?.kill('SIGKILL');
        this.events.dispose();
    }
}

exports.activate = context => {
    const diagnostics = vscode.window?.createOutputChannel('S3LCD Debugger');
    if (diagnostics) context.subscriptions.push(diagnostics);
    context.subscriptions.push(vscode.debug.registerDebugAdapterDescriptorFactory('s3lcd', {
        createDebugAdapterDescriptor(session) {
            const folder = session.workspaceFolder?.uri.fsPath || path.dirname(session.configuration.program);
            return new vscode.DebugAdapterInlineImplementation(new Adapter(folder, diagnostics));
        }
    }));
};
