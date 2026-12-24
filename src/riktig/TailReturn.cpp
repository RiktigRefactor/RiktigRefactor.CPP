#include "TailReturn.h"

#include "RefusalCodes.h"
#include "SelectionAnalysis.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/Attr.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/AST/StmtCXX.h"
#include "clang/Analysis/CFG.h"
#include "llvm/ADT/SmallPtrSet.h"

#include <algorithm>
#include <map>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

// Visits what runs as part of the function itself: not the bodies of lambdas, blocks and local classes.
template <class Derived> class OwnCodeVisitor : public RecursiveASTVisitor<Derived> {
    friend Derived;
    OwnCodeVisitor() = default;

  public:
    bool TraverseLambdaExpr(LambdaExpr * /*unused*/) { return true; }
    bool TraverseBlockExpr(BlockExpr * /*unused*/) { return true; }
    bool TraverseCXXRecordDecl(CXXRecordDecl * /*unused*/) { return true; }
};

// The temporaries whose lifetime the variable extends to its own.
std::vector<QualType> typesOfExtendedTemporaries(const VarDecl *variable) {
    struct Finder : RecursiveASTVisitor<Finder> {
        std::vector<QualType> types;
        bool VisitMaterializeTemporaryExpr(MaterializeTemporaryExpr *temporary) {
            if (temporary->getExtendingDecl()) {
                types.push_back(temporary->getType());
            }
            return true;
        }
    } finder;
    if (variable->getInit()) {
        finder.TraverseStmt(const_cast<Expr *>(variable->getInit()));
    }
    return finder.types;
}

// Whether the type is the named template of the standard library, not specialized by the program.
bool isStandard(QualType type, llvm::StringRef name) {
    const auto *specialization = dyn_cast_or_null<ClassTemplateSpecializationDecl>(type->getAsCXXRecordDecl());
    return specialization && specialization->isInStdNamespace() && specialization->getIdentifier() &&
           specialization->getName() == name && specialization->getSpecializationKind() != TSK_ExplicitSpecialization;
}

// Whether destroying an object of the type only frees what the object itself owns, so that it reads nothing that a
// pointer kept elsewhere refers to.
bool isDestroyedWithoutReadingOtherObjects(QualType type) {
    // Each with the position of the template argument whose code runs to free what the object owns, and the one
    // type that it is known to be harmless for. A program's own deleter or allocator can read anything.
    struct Freer {
        unsigned position;
        llvm::StringRef name;
    };
    static const std::map<std::string, std::optional<Freer>> ownersOfTheirElements{
        {"basic_string", Freer{.position = 2, .name = "allocator"}},
        {"vector", Freer{.position = 1, .name = "allocator"}},
        {"deque", Freer{.position = 1, .name = "allocator"}},
        {"list", Freer{.position = 1, .name = "allocator"}},
        {"forward_list", Freer{.position = 1, .name = "allocator"}},
        {"set", Freer{.position = 2, .name = "allocator"}},
        {"multiset", Freer{.position = 2, .name = "allocator"}},
        {"map", Freer{.position = 3, .name = "allocator"}},
        {"multimap", Freer{.position = 3, .name = "allocator"}},
        {"unordered_set", Freer{.position = 3, .name = "allocator"}},
        {"unordered_multiset", Freer{.position = 3, .name = "allocator"}},
        {"unordered_map", Freer{.position = 4, .name = "allocator"}},
        {"unordered_multimap", Freer{.position = 4, .name = "allocator"}},
        {"unique_ptr", Freer{.position = 1, .name = "default_delete"}},
        {"array", std::nullopt},
        {"pair", std::nullopt},
        {"tuple", std::nullopt},
        {"optional", std::nullopt},
        {"default_delete", std::nullopt},
        {"allocator", std::nullopt},
    };
    const auto *record = type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
    if (!record || (record->hasDefinition() && record->hasTrivialDestructor())) {
        return true;
    }
    const auto *specialization = dyn_cast<ClassTemplateSpecializationDecl>(record);
    if (!specialization || !record->isInStdNamespace() || !record->getIdentifier() ||
        specialization->getSpecializationKind() == TSK_ExplicitSpecialization) {
        return false;
    }
    auto owner = ownersOfTheirElements.find(record->getName().str());
    if (owner == ownersOfTheirElements.end()) {
        return false;
    }
    auto arguments = specialization->getTemplateArgs().asArray();
    if (const auto &freer = owner->second;
        freer &&
        (freer->position >= arguments.size() || arguments[freer->position].getKind() != TemplateArgument::Type ||
         !isStandard(arguments[freer->position].getAsType(), freer->name))) {
        return false;
    }
    auto isHarmless = [](const TemplateArgument &argument) {
        return argument.getKind() == TemplateArgument::Integral ||
               (argument.getKind() == TemplateArgument::Type &&
                isDestroyedWithoutReadingOtherObjects(argument.getAsType()));
    };
    return llvm::all_of(arguments, [&](const TemplateArgument &argument) {
        return argument.getKind() == TemplateArgument::Pack ? llvm::all_of(argument.pack_elements(), isHarmless)
                                                            : isHarmless(argument);
    });
}

