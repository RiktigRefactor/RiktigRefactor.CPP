#include "Refactorings.h"

#include "ChangeComment.h"
#include "CommitMessages.h"
#include "Contexts.h"
#include "ConvertToInstanceMethod.h"
#include "EditMap.h"
#include "ExtractConstant.h"
#include "ExtractIife.h"
#include "ExtractMethod.h"
#include "ExtractObjectFromArguments.h"
#include "ExtractVariable.h"
#include "InlineFunction.h"
#include "InlineVariable.h"
#include "IntroduceGuardClause.h"
#include "MakeMethodStatic.h"
#include "MoveStaticMember.h"
#include "RemoveDeadAssignment.h"
#include "RemoveUnusedInclude.h"
#include "Rename.h"
#include "ReplaceDuplicateMethod.h"
#include "ReplaceParameterWithValue.h"
#include "Results.h"
#include "ReturnFromEachBranch.h"
#include "SourceText.h"
#include "UnrollLoop.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"
#include "llvm/Support/raw_ostream.h"

#include <map>
#include <utility>

namespace riktig {

namespace {

constexpr const char *ExperimentalOption = "experimental";
// Every refactoring but Rename takes it, so that one request works in every language. This tool proceeds with no
// change of caller information yet, so it accepts the option and still refuses.
constexpr const char *CallerInfoOption = "allowCallerInfoChanges";

llvm::Error requestError(const llvm::Twine &message) {
    return llvm::createStringError(std::errc::invalid_argument, "%s", message.str().c_str());
}

std::vector<Refactoring> makeRefactorings() {
    Option newName{.name = "newName", .flag = "new-name", .required = true, .description = "The new name."};
    return {
        {
            .name = "rename",
            .title = "Rename",
            .location = LocationKind::Cursor,
            .options = {newName},
            .summary = "Renames a symbol and every reference to it in every translation unit of the workspace, "
                       "including headers.",
            .useWhen = "a name is wrong, vague, or no longer fits. A search and replace would change other things too.",
            .covers = "A declaration or a use of the symbol.",
            .preconditions = "Every reference is in the workspace and is understood, and the new name collides with "
                             "nothing.",
            .commonRefusals = {"conflicting-declaration", "not-renameable", "macro-involved"},
        },
        {
            .name = "extract-iife",
            .title = "Extract Non-capturing Lambda / IIFE",
            .location = LocationKind::Range,
            .options = {},
            .summary = "Wraps an expression or whole statements in an immediately-invoked non-capturing lambda.",
            .useWhen = "you want to see what a block of a long function reads and writes before deciding where it "
                       "belongs. Use extract_method if you have a name for it.",
            .covers = "One expression, or whole statements of one block, in a function body.",
            .preconditions = "No jump out of the selection; the types of what crosses its boundary can be written out.",
            .commonRefusals = {"invalid-selection", "non-local-control-flow", "type-not-nameable"},
        },
        {
            .name = "extract-method",
            .title = "Extract Method",
            .location = LocationKind::Range,
            .options = {newName},
            .summary = "Moves an expression or whole statements into a new function, or private member function, and "
                       "calls it.",
            .useWhen = "a part of a function does one thing that you can name, or you want to test or reuse it.",
            .covers = "One expression, or whole statements of one block, in a function body.",
            .preconditions = "No jump out of the selection; the new name is unused; the types can be written out.",
            .commonRefusals = {"invalid-selection", "non-local-control-flow", "uses-local-declaration"},
        },
        {
            .name = "make-method-static",
            .title = "Make Method Static",
            .location = LocationKind::Cursor,
            .options =
                {
                    {
                        .name = "receiverName",
                        .flag = "receiver-name",
                        .description = "The name of the new receiver parameter; by default `self`.",
                    },
                    {
                        .name = "pass",
                        .flag = "pass",
                        .description = "What is passed in: only `receiver`, the default, is supported.",
                    },
                },
            .summary = "Makes an instance method static, taking its receiver as the first parameter.",
            .useWhen = "a method uses little of its object, is hard to test, or is to move to another class.",
            .covers = "The method's name.",
            .preconditions = "The method is not virtual, and every use of it is a call.",
            .commonRefusals = {"virtual-dispatch", "member-function-pointer", "evaluation-order"},
        },
        {
            .name = "move-static-member",
            .title = "Move Static Member",
            .location = LocationKind::Cursor,
            .options =
                {
                    {
                        .name = "target",
                        .flag = "target",
                        .required = true,
                        .description = "The qualified name of the class or namespace to move to, such as "
                                       "`shop::Pricing`.",
                    },
                },
            .summary =
                "Moves a static member, or a namespace-scope function or variable, to another class or namespace "
                "and updates every reference.",
            .useWhen = "a function or constant is used more by another type or namespace than by its own.",
            .covers = "The member's name.",
            .preconditions = "The target is declared in the workspace; a variable is `constexpr`.",
            .commonRefusals = {"invalid-target", "dynamic-initialization", "binding-would-change"},
        },
        {
            .name = "convert-to-instance-method",
            .title = "Convert Static Method to Instance Method",
            .location = LocationKind::Cursor,
            .options =
                {
                    {
                        .name = "receiver",
                        .flag = "receiver",
                        .required = true,
                        .description = "The name of the parameter that becomes the receiver.",
                    },
                },
            .summary = "Makes a static method an instance method of the class that one of its parameters refers to.",
            .useWhen = "a static method works mostly on one of its parameters, whose type is yours to change.",
            .covers = "The method's name.",
            .preconditions = "The parameter is a reference to the method's own class, and every use of the method is a "
                             "call.",
            .commonRefusals = {"unsupported-parameter", "unsupported-target", "receiver-conversion"},
        },
        {
            .name = "extract-object-from-arguments",
            .title = "Extract Object from Arguments",
            .location = LocationKind::Cursor,
            .options =
                {
                    {
                        .name = "parameters",
                        .flag = "parameters",
                        .type = OptionType::Names,
                        .required = true,
                        .description = "The names of the adjacent parameters to group.",
                    },
                    {
                        .name = "typeName",
                        .flag = "type-name",
                        .required = true,
                        .description = "The name of the new type.",
                    },
                    {
                        .name = "parameterName",
                        .flag = "parameter-name",
                        .description = "The name of the new parameter; by default the type's name in "
                                       "lowerCamelCase.",
                    },
                },
            .summary = "Groups adjacent parameters of a function into a new aggregate type and updates the calls.",
            .useWhen = "the same parameters travel together, or a list of parameters is too long to read.",
            .covers = "The function's name.",
            .preconditions = "The parameters are next to each other and passed by value, and every use of the function "
                             "is a call.",
            .commonRefusals = {"non-contiguous-parameters", "unsupported-parameter", "evaluation-order"},
        },
        {
            .name = "return-from-each-branch",
            .title = "Return from Each Branch",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Returns the value from each branch instead of assigning a variable that is then returned.",
            .useWhen = "each branch only sets a variable that is returned right after.",
            .covers = "The returned variable, in the `return` or as the target of an assignment that ends a branch.",
            .preconditions = "Every branch of an `if` chain with an `else` ends with the assignment, and nothing else "
                             "can see the variable.",
            .commonRefusals = {"not-a-returned-variable", "branch-does-not-assign", "variable-observable"},
        },
        {
            .name = "extract-variable",
            .title = "Extract Variable",
            .location = LocationKind::Range,
            .options = {newName},
            .summary = "Assigns a scalar expression to a new `auto` variable just before its statement and uses the "
                       "variable in its place.",
            .useWhen = "an expression takes thought to read, or deserves a name.",
            .covers = "The expression.",
            .preconditions = "The expression is evaluated exactly once, and nothing evaluated before it depends on it.",
            .commonRefusals = {"invalid-selection", "evaluation-count", "evaluation-order"},
        },
        {
            .name = "extract-constant",
            .title = "Extract Constant",
            .location = LocationKind::Range,
            .options = {newName},
            .summary = "Moves a literal to a `constexpr` variable before its function.",
            .useWhen = "a literal has a meaning that its value does not tell.",
            .covers = "One number, character, boolean or string literal in a function body.",
            .preconditions = "The new name is unused, and the constant means the same as the literal where it stands.",
            .commonRefusals = {"not-a-literal", "name-collision", "unsupported-context"},
        },
        {
            .name = "replace-parameter-with-value",
            .title = "Replace Parameter with Value",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Drops a parameter that every call passes the same literal, and declares it as the first local "
                       "of the body.",
            .useWhen = "a parameter offers a choice that nobody makes.",
            .covers = "The parameter's name.",
            .preconditions = "Every use of the function is a call that passes the same literal.",
            .commonRefusals = {"not-a-literal", "different-values", "no-calls"},
        },
        {
            .name = "inline-function",
            .title = "Inline Function",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Replaces one call of a function that returns a scalar expression with that expression.",
            .useWhen = "a function says no more than its body, or one call needs its own version of the code.",
            .covers = "The function's name in the call.",
            .preconditions = "The body is a single `return` of a scalar value.",
            .commonRefusals = {"body-not-simple", "return-conversion", "evaluation-count"},
        },
        {
            .name = "replace-duplicate-method",
            .title = "Replace Duplicate Method with Call",
            .location = LocationKind::Cursor,
            .options =
                {
                    {
                        .name = "keep",
                        .flag = "keep",
                        .type = OptionType::Location,
                        .required = true,
                        .description = "The name of the function to keep; its file is by default that of location.",
                    },
                },
            .summary =
                "Redirects every call of a function to an identical function, `keep`, and deletes the duplicate.",
            .useWhen = "two functions are the same but for names, comments and layout.",
            .covers = "The name of the duplicate, which is deleted.",
            .preconditions = "The two have the same signature and bodies that bind the same way.",
            .commonRefusals = {"not-equivalent", "signature-differs", "member-function-pointer"},
        },
        {
            .name = "remove-dead-assignment",
            .title = "Remove Dead Assignment",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Deletes an assignment to a local variable that is never read.",
            .useWhen = "a value is computed into a variable and never used.",
            .covers = "The variable's name in the assignment or declaration.",
            .preconditions = "The variable is never read, and evaluating the value has no effect.",
            .commonRefusals = {"not-a-dead-assignment", "variable-is-read", "value-has-effect"},
        },
        {
            .name = "inline-variable",
            .title = "Inline Variable",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Replaces the uses of a local variable that is assigned once with its value.",
            .useWhen = "a variable says no more than the expression it holds.",
            .covers = "The variable's name.",
            .preconditions = "A number, enumeration or pointer whose value is the same at each use.",
            .commonRefusals = {"not-assigned-once", "value-not-stable", "target-typed-expression"},
        },
        {
            .name = "remove-unused-include",
            .title = "Remove Unused Include",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Deletes an `#include` line that nothing needs.",
            .useWhen = "an include is left over.",
            .covers = "The `#include` line; with selectionPattern, the keyword `include`, as in "
                      "`#(include) \"unused\\.h\"`.",
            .preconditions = "Without it everything still compiles and binds the same, and the header only declares.",
            .commonRefusals = {"name-is-used", "include-has-side-effects", "would-introduce-errors"},
        },
        {
            .name = "introduce-guard-clause",
            .title = "Introduce Guard Clause",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Un-nests an `if` by leaving the function or loop early.",
            .useWhen = "the main path of a function is indented inside a condition.",
            .covers = "The `if` keyword.",
            .preconditions = "The `if` has no `else` and ends the body of a `void` function or of a loop.",
            .commonRefusals = {"no-guard-form", "unsupported-layout", "would-introduce-errors"},
        },
        {
            .name = "unroll-loop",
            .title = "Unroll Loop",
            .location = LocationKind::Cursor,
            .options = {},
            .summary = "Replaces a small loop with a copy of its body per iteration.",
            .useWhen = "a loop with a few fixed values treats some of them differently.",
            .covers = "The `for` keyword.",
            .preconditions = "A counting loop or range-for over literals, run one to ten times, that the body does not "
                             "steer.",
            .commonRefusals = {"not-an-unrollable-loop", "iteration-count", "loop-variable-modified"},
        },
        {
            .name = "change-comment",
            .title = "Change Comment",
            .location = LocationKind::Range,
            .options =
                {
                    {
                        .name = "newText",
                        .flag = "new-text",
                        .type = OptionType::LongText,
                        .required = true,
                        .description = "The new comment with its delimiters, such as `// Sorted by date.`, on one line "
                                       "or several.",
                    },
                },
            .summary = "Replaces a comment with another one, and proves that the program stays the same.",
            .useWhen = "a comment is wrong, stale, or says what the code says. The tool does not check that the new "
                       "text is true.",
            .covers = "Exactly one whole comment: a block comment, or all `//` comments on consecutive lines in the "
                      "same column.",
            .preconditions = "The new text is one whole comment too, and the compiler reads the same code.",
            .commonRefusals = {"not-one-whole-comment", "new-text-not-one-comment", "preprocessor-region"},
        },
        {
            .name = "remove-comment",
            .title = "Remove Comment",
            .location = LocationKind::Range,
            .options = {},
            .summary = "Deletes a comment and the lines or whitespace that it leaves behind, and proves that the "
                       "program stays the same.",
            .useWhen = "a comment says what the code says, or is no longer true.",
            .covers = "Exactly one whole comment: a block comment, or all `//` comments on consecutive lines in the "
                      "same column.",
            .preconditions = "The compiler reads the same code.",
            .commonRefusals = {"not-one-whole-comment", "code-would-change", "preprocessor-region"},
        },
    };
}

llvm::Expected<Position> parsePosition(const llvm::json::Value &value, llvm::StringRef name) {
    const auto *object = value.getAsObject();
    std::optional<int64_t> line = object ? object->getInteger("line") : std::nullopt;
    std::optional<int64_t> column = object ? object->getInteger("column") : std::nullopt;
    if (!line || !column || *line < 1 || *column < 1 || std::cmp_greater(*line, UINT32_MAX) ||
        std::cmp_greater(*column, UINT32_MAX)) {
        return requestError("`" + name + "` needs a `line` and a `column` from 1.");
    }
    return Position{.line = static_cast<unsigned>(*line), .column = static_cast<unsigned>(*column)};
}

llvm::Expected<RequestedLocation> parseLocation(const llvm::json::Value &value, llvm::StringRef name) {
    const auto *object = value.getAsObject();
    if (!object) {
        return requestError("The option `" + name + "` is a location.");
    }
    RequestedLocation location;
    for (const auto &[key, member] : *object) {
        llvm::StringRef property = key;
        if (property == "start" || property == "end") {
            auto position = parsePosition(member, property);
            if (!position) {
                return position.takeError();
            }
            (property == "start" ? location.start : location.end) = *position;
        } else if (property == "file" && member.getAsString()) {
            location.file = member.getAsString()->str();
        } else if (property == "selectionPattern" && member.getAsString()) {
            location.selectionPattern = member.getAsString()->str();
        } else {
            return requestError("The location `" + name + "` has no property `" + property + "` of that kind.");
        }
    }
    return location;
}

std::optional<llvm::Error> checkOptions(const Refactoring &refactoring, const llvm::json::Object &options) {
    for (const auto &[key, value] : options) {
        llvm::StringRef name = key;
        if (name == ExperimentalOption) {
            continue;
        }
        if (name == CallerInfoOption && takesCallerInfoOption(refactoring)) {
            if (!value.getAsBoolean()) {
                return requestError("The option `" + name + "` has the wrong type.");
            }
            continue;
        }
        auto option = llvm::find_if(refactoring.options, [&](const Option &known) { return known.name == name; });
        if (option == refactoring.options.end()) {
            return requestError(refactoring.name + " has no option `" + name + "`.");
        }
        bool fits = option->type == OptionType::Location ? value.getAsObject() != nullptr
                    : option->type == OptionType::Names
                        ? value.getAsArray() && llvm::all_of(*value.getAsArray(),
                                                             [](const llvm::json::Value &element) {
                                                                 return element.getAsString().has_value();
                                                             })
                        : value.getAsString().has_value();
        if (!fits) {
            return requestError("The option `" + name + "` has the wrong type.");
        }
    }
    for (const auto &option : refactoring.options) {
        const auto *value = options.get(option.name);
        bool empty = value && ((value->getAsString() && value->getAsString()->empty()) ||
                               (value->getAsArray() && value->getAsArray()->empty()));
        if (option.required && (!value || (empty && option.type != OptionType::LongText))) {
            return requestError(refactoring.name + " needs the option `" + option.name + "` (--" +
                                (option.type == OptionType::Location ? option.flag + "-at" : option.flag) + ").");
        }
    }
    return std::nullopt;
}

struct ResolvedLocation {
    std::string file;
    FoundLocation at;
};

// The file, which must be in the workspace, and the positions; or why `selectionPattern` refuses them.
llvm::Expected<std::optional<RefusalReason>> resolve(const Workspace &workspace, const RequestedLocation &requested,
                                                     LocationKind kind, ResolvedLocation &resolved) {
    if (requested.file.empty()) {
        return requestError("A location needs a file (--file).");
    }
    if (!requested.start && !requested.selectionPattern) {
        return requestError(kind == LocationKind::Cursor
                                ? "A location needs a position (--at) or a selection pattern (--selection-pattern)."
                                : "A location needs a range (--range) or a selection pattern (--selection-pattern).");
    }
    bool wholeRange = requested.start.has_value() == requested.end.has_value();
    if (kind == LocationKind::Range && !wholeRange) {
        return requestError("A range has both a start and an end.");
    }
    if (kind == LocationKind::Cursor && requested.end &&
        (!requested.start || requested.start->line != requested.end->line ||
         requested.start->column != requested.end->column)) {
        return requestError("This refactoring takes a cursor, not a range.");
    }
    resolved.file = workspace.absolutePath(requested.file);
    if (!llvm::sys::fs::exists(resolved.file)) {
        return requestError("No such file: " + requested.file);
    }
    if (!workspace.contains(resolved.file)) {
        return requestError(requested.file + " is outside the workspace " + workspace.root() + ".");
    }
    auto text = workspace.read(resolved.file);
    if (!text) {
        return text.takeError();
    }
    for (const auto &position : {requested.start, requested.end}) {
        if (position && !offsetOfPosition(*text, *position)) {
            return requestError(std::to_string(position->line) + ":" + std::to_string(position->column) +
                                " is not in " + requested.file + ".");
        }
    }
    return findLocation(requested, kind, *text, workspace.displayPath(resolved.file), resolved.at);
}

// Where the location starts, after any space that a range starts with.
FileOffset offsetOf(const Workspace &workspace, const ResolvedLocation &location) {
    std::string text;
    if (auto content = workspace.read(location.file)) {
        text = std::move(*content);
    } else {
        llvm::consumeError(content.takeError());
    }
    unsigned offset = offsetOfPosition(text, location.at.start).value_or(0);
    while (offset < text.size() && isspace(static_cast<unsigned char>(text[offset]))) {
        ++offset;
    }
    return {.file = location.file, .offset = offset};
}

std::string textOption(const llvm::json::Object &options, llvm::StringRef name) {
    return options.getString(name).value_or("").str();
}

RefactoringResult dispatch(const Workspace &workspace, llvm::StringRef name, const ResolvedLocation &target,
                           const std::optional<ResolvedLocation> &keep, const llvm::json::Object &options) {
    const std::string &file = target.file;
    Position at = target.at.start;
    Position to = target.at.end;
    bool experimental = true; // the gate is in `runRequest`, which has passed
    if (name == "rename") {
        return rename(
            workspace,
            {.file = file, .at = at, .newName = textOption(options, "newName"), .experimental = experimental});
    }
    if (name == "extract-iife") {
        return extractIife(workspace, {.file = file, .from = at, .to = to, .experimental = experimental});
    }
    if (name == "extract-method") {
        return extractMethod(
            workspace,
            {.file = file, .from = at, .to = to, .newName = textOption(options, "newName"), .experimental = true});
    }
    if (name == "make-method-static") {
        MakeMethodStaticRequest request{.file = file, .at = at, .experimental = experimental};
        if (auto receiverName = options.getString("receiverName")) {
            request.receiverName = receiverName->str();
        }
        if (auto pass = options.getString("pass")) {
            request.pass = pass->str();
        }
        return makeMethodStatic(workspace, request);
    }
    if (name == "move-static-member") {
        return moveStaticMember(
            workspace, {.file = file, .at = at, .target = textOption(options, "target"), .experimental = experimental});
    }
    if (name == "convert-to-instance-method") {
        return convertToInstanceMethod(
            workspace,
            {.file = file, .at = at, .receiver = textOption(options, "receiver"), .experimental = experimental});
    }
    if (name == "extract-object-from-arguments") {
        ExtractObjectFromArgumentsRequest request{
            .file = file,
            .at = at,
            .parameters = {},
            .typeName = textOption(options, "typeName"),
            .parameterName = textOption(options, "parameterName"),
            .experimental = experimental,
        };
        for (const auto &parameter : *options.getArray("parameters")) {
            request.parameters.push_back(parameter.getAsString()->trim().str());
        }
        return extractObjectFromArguments(workspace, request);
    }
    if (name == "return-from-each-branch") {
        return returnFromEachBranch(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "extract-variable") {
        return extractVariable(
            workspace,
            {.file = file, .from = at, .to = to, .newName = textOption(options, "newName"), .experimental = true});
    }
    if (name == "extract-constant") {
        return extractConstant(
            workspace,
            {.file = file, .from = at, .to = to, .newName = textOption(options, "newName"), .experimental = true});
    }
    if (name == "replace-parameter-with-value") {
        return replaceParameterWithValue(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "inline-function") {
        return inlineFunction(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "replace-duplicate-method") {
        return replaceDuplicateMethod(
            workspace,
            {.file = file, .at = at, .keepFile = keep->file, .keepAt = keep->at.start, .experimental = experimental});
    }
    if (name == "unroll-loop") {
        return unrollLoop(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "remove-dead-assignment") {
        return removeDeadAssignment(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "inline-variable") {
        return inlineVariable(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    if (name == "change-comment") {
        return changeComment(
            workspace,
            {.file = file, .from = at, .to = to, .newText = textOption(options, "newText"), .experimental = true});
    }
    if (name == "remove-comment") {
        return removeComment(workspace, {.file = file, .from = at, .to = to, .experimental = experimental});
    }
    if (name == "remove-unused-include") {
        return removeUnusedInclude(workspace, {.file = file, .at = at, .experimental = experimental});
    }
    return introduceGuardClause(workspace, {.file = file, .at = at, .experimental = experimental});
}

// The root of a workspace that is not loaded, going by its path alone.
std::string rootWithoutLoading(llvm::StringRef workspacePath) {
    llvm::SmallString<256> root(workspacePath);
    llvm::sys::fs::make_absolute(root);
    llvm::sys::path::remove_dots(root, /*remove_dot_dot=*/true);
    if (llvm::sys::path::extension(root) == ".json") {
        llvm::sys::path::remove_filename(root);
    }
    llvm::sys::path::native(root);
    return std::string(root);
}

bool isInside(llvm::StringRef path, llvm::StringRef directory) {
    if (!path.consume_front(directory)) {
        return false;
    }
    return !path.empty() && (llvm::sys::path::is_separator(path.front()) ||
                             (!directory.empty() && llvm::sys::path::is_separator(directory.back())));
}

llvm::Error checkWritable(const Workspace &workspace, const EditedFile &file) {
    auto refuse = [&](const char *why) {
        return requestError(file.displayPath + " " + why + ", so nothing was changed.");
    };
    if (!workspace.contains(file.path)) {
        return refuse("is outside the workspace");
    }
    llvm::SmallString<256> realPath;
    llvm::SmallString<256> realRoot;
    if (llvm::sys::fs::real_path(file.path, realPath) || llvm::sys::fs::real_path(workspace.root(), realRoot)) {
        return refuse("can't be resolved");
    }
    if (!isInside(realPath, realRoot)) {
        return refuse("is a symbolic link, or is reached through one, to a file outside the workspace");
    }
    if (llvm::sys::fs::access(file.path, llvm::sys::fs::AccessMode::Write)) {
        return refuse("can't be written");
    }
    auto current = workspace.read(file.path);
    if (!current) {
        llvm::consumeError(current.takeError());
        return refuse("can't be read");
    }
    if (*current != file.before) {
        return refuse("changed while the tool ran");
    }
    return llvm::Error::success();
}

} // namespace

const std::vector<Refactoring> &allRefactorings() {
    static const std::vector<Refactoring> refactorings = makeRefactorings();
    return refactorings;
}

const Refactoring *findRefactoring(llvm::StringRef name) {
    for (const auto &refactoring : allRefactorings()) {
        if (refactoring.name == name) {
            return &refactoring;
        }
    }
    return nullptr;
}

bool takesCallerInfoOption(const Refactoring &refactoring) { return refactoring.name != "rename"; }

llvm::Expected<Outcome> runRequest(const Request &request) {
    const Refactoring *refactoring = findRefactoring(request.refactoring);
    if (!refactoring) {
        return requestError("Unknown refactoring " + request.refactoring);
    }
    if (request.options.getBoolean(ExperimentalOption) != true) {
        return Outcome{
            .result = RefactoringResult::refused(rootWithoutLoading(request.workspace), experimentalRefusal()),
            .workspace = std::nullopt,
        };
    }
    if (auto error = checkOptions(*refactoring, request.options)) {
        return std::move(*error);
    }
    auto workspace = Workspace::load(request.workspace);
    if (!workspace) {
        return workspace.takeError();
    }
    auto outcome = [&](RefactoringResult result) {
        return Outcome{.result = std::move(result), .workspace = std::move(*workspace)};
    };
    ResolvedLocation target;
    auto refusal = resolve(*workspace, request.location, refactoring->location, target);
    if (!refusal) {
        return refusal.takeError();
    }
    if (*refusal) {
        return outcome(RefactoringResult::refused(workspace->root(), **refusal));
    }
    std::optional<ResolvedLocation> keep;
    if (const auto *given = request.options.get("keep")) {
        auto location = parseLocation(*given, "keep");
        if (!location) {
            return location.takeError();
        }
        if (location->file.empty()) {
            location->file = request.location.file;
        }
        keep.emplace();
        auto keepRefusal = resolve(*workspace, *location, LocationKind::Cursor, *keep);
        if (!keepRefusal) {
            return keepRefusal.takeError();
        }
        if (*keepRefusal) {
            (*keepRefusal)->message = "keep: " + (*keepRefusal)->message;
            return outcome(RefactoringResult::refused(workspace->root(), **keepRefusal));
        }
    }
    auto refactor = [&](const Workspace &seen) {
        return dispatch(seen, refactoring->name, target, keep, request.options);
    };
    std::vector<FileOffset> requested;
    for (const auto *location : {&target, keep ? &*keep : nullptr}) {
        if (location) {
            requested.push_back(offsetOf(*workspace, *location));
        }
    }
    // These look at every translation unit themselves.
    bool runsOnce = llvm::is_contained({"rename", "change-comment", "remove-comment"}, refactoring->name);
    auto result = runsOnce ? runOnce(*workspace, refactor) : runInEveryContext(*workspace, requested, refactor);
    if (request.withCommitMessage && result.succeeded) {
        result.commit = commitMessageOf(*workspace,
                                        {
                                            .refactoring = *refactoring,
                                            .file = target.file,
                                            .at = target.at,
                                            .keep = keep ? std::optional(offsetOf(*workspace, *keep)) : std::nullopt,
                                            .options = request.options,
                                        },
                                        result);
    }
    workspace->forgetParses();
    return outcome(std::move(result));
}

llvm::Expected<std::vector<EditedFile>> editedFiles(const Workspace &workspace, const std::vector<TextEdit> &edits) {
    std::map<std::string, std::vector<TextEdit>> editsByFile;
    for (const auto &edit : edits) {
        editsByFile[edit.file].push_back(edit);
    }
    std::vector<EditedFile> files;
    for (const auto &[displayPath, fileEdits] : editsByFile) {
        auto path = workspace.absolutePath(displayPath);
        // The edits' offsets are into the text that was analyzed; `writeFiles` checks that the file still holds it.
        auto analyzed = workspace.analyzedText(path);
        auto before = analyzed ? llvm::Expected<std::string>(*analyzed) : workspace.read(path);
        if (!before) {
            return before.takeError();
        }
        EditMap map;
        for (const auto &edit : fileEdits) {
            map.add(path, Replacement{
                              .offset = edit.startOffset,
                              .length = edit.endOffset - edit.startOffset,
                              .newText = edit.newText,
                          });
        }
        auto after = map.apply(path, *before);
        files.push_back({.displayPath = displayPath, .path = path, .before = *before, .after = std::move(after)});
    }
    return files;
}

llvm::Error writeFiles(const Workspace &workspace, const std::vector<EditedFile> &files) {
    for (const auto &file : files) {
        if (auto error = checkWritable(workspace, file)) {
            return error;
        }
    }
    for (const auto &file : files) {
        std::error_code error;
        llvm::raw_fd_ostream out(file.path, error);
        if (error) {
            return requestError("Cannot write " + file.path + ": " + error.message());
        }
        out << file.after;
    }
    return llvm::Error::success();
}

} // namespace riktig
