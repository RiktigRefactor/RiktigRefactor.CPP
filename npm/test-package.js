// Installs the packed riktig-cpp with npm, as a user would, and runs it.
//
// Usage: node npm/test-package.js <directory holding the .tgz of riktig-cpp and of this platform's package>
"use strict";
const assert = require("node:assert");
const { spawnSync } = require("node:child_process");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const { newerVersion } = require("./newer-version.js");

const root = path.join(__dirname, "..");
const packed = path.resolve(process.argv[2]);
const tarballs = fs.readdirSync(packed).filter((name) => name.endsWith(".tgz"));
const mainTarball = path.join(packed, tarballs.find((name) => /^riktig-cpp-\d/.test(name)));
const platformPrefix = `riktigrefactor-cpp-${process.platform}-${process.arch}-`;
const platformTarball = path.join(packed, tarballs.find((name) => name.startsWith(platformPrefix)));
const version = path.basename(mainTarball, ".tgz").slice("riktig-cpp-".length);
const scratch = fs.mkdtempSync(path.join(os.tmpdir(), "riktig-cpp-test-"));

const environment = { ...process.env, npm_config_cache: path.join(scratch, "cache"), RIKTIG_NO_UPDATE_CHECK: "1" };

// Through a shell, because npm and the commands it installs are .cmd files on Windows.
function run(words, options = {}) {
    // Not "npm" in quotes: npm.cmd, found on the PATH by a quoted name, looks for npm in the current directory.
    const command = words.map((word) => (word === "npm" ? word : `"${word}"`)).join(" ");
    const result = spawnSync(command, { shell: true, encoding: "utf8", env: environment, ...options });
    process.stdout.write(`$ ${command}\n  exit ${result.status}\n`);
    return result;
}

function output(words, options) {
    const result = run(words, options);
    assert.strictEqual(result.status, 0, result.stdout + result.stderr);
    return result.stdout;
}

function install(name, tarballsToInstall, ...flags) {
    const prefix = path.join(scratch, name);
    output(["npm", "install", "--global", "--prefix", prefix, "--no-audit", "--no-fund", ...flags, ...tarballsToInstall]);
    return process.platform === "win32" ? path.join(prefix, "riktig-cpp.cmd") : path.join(prefix, "bin", "riktig-cpp");
}

const tool = install("installed", [mainTarball, platformTarball]);
// What the binary links in has licenses that go where it goes.
const modules = process.platform === "win32" ? "node_modules" : path.join("lib", "node_modules");
const installedPlatform = path.join(scratch, "installed", modules, "@riktigrefactor", `cpp-${process.platform}-${process.arch}`);
for (const file of ["LICENSE", "licenses/LLVM-LICENSE.txt", "licenses/THIRD-PARTY-NOTICES.txt"]) {
    assert.ok(fs.existsSync(path.join(installedPlatform, file)), `the platform package has ${file}`);
}
const skill = fs.readFileSync(path.join(root, "src", "cli", "SKILL.md"), "utf8");
assert.strictEqual(output([tool, "skill"]), skill);
assert.match(output([tool, "--help"]), /riktig-cpp rename/);
assert.ok(output([tool, "report-issue"]).includes(version), "report-issue names the packaged version");

// stddef.h is one of clang's built-in headers, which the platform package has to carry.
const workspace = path.join(scratch, "workspace");
fs.mkdirSync(workspace);
const source = path.join(workspace, "main.cpp");
fs.writeFileSync(source, "#include <stddef.h>\nint main() {\n    size_t totl = 0;\n    return static_cast<int>(totl);\n}\n");
const compileCommand = { directory: workspace, file: "main.cpp", arguments: ["clang++", "-std=c++17", "-c", "main.cpp"] };
fs.writeFileSync(path.join(workspace, "compile_commands.json"), JSON.stringify([compileCommand]));
output([tool, "rename", "--experimental", "--workspace", workspace, "--file", source, "--at", "3:12", "--new-name", "total", "--apply"]);
assert.match(fs.readFileSync(source, "utf8"), /return static_cast<int>\(total\);/);

const initialize = {
    jsonrpc: "2.0",
    id: 1,
    method: "initialize",
    params: { protocolVersion: "2025-11-25", capabilities: {}, clientInfo: { name: "test", version: "1" } },
};
const listTools = { jsonrpc: "2.0", id: 2, method: "tools/list" };
const answers = output([tool, "mcp"], { input: `${JSON.stringify(initialize)}\n${JSON.stringify(listTools)}\n` });
assert.match(answers, /"extract_method"/);

const npx = ["npm", "exec", "--yes", `--package=${mainTarball}`, `--package=${platformTarball}`, "--", "riktig-cpp", "skill"];
assert.strictEqual(output(npx, { cwd: scratch }), skill);

const withoutBinary = install("without-binary", [mainTarball], "--omit=optional");
assert.strictEqual(output([withoutBinary, "skill"]), skill);
const refused = run([withoutBinary, "--help"]);
assert.strictEqual(refused.status, 2);
assert.match(refused.stderr, /riktig-cpp has no binary to run/);

assert.deepStrictEqual(newerVersion("1.0.0-ci.2", { latest: "0.9.0", next: "1.0.0-ci.10" }), { tag: "next", version: "1.0.0-ci.10" });
assert.strictEqual(newerVersion("1.0.0", { latest: "1.0.0", next: "1.0.1-ci.3" }), undefined);

fs.rmSync(scratch, { recursive: true, force: true });
console.log("The npm package installs and runs.");