bool isDestroyedWithoutReadingOtherObjects(const VarDecl *variable) {
    if (variable->hasAttr<CleanupAttr>()) {
        return false;
    }
    if (const auto *decomposition = dyn_cast<DecompositionDecl>(variable)) {
        for (const auto *binding : decomposition->bindings()) {
            if (const auto *holder = binding->getHoldingVar();
                holder && !isDestroyedWithoutReadingOtherObjects(holder)) {
                return false;
            }
        }
    }
    return (variable->getType()->isReferenceType() || isDestroyedWithoutReadingOtherObjects(variable->getType())) &&
           llvm::all_of(typesOfExtendedTemporaries(variable),
                        [](QualType type) { return isDestroyedWithoutReadingOtherObjects(type); });
}

bool hasDestructorThatCanThrow(QualType type) {
    const auto *record = type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
    if (!record || !record->hasDefinition() || record->hasTrivialDestructor()) {
        return false;
    }
    const auto *destructor = record->getDestructor();
    const auto *prototype = destructor ? destructor->getType()->getAs<FunctionProtoType>() : nullptr;
    return !prototype || isUnresolvedExceptionSpec(prototype->getExceptionSpecType()) || !prototype->isNothrow();
}

// Copying or moving one is the same bitwise copy, and no other constructor can be chosen for it.
bool isTriviallyCopiedAggregate(const ASTContext &context, QualType type) {
    const auto *record = type->getAsCXXRecordDecl();
    return record && record->isAggregate() && type.isTriviallyCopyableType(context);
}

bool isCopiedJustAsItIsMoved(const ASTContext &context, QualType type) {
    const auto *record = type->getAsCXXRecordDecl();
    return isTriviallyCopiedAggregate(context, type) && record->hasSimpleCopyConstructor() &&
           record->hasSimpleMoveConstructor();
}

const Stmt *withoutLabels(const Stmt *statement) {
    while (true) {
        if (const auto *label = dyn_cast<SwitchCase>(statement)) {
            statement = label->getSubStmt();
        } else if (const auto *label = dyn_cast<LabelStmt>(statement)) {
            statement = label->getSubStmt();
        } else {
            return statement;
        }
    }
}

// The function or the call operator of the lambda whose body the statement is in.
const FunctionDecl *functionAround(ASTContext &context, const Stmt *statement) {
    DynTypedNode node = DynTypedNode::create(*statement);
    while (true) {
        auto parents = context.getParents(node);
        if (parents.empty()) {
            return nullptr;
        }
        if (const auto *function = parents[0].get<FunctionDecl>()) {
            return function;
        }
        if (const auto *lambda = parents[0].get<LambdaExpr>(); lambda && node.get<Stmt>() == lambda->getBody()) {
            return lambda->getCallOperator();
        }
        node = parents[0];
    }
}

const DeclRefExpr *variableNamedBy(const Expr *expression) {
    return expression ? dyn_cast<DeclRefExpr>(expression->IgnoreUnlessSpelledInSource()->IgnoreParens()) : nullptr;
}

