#include "RemoveDeadAssignment.h"

#include "FunctionRefactoring.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "SourceText.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclCXX.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

struct Deletion {
    std::string file;
    unsigned begin = 0;
    unsigned end = 0;
    bool operator==(const Deletion &) const = default;
};

struct Outcome {
    bool foundVariable = false;
    std::optional<RefusalReason> refusal;
    std::optional<Deletion> deletion;
};

struct ReferenceCollector : RecursiveASTVisitor<ReferenceCollector> {
    const VarDecl *variable = nullptr;
    std::vector<const DeclRefExpr *> references;
    bool capturedByLambda = false;

    bool VisitDeclRefExpr(DeclRefExpr *reference) {
        if (reference->getDecl() == variable) {
            references.push_back(reference);
        }
        return true;
    }
    bool VisitLambdaExpr(LambdaExpr *lambda) {
        for (const auto &capture : lambda->captures()) {
            if (capture.capturesVariable() && capture.getCapturedVar() == variable) {
                capturedByLambda = true;
            }
        }
        return true;
    }
};

const Stmt *singleParentStatement(ASTContext &context, const DynTypedNode &node) {
    auto parents = context.getParents(node);
    if (parents.size() != 1) {
        return nullptr;
    }
    return parents[0].get<Stmt>();
}

struct Assignment {
    const Expr *expression = nullptr;
    const Expr *value = nullptr;
};

// The assignment `name = value` (built-in or overloaded) whose target is the reference.
std::optional<Assignment> assignmentTargeting(ASTContext &context, const DeclRefExpr *reference) {
    const Stmt *parent = singleParentStatement(context, DynTypedNode::create(*reference));
    if (const auto *builtin = dyn_cast_or_null<BinaryOperator>(parent);
        builtin && builtin->getOpcode() == BO_Assign && builtin->getLHS() == reference) {
        return Assignment{.expression = builtin, .value = builtin->getRHS()};
    }
    if (const auto *overloaded = dyn_cast_or_null<CXXOperatorCallExpr>(parent);
        overloaded && overloaded->getOperator() == OO_Equal && overloaded->getNumArgs() == 2 &&
        overloaded->getArg(0) == reference) {
        return Assignment{.expression = overloaded, .value = overloaded->getArg(1)};
    }
    return std::nullopt;
}

bool isPlainAssignmentTarget(ASTContext &context, const DeclRefExpr *reference) {
    return assignmentTargeting(context, reference).has_value();
}

// The assignment, when it is a statement of a block.
std::optional<Assignment> assignmentStatementTargeting(ASTContext &context, const DeclRefExpr *reference) {
    auto assignment = assignmentTargeting(context, reference);
    if (assignment &&
        isa_and_nonnull<CompoundStmt>(singleParentStatement(context, DynTypedNode::create(*assignment->expression)))) {
        return assignment;
    }
    return std::nullopt;
}

bool isConstant(ASTContext &context, const Expr *expression) {
    Expr::EvalResult result;
    return !expression->isValueDependent() && expression->EvaluateAsRValue(result, context) && !result.HasSideEffects;
}

bool isReadableWithoutEffect(const VarDecl *variable) {
    QualType type = variable->getType();
    if (type->isReferenceType() || !type->isScalarType() || type.isVolatileQualified()) {
        return false;
    }
    if (variable->isUsableInConstantExpressions(variable->getASTContext())) {
        return true;
    }
    bool isLocalOrParameter = variable->hasLocalStorage() && !variable->isStaticLocal();
    return isLocalOrParameter && (isa<ParmVarDecl>(variable) || variable->hasInit());
}

bool isCastKindWithoutEffect(CastKind kind) {
    switch (kind) {
    case CK_NoOp:
    case CK_IntegralCast:
    case CK_IntegralToBoolean:
    case CK_IntegralToFloating:
    case CK_BooleanToSignedIntegral:
    case CK_PointerToBoolean:
    case CK_NullToPointer:
        return true;
    default:
        return false;
    }
}

