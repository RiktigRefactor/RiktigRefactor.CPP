#include "NameChecks.h"

#include "RawTokens.h"
#include "RefusalCodes.h"
#include "Results.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/Expr.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/Builtins.h"
#include "clang/Basic/CharInfo.h"
#include "clang/Lex/MacroInfo.h"
#include "clang/Lex/Preprocessor.h"
#include "llvm/ADT/STLExtras.h"

namespace riktig {

namespace codes = refusal_codes;

bool isReservedIdentifier(llvm::StringRef name) {
    return name.contains("__") || (name.size() >= 2 && name[0] == '_' && clang::isUppercase(name[1]));
}

bool isValidIdentifier(llvm::StringRef name) {
    if (name.empty() || !clang::isAsciiIdentifierStart(name.front())) {
        return false;
    }
    return llvm::all_of(name, [](char character) { return clang::isAsciiIdentifierContinue(character); });
}

std::optional<RefusalReason> validateNewName(const std::string &oldName, const std::string &newName) {
    if (!isValidIdentifier(newName)) {
        return makeRefusal(codes::InvalidIdentifier, "`" + newName + "` is not a valid C++ identifier.");
    }
    if (isCppKeyword(newName)) {
        return makeRefusal(codes::InvalidIdentifier, "`" + newName + "` is a C++ keyword.");
    }
    if (isReservedIdentifier(newName)) {
        return makeRefusal(codes::InvalidIdentifier,
                           "`" + newName +
                               "` is reserved for the implementation (it contains `__` or starts with "
                               "`_` and an uppercase letter).");
    }
    if (newName == oldName) {
        return makeRefusal(codes::InvalidIdentifier, "The new name is the same as the old name.");
    }
    return std::nullopt;
}

namespace {

// What code that conditional compilation skips can be made of: its own identifiers and numbers, and those in the
// macros it uses, which `##` can join into other names.
struct SkippedCode {
    std::set<std::string> pieces;
    std::set<const clang::IdentifierInfo *> visitedMacros;
    bool pastes = false;

