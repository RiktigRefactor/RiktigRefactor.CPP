#include "McpServer.h"

#include "Explanations.h"
#include "Refactorings.h"
#include "ReportIssue.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/Support/CrashRecoveryContext.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/Program.h"
#include "llvm/Support/raw_ostream.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <iostream>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace riktig {

namespace {

using llvm::json::Array;
using llvm::json::Object;
using llvm::json::Value;

constexpr const char *CurrentVersion = "2026-07-28";
constexpr const char *HandshakeVersion = "2025-11-25";

constexpr int ParseError = -32700;
constexpr int InvalidRequest = -32600;
constexpr int MethodNotFound = -32601;
constexpr int InvalidParameters = -32602;
constexpr int UnsupportedProtocolVersion = -32022;

constexpr const char *VersionKey = "io.modelcontextprotocol/protocolVersion";
constexpr const char *CapabilitiesKey = "io.modelcontextprotocol/clientCapabilities";
constexpr const char *ServerInfoKey = "io.modelcontextprotocol/serverInfo";

// Parsing and checking recurse deeply, so a call runs on a thread with a large stack.
constexpr unsigned CallStackSize = 64 << 20;

// The words of the specification's ai-agent-support.md, and a note on the regular expressions.
const std::string LocationWarning =
    "It is important to specify accurately the thing to be refactored: serious mistakes have been made by getting "
    "this wrong. A wrong location can still succeed, preserving behavior while changing the wrong code. Line and "
    "column numbers are easy to get wrong. In `selectionPattern`, give a regex for the code you intend to change: the "
    "whole identifier or keyword for a cursor, or the whole selection for a range. Write it from what you mean to "
    "change, not by reading back what is at your line and column, or it checks nothing. To say which occurrence you "
    "mean, include the surrounding code and put a group around the target, as in `var (count) = 0;`. Prefer to leave "
    "out the line and column: with a group around the target, the tool finds it, and refuses unless the regex matches "
    "exactly one place in the file. If you do give the line and column, they point at the target, not at the "
    "surrounding code. Use only one capturing group; write any others as `(?:…)`. Escape regex characters such as "
    "`(`, `.` and `[`. If the call is refused for a mismatch, correct the line and column or leave them out; do not "
    "loosen the regex to something like `.*`. "
    "Here `.` also matches line breaks, `^` and `$` match at each line, `\\A` and `\\z` at the ends of the file, and "
    "there are no lookarounds, backreferences or named groups.";

const std::string Instructions =
    "riktig-cpp refactors C++ code without changing its behavior, or refuses. Prefer it over editing by hand for "
    "every change that one of its tools covers. Refactor for a reason, in small steps, and commit a refactoring apart "
    "from behavior changes.\n\n"
    "Every refactoring here is experimental: it might change behavior in cases that nobody has found yet. So each call "
    "needs options.experimental: true; tell the user that you opt in, review the edits, and run the tests.\n\n"
    "`workspace` is the absolute path of compile_commands.json or of its directory. Point at the code with "
    "location.selectionPattern. " +
    LocationWarning +
    "\n\n"
    "The default is a preview, which writes nothing; `apply: true` writes the files. Read the warnings and tell the "
    "user: visible-outside-workspace means that code elsewhere may need the same change. When a call is refused, do "
    "what its suggestion says, or ask explain_refusal. Do not make the same change by hand without telling the user "
    "that nothing has checked it.";

// The strings of a schema are `std::string`, which a JSON value copies; of a `StringRef` it keeps only the reference.
Object typed(std::string type, std::string description) {
    return Object{{.K = "type", .V = std::move(type)}, {.K = "description", .V = std::move(description)}};
}

Object objectSchema(Object properties, Array required) {
    Object schema{{.K = "type", .V = "object"}, {.K = "properties", .V = std::move(properties)}};
    if (!required.empty()) {
        schema["required"] = std::move(required);
    }
    schema["additionalProperties"] = false;
    return schema;
}

Object positionSchema(std::string description) {
    Object schema = objectSchema(
        Object{
            {.K = "line", .V = typed("integer", "1-based line.")},
            {.K = "column", .V = typed("integer", "1-based column.")},
        },
        Array{"line", "column"});
    schema["description"] = std::move(description);
    return schema;
}

Object locationSchema(std::string description, Array required) {
    Object schema = objectSchema(
        Object{
            {.K = "file", .V = typed("string", "The file, relative to the workspaceRoot of results, or absolute.")},
            {.K = "selectionPattern", .V = typed("string", LocationWarning)},
            {.K = "start", .V = positionSchema("The 1-based start; columns count Unicode scalar values. Optional.")},
            {.K = "end", .V = positionSchema("Just after the end of a range. Leave it out for a cursor.")},
        },
        std::move(required));
    schema["description"] = std::move(description);
    return schema;
}

std::string toolName(const Refactoring &refactoring) {
    std::string name = refactoring.name;
    std::ranges::replace(name, '-', '_');
    return name;
}

std::string describeLocationKind(const Refactoring &refactoring) {
    return (refactoring.location == LocationKind::Cursor ? "A cursor: " : "A range: ") + refactoring.covers;
}

std::string toolDescription(const Refactoring &refactoring) {
    std::string refusals;
    for (const auto &code : refactoring.commonRefusals) {
        refusals += (refusals.empty() ? "" : ", ") + code;
    }
    return "Experimental, needs options.experimental: true. " + refactoring.summary + "\nUse it when " +
           refactoring.useWhen + "\nLocation: " + describeLocationKind(refactoring) +
           "\nPreconditions: " + refactoring.preconditions + "\nCommon refusals: " + refusals + ".";
}

Object inputSchema(const Refactoring &refactoring) {
    Object options{
        {.K = "experimental", .V = typed("boolean", "Must be true: the refactoring is experimental.")},
    };
    Array requiredOptions;
    if (takesCallerInfoOption(refactoring)) {
        options["allowCallerInfoChanges"] =
            typed("boolean", "Accepted, but this tool still refuses a change that would alter caller information.");
    }
    for (const auto &option : refactoring.options) {
        if (option.type == OptionType::Location) {
            options[option.name] = locationSchema(option.description, Array{"selectionPattern"});
        } else if (option.type == OptionType::Names) {
            Object names = typed("array", option.description);
            names["items"] = typed("string", "A name.");
            options[option.name] = std::move(names);
        } else {
            options[option.name] = typed("string", option.description);
        }
        if (option.required) {
            requiredOptions.push_back(option.name);
        }
    }
    Array required{"workspace", "location"};
    if (!requiredOptions.empty()) {
        required.push_back("options");
    }
    return objectSchema(
        Object{
            {
                .K = "workspace",
                .V = typed("string", "The absolute path of compile_commands.json, or of the directory holding it."),
            },
            {
                .K = "location",
                .V = locationSchema(describeLocationKind(refactoring), Array{"file", "selectionPattern"}),
            },
            {.K = "options", .V = objectSchema(std::move(options), std::move(requiredOptions))},
            {.K = "apply", .V = typed("boolean", "Write the edits to the files. The default, false, only previews.")},
        },
        std::move(required));
}

Object explainRefusalSchema() {
    return objectSchema(Object{{.K = "code", .V = typed("string", "The code of a refusal or of a warning.")}},
                        Array{"code"});
}

Object tool(std::string name, std::string description, Object schema) {
    return Object{
        {.K = "name", .V = std::move(name)},
        {.K = "description", .V = std::move(description)},
        {.K = "inputSchema", .V = std::move(schema)},
    };
}

Array toolList() {
    Array tools;
    for (const auto &refactoring : allRefactorings()) {
        tools.push_back(tool(toolName(refactoring), toolDescription(refactoring), inputSchema(refactoring)));
    }
    tools.push_back(tool("explain_refusal",
                         "Longer guidance on a refusal or warning code: what the tool found, and what to do next.",
                         explainRefusalSchema()));
    tools.push_back(tool("list_refactorings",
                         "Lists the refactorings of this server, with what each does, the kind of location it takes, "
                         "and whether it is experimental.",
                         objectSchema(Object{}, Array{})));
    return tools;
}

// Why the value does not fit the schema, for the kinds of schema written here.
std::optional<std::string> schemaProblem(const Value &value, const Object &schema, const std::string &path) {
    llvm::StringRef type = *schema.getString("type");
    bool fits = type == "object"    ? value.getAsObject() != nullptr
                : type == "array"   ? value.getAsArray() != nullptr
                : type == "string"  ? value.getAsString().has_value()
                : type == "boolean" ? value.getAsBoolean().has_value()
                                    : value.getAsInteger().has_value();
    if (!fits) {
        return path + " must be of type " + type.str();
    }
    if (const auto *array = value.getAsArray()) {
        for (size_t index = 0; index < array->size(); ++index) {
            if (auto problem = schemaProblem((*array)[index], *schema.getObject("items"),
                                             path + "[" + std::to_string(index) + "]")) {
                return problem;
            }
        }
    }
    if (const auto *object = value.getAsObject()) {
        if (const auto *required = schema.getArray("required")) {
            for (const auto &name : *required) {
                if (!object->get(*name.getAsString())) {
                    return path + " lacks the required property " + name.getAsString()->str();
                }
            }
        }
        for (const auto &[key, member] : *object) {
            const auto *property = schema.getObject("properties")->getObject(key);
            if (!property) {
                return path + " has no property " + llvm::StringRef(key).str();
            }
            if (auto problem = schemaProblem(member, *property, path + "." + llvm::StringRef(key).str())) {
                return problem;
            }
        }
    }
    return std::nullopt;
}

Array textContent(const std::string &text) {
    return Array{Object{{.K = "type", .V = "text"}, {.K = "text", .V = llvm::json::fixUTF8(text)}}};
}

Object structured(Value content, bool isError) {
    std::string text = llvm::formatv("{0}", content).str();
    return Object{
        {.K = "content", .V = textContent(text)},
        {.K = "structuredContent", .V = std::move(content)},
        {.K = "isError", .V = isError},
    };
}

Object failure(const std::string &message) {
    return Object{{.K = "content", .V = textContent(message)}, {.K = "isError", .V = true}};
}

RequestedLocation requestedLocation(const Object &location) {
    auto position = [&](llvm::StringRef name) -> std::optional<Position> {
        const auto *given = location.getObject(name);
        if (!given) {
            return std::nullopt;
        }
        auto clamped = [&](llvm::StringRef part) {
            // A number that no file has is as wrong as the largest.
            return static_cast<unsigned>(std::clamp<int64_t>(*given->getInteger(part), 0, UINT32_MAX));
        };
        return Position{.line = clamped("line"), .column = clamped("column")};
    };
    return RequestedLocation{
        .file = location.getString("file").value_or("").str(),
        .start = position("start"),
        .end = position("end"),
        .selectionPattern = location.getString("selectionPattern").value_or("").str(),
    };
}

Object refactor(const Refactoring &refactoring, const Object &arguments) {
    Request request{
        .refactoring = refactoring.name,
        .workspace = arguments.getString("workspace")->str(),
        .location = requestedLocation(*arguments.getObject("location")),
        .options = arguments.getObject("options") ? *arguments.getObject("options") : Object{},
        .withCommitMessage = true,
    };
    auto outcome = runRequest(request);
    if (!outcome) {
        return failure(llvm::toString(outcome.takeError()));
    }
    if (arguments.getBoolean("apply") == true && outcome->result.succeeded) {
        auto files = editedFiles(*outcome->workspace, outcome->result.edits);
        if (!files) {
            return failure(llvm::toString(files.takeError()));
        }
        if (auto error = writeFiles(*outcome->workspace, *files)) {
            return failure(llvm::toString(std::move(error)));
        }
    }
    return structured(toJson(outcome->result), !outcome->result.succeeded);
}

Object refactoringList() {
    Array refactorings;
    for (const auto &refactoring : allRefactorings()) {
        refactorings.push_back(Object{
            {.K = "name", .V = toolName(refactoring)},
            {.K = "summary", .V = refactoring.summary},
            {.K = "location", .V = refactoring.location == LocationKind::Cursor ? "cursor" : "range"},
            {.K = "experimental", .V = true},
        });
    }
    return Object{{.K = "refactorings", .V = std::move(refactorings)}};
}

// The result of `tools/call`, or nothing for a tool that there is not.
std::optional<Object> callTool(llvm::StringRef name, const Value &arguments) {
    const Refactoring *refactoring = nullptr;
    for (const auto &known : allRefactorings()) {
        if (toolName(known) == name) {
            refactoring = &known;
        }
    }
    bool isRefactoring = refactoring != nullptr;
    if (!isRefactoring && name != "explain_refusal" && name != "list_refactorings") {
        return std::nullopt;
    }
    Object schema = isRefactoring               ? inputSchema(*refactoring)
                    : name == "explain_refusal" ? explainRefusalSchema()
                                                : objectSchema(Object{}, Array{});
    if (auto problem = schemaProblem(arguments, schema, "arguments")) {
        return failure(*problem);
    }
    const Object &given = *arguments.getAsObject();
    if (isRefactoring) {
        return refactor(*refactoring, given);
    }
    if (name == "list_refactorings") {
        return structured(refactoringList(), false);
    }
    llvm::StringRef code = *given.getString("code");
    auto explanation = explainCode(code);
    return explanation ? structured(explanation->toJson(), false) : failure(unknownCodeMessage(code));
}

struct ProtocolError {
    int code;
    std::string message;
    std::optional<Value> data = std::nullopt;
};

// The JSON parser recurses, so a message nested deeper than any request needs could overflow the stack.
bool isNestedTooDeeply(llvm::StringRef json) {
    constexpr int DeepestNesting = 100;
    int depth = 0;
    bool inString = false;
    for (size_t index = 0; index < json.size(); ++index) {
        char character = json[index];
        if (inString) {
            if (character == '\\') {
                ++index;
            } else if (character == '"') {
                inString = false;
            }
        } else if (character == '"') {
            inString = true;
        } else if (character == '[' || character == '{') {
            if (++depth > DeepestNesting) {
                return true;
            }
        } else if (character == ']' || character == '}') {
            --depth;
        }
    }
    return false;
}

class Server {
  public:
    explicit Server(std::string toolVersion) : toolVersion_(std::move(toolVersion)) {}