bool isFloatingConversionThatMayBeUndefined(CastKind kind) {
    return kind == CK_FloatingCast || kind == CK_FloatingToIntegral || kind == CK_FloatingToBoolean;
}

// Why evaluating the expression could do something or fail, or nothing when it provably cannot.
std::optional<std::string> whyValueHasEffect(ASTContext &context, const Expr *expression) {
    auto mayDo = [](const std::string &what) { return std::optional<std::string>(what); };
    if (const auto *parenthesized = dyn_cast<ParenExpr>(expression)) {
        return whyValueHasEffect(context, parenthesized->getSubExpr());
    }
    if (const auto *constant = dyn_cast<ConstantExpr>(expression)) {
        return whyValueHasEffect(context, constant->getSubExpr());
    }
    if (isa<IntegerLiteral, FloatingLiteral, CharacterLiteral, CXXBoolLiteralExpr, CXXNullPtrLiteralExpr,
            StringLiteral>(expression)) {
        return std::nullopt;
    }
    if (const auto *reference = dyn_cast<DeclRefExpr>(expression)) {
        if (isa<EnumConstantDecl>(reference->getDecl())) {
            return std::nullopt;
        }
        return mayDo("a variable is used as more than its value");
    }
    if (const auto *cast = dyn_cast<CastExpr>(expression)) {
        CastKind kind = cast->getCastKind();
        const Expr *operand = cast->getSubExpr();
        if (kind == CK_LValueToRValue) {
            const auto *reference = dyn_cast<DeclRefExpr>(operand->IgnoreParens());
            const auto *variable = reference ? dyn_cast<VarDecl>(reference->getDecl()) : nullptr;
            if (!variable || !isReadableWithoutEffect(variable)) {
                return mayDo("reading it may be volatile, uninitialized or not a plain local");
            }
            return std::nullopt;
        }
        if (kind == CK_ArrayToPointerDecay) {
            return isa<StringLiteral>(operand->IgnoreParens()) ? std::nullopt
                                                               : mayDo("an array is converted to a pointer");
        }
        bool needsConstant = isFloatingConversionThatMayBeUndefined(kind) ||
                             (kind == CK_IntegralCast && expression->getType()->isEnumeralType());
        if (!isCastKindWithoutEffect(kind) && !needsConstant) {
            return mayDo("a conversion may call a function or have undefined behavior");
        }
        if (needsConstant && !isConstant(context, expression)) {
            return mayDo("a conversion may have undefined behavior for some values");
        }
        return whyValueHasEffect(context, operand);
    }
    if (const auto *unary = dyn_cast<UnaryOperator>(expression)) {
        switch (unary->getOpcode()) {
        case UO_Plus:
        case UO_Not:
        case UO_LNot:
            return whyValueHasEffect(context, unary->getSubExpr());
        case UO_Minus:
            if (!unary->getType()->isUnsignedIntegerType() && !unary->getType()->isFloatingType() &&
                !isConstant(context, unary)) {
                return mayDo("negating a signed value may overflow");
            }
            return whyValueHasEffect(context, unary->getSubExpr());
        default:
            return mayDo("it dereferences, takes an address or modifies a variable");
        }
    }
    if (const auto *binary = dyn_cast<BinaryOperator>(expression)) {
        switch (binary->getOpcode()) {
        case BO_LAnd:
        case BO_LOr:
        case BO_EQ:
        case BO_NE:
        case BO_LT:
        case BO_GT:
        case BO_LE:
        case BO_GE:
        case BO_And:
        case BO_Or:
        case BO_Xor:
            break;
        case BO_Add:
        case BO_Sub:
        case BO_Mul:
            if (!binary->getType()->isUnsignedIntegerType() && !isConstant(context, binary)) {
                return mayDo("arithmetic may overflow");
            }
            break;
        case BO_Div:
        case BO_Rem:
        case BO_Shl:
        case BO_Shr:
            if (!isConstant(context, binary)) {
                return mayDo("division and shifts may be undefined for some operands");
            }
            break;
        default:
            return mayDo("it assigns or sequences expressions");
        }
        if (auto reason = whyValueHasEffect(context, binary->getLHS())) {
            return reason;
        }
        return whyValueHasEffect(context, binary->getRHS());
    }
    if (const auto *conditional = dyn_cast<ConditionalOperator>(expression)) {
        for (const Expr *part : {conditional->getCond(), conditional->getTrueExpr(), conditional->getFalseExpr()}) {
            if (auto reason = whyValueHasEffect(context, part)) {
                return reason;
            }
        }
        return std::nullopt;
    }
    if (const auto *trait = dyn_cast<UnaryExprOrTypeTraitExpr>(expression)) {
        bool isSizeOrAlignment = trait->getKind() == UETT_SizeOf || trait->getKind() == UETT_AlignOf ||
                                 trait->getKind() == UETT_PreferredAlignOf;
        QualType operandType = trait->isArgumentType() ? trait->getArgumentType() : trait->getArgumentExpr()->getType();
        if (!isSizeOrAlignment || operandType->isVariablyModifiedType()) {
            return mayDo("the operand of sizeof may be evaluated");
        }
        return std::nullopt;
    }
    return mayDo(std::string("it contains a ") + expression->getStmtClassName());
}

