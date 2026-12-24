// Tries Extract Method or Extract Non-capturing Lambda / IIFE at every place of the input programs of the test cases,
// where features meet that no single case combines, and checks that every program the refactoring accepts to change
// still builds and passes its own assertion.
// Usage: riktig-cpp-every-place <tests/cases/extract-method or tests/cases/extract-iife> [part of a case's path]
// It tries thousands of places and takes hours, so it runs only with RIKTIG_EVERY_PLACE=1, and otherwise reports
// itself skipped.

#include "Bindings.h"
#include "CaseFiles.h"
#include "Contexts.h"
#include "ExtractIife.h"
#include "ExtractMethod.h"
#include "SourceText.h"
#include "Workspace.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"

#include <cstdlib>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace riktig;
using namespace riktig::cases;
using namespace clang;
namespace fs = llvm::sys::fs;
namespace path = llvm::sys::path;

namespace {

constexpr int skippedExitCode = 77;
constexpr unsigned longestRunOfStatements = 3;
const char *const newName = "extractedEverywhere";

struct Place {
    std::string file; // relative to the workspace
    unsigned begin = 0;
    unsigned end = 0;

    auto operator<=>(const Place &) const = default;
};

// Every expression, and every run of up to three statements of a block, in the bodies of the functions written in
// the workspace.
class PlaceFinder : public RecursiveASTVisitor<PlaceFinder> {
  public:
    PlaceFinder(ASTContext &context, const Workspace &workspace, std::set<Place> &places)
        : sourceManager_(context.getSourceManager()), options_(context.getLangOpts()), workspace_(workspace),
          places_(places) {}

    bool TraverseFunctionDecl(FunctionDecl *function) {
        ++functionDepth_;
        bool result = RecursiveASTVisitor::TraverseFunctionDecl(function);
        --functionDepth_;
        return result;
    }
    bool TraverseCXXMethodDecl(CXXMethodDecl *method) {
        ++functionDepth_;
        bool result = RecursiveASTVisitor::TraverseCXXMethodDecl(method);
        --functionDepth_;
        return result;
    }
    bool TraverseCXXConstructorDecl(CXXConstructorDecl *constructor) {
        ++functionDepth_;
        bool result = RecursiveASTVisitor::TraverseCXXConstructorDecl(constructor);
        --functionDepth_;
        return result;
    }

    bool VisitExpr(Expr *expression) {
        if (functionDepth_ > 0) {
            add(expression->getBeginLoc(), endOfToken(expression->getEndLoc()));
        }
        return true;
    }

    bool VisitCompoundStmt(CompoundStmt *block) {
        if (functionDepth_ == 0) {
            return true;
        }
        std::vector<const Stmt *> statements(block->body_begin(), block->body_end());
        for (size_t first = 0; first < statements.size(); ++first) {
            for (size_t last = first; last < statements.size() && last < first + longestRunOfStatements; ++last) {
                add(statements[first]->getBeginLoc(), endOfStatement(statements[last]));
            }
        }
        return true;
    }

  private:
    SourceLocation endOfToken(SourceLocation location) const {
        return Lexer::getLocForEndOfToken(location, 0, sourceManager_, options_);
    }

    // After the `;` that ends an expression statement.
    SourceLocation endOfStatement(const Stmt *statement) const {
        if (!isa<DeclStmt>(statement)) {
            auto afterSemicolon = Lexer::findLocationAfterToken(statement->getEndLoc(), tok::semi, sourceManager_,
                                                                options_, /*SkipTrailingWhitespaceAndNewLine=*/false);
            if (afterSemicolon.isValid()) {
                return afterSemicolon;
            }
        }
        return endOfToken(statement->getEndLoc());
    }

    void add(SourceLocation begin, SourceLocation end) {
        if (begin.isInvalid() || end.isInvalid() || begin.isMacroID() || end.isMacroID()) {
            return;
        }
        auto first = fileOffsetOf(sourceManager_, begin);
        auto last = fileOffsetOf(sourceManager_, end);
        if (!first || !last || first->file != last->file || first->offset >= last->offset ||
            !workspace_.contains(first->file)) {
            return;
        }
        places_.insert(Place{.file = workspace_.displayPath(first->file), .begin = first->offset, .end = last->offset});
    }