// Whether the address of the variable that the reference names could be kept, rather than only its value read,
// copied trivially or assigned.
bool letsTheAddressEscape(ASTContext &context, const DeclRefExpr *reference) {
    const Stmt *current = reference;
    while (true) {
        auto parents = context.getParents(*current);
        const auto *parent = parents.size() == 1 ? parents[0].get<Stmt>() : nullptr;
        if (!parent) {
            return true;
        }
        if (const auto *cast = dyn_cast<ImplicitCastExpr>(parent)) {
            if (cast->getCastKind() == CK_LValueToRValue) {
                return false;
            }
            if (cast->getCastKind() == CK_ArrayToPointerDecay) {
                auto users = context.getParents(*cast);
                const auto *subscript = users.size() == 1 ? users[0].get<ArraySubscriptExpr>() : nullptr;
                if (!subscript) {
                    return true;
                }
                current = subscript;
                continue;
            }
            if (cast->getCastKind() != CK_NoOp) {
                return true;
            }
        } else if (const auto *member = dyn_cast<MemberExpr>(parent)) {
            if (!isa<FieldDecl>(member->getMemberDecl())) {
                return true;
            }
        } else if (const auto *construction = dyn_cast<CXXConstructExpr>(parent)) {
            const auto *constructor = construction->getConstructor();
            return !constructor->isCopyOrMoveConstructor() || !constructor->isTrivial();
        } else if (const auto *binary = dyn_cast<BinaryOperator>(parent)) {
            if (!binary->isAssignmentOp()) {
                return true;
            }
        } else if (const auto *unary = dyn_cast<UnaryOperator>(parent)) {
            if (!unary->isIncrementDecrementOp()) {
                return true;
            }
            if (unary->isPostfix()) {
                return false;
            }
        } else if (!isa<ParenExpr, FullExpr>(parent)) {
            return !isa<CompoundStmt, ReturnStmt, IfStmt, ForStmt, WhileStmt, DoStmt, SwitchCase>(parent);
        }
        current = parent;
    }
}

// Whether the type mentions, also as a template argument, a type that is local to a function or has no name.
bool mentionsLocalOrUnnamedType(QualType type) {
    struct Finder : RecursiveASTVisitor<Finder> {
        bool found = false;
        bool VisitTypedefType(TypedefType *alias) {
            found = found || alias->getDecl()->getDeclContext()->isFunctionOrMethod();
            return true;
        }
        bool VisitTagType(TagType *tagType) {
            const auto *tag = tagType->getDecl();
            const auto *record = dyn_cast<CXXRecordDecl>(tag);
            found = found || (record && record->isLambda()) || tag->getParentFunctionOrMethod() ||
                    (!tag->getIdentifier() && !tag->getTypedefNameForAnonDecl());
            if (const auto *specialization = dyn_cast<ClassTemplateSpecializationDecl>(tag)) {
                for (const auto &argument : specialization->getTemplateArgs().asArray()) {
                    TraverseTemplateArgument(argument);
                }
            }
            return true;
        }
    } finder;
    finder.TraverseType(type);
    finder.TraverseType(type.getCanonicalType());
    return finder.found;
}

// Deduction can give `long` or `long long` on this target and another type on another one, and types that the program
// has no name for.
bool isDeducedTypeThatDependsOnTheTarget(QualType type) {
    while (type->isPointerType() || type->isReferenceType()) {
        type = type->getPointeeType();
    }
    if (isa<PredefinedSugarType>(type.getTypePtr())) {
        return true;
    }
    const auto *builtin = dyn_cast<BuiltinType>(type.getTypePtr());
    if (!builtin) {
        return false;
    }
    switch (builtin->getKind()) {
    case BuiltinType::Long:
    case BuiltinType::ULong:
    case BuiltinType::LongLong:
    case BuiltinType::ULongLong:
    case BuiltinType::NullPtr:
        return true;
    default:
        return false;
    }
}

} // namespace

std::vector<const ReturnStmt *> returnsOfTheEnclosingFunction(const Stmt *statement) {
    struct Finder : OwnCodeVisitor<Finder> {
        std::vector<const ReturnStmt *> found;
        bool VisitReturnStmt(ReturnStmt *statement) {
            found.push_back(statement);
            return true;
        }
    } finder;
    finder.TraverseStmt(const_cast<Stmt *>(statement));
    return finder.found;
}