    // The response to one line, or nothing when the line needs none.
    std::optional<Value> answer(llvm::StringRef line) {
        if (isNestedTooDeeply(line)) {
            return error(nullptr, {.code = InvalidRequest, .message = "The message is nested too deeply"});
        }
        auto message = llvm::json::parse(line);
        if (!message) {
            return error(nullptr, {.code = ParseError, .message = llvm::toString(message.takeError())});
        }
        const Object *request = message->getAsObject();
        if (!request) {
            return error(nullptr, {.code = InvalidRequest, .message = "A message is one JSON object"});
        }
        auto method = request->getString("method");
        if (!method) {
            // The server asks the client nothing, so a response has nothing to answer.
            if (request->get("result") || request->get("error")) {
                return std::nullopt;
            }
            return error(nullptr, {.code = InvalidRequest, .message = "A request has a method"});
        }
        const Value *id = request->get("id");
        if (!id) {
            return std::nullopt;
        }
        if (!id->getAsString() && !id->getAsNumber()) {
            return error(nullptr, {.code = InvalidRequest, .message = "An id is a string or a number"});
        }
        if (request->getString("jsonrpc") != "2.0") {
            return error(*id, {.code = InvalidRequest, .message = "The jsonrpc member must be \"2.0\""});
        }
        const Value *params = request->get("params");
        if (params && !params->getAsObject()) {
            return error(*id, {.code = InvalidParameters, .message = "params must be an object"});
        }
        Object empty;
        Object response{{.K = "jsonrpc", .V = "2.0"}, {.K = "id", .V = *id}};
        Object result;
        if (auto failed = handle(*method, params ? *params->getAsObject() : empty, result)) {
            return error(*id, std::move(*failed));
        }
        response["result"] = std::move(result);
        return Value(std::move(response));
    }