    void addMacro(clang::Preprocessor &preprocessor, const clang::IdentifierInfo *name) {
        if (!name->hadMacroDefinition() || !visitedMacros.insert(name).second) {
            return;
        }
        for (auto *directive = preprocessor.getLocalMacroDirectiveHistory(name); directive;
             directive = directive->getPrevious()) {
            const auto *definition = llvm::dyn_cast<clang::DefMacroDirective>(directive);
            if (!definition) {
                continue;
            }
            const auto *info = definition->getInfo();
            for (const auto &token : info->tokens()) {
                pastes = pastes || token.is(clang::tok::hashhash);
                if (const auto *identifier = token.getIdentifierInfo()) {
                    if (info->getParameterNum(identifier) < 0) {
                        pieces.insert(identifier->getName().str());
                    }
                    addMacro(preprocessor, identifier);
                }
            }
        }
    }
};

SkippedCode skippedCodeOf(const Workspace &workspace, const TranslationUnitList &units, const FileOverlay &overlay) {
    SkippedCode result;
    for (const auto &unit : units) {
        for (const auto &[file, ranges] : unit.skippedRanges) {
            auto text = workspace.read(file, overlay);
            if (!text) {
                llvm::consumeError(text.takeError());
                continue;
            }
            for (const auto &[begin, end] : ranges) {
                auto skipped = llvm::StringRef(*text).slice(begin, end);
                result.pastes = result.pastes || skipped.contains("##");
                auto &preprocessor = unit.unit->getPreprocessor();
                forEachRawIdentifier(skipped, [&](const RawIdentifier &identifier) {
                    result.pieces.insert(identifier.text.str());
                    result.addMacro(preprocessor, &preprocessor.getIdentifierTable().get(identifier.text));
                });
                // A number can only be joined after an identifier, so its digits are pieces too.
                llvm::StringRef rest = skipped;
                while (!(rest = rest.drop_until([](char c) { return clang::isDigit(c); })).empty()) {
                    auto number = rest.take_while([](char c) { return clang::isAsciiIdentifierContinue(c); });
                    result.pieces.insert(number.str());
                    rest = rest.drop_front(number.size());
                }
            }
        }
    }
    return result;
}

// Whether two or more of the pieces, one after another, make the name.
bool canBePasted(llvm::StringRef name, const std::set<std::string> &pieces) {
    std::vector<bool> reachable(name.size() + 1, false);
    reachable[0] = true;
    for (size_t end = 1; end <= name.size(); ++end) {
        for (size_t begin = 0; begin < end; ++begin) {
            bool isWholeName = begin == 0 && end == name.size();
            if (!isWholeName && reachable[begin] && pieces.contains(name.slice(begin, end).str())) {
                reachable[end] = true;
            }
        }
    }
    return reachable[name.size()];
}

} // namespace

std::optional<RefusalReason> checkEveryMentionIsUnderstood(const Workspace &workspace, const TranslationUnitList &units,
                                                           const std::set<std::string> &names,
                                                           const FileOverlay &overlay) {
    std::set<std::string> files;
    for (const auto &unit : units) {
        files.insert(unit.workspaceFiles.begin(), unit.workspaceFiles.end());
    }
    for (const auto &file : files) {
        auto text = workspace.read(file, overlay);
        if (!text) {
            llvm::consumeError(text.takeError());
            continue;
        }
        std::optional<RefusalReason> refusal;
        forEachRawIdentifier(*text, [&](const RawIdentifier &identifier) {
            if (refusal || !names.contains(identifier.text.str())) {
                return;
            }
            FileOffset location{.file = file, .offset = identifier.offset};
            auto range = rangeOf(workspace, location, identifier.text.size(), overlay);
            if (identifier.directive == "include" || identifier.directive == "include_next" ||
                identifier.directive == "import") {
                return;
            }
            for (const auto &unit : units) {
                if (auto skipped = unit.skippedRanges.find(file); skipped != unit.skippedRanges.end()) {
                    for (const auto &[begin, end] : skipped->second) {
                        if (begin <= identifier.offset && identifier.offset < end) {
                            refusal = makeRefusal(codes::PreprocessorRegion,
                                                  "`" + identifier.text.str() +
                                                      "` appears in a region that conditional compilation skips, "
                                                      "where the tool cannot tell what it refers to.",
                                                  range);
                            return;
                        }
                    }
                }
            }
            if (!identifier.directive.empty()) {
                refusal = makeRefusal(codes::MacroInvolved,
                                      "`" + identifier.text.str() + "` appears in a `#" + identifier.directive.str() +
                                          "` directive.",
                                      range);
                return;
            }
            bool understood = false;
            for (const auto &unit : units) {
                understood =
                    understood || unit.namedAtToken.contains(location) || unit.namedAtTokenInMacro.contains(location);
            }
            for (const auto &unit : units) {
                if (understood) {
                    break;
                }
                if (auto expansions = unit.macroExpansionRanges.find(file);
                    expansions != unit.macroExpansionRanges.end()) {
                    for (const auto &[begin, end] : expansions->second) {
                        if (begin <= identifier.offset && identifier.offset < end) {
                            refusal = makeRefusal(codes::MacroInvolved,
                                                  "`" + identifier.text.str() +
                                                      "` is an argument of a macro, which may stringize it or "
                                                      "paste it into another token.",
                                                  range);
                            return;
                        }
                    }
                }
            }
            if (!understood) {
                refusal = makeRefusal(codes::UnsupportedReference,
                                      "The tool does not know what `" + identifier.text.str() +
                                          "` refers to here, for example because it is in a template that is never "
                                          "instantiated.",
                                      range);
            }
        });
        if (refusal) {
            return refusal;
        }
    }
    auto skippedCode = skippedCodeOf(workspace, units, overlay);
    for (const auto &name : names) {
        if (skippedCode.pastes && canBePasted(name, skippedCode.pieces)) {
            return makeRefusal(codes::PreprocessorRegion,
                               "Code that conditional compilation skips joins tokens with `##`, and could make `" +
                                   name + "`, which the tool cannot tell apart from a reference to it.");
        }
    }
    return std::nullopt;
}

// A mangled symbol, `_Z...`, holds the names of its function and scopes.
static bool isMangledWith(llvm::StringRef symbol, const std::string &name) {
    return symbol.contains("_Z") && symbol.contains(std::to_string(name.size()) + name);
}

std::optional<RefusalReason> checkNoLinkerTextNames(const Workspace &workspace, const TranslationUnitList &units,
                                                    const std::set<std::string> &names) {
    for (const auto &unit : units) {
        for (const auto &[location, text] : unit.linkerTexts) {
            llvm::StringRef rest = text;
            while (!(rest = rest.drop_until([](char c) { return clang::isAsciiIdentifierStart(c); })).empty()) {
                auto symbol = rest.take_while([](char c) { return clang::isAsciiIdentifierContinue(c); });
                rest = rest.drop_front(symbol.size());
                for (const auto &name : names) {
                    if (symbol == name || symbol == "_" + name || isMangledWith(symbol, name)) {
                        return makeRefusal(codes::LinkerName,
                                           "Assembler code, a label or an alias names the symbol `" + symbol.str() +
                                               "`, which the linker would then bind differently.",
                                           rangeOf(workspace, location));
                    }
                }
            }
        }
    }
    return std::nullopt;
}

// Functions and variables of the C library and POSIX that clang does not know as builtins. A variable of the program
// with such a name replaces the library's.
static bool isLibrarySymbol(llvm::StringRef name) {
    static const std::set<llvm::StringRef> symbols{
        "abort",
        "access",
        "alarm",
        "asctime",
        "atexit",
        "atof",
        "atoi",
        "atol",
        "bind",
        "bsearch",
        "chdir",
        "chmod",
        "chown",
        "clock",
        "close",
        "closedir",
        "connect",
        "creat",
        "crypt",
        "ctime",
        "daylight",
        "difftime",
        "div",
        "dup",
        "dup2",
        "environ",
        "errno",
        "execl",
        "execle",
        "execlp",
        "execv",
        "execve",
        "execvp",
        "exit",
        "fclose",
        "fcntl",
        "fdopen",
        "feof",
        "ferror",
        "fflush",
        "fgetc",
        "fgetpos",
        "fgets",
        "fileno",
        "fopen",
        "fork",
        "fputc",
        "fputs",
        "fread",
        "freopen",
        "fseek",
        "fsetpos",
        "fstat",
        "ftell",
        "fwrite",
        "gethostbyname",
        "getc",
        "getchar",
        "getcwd",
        "getegid",
        "getenv",
        "geteuid",
        "getgid",
        "getopt",
        "getpid",
        "getppid",
        "gets",
        "gettimeofday",
        "getuid",
        "gmtime",
        "htonl",
        "htons",
        "index",
        "inet_addr",
        "ioctl",
        "isatty",
        "kill",
        "labs",
        "ldiv",
        "link",
        "listen",
        "localeconv",
        "localtime",
        "lseek",
        "lstat",
        "main",
        "mblen",
        "mbstowcs",
        "mbtowc",
        "mkdir",
        "mktime",
        "mmap",
        "munmap",
        "nanosleep",
        "ntohl",
        "ntohs",
        "open",
        "opendir",
        "optarg",
        "opterr",
        "optind",
        "optopt",
        "pause",
        "perror",
        "pipe",
        "poll",
        "program_invocation_name",
        "program_invocation_short_name",
        "putc",
        "putchar",
        "putenv",
        "puts",
        "qsort",
        "raise",
        "rand",
        "random",
        "read",
        "readdir",
        "readlink",
        "recv",
        "recvfrom",
        "regcomp",
        "regexec",
        "remove",
        "rename",
        "rewind",
        "rindex",
        "rmdir",
        "scanf",
        "select",
        "send",
        "sendto",
        "setbuf",
        "setenv",
        "setlocale",
        "setsid",
        "setsockopt",
        "setuid",
        "setvbuf",
        "shutdown",
        "sigaction",
        "signal",
        "signgam",
        "sleep",
        "socket",
        "srand",
        "srandom",
        "stat",
        "stderr",
        "stdin",
        "stdout",
        "strcoll",
        "strerror",
        "strftime",
        "strsignal",
        "strtod",
        "strtok",
        "strtol",
        "strtoul",
        "symlink",
        "sync",
        "sysconf",
        "syslog",
        "system",
        "tcgetattr",
        "time",
        "timezone",
        "tmpfile",
        "tmpnam",
        "tolower",
        "toupper",
        "truncate",
        "tzname",
        "tzset",
        "umask",
        "uname",
        "ungetc",
        "unlink",
        "unsetenv",
        "usleep",
        "vfprintf",
        "vprintf",
        "wait",
        "waitpid",
        "wcstombs",
        "wctomb",
        "write",
    };
    return symbols.contains(name);
}

// The linker knows a variable of the global namespace, and a function with C linkage, as all in a C file have, by its
// plain name.
static bool isPlainlyNamed(const clang::NamedDecl *declaration) {
    if (const auto *function = llvm::dyn_cast<clang::FunctionDecl>(declaration)) {
        return function->hasExternalFormalLinkage() && function->isExternC();
    }
    const auto *variable = llvm::dyn_cast<clang::VarDecl>(declaration);
    return variable && variable->hasExternalFormalLinkage() &&
           (variable->isExternC() || variable->getDeclContext()->getRedeclContext()->isTranslationUnit());
}

std::optional<RefusalReason> checkNoSymbolOfOtherCode(const Workspace &workspace, const TranslationUnitList &units,
                                                      const std::vector<const clang::NamedDecl *> &targets,
                                                      const std::set<std::string> &names) {
    const clang::NamedDecl *plainlyNamed = nullptr;
    std::set<std::string> targetUsrs;
    for (const auto *target : targets) {
        targetUsrs.insert(usrOf(target));
        if (isPlainlyNamed(target)) {
            plainlyNamed = target;
        }
    }
    if (!plainlyNamed) {
        return std::nullopt;
    }
    auto location = identityOf(plainlyNamed).location;
    for (const auto &unit : units) {
        const auto &context = unit.unit->getASTContext();
        for (const auto &name : names) {
            auto builtin = context.Idents.get(name).getBuiltinID();
            if (isLibrarySymbol(name) || (builtin && context.BuiltinInfo.isPredefinedLibFunction(builtin))) {
                return makeRefusal(
                    codes::LinkerName,
                    "`" + name +
                        "` is also a symbol of the C library, and the linker knows the renamed one by its "
                        "plain name, so one can take the place of the other.",
                    rangeOf(workspace, location));
            }
        }
        for (const auto *declaration : unit.declarations) {
            if (!declaration->getDeclName().isIdentifier() || !names.contains(declaration->getName().str()) ||
                declaration->getDeclContext()->isFunctionOrMethod() || targetUsrs.contains(usrOf(declaration))) {
                continue;
            }
            const auto *function = llvm::dyn_cast<clang::FunctionDecl>(declaration);
            const auto *variable = llvm::dyn_cast<clang::VarDecl>(declaration);
            if ((function && function->isExternC()) || (variable && variable->isExternC())) {
                return makeRefusal(codes::LinkerName,
                                   "`" + declaration->getName().str() +
                                       "` is also the name of a symbol with C linkage, and the linker knows the "
                                       "renamed one by its plain name, so one can take the place of the other.",
                                   rangeOf(workspace, location));
            }
        }
    }
    return std::nullopt;
}

namespace {

// The strings written in the workspace, and those given to a function that finds a symbol by its name.
struct StringFinder : clang::RecursiveASTVisitor<StringFinder> {
    StringFinder(const Workspace &workspace, clang::ASTContext &context) : workspace(workspace), context(context) {}

