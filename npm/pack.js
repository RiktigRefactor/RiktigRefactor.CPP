// Makes the npm packages of riktig-cpp: the launcher, and one package per platform with the binary.
//
// Usage: node npm/pack.js main <version> <output directory>
//        node npm/pack.js platform <version> <platform, such as linux-x64> <static build directory> <output directory>
"use strict";
const { execFileSync, execSync } = require("node:child_process");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");

const platforms = ["linux-x64", "linux-arm64", "darwin-x64", "darwin-arm64", "win32-x64", "win32-arm64"];
const root = path.join(__dirname, "..");
const common = {
    license: "MIT",
    repository: { type: "git", url: "git+https://github.com/RiktigRefactor/RiktigRefactor.CPP.git" },
    homepage: "https://github.com/RiktigRefactor/RiktigRefactor.CPP#readme",
    publishConfig: { access: "public" },
};

function copy(from, to) {
    fs.mkdirSync(path.dirname(to), { recursive: true });
    fs.copyFileSync(from, to);
}

function pack(stage, manifest, output) {
    fs.writeFileSync(path.join(stage, "package.json"), `${JSON.stringify(manifest, null, 2)}\n`);
    fs.mkdirSync(output, { recursive: true });
    execSync(`npm pack --pack-destination "${path.resolve(output)}"`, { cwd: stage, stdio: "inherit" });
}

function packMain(stage, version, output) {
    copy(path.join(root, "npm", "riktig-cpp.js"), path.join(stage, "bin", "riktig-cpp.js"));
    copy(path.join(root, "npm", "newer-version.js"), path.join(stage, "bin", "newer-version.js"));
    copy(path.join(root, "src", "cli", "SKILL.md"), path.join(stage, "SKILL.md"));
    copy(path.join(root, "npm", "README.md"), path.join(stage, "README.md"));
    copy(path.join(root, "LICENSE"), path.join(stage, "LICENSE"));
    const manifest = {
        name: "riktig-cpp",
        version,
        description:
            "Behavior-preserving refactorings for C++, built for AI agents. Refuses when it cannot prove a change is safe.",
        ...common,
        bin: { "riktig-cpp": "bin/riktig-cpp.js" },
        engines: { node: ">=22" },
        optionalDependencies: Object.fromEntries(platforms.map((name) => [`@riktigrefactor/cpp-${name}`, version])),
    };
    pack(stage, manifest, output);
}

function packPlatform(stage, version, platform, build, output) {
    if (!platforms.includes(platform)) throw new Error(`no package is published for ${platform}`);
    const [operatingSystem, cpu] = platform.split("-");
    // What the release archives hold: bin/riktig-cpp, and clang's built-in headers under lib/.
    execFileSync("cmake", ["--install", build, "--prefix", stage], { stdio: "inherit" });
    fs.rmSync(path.join(stage, "README.md"));
    const manifest = {
        name: `@riktigrefactor/cpp-${platform}`,
        version,
        description: `The riktig-cpp binary for ${platform}.`,
        ...common,
        // LLVM and clang are linked into the binary; licenses/ has theirs and the others.
        license: "SEE LICENSE IN licenses/THIRD-PARTY-NOTICES.txt",
        os: [operatingSystem],
        cpu: [cpu],
    };
    if (operatingSystem === "linux") manifest.libc = ["glibc"];
    pack(stage, manifest, output);
}

const [kind, version, ...rest] = process.argv.slice(2);
const stage = fs.mkdtempSync(path.join(os.tmpdir(), "riktig-cpp-npm-"));
try {
    if (kind === "main" && rest.length === 1) packMain(stage, version, rest[0]);
    else if (kind === "platform" && rest.length === 3) packPlatform(stage, version, ...rest);
    else throw new Error("usage: node npm/pack.js main VERSION OUTPUT | platform VERSION PLATFORM BUILD OUTPUT");
} finally {
    fs.rmSync(stage, { recursive: true, force: true });
}