  private:
    static Value error(Value id, ProtocolError failed) {
        Object described{{.K = "code", .V = failed.code}, {.K = "message", .V = llvm::json::fixUTF8(failed.message)}};
        if (failed.data) {
            described["data"] = std::move(*failed.data);
        }
        return Object{
            {.K = "jsonrpc", .V = "2.0"},
            {.K = "id", .V = std::move(id)},
            {.K = "error", .V = std::move(described)},
        };
    }

    [[nodiscard]] Object serverInfo() const {
        return Object{{.K = "name", .V = ToolName}, {.K = "version", .V = toolVersion_}};
    }

    static Object capabilities() { return Object{{.K = "tools", .V = Object{}}}; }

    std::optional<ProtocolError> handle(llvm::StringRef method, const Object &params, Object &result) {
        const Object *meta = params.getObject("_meta");
        const Value *requested = meta ? meta->get(VersionKey) : nullptr;
        // Clients of the current version say it in every request.
        if (requested || method == "server/discover") {
            return handleCurrent(method, params, meta, requested, result);
        }
        if (method == "initialize") {
            initialized_ = true;
            result = Object{
                {.K = "protocolVersion", .V = HandshakeVersion},
                {.K = "capabilities", .V = capabilities()},
                {.K = "serverInfo", .V = serverInfo()},
                {.K = "instructions", .V = Instructions},
            };
            return std::nullopt;
        }
        if (method == "ping") {
            return std::nullopt;
        }
        if (!initialized_) {
            return ProtocolError{
                .code = InvalidParameters,
                .message = std::string("Missing _meta ") + VersionKey + ", and no initialize request came first",
            };
        }
        return handleMethod(method, params, result);
    }