const Expr *initializerValue(const Expr *initializer) {
    if (const auto *list = dyn_cast_or_null<InitListExpr>(initializer)) {
        return list->getNumInits() == 1 ? list->getInit(0) : nullptr;
    }
    return initializer;
}

bool isCommentLine(llvm::StringRef line) {
    line = line.trim();
    return line.starts_with("//") || line.starts_with("/*") || line.ends_with("*/");
}

bool previousLineIsComment(const std::string &text, unsigned offset) {
    unsigned lineStart = startOfLine(text, offset);
    if (lineStart == 0) {
        return false;
    }
    unsigned previousStart = startOfLine(text, lineStart - 1);
    return isCommentLine(llvm::StringRef(text).slice(previousStart, lineStart - 1));
}

// The end of the statement, after its semicolon.
std::optional<unsigned> endAfterSemicolon(const std::string &text, unsigned end) {
    if (end > 0 && text[end - 1] == ';') {
        return end;
    }
    auto semicolon = text.find_first_not_of(" \t\r\n", end);
    if (semicolon == std::string::npos || text[semicolon] != ';') {
        return std::nullopt;
    }
    return static_cast<unsigned>(semicolon) + 1;
}

class UnitAnalysis {
  public:
    UnitAnalysis(const Workspace &workspace, TranslationUnitBindings &unit, std::string file, const std::string &text,
                 unsigned tokenStart, unsigned tokenLength, bool naive)
        : workspace_(workspace), context_(unit.unit->getASTContext()), unit_(unit), file_(std::move(file)), text_(text),
          tokenStart_(tokenStart), tokenLength_(tokenLength), naive_(naive) {}

    Outcome run(const std::vector<const NamedDecl *> &named) {
        const VarDecl *variable = nullptr;
        for (const auto *declaration : named) {
            if (const auto *candidate = dyn_cast<VarDecl>(declaration); candidate && !candidate->isImplicit()) {
                variable = candidate;
            }
        }
        if (!variable) {
            return {};
        }
        Outcome outcome;
        outcome.foundVariable = true;
        auto refusal = analyze(variable, outcome);
        outcome.refusal = std::move(refusal);
        return outcome;
    }

  private:
    std::optional<RefusalReason> problem(const char *code, std::string message) const {
        return makeRefusal(code, std::move(message),
                           rangeOf(workspace_, FileOffset{.file = file_, .offset = tokenStart_}, tokenLength_));
    }