bool canRunOffTheEnd(ASTContext &context, const FunctionDecl *function, const std::vector<const Stmt *> &statements) {
    if (statements.empty()) {
        return true;
    }
    llvm::SmallVector<Stmt *> body;
    for (const auto *statement : statements) {
        body.push_back(const_cast<Stmt *>(statement));
    }
    auto *block = CompoundStmt::Create(context, body, FPOptionsOverride(), statements.front()->getBeginLoc(),
                                       statements.back()->getEndLoc());
    CFG::BuildOptions options;
    options.PruneTriviallyFalseEdges = true;
    options.AddEHEdges = false;
    options.AddImplicitDtors = true;
    options.AddTemporaryDtors = true;
    options.AssumeReachableDefaultInSwitchStatements = true;
    auto graph = CFG::buildCFG(function, block, &context, options);
    if (!graph) {
        return true;
    }
    // Without edges for exceptions, nothing leads to the handlers of a `try`, so they are taken as reachable.
    llvm::SmallPtrSet<const CFGBlock *, 32> reachable;
    llvm::SmallVector<const CFGBlock *> pending{&graph->getEntry()};
    pending.append(graph->try_blocks_begin(), graph->try_blocks_end());
    while (!pending.empty()) {
        const auto *current = pending.pop_back_val();
        if (!reachable.insert(current).second) {
            continue;
        }
        for (const auto &successor : current->succs()) {
            if (const auto *next = successor.getReachableBlock()) {
                pending.push_back(next);
            }
        }
    }
    return llvm::any_of(graph->getExit().preds(), [&](const CFGBlock::AdjacentBlock &predecessor) {
        const auto *last = predecessor.getReachableBlock();
        if (!last || !reachable.contains(last) || last->hasNoReturnElement() ||
            isa_and_nonnull<CXXTryStmt>(last->getTerminatorStmt())) {
            return false;
        }
        return llvm::none_of(*last, [](const CFGElement &element) {
            auto statement = element.getAs<CFGStmt>();
            return statement && isa<ReturnStmt, CXXThrowExpr>(statement->getStmt());
        });
    });
}

void SelectionAnalysis::findReturns() {
    if (expression_ || !enclosingFunction_ || block_ != enclosingBody_ || !selectionEndsBlock_) {
        return;
    }
    for (const auto *statement : statements_) {
        for (const auto *found : returnsOfTheEnclosingFunction(statement)) {
            returns_.push_back(found);
        }
    }
}

bool SelectionAnalysis::callIsReturned() const {
    return returnsFromTheEnclosingFunction() && !isa<CXXConstructorDecl, CXXDestructorDecl>(enclosingFunction_);
}

void SelectionAnalysis::checkReturns() {
    checkThrownVariables();
    if (!returns_.empty()) {
        checkReturnType();
        if (!returnedType_->isVoidType() && canRunOffTheEnd(*context_, enclosingFunction_, statements_)) {
            breakPrecondition(codes::MissingReturn,
                              "A path through the selection can reach its end without a `return`: the enclosing "
                              "function returns a value, and running off the end of the new " +
                                  callable_ + " would not return the same one.",
                              statements_.back()->getBeginLoc(), "End every path with a `return` or a `throw`.");
        }
        checkReturnedVariables();
        checkCopyElision();
        checkDestructorsThatThrowAfterTheResult();
    }
    checkStorageReadByOuterDestructors();
}

std::optional<DeclIdentity> SelectionAnalysis::copyInsteadOfMove(const BindingKey &key,
                                                                 const DeclIdentity &identity) const {
    llvm::StringRef tag = identity.tag;
    if (key.role != "construct" || !copiedInsteadOfMoved_.contains(key.location) ||
        !tag.consume_back(":implicit:move-constructor")) {
        return std::nullopt;
    }
    return DeclIdentity{.location = identity.location, .tag = tag.str() + ":implicit:copy-constructor"};
}