    std::optional<ProtocolError> handleCurrent(llvm::StringRef method, const Object &params, const Object *meta,
                                               const Value *requested, Object &result) {
        if (!requested || !requested->getAsString()) {
            return ProtocolError{.code = InvalidParameters, .message = std::string("Missing _meta ") + VersionKey};
        }
        if (*requested->getAsString() != CurrentVersion) {
            return ProtocolError{
                .code = UnsupportedProtocolVersion,
                .message = "Unsupported protocol version",
                .data = Object{{.K = "supported", .V = Array{CurrentVersion}}, {.K = "requested", .V = *requested}},
            };
        }
        if (!meta->getObject(CapabilitiesKey)) {
            return ProtocolError{.code = InvalidParameters, .message = std::string("Missing _meta ") + CapabilitiesKey};
        }
        if (method == "server/discover") {
            result = Object{
                {.K = "supportedVersions", .V = Array{CurrentVersion}},
                {.K = "capabilities", .V = capabilities()},
                {.K = "instructions", .V = Instructions},
            };
        } else if (auto failed = handleMethod(method, params, result)) {
            return failed;
        }
        result["resultType"] = "complete";
        if (method == "server/discover" || method == "tools/list") {
            // The answer is the same for everyone, and changes only with the version of the tool.
            result["ttlMs"] = 3600000;
            result["cacheScope"] = "public";
        }
        result["_meta"] = Object{{.K = ServerInfoKey, .V = serverInfo()}};
        return std::nullopt;
    }

