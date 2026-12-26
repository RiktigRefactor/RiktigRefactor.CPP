#!/usr/bin/env node
// Runs the riktig-cpp binary of the platform package that npm installs beside this one.
"use strict";
const { spawn } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");
const { startCheckingForNewerVersion } = require("./newer-version.js");
const { version } = require("../package.json");

const packageDirectory = path.join(__dirname, "..");
const platformPackage = `@riktigrefactor/cpp-${process.platform}-${process.arch}`;
const programName = process.platform === "win32" ? "riktig-cpp.exe" : "riktig-cpp";
const exitError = 2;

function platformBinary() {
    try {
        const packageJson = require.resolve(`${platformPackage}/package.json`);
        return path.join(path.dirname(packageJson), "bin", programName);
    } catch {
        return undefined;
    }
}

function explainMissingBinary(reason) {
    process.stderr.write(
        `riktig-cpp has no binary to run: ${reason}\n` +
            `It is in the npm package ${platformPackage}: reinstall without --omit=optional.\n` +
            "There are packages for Linux (glibc), macOS and Windows, on x64 and arm64.\n",
    );
    return exitError;
}

function runTool(program, toolArguments) {
    return new Promise((resolve) => {
        const child = spawn(program, toolArguments, { stdio: "inherit" });
        // An MCP client that stops the server signals this process, not the one that does the work.
        for (const signal of ["SIGINT", "SIGTERM", "SIGHUP"]) process.on(signal, () => child.kill(signal));
        child.on("error", (error) => resolve({ error }));
        child.on("close", (status) => resolve({ status }));
    });
}

async function main(argumentsForTool) {
    if (argumentsForTool[0] === "skill") {
        process.stdout.write(fs.readFileSync(path.join(packageDirectory, "SKILL.md"), "utf8"));
        return 0;
    }
    const binary = platformBinary();
    if (!binary) return explainMissingBinary("this installation has none for this platform.");
    const tellAboutNewerVersion = startCheckingForNewerVersion("riktig-cpp", version);
    const result = await runTool(binary, argumentsForTool);
    tellAboutNewerVersion();
    if (result.error) return explainMissingBinary(`${binary} could not be run: ${result.error.message}`);
    if (result.status === null) return exitError;
    return result.status;
}

main(process.argv.slice(2)).then((exitCode) => {
    process.exitCode = exitCode;
});