bool SelectionAnalysis::isInMoveConstructorNoLongerUsed(const EditMap &edits, const BindingKey &keyAfter) const {
    return keyAfter.role == "type" && llvm::any_of(classesCopiedInsteadOfMoved_, [&](const DeclIdentity &identity) {
               return moved(edits, identity).location == keyAfter.location;
           });
}

std::optional<RefusalReason> SelectionAnalysis::verifyReturns(const FunctionDecl *newCallable) const {
    auto range = rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_);
    auto expected = returnedType_.getCanonicalType().getAsString();
    auto actual = newCallable->getReturnType().getCanonicalType().getAsString();
    if (expected != actual) {
        return makeRefusal(codes::InternalVerificationFailed,
                           "The tool's check of its own result failed, which is a bug in the tool; please report it. "
                           "The new " +
                               callable_ + " returns " + actual + " instead of " + expected + ".",
                           range);
    }
    // A condition that was a constant in the enclosing function is not one when it reads a parameter.
    const auto *body = dyn_cast_or_null<CompoundStmt>(newCallable->getBody());
    if (!returnedType_->isVoidType() &&
        (!body || canRunOffTheEnd(newCallable->getASTContext(), newCallable, {body->body_begin(), body->body_end()}))) {
        return makeRefusal(
            codes::MissingReturn,
            "Every path through the selection returns only because a variable is a constant; in the new " + callable_ +
                " it is a parameter, so the compiler would see a path that does not return.",
            range);
    }
    return std::nullopt;
}

std::optional<RefusalReason> SelectionAnalysis::verifyEndOfTheEnclosingFunction(ASTContext &contextAfter,
                                                                                const CallExpr *call) const {
    bool mayRunOffItsEnd = enclosingFunction_->isMain() ||
                           (enclosingFunction_->getReturnType()->isVoidType() && !enclosingFunction_->isNoReturn());
    if (returnsFromTheEnclosingFunction() || mayRunOffItsEnd ||
        canRunOffTheEnd(*context_, enclosingFunction_, {enclosingBody_})) {
        return std::nullopt;
    }
    // Clang infers that a function it has seen the body of never returns; other compilers don't.
    for (auto *declaration : call->getDirectCallee()->redecls()) {
        declaration->dropAttr<InferredNoReturnAttr>();
    }
    const auto *functionAfter = functionAround(contextAfter, call);
    if (functionAfter && !canRunOffTheEnd(contextAfter, functionAfter, {functionAfter->getBody()})) {
        return std::nullopt;
    }
    return makeRefusal(
        codes::MissingReturn,
        "The enclosing function ends in the selection, without a `return`, and a compiler can't see that "
        "the call of the new " +
            callable_ + " ends it too: it would see a path that runs off the end of the function.",
        rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_));
}

void SelectionAnalysis::checkReturnType() {
    auto type = enclosingFunction_->getReturnType();
    bool isDeduced = enclosingFunction_->getDeclaredReturnType()->getContainedAutoType() != nullptr;
    if (isDeduced) {
        if (const auto *deduced = dyn_cast<AutoType>(type.getTypePtr());
            deduced && !deduced->getDeducedType().isNull()) {
            type = deduced->getDeducedType();
        } else if (type->getContainedAutoType()) {
            type = type.getCanonicalType();
        }
    }
    returnedType_ = type;
    auto written = mentionsLocalOrUnnamedType(type) || (isDeduced && isDeducedTypeThatDependsOnTheTarget(type))
                       ? std::nullopt
                       : declarationOfType(type, "");
    if (!written) {
        breakPrecondition(codes::TypeNotNameable,
                          "The return type of the enclosing function can't be written out as that of the new " +
                              callable_ + ".",
                          returns_.front()->getBeginLoc());
    }
    returnedTypeAsWritten_ = written.value_or("auto");
    if (!isDeduced) {
        return;
    }
    // Where the new function is defined, or before the first `return` in it, the deduced type is not known.
    struct Finder : RecursiveASTVisitor<Finder> {
        const FunctionDecl *function = nullptr;
        SourceLocation found;
        void check(const ValueDecl *used, SourceLocation location) {
            if (used->getCanonicalDecl() == function->getCanonicalDecl()) {
                found = location;
            }
        }
        bool VisitDeclRefExpr(DeclRefExpr *reference) {
            check(reference->getDecl(), reference->getLocation());
            return true;
        }
        bool VisitMemberExpr(MemberExpr *member) {
            check(member->getMemberDecl(), member->getMemberLoc());
            return true;
        }
    } finder;
    finder.function = enclosingFunction_;
    for (const auto *statement : statements_) {
        finder.TraverseStmt(const_cast<Stmt *>(statement));
    }
    if (finder.found.isValid()) {
        breakPrecondition(codes::UsesLocalDeclaration,
                          "The selection uses the enclosing function, whose return type is deduced and is not known "
                          "yet where the new " +
                              callable_ + " is.",
                          finder.found, "Write the return type of the enclosing function.");
    }
}

