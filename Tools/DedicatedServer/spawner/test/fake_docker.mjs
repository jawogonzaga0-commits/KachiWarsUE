#!/usr/bin/env node
// Fake `docker` CLI for spawner_agent_test.mjs.
// Usage (as DOCKER_CMD): node fake_docker.mjs <stateDir> <docker args...>
// State:  <stateDir>/state.json   { containers: { name: { id, labels, state } } }
// Log:    <stateDir>/calls.jsonl  one JSON line per call: argv, plus for `run` the env-file
//         path, its mode and its KEYS only (values are never recorded).
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const [stateDir, ...args] = process.argv.slice(2);
const statePath = path.join(stateDir, 'state.json');
const logPath = path.join(stateDir, 'calls.jsonl');

function load() {
  try {
    return JSON.parse(fs.readFileSync(statePath, 'utf8'));
  } catch {
    return { containers: {} };
  }
}
function save(s) {
  fs.writeFileSync(statePath + '.tmp', JSON.stringify(s, null, 2));
  fs.renameSync(statePath + '.tmp', statePath);
}
function record(entry) {
  fs.appendFileSync(logPath, JSON.stringify(entry) + '\n');
}

const entry = { argv: args };
const state = load();
const cmd = args[0];

function optValues(name) {
  const out = [];
  for (let i = 0; i < args.length; i++) if (args[i] === name) out.push(args[i + 1]);
  return out;
}

if (cmd === 'ps') {
  record(entry);
  const filters = optValues('--filter');
  const format = optValues('--format')[0] || '';
  for (const [name, c] of Object.entries(state.containers)) {
    let match = true;
    for (const f of filters) {
      if (f.startsWith('label=')) {
        const [k, v] = f.slice(6).split('=');
        if (c.labels[k] !== v) match = false;
      } else if (f.startsWith('name=')) {
        if (!name.includes(f.slice(5))) match = false;
      }
    }
    if (!match) continue;
    if (format === '{{json .}}') {
      const labels = Object.entries(c.labels)
        .map(([k, v]) => `${k}=${v}`)
        .join(',');
      process.stdout.write(
        JSON.stringify({
          ID: c.id,
          Names: name,
          Labels: labels,
          State: c.state,
          Status: c.state === 'running' ? 'Up 5 seconds' : 'Exited (0) 1 second ago',
        }) + '\n'
      );
    } else if (format === '{{.Names}}') {
      process.stdout.write(name + '\n');
    }
  }
  process.exit(0);
}

if (cmd === 'run') {
  const name = optValues('--name')[0];
  const envFile = optValues('--env-file')[0];
  entry.envFile = envFile || null;
  if (envFile) {
    try {
      entry.envFileMode = (fs.statSync(envFile).mode & 0o777).toString(8);
      entry.envKeys = fs
        .readFileSync(envFile, 'utf8')
        .split('\n')
        .filter(Boolean)
        .map((l) => l.split('=')[0]);
    } catch (e) {
      entry.envFileError = e.code;
    }
  }
  record(entry);
  if (state.containers[name]) {
    process.stderr.write(`docker: Error response from daemon: Conflict. The container name "/${name}" is already in use.\n`);
    process.exit(125);
  }
  const labels = {};
  for (const l of optValues('--label')) {
    const i = l.indexOf('=');
    labels[l.slice(0, i)] = l.slice(i + 1);
  }
  const id = crypto.randomBytes(32).toString('hex');
  state.containers[name] = { id, labels, state: 'running' };
  save(state);
  process.stdout.write(id + '\n');
  process.exit(0);
}

if (cmd === 'rm') {
  record(entry);
  const names = args.slice(1).filter((a) => !a.startsWith('-'));
  for (const n of names) delete state.containers[n];
  save(state);
  for (const n of names) process.stdout.write(n + '\n');
  process.exit(0);
}

record(entry);
process.stderr.write(`fake docker: unsupported command ${cmd}\n`);
process.exit(1);