    [[nodiscard]] static bool shouldVisitTemplateInstantiations() { return true; }

    // `__func__` holds the name as a string, which follows the rename.
    static bool TraversePredefinedExpr(clang::PredefinedExpr * /*unused*/) { return true; }

    bool VisitStringLiteral(clang::StringLiteral *literal) {
        if (literal->getCharByteWidth() == 1) {
            add(literal, literal->getBytes(), "");
        }
        return true;
    }

    bool VisitCallExpr(clang::CallExpr *call) {
        const auto *callee = call->getDirectCallee();
        if (!callee || !callee->isExternC() || !callee->getIdentifier() || call->getNumArgs() < 2 ||
            !llvm::is_contained({"dlsym", "dlvsym", "GetProcAddress"}, callee->getName())) {
            return true;
        }
        addLookedUp(call->getArg(1), callee->getName());
        return true;
    }

    // The strings that the expression can be, as far as they are written in it.
    void addLookedUp(const clang::Expr *name, llvm::StringRef lookedUpBy) {
        if (const auto *conditional = llvm::dyn_cast<clang::ConditionalOperator>(name->IgnoreParenCasts())) {
            addLookedUp(conditional->getTrueExpr(), lookedUpBy);
            addLookedUp(conditional->getFalseExpr(), lookedUpBy);
        } else if (!name->isValueDependent()) {
            if (auto text = name->tryEvaluateString(context)) {
                add(name, *text, lookedUpBy);
            }
        }
    }