// A named operand of `return` or `throw` is moved from when it is a variable of the function itself, not when it is the
// reference parameter that takes its place.
void SelectionAnalysis::checkOperandThatIsMovedFrom(const Expr *operand, QualType result) {
    const auto *reference = variableNamedBy(operand);
    const auto *variable = reference ? dyn_cast<VarDecl>(reference->getDecl()) : nullptr;
    auto parameter =
        llvm::find_if(parameters_, [&](const ExtractedParameter &candidate) { return candidate.variable == variable; });
    if (!variable || parameter == parameters_.end() || !parameter->byReference ||
        variable->getType()->isLValueReferenceType()) {
        return;
    }
    auto type = variable->getType().getNonReferenceType();
    if (!type->isRecordType() && !result->isRecordType() && !result->isReferenceType()) {
        return;
    }
    if (clang::ASTContext::hasSameUnqualifiedType(type, result) && isCopiedJustAsItIsMoved(*context_, type) &&
        !addressCanBeKept(variable)) {
        if (auto offset = fileOffsetOf(context_->getSourceManager(), reference->getLocation())) {
            copiedInsteadOfMoved_.insert(*offset);
            classesCopiedInsteadOfMoved_.insert(identityOf(type->getAsCXXRecordDecl()));
        }
        return;
    }
    breakPrecondition(codes::TargetTypedExpression,
                      "`" + variable->getNameAsString() +
                          "` is moved from, or built in place as the result, where the enclosing function returns "
                          "or throws it; the new " +
                          callable_ + " would have a reference to it, and copy it.",
                      reference->getLocation());
}

void SelectionAnalysis::checkThrownVariables() {
    struct Finder : OwnCodeVisitor<Finder> {
        std::vector<const Expr *> thrown;
        bool VisitCXXThrowExpr(CXXThrowExpr *expression) {
            if (expression->getSubExpr()) {
                thrown.push_back(expression->getSubExpr());
            }
            return true;
        }
    } finder;
    finder.TraverseStmt(const_cast<Expr *>(expression_));
    for (const auto *statement : statements_) {
        finder.TraverseStmt(const_cast<Stmt *>(statement));
    }
    for (const auto *operand : finder.thrown) {
        checkOperandThatIsMovedFrom(operand, operand->getType());
    }
}

void SelectionAnalysis::checkReturnedVariables() {
    struct Finder : OwnCodeVisitor<Finder> {
        SourceLocation mustTail;
        bool VisitAttributedStmt(AttributedStmt *statement) {
            if (llvm::any_of(statement->getAttrs(),
                             [](const Attr *attribute) { return isa<MustTailAttr>(attribute); })) {
                mustTail = statement->getBeginLoc();
            }
            return true;
        }
    } finder;
    for (const auto *statement : statements_) {
        finder.TraverseStmt(const_cast<Stmt *>(statement));
    }
    if (finder.mustTail.isValid()) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection has a `musttail` call, which needs the signature and the stack frame of the "
                          "enclosing function.",
                          finder.mustTail);
    }
    for (const auto *statement : returns_) {
        checkOperandThatIsMovedFrom(statement->getRetValue(), returnedType_);
        checkBracedConstants(statement);
    }
}