    const SourceManager &sourceManager_;
    const LangOptions &options_;
    const Workspace &workspace_;
    std::set<Place> &places_;
    int functionDepth_ = 0;
};

std::vector<std::string> caseDirectoriesUnder(const std::string &directory, llvm::StringRef filter) {
    std::vector<std::string> cases;
    for (const auto &file : listFiles(directory)) {
        if (path::filename(file) == "case.json" && llvm::StringRef(file).contains(filter)) {
            cases.push_back(directory + "/" + path::parent_path(file).str());
        }
    }
    return cases;
}

void copyWorkspace(const std::string &from, const std::string &to) {
    fs::remove_directories(to);
    for (const auto &file : listFiles(from)) {
        writeFile(to + "/" + file, readFile(from + "/" + file));
    }
}

RefactoringResult refactorAt(const Workspace &workspace, llvm::StringRef refactoring, const Place &place,
                             const std::string &text) {
    auto from = positionOfOffset(text, place.begin);
    auto to = positionOfOffset(text, place.end);
    FileOffset requested{.file = workspace.absolutePath(place.file), .offset = place.begin};
    return runInEveryContext(workspace, {requested}, [&](const Workspace &seen) {
        if (refactoring == "extract-iife") {
            return extractIife(seen, ExtractIifeRequest{place.file, from, to, /*experimental=*/true});
        }
        return extractMethod(seen, ExtractMethodRequest{place.file, from, to, newName, /*experimental=*/true});
    });
}

struct Tally {
    unsigned tried = 0;
    unsigned accepted = 0;
    std::vector<std::string> changedBehavior;
    std::vector<std::string> failedOwnCheck;
};

void tryEveryPlace(const std::string &caseDirectory, llvm::StringRef refactoring, const std::string &scratch,
                   Tally &tally) {
    auto workspaceDirectory = scratch + "/workspace";
    auto trialDirectory = scratch + "/trial";
    fs::remove_directories(workspaceDirectory);
    copyInputWithoutMarkers(caseDirectory + "/input", workspaceDirectory);
    writeCompileCommands(workspaceDirectory, DefaultLanguageStandard);
    if (!buildAndRun(workspaceDirectory, DefaultLanguageStandard).passed) {
        llvm::outs() << "  the input does not pass its own assertion; skipped\n";
        return;
    }
    auto workspace = Workspace::load(workspaceDirectory);
    if (!workspace) {
        throw Failure{llvm::toString(workspace.takeError())};
    }
    std::set<Place> places;
    auto parsed = parse(*workspace, {});
    for (auto &unit : parsed.units) {
        PlaceFinder(unit->ast->getASTContext(), *workspace, places)
            .TraverseDecl(unit->ast->getASTContext().getTranslationUnitDecl());
    }
    unsigned accepted = 0;
    for (const auto &place : places) {
        auto text = readFile(workspaceDirectory + "/" + place.file);
        auto where = caseDirectory + " " + place.file + ":" + std::to_string(positionOfOffset(text, place.begin).line) +
                     ": " + text.substr(place.begin, place.end - place.begin);
        auto result = refactorAt(*workspace, refactoring, place, text);
        ++tally.tried;
        if (!result.succeeded) {
            if (!result.reasons.empty() && result.reasons.front().code == "internal-verification-failed") {
                tally.failedOwnCheck.push_back(where + "\n" + describeRefusal(result));
            }
            continue;
        }
        ++accepted;
        copyWorkspace(workspaceDirectory, trialDirectory);
        applyResult(result, trialDirectory);
        auto after = buildAndRun(trialDirectory, DefaultLanguageStandard);
        if (!after.passed) {
            std::string files;
            for (const auto &file : listFiles(trialDirectory)) {
                if (isSourceFile(file)) {
                    files += "--- " + file + "\n" + readFile(trialDirectory + "/" + file);
                }
            }
            tally.changedBehavior.push_back(where + "\n" + after.log + files);
        }
    }
    tally.accepted += accepted;
    llvm::outs() << "  " << accepted << " of " << places.size() << " places accepted\n";
}

} // namespace

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) {
        llvm::errs() << "Usage: riktig-cpp-every-place <cases directory> [part of a case's path]\n";
        return 2;
    }
    const char *everyPlace = std::getenv("RIKTIG_EVERY_PLACE");
    if (!everyPlace || llvm::StringRef(everyPlace) != "1") {
        llvm::outs() << "Skipped: set RIKTIG_EVERY_PLACE=1 to try the refactoring at every place of the cases' "
                        "programs, which takes hours.\n";
        return skippedExitCode;
    }
    llvm::SmallString<256> casesDirectory(argv[1]);
    fs::make_absolute(casesDirectory);
    path::remove_dots(casesDirectory, true);
    llvm::StringRef refactoring = path::filename(casesDirectory);
    llvm::StringRef filter = argc == 3 ? argv[2] : "";
    llvm::SmallString<256> scratch;
    if (fs::createUniqueDirectory("riktig-every-place", scratch)) {
        llvm::errs() << "Cannot create a temporary directory\n";
        return 2;
    }
    Tally tally;
    try {
        for (const auto &caseDirectory : caseDirectoriesUnder(std::string(casesDirectory), filter)) {
            llvm::outs() << caseDirectory << "\n";
            llvm::outs().flush();
            tryEveryPlace(caseDirectory, refactoring, std::string(scratch), tally);
        }
    } catch (const Failure &failure) {
        llvm::errs() << failure.message << "\n";
        return 2;
    }
    fs::remove_directories(scratch);
    for (const auto &failed : tally.failedOwnCheck) {
        llvm::outs() << "\nREFUSED BY ITS OWN CHECK, which is a bug: " << failed << "\n";
    }
    for (const auto &changed : tally.changedBehavior) {
        llvm::outs() << "\nCORRECTNESS BUG: the refactored program does not pass its assertion: " << changed << "\n";
    }
    llvm::outs() << "\n"
                 << tally.accepted << " of " << tally.tried << " places accepted; " << tally.changedBehavior.size()
                 << " changed behavior; " << tally.failedOwnCheck.size() << " refused by the tool's own check.\n";
    return tally.changedBehavior.empty() ? 0 : 1;
}
