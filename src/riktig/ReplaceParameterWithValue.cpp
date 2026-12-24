#include "ReplaceParameterWithValue.h"

#include "FunctionRefactoring.h"
#include "NameChecks.h"
#include "OutsideVisibility.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SharedRules.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/StmtCXX.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct LiteralValue {
    std::string text;
    std::string type;
    bool operator==(const LiteralValue &) const = default;
};

std::optional<LiteralValue> literalOf(const ASTContext &context, const Expr *argument, const std::string &text,
                                      const std::string &file) {
    const Expr *inner = withoutImplicit(argument);
    const Expr *core = inner;
    if (const auto *unary = dyn_cast<UnaryOperator>(inner);
        unary && (unary->getOpcode() == UO_Minus || unary->getOpcode() == UO_Plus)) {
        core = unary->getSubExpr()->IgnoreParenImpCasts();
        if (!isa<IntegerLiteral, FloatingLiteral>(core)) {
            return std::nullopt;
        }
    }
    if (!isa<IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, StringLiteral,
             CXXNullPtrLiteralExpr>(core)) {
        return std::nullopt;
    }
    auto range = fileRangeOf(context, inner->getSourceRange());
    if (!range || range->file != file) {
        return std::nullopt;
    }
    return LiteralValue{
        .text = text.substr(range->begin, range->end - range->begin),
        .type = inner->getType().getCanonicalType().getAsString(),
    };
}

// The span to delete to remove item `index` of a comma-separated list whose items occupy `ranges`.
OffsetRange removalSpan(const std::vector<OffsetRange> &ranges, unsigned index) {
    OffsetRange span = ranges[index];
    if (ranges.size() == 1) {
        return span;
    }
    if (index == 0) {
        span.end = ranges[1].begin;
    } else {
        span.begin = ranges[index - 1].end;
    }
    return span;
}

bool spanIsOnlyItemAndCommas(const std::string &text, const OffsetRange &span, const OffsetRange &item) {
    auto between = [&](unsigned begin, unsigned end) {
        auto slice = withCommentsBlanked(llvm::StringRef(text).slice(begin, end));
        return slice.find_first_not_of(", \t\r\n") == std::string::npos;
    };
    return between(span.begin, item.begin) && between(item.end, span.end);
}

} // namespace