void SelectionAnalysis::checkBracedConstants(const ReturnStmt *statement) {
    struct Finder : RecursiveASTVisitor<Finder> {
        std::vector<const DeclRefExpr *> inBraces;
        int braceDepth = 0;
        bool inside(bool isBraced, llvm::function_ref<bool()> traverse) {
            braceDepth += isBraced ? 1 : 0;
            bool result = traverse();
            braceDepth -= isBraced ? 1 : 0;
            return result;
        }
        bool TraverseInitListExpr(InitListExpr *list) {
            return inside(true, [&] { return RecursiveASTVisitor::TraverseInitListExpr(list); });
        }
        bool TraverseCXXConstructExpr(CXXConstructExpr *construction) {
            return inside(construction->isListInitialization(),
                          [&] { return RecursiveASTVisitor::TraverseCXXConstructExpr(construction); });
        }
        bool TraverseCXXTemporaryObjectExpr(CXXTemporaryObjectExpr *construction) {
            return inside(construction->isListInitialization(),
                          [&] { return RecursiveASTVisitor::TraverseCXXTemporaryObjectExpr(construction); });
        }
        bool VisitDeclRefExpr(DeclRefExpr *reference) {
            if (braceDepth > 0) {
                inBraces.push_back(reference);
            }
            return true;
        }
    } finder;
    finder.TraverseStmt(const_cast<ReturnStmt *>(statement));
    for (const auto *reference : finder.inBraces) {
        const auto *variable = dyn_cast<VarDecl>(reference->getDecl());
        if (variable && variable->hasLocalStorage() && !isInSelection(variable->getLocation()) &&
            variable->isUsableInConstantExpressions(*context_)) {
            breakPrecondition(codes::TargetTypedExpression,
                              "`" + variable->getNameAsString() +
                                  "` is a constant in a braced list that is returned, where a constant may be "
                                  "converted to a narrower type; in the new " +
                                  callable_ + " it would be a parameter, which is not a constant.",
                              reference->getLocation());
        }
    }
}

void SelectionAnalysis::checkCopyElision() {
    if (!returnedType_->isRecordType()) {
        return;
    }
    if (!context_->getLangOpts().CPlusPlus17) {
        breakPrecondition(codes::CopyElision,
                          "The enclosing function returns an object of a class, and before C++17 returning the result "
                          "of the new " +
                              callable_ + " may copy or move it once more.",
                          returns_.front()->getBeginLoc());
        return;
    }
    if (returnsOfTheEnclosingFunction(enclosingBody_).size() == returns_.size()) {
        return;
    }
    for (const auto *statement : returns_) {
        const auto *reference = variableNamedBy(statement->getRetValue());
        const auto *variable = reference ? dyn_cast<VarDecl>(reference->getDecl()) : nullptr;
        if (!variable || !variable->hasLocalStorage() || !isInSelection(variable->getLocation()) ||
            !variable->getType()->isRecordType()) {
            continue;
        }
        if (!isTriviallyCopiedAggregate(*context_, variable->getType()) || addressCanBeKept(variable)) {
            breakPrecondition(codes::CopyElision,
                              "The enclosing function has a `return` before the selection, which can keep the compiler "
                              "from building `" +
                                  variable->getNameAsString() + "` in place as the result; in the new " + callable_ +
                                  " nothing does, so a move of it could disappear.",
                              reference->getLocation());
        }
    }
}

bool SelectionAnalysis::addressCanBeKept(const VarDecl *variable) {
    struct Finder : RecursiveASTVisitor<Finder> {
        ASTContext *context = nullptr;
        const VarDecl *variable = nullptr;
        bool found = false;
        bool VisitDeclRefExpr(DeclRefExpr *reference) {
            found = found || (reference->getDecl() == variable && letsTheAddressEscape(*context, reference));
            return true;
        }
        bool VisitLambdaExpr(LambdaExpr *lambda) {
            for (const auto &capture : lambda->captures()) {
                found = found || (capture.capturesVariable() && capture.getCaptureKind() == LCK_ByRef &&
                                  capture.getCapturedVar() == variable);
            }
            return true;
        }
    } finder;
    finder.context = context_;
    finder.variable = variable;
    finder.TraverseStmt(const_cast<Stmt *>(enclosingBody_));
    return finder.found || constructionCanKeepItsAddress(variable->getInit());
}