    void add(const clang::Expr *expression, llvm::StringRef text, llvm::StringRef lookedUpBy) {
        const auto &sourceManager = context.getSourceManager();
        auto location = fileOffsetOf(sourceManager, sourceManager.getExpansionLoc(expression->getBeginLoc()));
        if (location && workspace.contains(location->file)) {
            // The functions read the string up to its first null character.
            found.push_back({
                .location = *location,
                .symbol = text.take_until([](char c) { return c == '\0'; }).str(),
                .lookedUpBy = lookedUpBy.str(),
            });
        }
    }

    const Workspace &workspace;
    clang::ASTContext &context;
    std::vector<SymbolInString> found;
};

} // namespace

std::vector<SymbolInString> symbolsInStrings(const Workspace &workspace, const TranslationUnitList &units,
                                             const std::vector<const clang::NamedDecl *> &targets,
                                             const std::string &oldName, const std::string &newName) {
    // Nothing finds a symbol by its name unless other files can see it, as they can a static local of an inline
    // function.
    if (llvm::none_of(targets, [](const auto *target) { return target->isExternallyVisible(); })) {
        return {};
    }
    bool hasPlainName = llvm::any_of(targets, isPlainlyNamed);
    auto isSymbolWith = [&](llvm::StringRef symbol, const std::string &name) {
        // Microsoft's mangled symbols start with `?`, and end each name with `@`.
        return (hasPlainName && symbol == name) || (symbol.starts_with("_Z") && isMangledWith(symbol, name)) ||
               (symbol.starts_with("?") && symbol.contains(name + "@"));
    };
    std::vector<SymbolInString> result;
    std::set<std::pair<FileOffset, std::string>> seen;
    for (const auto &unit : units) {
        StringFinder finder(workspace, unit.unit->getASTContext());
        finder.TraverseDecl(unit.unit->getASTContext().getTranslationUnitDecl());
        for (auto &string : finder.found) {
            string.isOldName = isSymbolWith(string.symbol, oldName);
            if ((string.isOldName || isSymbolWith(string.symbol, newName)) &&
                seen.emplace(string.location, string.lookedUpBy).second) {
                result.push_back(std::move(string));
            }
        }
    }
    return result;
}

} // namespace riktig
