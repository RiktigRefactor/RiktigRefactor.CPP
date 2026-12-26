#include "InlineFunction.h"

#include "FunctionRefactoring.h"
#include "Independence.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SharedRules.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct CallFinder : RecursiveASTVisitor<CallFinder> {
    ASTContext *context = nullptr;
    std::string file;
    unsigned tokenStart = 0;
    const CallExpr *call = nullptr;
    const FunctionDecl *callee = nullptr;
    bool VisitCallExpr(CallExpr *candidate) {
        if (call) {
            return true;
        }
        auto *reference = dyn_cast<DeclRefExpr>(candidate->getCallee()->IgnoreParenImpCasts());
        auto *function = reference ? dyn_cast<FunctionDecl>(reference->getDecl()) : nullptr;
        if (!function) {
            return true;
        }
        auto at = fileOffsetOfLocation(*context, reference->getLocation());
        if (at && at->file == file && at->offset == tokenStart) {
            call = candidate;
            callee = function;
        }
        return true;
    }
};

// Constructs in the returned expression that mean something else at another place.
struct BodyHazards : RecursiveASTVisitor<BodyHazards> {
    bool hazard = false;
    bool VisitLambdaExpr(LambdaExpr * /*unused*/) { return hazard = true, true; }
    bool VisitPredefinedExpr(PredefinedExpr * /*unused*/) { return hazard = true, true; }
    bool VisitCXXThisExpr(CXXThisExpr * /*unused*/) { return hazard = true, true; }
    bool VisitSourceLocExpr(SourceLocExpr * /*unused*/) { return hazard = true, true; }
    bool VisitCXXTypeidExpr(CXXTypeidExpr * /*unused*/) { return hazard = true, true; }
    bool VisitStmtExpr(StmtExpr * /*unused*/) { return hazard = true, true; }
    bool VisitBlockExpr(BlockExpr * /*unused*/) { return hazard = true, true; }
    // A default argument or default member initializer is evaluated where it is used, such as
    // `std::source_location::current()`, which then gives the place of the use.
    bool VisitCXXDefaultArgExpr(CXXDefaultArgExpr *argument) { return TraverseStmt(argument->getExpr()); }
    bool VisitCXXDefaultInitExpr(CXXDefaultInitExpr *initializer) { return TraverseStmt(initializer->getExpr()); }
};

bool endsTheProgramOrChangesWhatIsThrown(const FunctionDecl *function) {
    const auto *prototype = function->getType()->getAs<FunctionProtoType>();
    if (!prototype || function->hasAttr<NoThrowAttr>()) {
        return true;
    }
    auto specification = prototype->getExceptionSpecType();
    return specification != EST_None && specification != EST_MSAny && specification != EST_NoexceptFalse;
}

// Whether evaluating the scalar expression runs only built-in operations and calls of functions that can't throw.
bool cannotThrow(const Stmt *expression) {
    if (const auto *call = dyn_cast<CallExpr>(expression)) {
        const auto *callee = call->getDirectCallee();
        const auto *prototype = callee ? callee->getType()->getAs<FunctionProtoType>() : nullptr;
        if (!prototype || isUnresolvedExceptionSpec(prototype->getExceptionSpecType()) || !prototype->isNothrow()) {
            return false;
        }
    } else if (isa<UnaryExprOrTypeTraitExpr>(expression)) {
        return true;
    } else if (!isa<ParenExpr, DeclRefExpr, MemberExpr, ArraySubscriptExpr, IntegerLiteral, FloatingLiteral,
                    CharacterLiteral, CXXBoolLiteralExpr, CXXNullPtrLiteralExpr, StringLiteral, ImplicitCastExpr,
                    CStyleCastExpr, CXXFunctionalCastExpr, CXXStaticCastExpr, UnaryOperator, BinaryOperator,
                    ConditionalOperator>(expression)) {
        return false;
    }
    return llvm::all_of(expression->children(), cannotThrow);
}