void SelectionAnalysis::checkDestructorsThatThrowAfterTheResult() {
    struct Finder : OwnCodeVisitor<Finder> {
        SourceLocation throwingDestruction;
        bool VisitVarDecl(VarDecl *variable) {
            if (variable->hasLocalStorage()) {
                check(variable->getType(), variable->getLocation());
            }
            return true;
        }
        bool VisitCXXBindTemporaryExpr(CXXBindTemporaryExpr *temporary) {
            check(temporary->getType(), temporary->getBeginLoc());
            return true;
        }
        void check(QualType type, SourceLocation location) {
            if (throwingDestruction.isInvalid() && hasDestructorThatCanThrow(type)) {
                throwingDestruction = location;
            }
        }
    } finder;
    for (const auto *statement : statements_) {
        finder.TraverseStmt(const_cast<Stmt *>(statement));
    }
    const auto *returnedClass = returnedType_->getAsCXXRecordDecl();
    if (returnedClass && !returnedClass->hasTrivialDestructor() && finder.throwingDestruction.isValid()) {
        breakPrecondition(
            codes::DestructorTiming,
            "An object in the selection has a destructor that can throw after the result is built; the "
            "result could then be destroyed before, instead of after, the enclosing function's variables.",
            finder.throwingDestruction);
    }
}

void SelectionAnalysis::checkStorageReadByOuterDestructors() {
    if (expression_ || !selectionEndsBlock_ || !enclosingFunction_) {
        return;
    }
    struct Finder : OwnCodeVisitor<Finder> {
        std::vector<const VarDecl *> variables;
        bool VisitVarDecl(VarDecl *variable) {
            if (variable->hasLocalStorage()) {
                variables.push_back(variable);
            }
            return true;
        }
    } finder;
    for (const auto *statement : statements_) {
        finder.TraverseStmt(const_cast<Stmt *>(statement));
    }

    // The objects declared before the selection in its block are destroyed after the call, where the storage of the
    // selection's variables has ended.
    const VarDecl *destroyedLater = nullptr;
    auto consider = [&](const VarDecl *variable) {
        if (!destroyedLater && variable->hasLocalStorage() && !isDestroyedWithoutReadingOtherObjects(variable)) {
            destroyedLater = variable;
        }
    };
    if (block_ == enclosingBody_) {
        llvm::for_each(enclosingFunction_->parameters(), consider);
    }
    for (const auto *statement : block_->body()) {
        if (statement == statements_.front()) {
            break;
        }
        if (const auto *declarations = dyn_cast<DeclStmt>(withoutLabels(statement))) {
            for (const auto *declaration : declarations->decls()) {
                if (const auto *variable = dyn_cast<VarDecl>(declaration)) {
                    consider(variable);
                }
            }
        }
    }
    if (!destroyedLater) {
        return;
    }
    auto refuse = [&](const std::string &what, SourceLocation location) {
        breakPrecondition(
            codes::DestructorTiming,
            "The address of " + what + " could be kept and used when `" + destroyedLater->getNameAsString() +
                "` is destroyed, and its storage would already have ended when the new " + callable_ + " returned.",
            location);
    };
    for (const auto *variable : finder.variables) {
        // An object whose destructor does something is gone before the outer ones in the enclosing function too.
        bool holdsStorageToTheEnd = !typesOfExtendedTemporaries(variable).empty() ||
                                    (!variable->getType()->isReferenceType() && !variable->needsDestruction(*context_));
        if (holdsStorageToTheEnd && addressCanBeKept(variable)) {
            refuse("`" + variable->getNameAsString() + "`", variable->getLocation());
        }
    }
    const auto *returnedClass = returns_.empty() ? nullptr : returnedType_->getAsCXXRecordDecl();
    if (returnedClass && returnedClass->canPassInRegisters()) {
        for (const auto *statement : returns_) {
            if (constructionCanKeepItsAddress(statement->getRetValue())) {
                refuse("the returned object, which can be returned in registers as a copy,", statement->getBeginLoc());
            }
        }
    }
}

} // namespace riktig