    std::optional<ProtocolError> handleMethod(llvm::StringRef method, const Object &params, Object &result) {
        if (method == "tools/list") {
            result = Object{{.K = "tools", .V = toolList()}};
            return std::nullopt;
        }
        if (method != "tools/call") {
            return ProtocolError{.code = MethodNotFound, .message = "Unknown method: " + method.str()};
        }
        auto name = params.getString("name");
        if (!name) {
            return ProtocolError{.code = InvalidParameters, .message = "tools/call needs the name of a tool"};
        }
        const Value *given = params.get("arguments");
        Value arguments = given ? *given : Value(Object{});
        std::optional<Object> called;
        std::string exception;
        // A crash, such as a failed assertion in clang, fails the call and not the server.
        llvm::CrashRecoveryContext recovery;
        bool survived = recovery.RunSafelyOnThread(
            [&] {
                try {
                    called = callTool(*name, arguments);
                } catch (const std::exception &thrown) {
                    exception = thrown.what();
                    called = failure("Unexpected error: " + exception + "\n" + crashMessage(toolVersion_));
                }
            },
            CallStackSize);
        if (!survived) {
            called = failure("Unexpected crash\n" + crashMessage(toolVersion_));
        }
        if (!called) {
            return ProtocolError{.code = InvalidParameters, .message = "Unknown tool: " + name->str()};
        }
        result = std::move(*called);
        return std::nullopt;
    }

    std::string toolVersion_;
    bool initialized_ = false;
};

// A descriptor for the protocol alone; whatever else writes to stdout from then on goes to stderr.
int takeOverStandardOutput() {
    std::fflush(stdout);
#ifdef _WIN32
    int protocol = _dup(1);
    _dup2(2, 1);
#else
    int protocol = dup(1);
    dup2(2, 1);
#endif
    return protocol;
}

} // namespace

void serveMcp(const std::string &toolVersion) {
    llvm::sys::ChangeStdinToBinary();
    int protocol = takeOverStandardOutput();
#ifdef _WIN32
    _setmode(protocol, 0x8000 /* binary */);
#endif
    llvm::raw_fd_ostream out(protocol, /*shouldClose=*/true);
    llvm::CrashRecoveryContext::Enable();
    Server server(toolVersion);
    std::string line;
    while (!out.has_error() && std::getline(std::cin, line)) {
        if (llvm::StringRef(line).trim().empty()) {
            continue;
        }
        if (auto response = server.answer(line)) {
            out << llvm::formatv("{0}", *response) << "\n";
            out.flush();
        }
    }
    // A closed pipe ends the server quietly.
    out.clear_error();
}

} // namespace riktig