RefactoringResult replaceParameterWithValue(const Workspace &workspace,
                                            const ReplaceParameterWithValueRequest &request) {
    if (!request.experimental) {
        return RefactoringResult::refused(workspace.root(), experimentalRefusal());
    }
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    LoadedWorkspace loaded;
    if (auto refusal = loadWorkspace(workspace, loaded)) {
        return refuse(*refusal);
    }
    auto file = workspace.absolutePath(request.file);
    auto textOrError = workspace.read(file);
    if (!textOrError) {
        llvm::consumeError(textOrError.takeError());
        return refuse(makeRefusal(codes::InvalidLocation, "Cannot read " + request.file + "."));
    }
    auto cursor = offsetOfPosition(*textOrError, request.at);
    std::optional<unsigned> tokenStart = cursor ? identifierStartAround(*textOrError, *cursor) : std::nullopt;
    if (!tokenStart) {
        return refuse(
            makeRefusal(codes::InvalidParameter, "There is no identifier at the cursor.",
                        FileRange{.file = workspace.displayPath(file), .start = request.at, .end = request.at}));
    }
    auto tokenRange = rangeOf(workspace, FileOffset{.file = file, .offset = *tokenStart});
    std::map<std::string, const ParmVarDecl *> parameters;
    for (const auto &unit : loaded.units) {
        if (auto named = unit.namedAtToken.find(FileOffset{.file = file, .offset = *tokenStart});
            named != unit.namedAtToken.end()) {
            for (const auto *declaration : named->second) {
                if (const auto *parameter = dyn_cast<ParmVarDecl>(declaration)) {
                    parameters.emplace(identityOf(parameter).describe(), parameter);
                }
            }
        }
    }
    if (parameters.size() != 1) {
        return refuse(makeRefusal(codes::InvalidParameter, "The cursor is not on a function parameter.", tokenRange,
                                  "Put the cursor on the parameter's name."));
    }
    const ParmVarDecl *parameter = parameters.begin()->second;
    const auto *function = dyn_cast_or_null<FunctionDecl>(parameter->getDeclContext());
    if (!function) {
        return refuse(makeRefusal(codes::InvalidParameter, "The parameter is not a function's parameter.", tokenRange));
    }
    const auto *canonical = cast<FunctionDecl>(function->getCanonicalDecl());
    if (auto refusal = checkSameInEveryUnit(workspace, loaded, canonical)) {
        return refuse(*refusal);
    }
    unsigned index = parameter->getFunctionScopeIndex();
    const std::string functionName = canonical->getNameAsString();
    const std::string parameterName = parameter->getNameAsString();
    auto problem = [&](const char *code, std::string message, const ASTContext *context = nullptr,
                       SourceLocation location = {}) {
        std::optional<FileRange> range = tokenRange;
        if (context && location.isValid()) {
            if (auto offset = fileOffsetOfLocation(*context, location)) {
                range = rangeOf(workspace, *offset);
            }
        }
        return refuse(makeRefusal(code, std::move(message), range));
    };
    if (!request.naive &&
        (canonical->isOverloadedOperator() || isa<CXXConstructorDecl>(canonical) || isa<CXXDestructorDecl>(canonical) ||
         isa<CXXConversionDecl>(canonical) || !canonical->getDeclName().isIdentifier())) {
        return problem(codes::UnsupportedMethod,
                       "`" + functionName + "` is a constructor, destructor, conversion function or operator.");
    }
    auto declarations = declarationsOf(loaded, canonical);
    const FunctionDecl *definition = nullptr;
    for (const auto *declaration : declarations) {
        if (const auto *candidate = dyn_cast<FunctionDecl>(declaration);
            candidate && candidate->doesThisDeclarationHaveABody()) {
            definition = candidate;
        }
    }
    auto references = findReferences(workspace, loaded, canonical);

    if (!request.naive) {
        auto &context = canonical->getASTContext();
        auto identity = identityOf(canonical);
        if (identity.location.file.empty() || !workspace.contains(identity.location.file) || !definition) {
            return problem(codes::DeclaredOutsideWorkspace, "`" + functionName + "` is not defined in the workspace.");
        }
        if (identity.tag.find('@') != std::string::npos) {
            return problem(codes::MacroInvolved, "`" + functionName + "` is declared by a macro.");
        }
        if (canonical->isMain() || canonical->isExternC() || canonical->isVariadic() || canonical->isDeleted() ||
            canonical->isDefaulted() || canonical->isOverloadedOperator() || isa<CXXConstructorDecl>(canonical) ||
            isa<CXXDestructorDecl>(canonical) || isa<CXXConversionDecl>(canonical)) {
            return problem(codes::UnsupportedMethod, "`" + functionName +
                                                         "` is main, has C linkage, is variadic, deleted, defaulted, a "
                                                         "constructor, destructor or operator.");
        }
        if (const auto *method = dyn_cast<CXXMethodDecl>(canonical)) {
            if (method->isVirtual() || method->size_overridden_methods() > 0) {
                return problem(codes::VirtualDispatch, "`" + functionName + "` is virtual or overrides another.");
            }
            if (method->getParent()->isDependentContext() ||
                isa<ClassTemplateSpecializationDecl>(method->getParent())) {
                return problem(codes::TemplateInvolved, "`" + functionName + "` is a member of a template.");
            }
        }
        if (canonical->getTemplatedKind() != FunctionDecl::TK_NonTemplate) {
            return problem(codes::TemplateInvolved, "`" + functionName + "` is a template.");
        }
        auto type = parameter->getType();
        if (type->isReferenceType() || !type->isScalarType() || type->isMemberPointerType() ||
            type.isVolatileQualified() || parameter->isParameterPack()) {
            return problem(codes::UnsupportedParameter,
                           "`" + parameterName +
                               "` must be a plain value parameter of a number, character, boolean, "
                               "enumeration or pointer type.");
        }
        if (parameterName.empty()) {
            return problem(codes::UnsupportedParameter, "The parameter has no name.");
        }
        if (!definition->getBody() || !isa<CompoundStmt>(definition->getBody())) {
            return problem(codes::UnsupportedMethod, "The function body is a function-try-block or a coroutine.");
        }
        for (const auto *declaration : declarations) {
            const auto *each = cast<FunctionDecl>(declaration);
            if (each->getFriendObjectKind() != Decl::FOK_None) {
                return problem(codes::UnsupportedMethod, "A friend declaration names `" + functionName + "`.");
            }
            if (each->getParamDecl(index)->hasDefaultArg()) {
                return problem(codes::UnsupportedDefault, "The parameter has a default argument.",
                               &each->getASTContext(), each->getParamDecl(index)->getLocation());
            }
        }
        // The parameter's name may be used only in the body, and the new signature must not collide.
        for (const auto *declaration : declarations) {
            const auto *each = cast<FunctionDecl>(declaration);
            auto range = fileRangeOf(each->getASTContext(), each->getSourceRange());
            if (!range) {
                return problem(codes::MacroInvolved,
                               "A declaration of `" + functionName + "` is written with a macro.");
            }
            auto declarationText = workspace.read(range->file);
            if (!declarationText) {
                llvm::consumeError(declarationText.takeError());
                continue;
            }
            unsigned headerEnd = range->end;
            if (each->doesThisDeclarationHaveABody()) {
                if (auto body = fileRangeOf(each->getASTContext(), each->getBody()->getSourceRange())) {
                    headerEnd = body->begin;
                }
            }
            auto parameterAt = fileOffsetOfLocation(each->getASTContext(), each->getParamDecl(index)->getLocation());
            std::string header = declarationText->substr(range->begin, headerEnd - range->begin);
            bool collides = false;
            forEachRawIdentifier(header, [&](const RawIdentifier &identifier) {
                if (identifier.text == parameterName &&
                    !(parameterAt && range->begin + identifier.offset == parameterAt->offset)) {
                    collides = true;
                }
            });
            if (collides) {
                return problem(codes::UnsupportedContext,
                               "The parameter's name is used in the function's declaration outside the parameter "
                               "itself (a trailing return type, noexcept specification or another parameter).",
                               &each->getASTContext(), each->getLocation());
            }
        }
        for (const auto *other : canonical->getDeclContext()->getRedeclContext()->lookup(canonical->getDeclName())) {
            const auto *otherFunction = dyn_cast<FunctionDecl>(other);
            if (!otherFunction || otherFunction->getCanonicalDecl() == canonical ||
                otherFunction->getNumParams() != canonical->getNumParams() - 1) {
                continue;
            }
            bool same = true;
            unsigned next = 0;
            for (unsigned each = 0; each < canonical->getNumParams(); ++each) {
                if (each == index) {
                    continue;
                }
                same = same && clang::ASTContext::hasSameType(canonical->getParamDecl(each)->getType(),
                                                              otherFunction->getParamDecl(next)->getType());
                ++next;
            }
            if (same) {
                return problem(codes::NameCollision, "Removing the parameter would give `" + functionName +
                                                         "` the signature of another overload.");
            }
        }
        if (auto refusal = checkEveryMentionIsUnderstood(workspace, loaded.units, {functionName}, {})) {
            return refuse(*refusal);
        }
        if (auto refusal = checkNoLinkerTextNames(workspace, loaded.units, {functionName})) {
            return refuse(*refusal);
        }
        if (auto refusal =
                checkFunctionCanChange(workspace, loaded.units, {declarations.begin(), declarations.end()})) {
            return refuse(*refusal);
        }
        if (references.empty()) {
            return problem(codes::NoCalls, "Nothing calls `" + functionName + "`, so there is no value to substitute.");
        }
    }

    // Every call must pass the same literal.
    std::optional<LiteralValue> value;
    EditMap edits;
    std::vector<std::pair<std::string, OffsetRange>> removed;
    auto removeItem = [&](const std::string &itemFile, const std::vector<OffsetRange> &ranges,
                          unsigned item) -> std::optional<RefusalReason> {
        auto itemText = workspace.read(itemFile);
        if (!itemText) {
            llvm::consumeError(itemText.takeError());
            return makeRefusal(codes::InvalidLocation, "Cannot read " + itemFile + ".");
        }
        auto span = removalSpan(ranges, item);
        if (!spanIsOnlyItemAndCommas(*itemText, span, ranges[item])) {
            return makeRefusal(codes::UnsupportedContext,
                               "A preprocessor line sits next to the removed parameter or argument.",
                               rangeOf(workspace, FileOffset{.file = itemFile, .offset = ranges[item].begin}));
        }
        edits.add(itemFile, Replacement{.offset = span.begin, .length = span.end - span.begin, .newText = ""});
        removed.emplace_back(itemFile, span);
        return std::nullopt;
    };
    for (const auto &reference : references) {
        auto &referenceContext = *reference.context;
        auto at = reference.expression->getExprLoc();
        if (!request.naive) {
            if (!reference.inWorkspace) {
                return problem(codes::ReferenceOutsideWorkspace,
                               "Code outside the workspace refers to `" + functionName + "`.");
            }
            if (reference.inMacro) {
                return problem(codes::MacroInvolved, "A macro refers to `" + functionName + "`.", &referenceContext,
                               at);
            }
            if (reference.inTemplateInstantiation) {
                return problem(codes::TemplateInvolved, "A template refers to `" + functionName + "`.",
                               &referenceContext, at);
            }
            if (!reference.call) {
                return problem(
                    codes::MemberFunctionPointer,
                    "`" + functionName +
                        "` is used other than by calling it, so a call through that use could not be updated.",
                    &referenceContext, at);
            }
        }
        if (!reference.call) {
            continue;
        }
        auto arguments = writtenArguments(reference.call);
        if (arguments.size() <= index) {
            return problem(codes::UnsupportedContext, "A call does not pass the parameter.", &referenceContext, at);
        }
        std::vector<OffsetRange> ranges;
        std::string callFile;
        for (const auto *argument : arguments) {
            auto range = fileRangeOf(referenceContext, argument->getSourceRange());
            if (!range || (!callFile.empty() && range->file != callFile)) {
                return problem(codes::MacroInvolved, "A call's arguments are written with a macro.", &referenceContext,
                               at);
            }
            callFile = range->file;
            ranges.push_back(*range);
        }
        auto callText = workspace.read(callFile);
        if (!callText) {
            llvm::consumeError(callText.takeError());
            return problem(codes::InvalidLocation, "Cannot read " + callFile + ".");
        }
        auto literal = literalOf(referenceContext, arguments[index], *callText, callFile);
        if (!literal && !request.naive) {
            return problem(codes::NotALiteral, "A call passes something other than a literal.", &referenceContext,
                           arguments[index]->getBeginLoc());
        }
        if (!literal) {
            const auto &range = ranges[index];
            literal = LiteralValue{.text = callText->substr(range.begin, range.end - range.begin), .type = ""};
        }
        if (!value) {
            value = literal;
        } else if (!request.naive && !(*value == *literal)) {
            return problem(codes::DifferentValues, "The calls do not all pass the same literal.", &referenceContext,
                           arguments[index]->getBeginLoc());
        }
        if (auto refusal = removeItem(callFile, ranges, index)) {
            return refuse(*refusal);
        }
    }
    if (!value) {
        return problem(codes::NoCalls, "Nothing calls `" + functionName + "`.");
    }

    // The declarations lose the parameter, and the definition declares it as its first local.
    unsigned insertionOffset = 0;
    std::string insertionFile;
    std::string insertedText;
    unsigned nameInInserted = 0;
    for (const auto *declaration : declarations) {
        const auto *each = cast<FunctionDecl>(declaration);
        auto &eachContext = each->getASTContext();
        std::vector<OffsetRange> ranges;
        std::string declarationFile;
        for (unsigned position = 0; position < each->getNumParams(); ++position) {
            auto range = fileRangeOf(eachContext, each->getParamDecl(position)->getSourceRange());
            if (!range || (!declarationFile.empty() && range->file != declarationFile)) {
                return problem(codes::MacroInvolved, "A parameter of `" + functionName + "` is written with a macro.");
            }
            declarationFile = range->file;
            ranges.push_back(*range);
        }
        if (auto refusal = removeItem(declarationFile, ranges, index)) {
            return refuse(*refusal);
        }
        if (each == definition) {
            auto declarationText = workspace.read(declarationFile);
            if (!declarationText) {
                llvm::consumeError(declarationText.takeError());
                return problem(codes::InvalidLocation, "Cannot read " + declarationFile + ".");
            }
            auto nameAt = fileOffsetOfLocation(eachContext, each->getParamDecl(index)->getLocation());
            if (!nameAt || nameAt->offset + parameterName.size() != ranges[index].end) {
                return problem(codes::UnsupportedParameter,
                               "The parameter's declarator is too complex to move into the body.");
            }
            std::string declarator =
                declarationText->substr(ranges[index].begin, ranges[index].end - ranges[index].begin);
            auto body = fileRangeOf(eachContext, each->getBody()->getSourceRange());
            if (!body || body->file != declarationFile) {
                return problem(codes::MacroInvolved, "The body is written with a macro.");
            }
            insertionFile = declarationFile;
            insertionOffset = body->begin + 1;
            std::string newline = declarationText->find("\r\n") != std::string::npos ? "\r\n" : "\n";
            std::string declarationLine = declarator + " = " + value->text + ";";
            std::string indentation;
            if (restOfLineIsBlank(*declarationText, insertionOffset)) {
                // Use the indentation of the first statement, or one level in from the function.
                auto firstStatement = declarationText->find_first_not_of(" \t\r\n", insertionOffset);
                unsigned lineOfFirst = firstStatement == std::string::npos ? insertionOffset : firstStatement;
                if (lineOfFirst < body->end - 1 && indentationIfFirstOnLine(*declarationText, lineOfFirst)) {
                    indentation = *indentationIfFirstOnLine(*declarationText, lineOfFirst);
                } else {
                    auto functionIndent = indentationIfFirstOnLine(*declarationText, body->begin).value_or("");
                    indentation = functionIndent + indentationUnit(functionIndent);
                }
                insertedText = newline + indentation + declarationLine;
                nameInInserted = newline.size() + indentation.size() + (nameAt->offset - ranges[index].begin);
            } else {
                insertedText = " " + declarationLine;
                nameInInserted = 1 + (nameAt->offset - ranges[index].begin);
            }
            edits.add(insertionFile, Replacement{.offset = insertionOffset, .length = 0, .newText = insertedText});
        }
    }

    if (auto refusal = verifyCompiles(workspace, edits, "replacing the parameter with a value")) {
        return refuse(*refusal);
    }
    {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        unsigned insertedStart = edits.mapOffset(insertionFile, insertionOffset) - insertedText.size();
        auto parameterIdentity = identityOf(parameter);
        BindingExpectations expectations;
        expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &identity) {
            for (const auto &[removedFile, span] : removed) {
                if (key.location.file == removedFile && span.begin <= key.location.offset &&
                    key.location.offset < span.end) {
                    return true;
                }
            }
            return false;
        };
        expectations.substitute = [&](const BindingKey &key,
                                      const DeclIdentity &identity) -> std::optional<DeclIdentity> {
            if (identity == parameterIdentity) {
                return DeclIdentity{
                    .location = FileOffset{.file = insertionFile, .offset = insertedStart + nameInInserted},
                    .tag = "Var",
                };
            }
            return std::nullopt;
        };
        expectations.isNew = [&](const BindingKey &key) {
            return key.location.file == insertionFile && insertedStart <= key.location.offset &&
                   key.location.offset < insertedStart + insertedText.size();
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After removing the parameter, a reference would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    std::vector<const NamedDecl *> changed(declarations.begin(), declarations.end());
    auto result = successWith(workspace, edits);
    llvm::append_range(result.warnings, warningsForOutsideUsers(workspace, loaded.units, changed,
                                                                "would still pass the arguments that it took before"));
    return result;
}

} // namespace riktig