struct Segment {
    unsigned afterStart = 0;
    unsigned length = 0;
    std::string sourceFile;
    unsigned sourceStart = 0;
};

bool needsParentheses(ASTContext &context, const CallExpr *call, const Expr *body) {
    const Expr *inner = body->IgnoreParens();
    if (isa<DeclRefExpr, IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, CallExpr, ParenExpr>(
            inner)) {
        return false;
    }
    DynTypedNode node = DynTypedNode::create(*static_cast<const Expr *>(call));
    auto parents = context.getParents(node);
    while (parents.size() == 1 && (parents[0].get<ImplicitCastExpr>() || parents[0].get<ExprWithCleanups>())) {
        node = parents[0];
        parents = context.getParents(node);
    }
    if (parents.size() == 1) {
        if (parents[0].get<ReturnStmt>() || parents[0].get<VarDecl>() || parents[0].get<CompoundStmt>()) {
            return false;
        }
    }
    return true;
}

} // namespace

RefactoringResult inlineFunction(const Workspace &workspace, const InlineFunctionRequest &request) {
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
    const std::string text = *textOrError;
    auto cursor = offsetOfPosition(text, request.at);
    std::optional<unsigned> tokenStart = cursor ? identifierStartAround(text, *cursor) : std::nullopt;
    if (!tokenStart) {
        return refuse(
            makeRefusal(codes::NoSymbol, "There is no identifier at the cursor.",
                        FileRange{.file = workspace.displayPath(file), .start = request.at, .end = request.at}));
    }
    auto tokenRange = rangeOf(workspace, FileOffset{.file = file, .offset = *tokenStart});

    TranslationUnitBindings *unit = nullptr;
    const CallExpr *call = nullptr;
    const FunctionDecl *callee = nullptr;
    for (auto &each : loaded.units) {
        if (each.timesCompiled(file, *tokenStart) == 0) {
            continue;
        }
        CallFinder finder;
        finder.context = &each.unit->getASTContext();
        finder.file = file;
        finder.tokenStart = *tokenStart;
        finder.TraverseDecl(finder.context->getTranslationUnitDecl());
        if (finder.call) {
            unit = &each;
            call = finder.call;
            callee = finder.callee;
        }
        break;
    }
    if (!call) {
        return refuse(
            makeRefusal(codes::NoSymbol, "The cursor is not on the name of a call of a function.", tokenRange));
    }
    ASTContext &context = unit->unit->getASTContext();
    auto problem = [&](const char *code, std::string message) {
        return refuse(makeRefusal(code, std::move(message), tokenRange));
    };
    if (auto refusal = checkSameInEveryUnit(workspace, loaded, callee)) {
        return refuse(*refusal);
    }
    const FunctionDecl *definition = nullptr;
    for (const auto *declaration : declarationsOf(loaded, callee)) {
        if (const auto *candidate = dyn_cast<FunctionDecl>(declaration);
            candidate && candidate->doesThisDeclarationHaveABody()) {
            definition = candidate;
        }
    }
    const std::string calleeName = callee->getNameAsString();
    if (!definition) {
        return problem(codes::DeclaredOutsideWorkspace, "`" + calleeName + "` is not defined in the workspace.");
    }
    ASTContext &calleeContext = definition->getASTContext();
    auto calleeIdentity = identityOf(definition);
    const FunctionDecl *caller = enclosingFunctionOf(context, DynTypedNode::create(*static_cast<const Expr *>(call)));

    // The function.
    if (!request.naive) {
        if (!workspace.contains(calleeIdentity.location.file) || calleeIdentity.tag.find('@') != std::string::npos) {
            return problem(codes::DeclaredOutsideWorkspace,
                           "`" + calleeName + "` is declared outside the workspace or by a macro.");
        }
        if (definition->isMain() || definition->isVariadic() || definition->isDeleted() || definition->isDefaulted() ||
            definition->isOverloadedOperator() || isa<CXXConstructorDecl>(definition) ||
            isa<CXXDestructorDecl>(definition) || definition->isExternC()) {
            return problem(codes::UnsupportedMethod,
                           "`" + calleeName +
                               "` is main, variadic, deleted, defaulted, an operator, or has C linkage.");
        }
        if (const auto *method = dyn_cast<CXXMethodDecl>(definition); method && !method->isStatic()) {
            return problem(codes::NotAStaticMember,
                           "`" + calleeName +
                               "` is an instance method; only free functions and static methods are supported.");
        }
        if (definition->getTemplatedKind() != FunctionDecl::TK_NonTemplate || definition->isConstexpr() ||
            definition->isConsteval()) {
            return problem(codes::TemplateInvolved, "`" + calleeName + "` is a template or constexpr.");
        }
        if (const auto *method = dyn_cast<CXXMethodDecl>(definition);
            method && method->getParent()->isDependentContext()) {
            return problem(codes::TemplateInvolved, "`" + calleeName + "` is a member of a template.");
        }
    }
    auto *body = dyn_cast_or_null<CompoundStmt>(definition->getBody());
    auto *returned = body && body->size() == 1 ? dyn_cast<ReturnStmt>(body->body_front()) : nullptr;
    if (!returned || !returned->getRetValue()) {
        return problem(codes::BodyNotSimple, "The body of `" + calleeName + "` is not a single `return` of a value.");
    }
    const Expr *value = returned->getRetValue();
    if (!request.naive) {
        auto returnType = definition->getReturnType();
        if (returnType->isReferenceType() || !returnType->isScalarType() || returnType->isUndeducedType()) {
            return problem(codes::BodyNotSimple, "The function must return a scalar by value.");
        }
        if (isa<ImplicitCastExpr>(value->IgnoreParens()) || !value->isPRValue() ||
            value->getType().getCanonicalType().getUnqualifiedType() !=
                returnType.getCanonicalType().getUnqualifiedType()) {
            return problem(codes::ReturnConversion,
                           "The returned expression is converted, or is an lvalue, so the call and the expression "
                           "differ in type or value category.");
        }
        BodyHazards hazards;
        hazards.TraverseStmt(const_cast<Expr *>(value));
        if (hazards.hazard) {
            return problem(codes::FunctionNameObserved,
                           "The returned expression uses a lambda, `this`, `__func__`, a source location or typeid, "
                           "which mean something else where the call is.");
        }
        if (endsTheProgramOrChangesWhatIsThrown(definition) && !cannotThrow(value)) {
            return problem(codes::UnsupportedMethod,
                           "`" + calleeName +
                               "` has an exception specification, and its returned expression could throw: the "
                               "exception would end the program in the function, and reach the caller's handlers "
                               "where the call is.");
        }
        if (isFloatingPointMultiplication(value) && isOperandOfAddition(context, call)) {
            return problem(codes::UnsupportedContext,
                           "The returned expression is a floating-point multiplication and the call is added or "
                           "subtracted, which the compiler could then fuse into one operation, rounded once; the call "
                           "rounds the product before it is added.");
        }
        struct FloatingPointOptions : RecursiveASTVisitor<FloatingPointOptions> {
            const ASTContext *context = nullptr;
            FPOptions atTheCall;
            bool differ = false;
            bool VisitStmt(Stmt *statement) {
                if (isFloatingPointOperationRewrittenAcrossStatements(*context, statement)) {
                    differ = true;
                }
                const auto *operation = dyn_cast<Expr>(statement);
                if (isa<BinaryOperator, UnaryOperator>(statement) &&
                    operation->getType()->hasFloatingRepresentation()) {
                    auto options = isa<BinaryOperator>(operation)
                                       ? cast<BinaryOperator>(operation)->getFPFeaturesInEffect(context->getLangOpts())
                                       : cast<UnaryOperator>(operation)->getFPFeaturesInEffect(context->getLangOpts());
                    differ = differ || options.getAsOpaqueInt() != atTheCall.getAsOpaqueInt();
                }
                return true;
            }
        } floatingPoint;
        floatingPoint.context = &context;
        floatingPoint.atTheCall = call->getFPFeaturesInEffect(context.getLangOpts());
        floatingPoint.TraverseStmt(const_cast<Expr *>(value));
        if (floatingPoint.differ) {
            return problem(codes::UnsupportedContext,
                           "The returned expression has floating-point arithmetic whose options, such as from a "
                           "`#pragma` or `-ffp-contract=fast` or `-ffast-math`, differ where the call is, or let the "
                           "compiler fuse or rearrange it with arithmetic in other statements.");
        }
        for (const auto *parameter : definition->parameters()) {
            auto type = parameter->getType();
            if (type->isReferenceType() || !type->isScalarType() || type->isMemberPointerType() ||
                type.isVolatileQualified() || parameter->getName().empty() || parameter->hasDefaultArg() ||
                parameter->isParameterPack()) {
                return problem(codes::UnsupportedParameter,
                               "Every parameter must be a named scalar value parameter without a default argument.");
            }
        }
        if (isInTemplate(context, DynTypedNode::create(*static_cast<const Expr *>(call)))) {
            return problem(codes::TemplateInvolved, "The call is in a template.");
        }
    }
    if (!caller || !caller->hasBody()) {
        return problem(codes::UnsupportedContext,
                       "The call is not in a function body, where the new locals would be hidden.");
    }
    auto arguments = writtenArguments(call);
    if (arguments.size() != definition->getNumParams() || call->getNumArgs() != definition->getNumParams()) {
        return problem(codes::UnsupportedContext, "The call omits arguments, which would use default arguments.");
    }

    auto placement = placementOf(context, call);
    if (!request.naive && placement.refusal) {
        return problem(placement.refusal->code, placement.refusal->message);
    }
    if (!placement.containing) {
        return problem(codes::UnsupportedContext, "No statement of a block holds the call.");
    }
    if (!request.naive && functionAroundHasDirective(context, DynTypedNode::create(*placement.containing), text)) {
        return problem(codes::PreprocessorRegion, "The function has a preprocessor directive, so the statement may "
                                                  "have other code around it in another configuration.");
    }
    if (!request.naive) {
        if (isInArgumentOfBuiltinThatAsksWhatTheCompilerKnows(context, call)) {
            return problem(codes::UnsupportedContext,
                           "The call is in an argument of `__builtin_constant_p` or an object-size builtin, which "
                           "answers what the compiler can prove about it there; it can prove more about the returned "
                           "expression written out.");
        }
        // The parameters become locals, whose value the compiler can use only if they are const.
        bool couldBeWorkedOut =
            value->isEvaluatable(calleeContext) || llvm::any_of(definition->parameters(), [](const auto *parameter) {
                return parameter->getType().isConstQualified();
            });
        if (isInConditionThatDecidesAFusion(context, call)) {
            return problem(codes::UnsupportedContext,
                           "The call is in the condition of a conditional expression whose floating-point "
                           "multiplication the addition or subtraction around it can fuse with, rounded once, when the "
                           "compiler works out the condition, as it may with the returned expression written out.");
        }
        if (const auto *initialized = variableInitializedBy(context, call);
            initialized && initialized->getType().isConstQualified() && couldBeWorkedOut) {
            return problem(codes::UnsupportedContext,
                           "The call initializes `" + initialized->getNameAsString() +
                               "`, whose type is const: with the returned expression written out, the compiler could "
                               "work out its value and use it as a constant, as in an array bound or "
                               "`__builtin_constant_p`.");
        }
        IndependenceAnalysis independence(context, caller);
        for (const Expr *earlier : placement.evaluatedBefore) {
            for (const Expr *argument : arguments) {
                if (!independence.areIndependent(earlier, argument)) {
                    return problem(codes::EvaluationOrder,
                                   "Something the statement evaluates before the call may depend on an argument, and "
                                   "the tool cannot show they are independent.");
                }
            }
        }
        for (size_t first = 0; first < arguments.size(); ++first) {
            for (size_t second = first + 1; second < arguments.size(); ++second) {
                if (!independence.areIndependent(arguments[first], arguments[second])) {
                    return problem(codes::EvaluationOrder,
                                   "Arguments are evaluated in an unspecified order, but the new locals in order, and "
                                   "the tool cannot show the arguments are independent.");
                }
            }
        }
        for (const auto *parameter : definition->parameters()) {
            if (auto reason = whyNameIsTaken(context, *unit, caller, text, parameter->getNameAsString())) {
                return problem(codes::NameCollision, *reason);
            }
        }
    }

    // Texts.
    auto callRange = fileRangeOf(context, call->getSourceRange());
    auto statementRange = fileRangeOf(context, placement.containing->getSourceRange());
    auto valueRange = fileRangeOf(calleeContext, value->getSourceRange());
    if (!callRange || callRange->file != file || !statementRange || statementRange->file != file || !valueRange) {
        return problem(codes::MacroInvolved,
                       "The call, its statement or the function's returned expression is written with a macro.");
    }
    auto calleeText = workspace.read(valueRange->file);
    if (!calleeText) {
        llvm::consumeError(calleeText.takeError());
        return problem(codes::InvalidLocation, "Cannot read " + valueRange->file + ".");
    }
    auto indentation = indentationIfFirstOnLine(text, statementRange->begin);
    if (!indentation) {
        return problem(codes::UnsupportedContext, "The call's statement shares its line with an earlier one.");
    }
    std::string newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    std::string bodyText = calleeText->substr(valueRange->begin, valueRange->end - valueRange->begin);
    if (hasPreprocessorDirective(bodyText)) {
        return problem(codes::PreprocessorRegion, "The returned expression contains a preprocessor directive.");
    }
    bool parentheses = request.naive ? false : needsParentheses(context, call, value);
    std::string replacement = parentheses ? "(" + bodyText + ")" : bodyText;

    std::string declarations;
    std::vector<Segment> segments;
    std::vector<unsigned> localNameOffsets; // relative to the start of the inserted declarations
    struct ArgumentMove {
        OffsetRange original;
        unsigned inDeclarations;
    };
    std::vector<ArgumentMove> argumentMoves;
    declarations = *indentation;
    for (unsigned index = 0; index < definition->getNumParams(); ++index) {
        const auto *parameter = definition->getParamDecl(index);
        auto parameterRange = fileRangeOf(calleeContext, parameter->getSourceRange());
        auto nameAt = fileOffsetOfLocation(calleeContext, parameter->getLocation());
        if (!parameterRange || !nameAt || parameterRange->file != valueRange->file ||
            nameAt->offset + parameter->getNameAsString().size() != parameterRange->end) {
            return problem(codes::UnsupportedParameter, "A parameter's declarator is too complex to copy.");
        }
        auto argumentRange = fileRangeOf(context, arguments[index]->getSourceRange());
        if (!argumentRange || argumentRange->file != file) {
            return problem(codes::MacroInvolved, "An argument is written with a macro.");
        }
        std::string declarator = calleeText->substr(parameterRange->begin, parameterRange->end - parameterRange->begin);
        if (index > 0) {
            declarations += newline + *indentation;
        }
        unsigned declaratorStart = declarations.size();
        declarations += declarator + " = ";
        unsigned argumentStart = declarations.size();
        declarations += text.substr(argumentRange->begin, argumentRange->end - argumentRange->begin) + ";";
        segments.push_back(Segment{
            .afterStart = declaratorStart,
            .length = static_cast<unsigned>(declarator.size()),
            .sourceFile = parameterRange->file,
            .sourceStart = parameterRange->begin,
        });
        localNameOffsets.push_back(declaratorStart + (nameAt->offset - parameterRange->begin));
        argumentMoves.push_back(ArgumentMove{.original = *argumentRange, .inDeclarations = argumentStart});
    }
    declarations += newline + *indentation;
    unsigned lineStart = startOfLine(text, statementRange->begin);

    EditMap edits;
    edits.add(file,
              Replacement{.offset = lineStart, .length = statementRange->begin - lineStart, .newText = declarations});
    edits.add(
        file,
        Replacement{.offset = callRange->begin, .length = callRange->end - callRange->begin, .newText = replacement});
    if (auto refusal = verifyCompiles(workspace, edits, "inlining the function")) {
        return refuse(*refusal);
    }
    if (!request.naive) {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        unsigned declarationsStart = edits.mapOffset(file, lineStart);
        unsigned bodyStart = edits.mapOffset(file, callRange->begin) + (parentheses ? 1 : 0);
        std::vector<DeclIdentity> parameterIdentities;
        std::vector<DeclIdentity> localIdentities;
        for (unsigned index = 0; index < definition->getNumParams(); ++index) {
            parameterIdentities.push_back(identityOf(definition->getParamDecl(index)));
            localIdentities.push_back(DeclIdentity{
                .location = FileOffset{.file = file, .offset = declarationsStart + localNameOffsets[index]},
                .tag = "Var",
            });
        }
        segments.push_back(Segment{
            .afterStart = bodyStart - declarationsStart,
            .length = 0,
            .sourceFile = "",
            .sourceStart = 0,
        }); // placeholder, replaced below
        segments.pop_back();
        auto expectedAt = [&](const FileOffset &afterLocation,
                              const std::string &role) -> std::optional<std::set<DeclIdentity>> {
            std::optional<FileOffset> source;
            if (afterLocation.file == file && bodyStart <= afterLocation.offset &&
                afterLocation.offset < bodyStart + bodyText.size()) {
                source = FileOffset{
                    .file = valueRange->file,
                    .offset = valueRange->begin + (afterLocation.offset - bodyStart),
                };
            } else if (afterLocation.file == file) {
                for (const auto &segment : segments) {
                    unsigned start = declarationsStart + segment.afterStart;
                    if (start <= afterLocation.offset && afterLocation.offset < start + segment.length) {
                        source = FileOffset{
                            .file = segment.sourceFile,
                            .offset = segment.sourceStart + (afterLocation.offset - start),
                        };
                    }
                }
            }
            if (!source) {
                return std::nullopt;
            }
            for (const auto &each : loaded.units) {
                auto found = each.bindings.find(BindingKey{.location = *source, .role = role});
                if (found == each.bindings.end()) {
                    continue;
                }
                std::set<DeclIdentity> expected;
                for (const auto &identity : found->second) {
                    DeclIdentity substituted = moved(edits, identity);
                    for (unsigned index = 0; index < parameterIdentities.size(); ++index) {
                        if (identity == parameterIdentities[index]) {
                            substituted = localIdentities[index];
                        }
                    }
                    expected.insert(substituted);
                }
                return expected;
            }
            return std::nullopt;
        };
        BindingExpectations expectations;
        expectations.relocate = [&](const FileOffset &before) -> std::optional<FileOffset> {
            if (before.file != file) {
                return std::nullopt;
            }
            for (const auto &move : argumentMoves) {
                if (move.original.begin <= before.offset && before.offset < move.original.end) {
                    return FileOffset{
                        .file = file,
                        .offset = declarationsStart + move.inDeclarations + (before.offset - move.original.begin),
                    };
                }
            }
            return std::nullopt;
        };
        expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &) {
            if (key.location.file != file || key.location.offset < callRange->begin ||
                key.location.offset >= callRange->end) {
                return false;
            }
            for (const auto &move : argumentMoves) {
                if (move.original.begin <= key.location.offset && key.location.offset < move.original.end) {
                    return false;
                }
            }
            return true;
        };
        expectations.isExpectedNew = [&](const BindingKey &key, const std::set<DeclIdentity> &identities) {
            auto expected = expectedAt(key.location, key.role);
            return expected && *expected == identities;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(codes::BindingWouldChange,
                                      "After inlining, a name would bind differently: " + difference->description + ".",
                                      rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    return successWith(workspace, edits);
}

} // namespace riktig