    std::optional<RefusalReason> analyze(const VarDecl *variable, Outcome &outcome) {
        const auto *function = dyn_cast<FunctionDecl>(variable->getDeclContext());
        if (!function || !function->hasBody()) {
            return problem(codes::NotADeadAssignment, "The variable is not a local variable of a function.");
        }
        auto declarationAt = fileOffsetOfLocation(context_, variable->getLocation());
        bool onDeclaration = declarationAt && declarationAt->file == file_ && declarationAt->offset == tokenStart_;

        if (!naive_ && isInTemplate(context_, DynTypedNode::create(*variable))) {
            return problem(codes::TemplateInvolved, "The variable is in a template.");
        }
        ReferenceCollector collector;
        collector.variable = variable;
        collector.TraverseStmt(const_cast<Stmt *>(function->getBody()));

        const DeclRefExpr *target = nullptr;
        for (const auto *reference : collector.references) {
            auto at = fileOffsetOfLocation(context_, reference->getLocation());
            if (at && at->file == file_ && at->offset == tokenStart_) {
                target = reference;
            }
        }
        if (!onDeclaration && !target) {
            return problem(codes::NotADeadAssignment,
                           "The cursor is not on a variable's declaration or on an assigned name.");
        }

        if (!naive_) {
            if (auto refusal = checkVariableAndFunction(variable, function)) {
                return refusal;
            }
        }
        const Stmt *statement = nullptr;
        const Expr *value = nullptr;
        if (onDeclaration) {
            if (!variable->hasInit()) {
                return problem(codes::NotADeadAssignment, "The variable is declared without a value.");
            }
            statement = singleParentStatement(context_, DynTypedNode::create(*variable));
            if (!isa_and_nonnull<DeclStmt>(statement)) {
                return problem(codes::UnsupportedContext, "The variable is not declared by a declaration statement.");
            }
            value = variable->getInit();
        } else {
            auto assignment =
                naive_ ? assignmentTargeting(context_, target) : assignmentStatementTargeting(context_, target);
            if (!assignment) {
                return problem(isPlainAssignmentTarget(context_, target) ? codes::UnsupportedContext
                                                                         : codes::NotADeadAssignment,
                               isPlainAssignmentTarget(context_, target)
                                   ? "The assignment is not a statement directly in a block."
                                   : "The name is not the target of a plain assignment statement.");
            }
            statement = assignment->expression;
            value = assignment->value;
        }

        if (!naive_) {
            if (auto refusal = checkReferences(variable, function, collector, target, onDeclaration)) {
                return refusal;
            }
            if (auto refusal = checkStatement(statement, variable, onDeclaration)) {
                return refusal;
            }
            const Expr *effectiveValue = initializerValue(value);
            std::optional<std::string> why = effectiveValue
                                                 ? whyValueHasEffect(context_, effectiveValue)
                                                 : std::optional<std::string>("it is a list of several values");
            if (why) {
                return problem(codes::ValueHasEffect, "Evaluating the value could do something or fail: " + *why + ".");
            }
        }
        return chooseDeletion(statement, outcome);
    }

    std::optional<RefusalReason> checkVariableAndFunction(const VarDecl *variable, const FunctionDecl *function) {
        QualType type = variable->getType();
        if (!variable->hasLocalStorage() || variable->isStaticLocal() || isa<ParmVarDecl>(variable) ||
            isa<DecompositionDecl>(variable) || variable->isExceptionVariable() || variable->isInitCapture() ||
            variable->isCXXForRangeDecl() || type->isReferenceType() || type.isVolatileQualified() ||
            type->isArrayType()) {
            return problem(codes::NotADeadAssignment,
                           "Only an ordinary, non-volatile local variable that is not a reference, parameter, static "
                           "or thread-local variable can have a dead assignment.");
        }
        if (!type->isScalarType()) {
            return problem(codes::ValueHasEffect,
                           "The variable has a class type, so constructing or assigning it may have effects.");
        }
        for (const auto *attribute : variable->attrs()) {
            if (!isa<UnusedAttr>(attribute)) {
                return problem(codes::ValueHasEffect,
                               "The variable has the attribute `" + attribute->getNormalizedFullName() +
                                   "`, which may use the variable, as `cleanup` does at the end of its scope.");
            }
        }
        auto body = fileRangeOf(context_, function->getBody()->getSourceRange());
        if (!body || body->file != file_) {
            return problem(codes::MacroInvolved, "The function is written with a macro.");
        }
        std::string bodyText = text_.substr(body->begin, body->end - body->begin);
        if (hasPreprocessorDirective(bodyText)) {
            return problem(codes::PreprocessorRegion, "The function contains a preprocessor directive.");
        }
        return std::nullopt;
    }

    std::optional<RefusalReason> checkReferences(const VarDecl *variable, const FunctionDecl *function,
                                                 const ReferenceCollector &collector, const DeclRefExpr *target,
                                                 bool onDeclaration) {
        if (collector.capturedByLambda) {
            return problem(codes::VariableIsRead, "A lambda captures the variable.");
        }
        std::set<unsigned> accountedOffsets;
        for (const auto *reference : collector.references) {
            auto at = fileOffsetOfLocation(context_, reference->getLocation());
            if (!at || at->file != file_) {
                return problem(codes::VariableIsRead, "The variable is referenced through a macro.");
            }
            accountedOffsets.insert(at->offset);
            bool isOtherDeadWrite =
                !onDeclaration && reference != target && assignmentStatementTargeting(context_, reference).has_value();
            if (reference != target && !isOtherDeadWrite) {
                return problem(codes::VariableIsRead,
                               "The variable is used elsewhere: read, modified, borrowed or captured.");
            }
        }
        if (onDeclaration && !collector.references.empty()) {
            return problem(codes::VariableIsRead, "The variable is used elsewhere, so its declaration is needed.");
        }
        if (auto declarationAt = fileOffsetOfLocation(context_, variable->getLocation())) {
            accountedOffsets.insert(declarationAt->offset);
        }
        auto body = fileRangeOf(context_, function->getBody()->getSourceRange());
        std::set<unsigned> spelledOffsets;
        forEachRawIdentifier(llvm::StringRef(text_).slice(body->begin, body->end),
                             [&](const RawIdentifier &identifier) {
                                 if (identifier.text == variable->getName()) {
                                     spelledOffsets.insert(body->begin + identifier.offset);
                                 }
                             });
        if (spelledOffsets != accountedOffsets) {
            return problem(codes::VariableIsRead,
                           "The name is spelled where the tool cannot tell what it refers to (a macro argument, a "
                           "member, a shadowing declaration or an inactive region).");
        }
        return std::nullopt;
    }

    std::optional<RefusalReason> checkStatement(const Stmt *statement, const VarDecl *variable, bool onDeclaration) {
        if (onDeclaration) {
            if (!cast<DeclStmt>(statement)->isSingleDecl()) {
                return problem(codes::UnsupportedContext, "The declaration declares several names.");
            }
        }
        if (!isa_and_nonnull<CompoundStmt>(singleParentStatement(context_, DynTypedNode::create(*statement)))) {
            return problem(codes::UnsupportedContext, "The statement is not directly in a block.");
        }
        auto range = fileRangeOf(context_, statement->getSourceRange());
        if (!range || range->file != file_) {
            return problem(codes::MacroInvolved, "The statement is written with a macro.");
        }
        auto end = endAfterSemicolon(text_, range->end);
        if (!end) {
            return problem(codes::CommentWouldBeLost, "The statement is not followed directly by its semicolon.");
        }
        std::string statementText = text_.substr(range->begin, *end - range->begin);
        if (containsComment(statementText) || hasPreprocessorDirective(statementText)) {
            return problem(codes::CommentWouldBeLost, "The statement contains a comment or a directive.");
        }
        if (!indentationIfFirstOnLine(text_, range->begin) || !restOfLineIsBlank(text_, *end)) {
            return problem(codes::CommentWouldBeLost, "The statement shares its line with other text.");
        }
        if (previousLineIsComment(text_, range->begin)) {
            return problem(codes::CommentWouldBeLost, "A comment on the previous line may describe the statement.");
        }
        return std::nullopt;
    }

    std::optional<RefusalReason> chooseDeletion(const Stmt *statement, Outcome &outcome) {
        auto range = fileRangeOf(context_, statement->getSourceRange());
        if (!range || range->file != file_) {
            return problem(codes::MacroInvolved, "The statement is written with a macro.");
        }
        auto end = endAfterSemicolon(text_, range->end);
        if (!end) {
            return problem(codes::UnsupportedContext, "The statement is not followed directly by its semicolon.");
        }
        Deletion deletion{.file = file_, .begin = range->begin, .end = *end};
        if (indentationIfFirstOnLine(text_, range->begin) && restOfLineIsBlank(text_, *end)) {
            deletion.begin = startOfLine(text_, range->begin);
            deletion.end = std::min<unsigned>(endOfLine(text_, *end) + 1, text_.size());
        }
        outcome.deletion = deletion;
        return std::nullopt;
    }

    const Workspace &workspace_;
    ASTContext &context_;
    TranslationUnitBindings &unit_;
    std::string file_;
    const std::string &text_;
    unsigned tokenStart_;
    unsigned tokenLength_;
    bool naive_;
};

} // namespace

RefactoringResult removeDeadAssignment(const Workspace &workspace, const RemoveDeadAssignmentRequest &request) {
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
    unsigned tokenLength = identifierAt(text, *tokenStart)->size();
    FileOffset token{.file = file, .offset = *tokenStart};

    bool foundVariable = false;
    bool inMacro = false;
    std::optional<Deletion> deletion;
    for (auto &unit : loaded.units) {
        if (!unitCovers(unit, file)) {
            continue;
        }
        auto named = unit.namedAtToken.find(token);
        if (named == unit.namedAtToken.end()) {
            inMacro = inMacro || unit.namedAtTokenInMacro.contains(token);
            continue;
        }
        UnitAnalysis analysis(workspace, unit, file, text, *tokenStart, tokenLength, request.naive);
        Outcome outcome = analysis.run(named->second);
        if (!outcome.foundVariable) {
            continue;
        }
        if (outcome.refusal) {
            return refuse(*outcome.refusal);
        }
        if (deletion && !(*deletion == *outcome.deletion)) {
            return refuse(makeRefusal(codes::UnsupportedContext,
                                      "Translation units that include this code see the statement differently.",
                                      rangeOf(workspace, token, tokenLength)));
        }
        foundVariable = true;
        deletion = outcome.deletion;
    }
    if (!foundVariable) {
        if (inMacro) {
            return refuse(makeRefusal(codes::MacroInvolved, "The identifier at the cursor is part of a macro.",
                                      rangeOf(workspace, token, tokenLength)));
        }
        return refuse(makeRefusal(codes::NoSymbol, "There is no local variable at the cursor.",
                                  rangeOf(workspace, token, tokenLength)));
    }

    EditMap edits;
    edits.add(file, Replacement{.offset = deletion->begin, .length = deletion->end - deletion->begin, .newText = ""});
    if (request.naive) {
        return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
    }
    if (auto refusal = verifyCompiles(workspace, edits, "removing the dead assignment")) {
        return refuse(*refusal);
    }
    {
        auto overlay = applyEdits(workspace, edits);
        auto parsedAfter = parse(workspace, overlay);
        auto after = collectBindings(workspace, parsedAfter);
        BindingExpectations expectations;
        expectations.isDropped = [&](const BindingKey &key, const DeclIdentity &) {
            return key.location.file == deletion->file && deletion->begin <= key.location.offset &&
                   key.location.offset < deletion->end;
        };
        if (auto difference = compareBindings(loaded.units, after, edits, expectations)) {
            return refuse(makeRefusal(
                codes::BindingWouldChange,
                "After removing the statement, a reference would bind differently: " + difference->description + ".",
                rangeOf(workspace, edits.unmap(difference->location))));
        }
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, edits));
}

} // namespace riktig
