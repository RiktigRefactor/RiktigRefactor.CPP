#include "ExtractMethod.h"

#include "NameChecks.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "Support.h"
#include "Verification.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTLambda.h"
#include "clang/AST/Attr.h"
#include "clang/AST/DeclFriend.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/ParentMapContext.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/CharInfo.h"
#include "clang/Basic/PartialDiagnostic.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Lex/Lexer.h"
#include "clang/Lex/Preprocessor.h"

#include <set>

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

namespace {

// Names that the language, the standard library or a common framework looks up without the program spelling them
// at the place of use: entry points, the range and tuple protocols, coroutine promises, and customization points
// found by argument-dependent lookup.
const std::set<std::string> &namesWithARoleByConvention() {
    static const std::set<std::string> names{
        "main",
        "wmain",
        "WinMain",
        "wWinMain",
        "DllMain",
        "begin",
        "end",
        "cbegin",
        "cend",
        "rbegin",
        "rend",
        "crbegin",
        "crend",
        "size",
        "ssize",
        "data",
        "empty",
        "swap",
        "get",
        "tuple_size",
        "tuple_element",
        "await_ready",
        "await_suspend",
        "await_resume",
        "await_transform",
        "initial_suspend",
        "final_suspend",
        "return_void",
        "return_value",
        "yield_value",
        "promise_type",
        "hash_value",
        "iter_move",
        "iter_swap",
        "tag_invoke",
        "to_json",
        "from_json",
        "to_string",
        "format_as",
        "format",
        "parse",
        "what",
        "PrintTo",
        "SetUp",
        "TearDown",
        "TestBody",
        "get_return_object",
        "unhandled_exception",
        "get_return_object_on_allocation_failure",
        "intrusive_ptr_add_ref",
        "intrusive_ptr_release",
        // Serialization libraries (Boost.Serialization, cereal) call these members through a class that the
        // serialized class befriends, so a private member with the name is found.
        "serialize",
        "save",
        "load",
        "save_minimal",
        "load_minimal",
        "load_and_construct",
        "save_construct_data",
        "load_construct_data",
        "prologue",
        "epilogue",
        "AbslHashValue",
        "AbslStringify",
        "AbslParseFlag",
        "AbslUnparseFlag",
        "qHash",
        "range_begin",
        "range_end",
    };
    return names;
}

struct TokenBefore {
    bool exists = false;
    tok::TokenKind kind = tok::unknown;
    unsigned offset = 0;
    bool onDirectiveLine = false;
    std::string directive;
};

// The last token written before the offset, skipping comments.
TokenBefore lastTokenBefore(const std::string &text, unsigned offset, const LangOptions &options) {
    std::string prefix = text.substr(0, offset);
    Lexer lexer(SourceLocation::getFromRawEncoding(1), options, prefix.c_str(), prefix.c_str(),
                prefix.c_str() + prefix.size());
    lexer.SetCommentRetentionState(false);
    TokenBefore last;
    Token token;
    bool onDirectiveLine = false;
    bool expectDirectiveName = false;
    std::string directive;
    while (true) {
        lexer.LexFromRawLexer(token);
        if (token.is(tok::eof)) {
            return last;
        }
        unsigned tokenOffset = token.getLocation().getRawEncoding() - 1;
        if (token.isAtStartOfLine()) {
            onDirectiveLine = token.is(tok::hash);
            expectDirectiveName = onDirectiveLine;
            directive.clear();
        } else if (expectDirectiveName) {
            if (token.is(tok::raw_identifier)) {
                directive = prefix.substr(tokenOffset, token.getLength());
            }
            expectDirectiveName = false;
        }
        last = TokenBefore{
            .exists = true,
            .kind = token.getKind(),
            .offset = tokenOffset,
            .onDirectiveLine = onDirectiveLine,
            .directive = directive,
        };
    }
}

// Attributes of the enclosing function that say nothing about how its body is compiled or run, so code moved out of
// the body means the same without them.
bool isAttributeThatLeavesTheBodyAlone(const Attr *attribute) {
    if (attribute->isImplicit()) {
        return true;
    }
    switch (attribute->getKind()) {
    case attr::WarnUnusedResult:
    case attr::Unused:
    case attr::Deprecated:
    case attr::CXX11NoReturn:
    case attr::NoReturn:
    case attr::Override:
    case attr::Final:
    case attr::AlwaysInline:
    case attr::NoInline:
    case attr::Visibility:
    case attr::DLLExport:
    case attr::DLLImport:
    case attr::Used:
    case attr::Cold:
    case attr::Hot:
    case attr::AsmLabel:
    case attr::NoThrow:
        return true;
    default:
        return false;
    }
}

// What the selection uses that depends on where the code is: members and nested types of the enclosing function's
// class and of the classes related to it, and members that are not public.
class AccessNeeds : public RecursiveASTVisitor<AccessNeeds> {
  public:
    explicit AccessNeeds(const CXXRecordDecl *ownClass) : ownClass_(ownClass) {}

    [[nodiscard]] bool shouldVisitImplicitCode() const { return true; }

    bool VisitDeclRefExpr(DeclRefExpr *expression) {
        use(expression->getDecl());
        use(expression->getFoundDecl());
        return true;
    }
    bool VisitMemberExpr(MemberExpr *expression) {
        use(expression->getMemberDecl());
        use(expression->getFoundDecl().getDecl());
        return true;
    }
    bool VisitCXXConstructExpr(CXXConstructExpr *expression) {
        use(expression->getConstructor());
        return true;
    }
    bool VisitCXXBindTemporaryExpr(CXXBindTemporaryExpr *expression) {
        use(expression->getTemporary()->getDestructor());
        return true;
    }
    bool VisitCXXNewExpr(CXXNewExpr *expression) {
        use(expression->getOperatorNew());
        use(expression->getOperatorDelete());
        return true;
    }
    bool VisitCXXDeleteExpr(CXXDeleteExpr *expression) {
        use(expression->getOperatorDelete());
        if (auto destroyed = expression->getDestroyedType(); !destroyed.isNull()) {
            useDestructorOf(destroyed);
        }
        return true;
    }
    bool VisitVarDecl(VarDecl *variable) {
        useDestructorOf(variable->getType());
        return true;
    }
    bool VisitCastExpr(CastExpr *expression) {
        for (const auto *base : expression->path()) {
            if (base->getAccessSpecifier() != AS_public) {
                usesInaccessibleBase = true;
            }
        }
        return true;
    }
    bool VisitTagTypeLoc(TagTypeLoc type) {
        use(type.getDecl());
        return true;
    }
    bool VisitTypedefTypeLoc(TypedefTypeLoc type) {
        use(type.getTypePtr()->getDecl());
        return true;
    }

    void use(const Decl *declaration) {
        const auto *named = dyn_cast_or_null<NamedDecl>(declaration);
        for (const Decl *current = declaration; current;) {
            const DeclContext *scope = current->getDeclContext();
            if (!scope) {
                return;
            }
            if (const auto *record = dyn_cast<CXXRecordDecl>(scope)) {
                bool related = isRelatedToOwnClass(record);
                if (current->getAccess() == AS_private || current->getAccess() == AS_protected) {
                    if (!usesNonPublic && named) {
                        nonPublicName = named->getNameAsString();
                    }
                    usesNonPublic = true;
                    usesNonPublicOfAnotherClass = usesNonPublicOfAnotherClass || !related;
                }
                usesOwnClass = usesOwnClass || related;
            }
            if (scope->isFunctionOrMethod() || scope->isFileContext()) {
                return;
            }
            current = Decl::castFromDeclContext(scope);
        }
    }

    bool usesNonPublic = false;
    std::string nonPublicName;
    bool usesNonPublicOfAnotherClass = false;
    bool usesOwnClass = false;
    bool usesInaccessibleBase = false;

  private:
    void useDestructorOf(QualType type) {
        if (const auto *record = type->getBaseElementTypeUnsafe()->getAsCXXRecordDecl();
            record && record->hasDefinition()) {
            use(record->getDestructor());
        }
    }

    // The class itself, a base of it, a class around it, or a class nested in one of those.
    bool isRelatedToOwnClass(const CXXRecordDecl *record) const {
        if (!ownClass_) {
            return false;
        }
        for (const DeclContext *scope = record; scope; scope = scope->getParent()) {
            const auto *candidate = dyn_cast<CXXRecordDecl>(scope);
            if (!candidate) {
                continue;
            }
            if (candidate->getCanonicalDecl() == ownClass_->getCanonicalDecl()) {
                return true;
            }
            if (candidate->hasDefinition() && ownClass_->hasDefinition() && !candidate->isDependentContext() &&
                ownClass_->isDerivedFrom(candidate)) {
                return true;
            }
            for (const DeclContext *around = ownClass_->getParent(); around; around = around->getParent()) {
                if (const auto *enclosing = dyn_cast<CXXRecordDecl>(around);
                    enclosing && enclosing->getCanonicalDecl() == candidate->getCanonicalDecl()) {
                    return true;
                }
            }
        }
        return false;
    }

    const CXXRecordDecl *ownClass_;
};

bool isNamedInAFriendDeclaration(ASTContext &context, const FunctionDecl *function) {
    struct FriendFinder : RecursiveASTVisitor<FriendFinder> {
        const FunctionDecl *canonical = nullptr;
        bool found = false;
        bool VisitFriendDecl(FriendDecl *declaration) {
            if (const auto *named = declaration->getFriendDecl()) {
                if (const auto *befriended = named->getAsFunction();
                    befriended && befriended->getCanonicalDecl() == canonical) {
                    found = true;
                }
            }
            return true;
        }
    } finder;
    finder.canonical = function->getCanonicalDecl();
    finder.TraverseDecl(context.getTranslationUnitDecl());
    return finder.found || llvm::any_of(function->redecls(), [](const FunctionDecl *declaration) {
               return declaration->getFriendObjectKind() != Decl::FOK_None;
           });
}

// A using-directive, using-declaration or namespace alias at block scope: it changes what names mean in the code
// after it, and the new function would not have it.
SourceLocation blockScopeUsingBefore(const Stmt *body, const SourceManager &sourceManager, SourceLocation limit) {
    struct UsingFinder : RecursiveASTVisitor<UsingFinder> {
        const SourceManager *sourceManager = nullptr;
        SourceLocation limit;
        SourceLocation found;
        bool VisitDeclStmt(DeclStmt *statement) {
            for (const auto *declaration : statement->decls()) {
                if (isa<UsingDirectiveDecl, UsingDecl, UsingEnumDecl, NamespaceAliasDecl>(declaration) &&
                    found.isInvalid() && sourceManager->isBeforeInTranslationUnit(declaration->getLocation(), limit)) {
                    found = declaration->getLocation();
                }
            }
            return true;
        }
    } finder;
    finder.sourceManager = &sourceManager;
    finder.limit = limit;
    finder.TraverseStmt(const_cast<Stmt *>(body));
    return finder.found;
}

bool mentionsFunctionLocalTypedef(QualType type) {
    struct TypedefFinder : RecursiveASTVisitor<TypedefFinder> {
        bool found = false;
        bool VisitTypedefType(TypedefType *type) {
            if (type->getDecl()->getDeclContext()->isFunctionOrMethod()) {
                found = true;
            }
            return true;
        }
    } finder;
    finder.TraverseType(type);
    return finder.found;
}

AccessSpecifier accessInEffectBefore(const CXXRecordDecl *record, const Decl *stopAt) {
    AccessSpecifier access = record->isClass() ? AS_private : AS_public;
    for (const auto *declaration : record->decls()) {
        if (declaration == stopAt) {
            break;
        }
        if (const auto *label = dyn_cast<AccessSpecDecl>(declaration)) {
            access = label->getAccess();
        }
    }
    return access;
}

std::string spellingOf(AccessSpecifier access) {
    return access == AS_public ? "public" : access == AS_protected ? "protected" : "private";
}

// The indentation the class already uses for an access specifier, or that of the line the class starts on.
std::string accessSpecifierIndentation(ASTContext &context, const CXXRecordDecl *record, const std::string &file,
                                       const std::string &text) {
    for (const auto *declaration : record->decls()) {
        if (const auto *label = dyn_cast<AccessSpecDecl>(declaration)) {
            auto location = fileOffsetOfLocation(context, label->getAccessSpecifierLoc());
            if (location && location->file == file) {
                if (auto indentation = indentationIfFirstOnLine(text, location->offset)) {
                    return *indentation;
                }
            }
        }
    }
    auto begin = fileOffsetOfLocation(context, record->getBeginLoc());
    if (begin && begin->file == file) {
        auto lineStart = startOfLine(text, begin->offset);
        auto length = llvm::StringRef(text).substr(lineStart).find_first_not_of(" \t");
        return text.substr(lineStart, length == llvm::StringRef::npos ? 0 : length);
    }
    return "";
}

// A pointer to an array or to a function, whose type is written around the name it declares.
bool isWrittenAroundTheName(QualType type) {
    while (true) {
        if (type->isPointerType() || type->isReferenceType()) {
            type = type->getPointeeType();
        } else if (const auto *member = type->getAs<MemberPointerType>()) {
            type = member->getPointeeType();
        } else {
            return type->isFunctionType() || type->isArrayType();
        }
    }
}

// A function that is not constexpr, called wherever the selection completes, keeps it from ever being a constant
// expression; older compilers reject a constexpr function that calls one so. A call on only some paths, after a
// condition, leaves the other paths constant.
bool callsFunctionThatIsNotConstexprOnEveryPath(const Stmt *statement) {
    if (!statement || isa<LambdaExpr>(statement)) {
        return false;
    }
    if (const auto *call = dyn_cast<CallExpr>(statement)) {
        const auto *callee = call->getDirectCallee();
        if (callee && !callee->isConstexpr() && !callee->getBuiltinID()) {
            return true;
        }
    }
    if (const auto *construction = dyn_cast<CXXConstructExpr>(statement);
        construction && !construction->getConstructor()->isConstexpr()) {
        return true;
    }
    std::vector<const Stmt *> unconditional;
    if (const auto *conditional = dyn_cast<AbstractConditionalOperator>(statement)) {
        unconditional = {conditional->getCond()};
    } else if (const auto *binary = dyn_cast<BinaryOperator>(statement); binary && binary->isLogicalOp()) {
        unconditional = {binary->getLHS()};
    } else if (const auto *ifStatement = dyn_cast<IfStmt>(statement)) {
        unconditional = {ifStatement->getInit(), ifStatement->getConditionVariableDeclStmt(), ifStatement->getCond()};
    } else if (const auto *switchStatement = dyn_cast<SwitchStmt>(statement)) {
        unconditional = {
            switchStatement->getInit(),
            switchStatement->getConditionVariableDeclStmt(),
            switchStatement->getCond(),
        };
    } else if (const auto *whileStatement = dyn_cast<WhileStmt>(statement)) {
        unconditional = {whileStatement->getConditionVariableDeclStmt(), whileStatement->getCond()};
    } else if (const auto *forStatement = dyn_cast<ForStmt>(statement)) {
        unconditional = {
            forStatement->getInit(),
            forStatement->getConditionVariableDeclStmt(),
            forStatement->getCond(),
        };
    } else if (isa<DoStmt, CXXForRangeStmt, CXXTryStmt>(statement)) {
        // A loop body may run no times or stop early, and a handler runs only after a throw.
        return false;
    } else {
        unconditional.assign(statement->child_begin(), statement->child_end());
    }
    return llvm::any_of(unconditional, callsFunctionThatIsNotConstexprOnEveryPath);
}

// A name equal to the new name that a macro writes, by pasting tokens or in a definition outside the workspace,
// where the scan of the workspace's text does not see it; only declarations written in the given files are searched.
SourceLocation nameMadeByAMacro(ASTContext &context, const std::set<std::string> &files, llvm::StringRef name) {
    struct Finder : RecursiveASTVisitor<Finder> {
        llvm::StringRef name;
        SourceLocation found;
        void check(const DeclarationNameInfo &written) {
            const auto *identifier = written.getName().getAsIdentifierInfo();
            if (found.isInvalid() && written.getLoc().isMacroID() && identifier && identifier->getName() == name) {
                found = written.getLoc();
            }
        }
        bool VisitNamedDecl(NamedDecl *declaration) {
            check(DeclarationNameInfo(declaration->getDeclName(), declaration->getLocation()));
            return true;
        }
        bool VisitDeclRefExpr(DeclRefExpr *expression) {
            check(expression->getNameInfo());
            return true;
        }
        bool VisitOverloadExpr(OverloadExpr *expression) {
            check(expression->getNameInfo());
            return true;
        }
        bool VisitMemberExpr(MemberExpr *expression) {
            check(expression->getMemberNameInfo());
            return true;
        }
        bool VisitDependentScopeDeclRefExpr(DependentScopeDeclRefExpr *expression) {
            check(expression->getNameInfo());
            return true;
        }
        bool VisitCXXDependentScopeMemberExpr(CXXDependentScopeMemberExpr *expression) {
            check(expression->getMemberNameInfo());
            return true;
        }
    } finder;
    finder.name = name;
    const auto &sourceManager = context.getSourceManager();
    for (auto *declaration : context.getTranslationUnitDecl()->decls()) {
        auto location = fileOffsetOf(sourceManager, sourceManager.getExpansionLoc(declaration->getLocation()));
        if (location && files.contains(location->file)) {
            finder.TraverseDecl(declaration);
        }
    }
    return finder.found;
}

struct NewFunctionFinder : RecursiveASTVisitor<NewFunctionFinder> {
    const SourceManager *sourceManager = nullptr;
    std::string file;
    unsigned nameOffset = 0;
    unsigned callOffset = 0;
    const FunctionDecl *definition = nullptr;
    std::vector<const CallExpr *> callsAtCallOffset;

    bool VisitFunctionDecl(FunctionDecl *function) {
        auto location = fileOffsetOf(*sourceManager, function->getLocation());
        if (location && location->file == file && location->offset == nameOffset &&
            function->isThisDeclarationADefinition()) {
            definition = function;
        }
        return true;
    }
    bool VisitCallExpr(CallExpr *call) {
        auto begin = fileOffsetOf(*sourceManager, call->getBeginLoc());
        if (begin && begin->file == file && begin->offset == callOffset) {
            callsAtCallOffset.push_back(call);
        }
        return true;
    }
};

} // namespace

MethodPlanner::MethodPlanner(const Workspace &workspace, const ExtractMethodRequest &request)
    : SelectionAnalysis(workspace, request.file, request.from, request.to, "function"), newName_(request.newName) {}

std::optional<FileRange> MethodPlanner::selectionRange() const {
    return rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}, end_ - start_);
}

std::optional<RefusalReason> MethodPlanner::findNewHome() {
    auto cannotPlace = [&](std::string message) {
        return makeRefusal(codes::UnsupportedContext, std::move(message), selectionRange());
    };
    if (!enclosingBody_) {
        return brokenPrecondition_ ? *brokenPrecondition_
                                   : cannotPlace("The selection is not inside the body of a function.");
    }
    DynTypedNode node = DynTypedNode::create(*enclosingBody_);
    while (!function_) {
        auto parents = context_->getParents(node);
        if (parents.size() != 1) {
            return cannotPlace("The selection is not inside the body of a function.");
        }
        DynTypedNode parent = parents[0];
        if (const auto *function = parent.get<FunctionDecl>()) {
            if (node.get<Stmt>() != function->getBody()) {
                return cannotPlace("The selection is not inside the body of a function.");
            }
            if (isLambdaCallOperator(function)) {
                // A lambda's body is in its call operator, which is in its class, which is in the lambda expression.
                node = parent;
            } else {
                function_ = function;
            }
        } else if (const auto *record = parent.get<CXXRecordDecl>(); record && record->isLambda()) {
            node = parent;
        } else if (const auto *lambda = parent.get<LambdaExpr>()) {
            if (node.get<CXXRecordDecl>() || node.get<Stmt>() == lambda->getBody()) {
                enclosingLambdas_.push_back(lambda);
            }
            node = parent;
        } else if (parent.get<Stmt>()) {
            node = parent;
        } else if (const auto *variable = parent.get<VarDecl>(); variable && variable->isLocalVarDecl()) {
            node = parent;
        } else {
            return cannotPlace("The selection is not inside the body of a function; a default argument, a member "
                               "initializer and a default member initializer have no function to call from.");
        }
    }
    if (function_->isTemplated() || function_->getTemplateSpecializationKind() != TSK_Undeclared ||
        function_->getPrimaryTemplate()) {
        return cannotPlace("The enclosing function is a template or a specialization of one, which the tool does "
                           "not support yet.");
    }
    for (const DeclContext *scope = function_->getDeclContext(); scope; scope = scope->getParent()) {
        if (scope->isFunctionOrMethod()) {
            return cannotPlace("The enclosing function is a member of a local class, which no function outside it "
                               "can name.");
        }
        if (const auto *record = dyn_cast<CXXRecordDecl>(scope)) {
            if (record->isTemplated() || isa<ClassTemplateSpecializationDecl>(record)) {
                return cannotPlace("The enclosing function is a member of a class template, which the tool does not "
                                   "support yet.");
            }
            if (!record->getIdentifier() || record->isLambda()) {
                return cannotPlace("The enclosing function is a member of an unnamed class.");
            }
        }
    }
    auto functionRange = fileRangeOf(*context_, function_->getSourceRange());
    auto bodyRange = fileRangeOf(*context_, function_->getBody()->getSourceRange());
    if (!functionRange || functionRange->file != file_ || !bodyRange || bodyRange->file != file_) {
        return cannotPlace("The enclosing function is written by a macro.");
    }
    functionBegin_ = functionRange->begin;

    AccessNeeds access(dyn_cast<CXXMethodDecl>(function_) ? cast<CXXMethodDecl>(function_)->getParent() : nullptr);
    if (expression_) {
        access.TraverseStmt(const_cast<Expr *>(expression_));
    } else {
        for (const auto *statement : statements_) {
            access.TraverseStmt(const_cast<Stmt *>(statement));
        }
    }
    for (const auto *variable : passedVariables_) {
        if (const auto *tag = variable->getType().getNonReferenceType()->getBaseElementTypeUnsafe()->getAsTagDecl()) {
            access.use(tag);
        }
    }
    if (expression_) {
        if (const auto *tag = expression_->getType()->getBaseElementTypeUnsafe()->getAsTagDecl()) {
            access.use(tag);
        }
    }

    unsigned unitsThatSeeTheFile = 0;
    bool isMainFile = false;
    for (const auto &unit : translationUnits_) {
        unitsThatSeeTheFile += unitCovers(unit, file_);
        isMainFile = isMainFile || unit.mainFile == file_;
    }
    bool onlyOneUnitSeesTheFunction = isMainFile && unitsThatSeeTheFile == 1;

    const auto *method = dyn_cast<CXXMethodDecl>(function_);
    bool definedInClassBody = function_->getLexicalDeclContext()->isRecord();
    if (!method) {
        if (isa<LinkageSpecDecl>(function_->getLexicalDeclContext())) {
            return cannotPlace("The enclosing function is in a linkage specification, such as `extern \"C\"`, "
                               "which the new function before it would be in too.");
        }
        if (!function_->getLexicalDeclContext()->isFileContext()) {
            return cannotPlace("The enclosing function is a friend defined in a class, where a function declared "
                               "before it would become a member.");
        }
        form_ = Form::FreeFunction;
        if (!function_->getLexicalDeclContext()->Equals(function_->getDeclContext())) {
            breakPrecondition(codes::UnsupportedContext,
                              "The enclosing function is defined outside its namespace, where the new function "
                              "would be in another namespace.");
        }
        if (!onlyOneUnitSeesTheFunction) {
            breakPrecondition(codes::UnsupportedContext,
                              "The enclosing function is a free function in a header: a new function with internal "
                              "linkage would break the one-definition rule there, and one with external linkage "
                              "could collide with a name in another translation unit.");
        }
        if (access.usesNonPublic || access.usesInaccessibleBase) {
            breakPrecondition(
                codes::AccessWouldBeLost,
                "The selection uses " +
                    (access.usesNonPublic ? "`" + access.nonPublicName + "`" : std::string("a base class")) +
                    ", which is not public: the enclosing function has access as a friend, and the "
                    "new function would not.");
        }
    } else {
        class_ = method->getParent()->getDefinition();
        bool definedInItsNamespace =
            definedInClassBody || function_->getLexicalDeclContext()->Equals(class_->getEnclosingNamespaceContext());
        bool needsMember = needsThis_ || access.usesOwnClass || access.usesNonPublic || access.usesInaccessibleBase ||
                           definedInClassBody || !onlyOneUnitSeesTheFunction || !definedInItsNamespace ||
                           function_->isInlined();
        form_ = !needsMember         ? Form::FreeFunction
                : definedInClassBody ? Form::MemberDefinedInClass
                                     : Form::MemberDefinedOutOfClass;
        if (form_ != Form::FreeFunction && (access.usesNonPublicOfAnotherClass || access.usesInaccessibleBase) &&
            isNamedInAFriendDeclaration(*context_, function_)) {
            breakPrecondition(codes::AccessWouldBeLost,
                              "The selection uses a member that is not public, and a class names the enclosing "
                              "function as its friend: the new function would not have that access.");
        }
    }
    isStatic_ = !needsThis_;
    isInline_ = function_->isInlined();
    if (method && !isStatic_) {
        qualifiers_ = std::string(method->isConst() ? " const" : "") + (method->isVolatile() ? " volatile" : "");
    }
    const FunctionDecl *innermost =
        enclosingLambdas_.empty() ? function_ : enclosingLambdas_.front()->getCallOperator();
    constexprKeyword_ = innermost->isConsteval() ? "consteval " : innermost->isConstexpr() ? "constexpr " : "";

    if (auto refusal = placeDefinition()) {
        return refusal;
    }
    if (form_ == Form::MemberDefinedOutOfClass) {
        if (auto refusal = placeMemberDeclaration()) {
            return refusal;
        }
    }
    decideReturnType();
    checkReturnTypeCanBeDeduced();
    checkNewPlaceKeepsMeaning();
    return std::nullopt;
}

std::optional<RefusalReason> MethodPlanner::placeDefinition() {
    auto cannotPlace = [&](std::string message) {
        return makeRefusal(codes::UnsupportedContext, std::move(message), selectionRange());
    };
    auto indentation = indentationIfFirstOnLine(text_, functionBegin_);
    if (!indentation) {
        return cannotPlace("The enclosing function must start its line, so that the new function can go before it.");
    }
    functionIndentation_ = *indentation;
    indentationUnit_ = indentationUnit(functionIndentation_);
    if (const auto *body = dyn_cast<CompoundStmt>(function_->getBody()); body && !body->body_empty()) {
        auto first = fileOffsetOfLocation(*context_, body->body_front()->getBeginLoc());
        auto firstIndentation = first && first->file == file_ ? indentationIfFirstOnLine(text_, first->offset)
                                                              : std::optional<std::string>();
        if (firstIndentation && firstIndentation->size() > functionIndentation_.size() &&
            llvm::StringRef(*firstIndentation).starts_with(functionIndentation_)) {
            indentationUnit_ = firstIndentation->substr(functionIndentation_.size());
        }
    }
    insertAt_ = startOfLine(text_, functionBegin_);
    // Comments directly above the enclosing function stay with it.
    while (insertAt_ > 0) {
        unsigned previousLine = startOfLine(text_, insertAt_ - 1);
        auto line = llvm::StringRef(text_).slice(previousLine, insertAt_ - 1).trim();
        // A line continued from the one before it is part of a directive or of a longer comment.
        if (previousLine > 1 && llvm::StringRef(text_).substr(0, previousLine - 1).rtrim("\r").ends_with("\\")) {
            break;
        }
        if (line.starts_with("//")) {
            insertAt_ = previousLine;
            continue;
        }
        if (line.ends_with("*/")) {
            auto open = llvm::StringRef(text_).substr(0, insertAt_).rfind("/*");
            if (open != llvm::StringRef::npos && indentationIfFirstOnLine(text_, open)) {
                insertAt_ = startOfLine(text_, open);
                continue;
            }
        }
        break;
    }
    auto startsADeclaration = [&](const TokenBefore &before, bool inClassBody) {
        if (!before.exists) {
            return true;
        }
        if (before.onDirectiveLine) {
            if (before.directive == "pragma") {
                breakPrecondition(codes::DirectiveInTheWay,
                                  "A `#pragma` is written directly before the enclosing function, and the new "
                                  "function would come between them.");
            }
            return true;
        }
        return before.kind == tok::semi || before.kind == tok::r_brace || before.kind == tok::l_brace ||
               (inClassBody && before.kind == tok::colon);
    };
    const char *notUnderstood = "The tool does not understand what is written before the enclosing function, such "
                                "as an attribute or a linkage specification, so it can't put the new function there.";
    auto before = lastTokenBefore(text_, insertAt_, context_->getLangOpts());
    if (!startsADeclaration(before, form_ == Form::MemberDefinedInClass)) {
        return cannotPlace(notUnderstood);
    }
    if (form_ != Form::MemberDefinedInClass) {
        return std::nullopt;
    }
    auto opening = fileOffsetOfLocation(*context_, class_->getBraceRange().getBegin());
    if (!opening || opening->file != file_ ||
        hasPreprocessorDirective(llvm::StringRef(text_).slice(opening->offset, functionBegin_))) {
        breakPrecondition(codes::DirectiveInTheWay,
                          "A preprocessor directive is written in the class body before the enclosing function, so "
                          "the access in effect there could differ in another configuration, and the access the tool "
                          "writes around the new function would change it.");
    }
    auto labelIndentation = accessSpecifierIndentation(*context_, class_, file_, text_);
    auto access = function_->getAccess();
    if (!before.onDirectiveLine && before.kind == tok::colon) {
        // The enclosing function comes first under an access specifier: the new function goes before the specifier.
        const AccessSpecDecl *label = nullptr;
        for (const auto *declaration : class_->decls()) {
            if (const auto *candidate = dyn_cast<AccessSpecDecl>(declaration)) {
                auto colon = fileOffsetOfLocation(*context_, candidate->getColonLoc());
                if (colon && colon->file == file_ && colon->offset == before.offset) {
                    label = candidate;
                }
            }
        }
        auto labelBegin =
            label ? fileOffsetOfLocation(*context_, label->getAccessSpecifierLoc()) : std::optional<FileOffset>();
        if (!labelBegin || labelBegin->file != file_ || !indentationIfFirstOnLine(text_, labelBegin->offset)) {
            return cannotPlace(notUnderstood);
        }
        insertAt_ = startOfLine(text_, labelBegin->offset);
        if (!startsADeclaration(lastTokenBefore(text_, insertAt_, context_->getLangOpts()), false)) {
            return cannotPlace(notUnderstood);
        }
        if (accessInEffectBefore(class_, label) != AS_private) {
            textBeforeDefinition_ = labelIndentation + "private:\n";
        }
    } else if (access != AS_private) {
        textBeforeDefinition_ = labelIndentation + "private:\n";
        textAfterDefinition_ = labelIndentation + spellingOf(access) + ":\n";
    }
    return std::nullopt;
}

std::optional<RefusalReason> MethodPlanner::placeMemberDeclaration() {
    auto cannotPlace = [&](std::string message) {
        return makeRefusal(codes::UnsupportedContext, std::move(message), selectionRange());
    };
    auto opening = fileOffsetOfLocation(*context_, class_->getBraceRange().getBegin());
    auto closing = fileOffsetOfLocation(*context_, class_->getBraceRange().getEnd());
    if (!opening || !closing || opening->file != closing->file || !workspace_.contains(closing->file)) {
        return makeRefusal(codes::DeclaredOutsideWorkspace,
                           "The class of the enclosing function is defined outside the workspace or by a macro, so "
                           "the new member function can't be declared in it.",
                           selectionRange());
    }
    auto content = workspace_.read(closing->file);
    if (!content) {
        llvm::consumeError(content.takeError());
        return cannotPlace("Cannot read " + workspace_.displayPath(closing->file) + ".");
    }
    const std::string &text = *content;
    auto closingIndentation = indentationIfFirstOnLine(text, closing->offset);
    if (!closingIndentation) {
        return cannotPlace("The closing brace of the class must start its line, so that the new member function "
                           "can be declared before it.");
    }
    if (hasPreprocessorDirective(llvm::StringRef(text).slice(opening->offset, closing->offset))) {
        breakPrecondition(codes::DirectiveInTheWay,
                          "The class of the enclosing function has a preprocessor directive in its body, so the "
                          "tool can't tell that a declaration at its end is seen in every configuration.");
    }
    auto qualifier = function_->getQualifierLoc();
    auto qualifierRange = qualifier ? fileRangeOf(*context_, qualifier.getSourceRange()) : std::optional<OffsetRange>();
    if (!qualifierRange || qualifierRange->file != file_) {
        return cannotPlace("The tool can't read how the enclosing function's definition names its class.");
    }
    qualifierInDefinition_ = text_.substr(qualifierRange->begin, qualifierRange->end - qualifierRange->begin);
    if (!llvm::StringRef(qualifierInDefinition_).ends_with("::")) {
        qualifierInDefinition_ += "::";
    }
    declarationFile_ = closing->file;
    declarationAt_ = startOfLine(text, closing->offset);
    declarationIndentation_ = *closingIndentation + indentationUnit(*closingIndentation);
    for (const auto *declaration : class_->decls()) {
        if (declaration->isImplicit() || isa<AccessSpecDecl>(declaration)) {
            continue;
        }
        auto begin = fileOffsetOfLocation(*context_, declaration->getBeginLoc());
        if (begin && begin->file == declarationFile_) {
            if (auto indentation = indentationIfFirstOnLine(text, begin->offset)) {
                declarationIndentation_ = *indentation;
                break;
            }
        }
    }
    if (accessInEffectBefore(class_, nullptr) != AS_private) {
        textBeforeDeclaration_ = accessSpecifierIndentation(*context_, class_, declarationFile_, text) + "private:\n";
    }
    return std::nullopt;
}

void MethodPlanner::decideReturnType() {
    if (!expression_) {
        returnType_ = "void";
        return;
    }
    auto type = expression_->getType();
    if (!expression_->isPRValue()) {
        returnType_ = "decltype(auto)";
        if (!declarationOfType(type, "")) {
            breakPrecondition(codes::TypeNotNameable, "The type of the selection can't be named outside its function.");
        }
        return;
    }
    if (type->isVoidType()) {
        returnType_ = "void";
        return;
    }
    if (mentionsTypeNamedByTheCompiler(type)) {
        returnType_ = "auto";
        return;
    }
    // Arithmetic on `std::size_t` or `std::int64_t` can have the type they stand for on this target, such as `long`
    // or `long long`, with no alias; another target makes `long` narrower, or the alias another type, and `auto` is the
    // type of the arithmetic on every target.
    if (const auto *builtin = dyn_cast<BuiltinType>(type.getTypePtr());
        builtin && (builtin->getKind() == BuiltinType::Long || builtin->getKind() == BuiltinType::ULong ||
                    builtin->getKind() == BuiltinType::LongLong || builtin->getKind() == BuiltinType::ULongLong)) {
        returnType_ = "auto";
        return;
    }
    auto written = declarationOfType(type, "");
    if (!written || mentionsFunctionLocalTypedef(type)) {
        breakPrecondition(codes::TypeNotNameable,
                          "The type of the selection can't be written out as the new function's return type.");
        returnType_ = "auto";
        return;
    }
    returnType_ = type->isNullPtrType() || isWrittenAroundTheName(type) ? "auto" : *written;
}

void MethodPlanner::checkReturnTypeCanBeDeduced() {
    if ((returnType_ == "auto" || returnType_ == "decltype(auto)") && !context_->getLangOpts().CPlusPlus14) {
        breakPrecondition(codes::TypeNotNameable, "The new function's return type would be `" + returnType_ +
                                                      "`, which needs C++14, and the code is compiled as an earlier "
                                                      "C++.");
    }
}

void MethodPlanner::checkNewPlaceKeepsMeaning() {
    auto &sourceManager = context_->getSourceManager();
    auto refuseAttributesOf = [&](const FunctionDecl *function, const std::string &what) {
        for (const auto *declaration : function->redecls()) {
            for (const auto *attribute : declaration->attrs()) {
                if (!isAttributeThatLeavesTheBodyAlone(attribute)) {
                    breakPrecondition(codes::UnsupportedContext,
                                      what + " has the attribute `" + std::string(attribute->getSpelling()) +
                                          "`, which the tool does not know; it may change how the body is "
                                          "compiled or run, and the new function would not have it.",
                                      attribute->getLocation());
                }
            }
        }
    };
    refuseAttributesOf(function_, "The enclosing function");
    for (const auto *lambda : enclosingLambdas_) {
        refuseAttributesOf(lambda->getCallOperator(), "The enclosing lambda");
        if (needsThis_) {
            for (const auto &capture : lambda->captures()) {
                if (capture.getCaptureKind() == LCK_StarThis) {
                    breakPrecondition(codes::CapturedVariable,
                                      "The enclosing lambda captures a copy of `*this`, which the tool does not "
                                      "support for a selection that uses members.",
                                      capture.getLocation());
                }
            }
        }
    }
    if (hasPreprocessorDirective(llvm::StringRef(text_).slice(functionBegin_, start_))) {
        breakPrecondition(codes::DirectiveInTheWay,
                          "A preprocessor directive is written between the start of the enclosing function and the "
                          "selection, so the compiler's state, or the code another configuration compiles, could "
                          "differ at the new function.");
    }
    for (const auto &unit : translationUnits_) {
        auto pragmas = unit.pragmaOperatorOffsets.find(file_);
        if (pragmas != unit.pragmaOperatorOffsets.end() && llvm::any_of(pragmas->second, [&](unsigned offset) {
                return functionBegin_ <= offset && offset < start_;
            })) {
            breakPrecondition(codes::DirectiveInTheWay,
                              "A `_Pragma` operator, or a macro that can expand to one, is written between the start "
                              "of the enclosing function and the selection, so the compiler's state could differ at "
                              "the new function.");
        }
    }
    if (auto location =
            blockScopeUsingBefore(function_->getBody(), sourceManager,
                                  expression_ ? expression_->getBeginLoc() : statements_.front()->getBeginLoc());
        location.isValid() && !isInSelection(location)) {
        breakPrecondition(codes::UsesLocalDeclaration,
                          "The enclosing function has a using-directive, using-declaration or namespace alias "
                          "before the selection, which can change what names in the selection mean; the new "
                          "function would not have it.",
                          location);
    }
    if (expression_ && constexprKeyword_.empty() && isNarrowedByListInitialization(*context_, expression_)) {
        breakPrecondition(codes::UnsupportedContext,
                          "The selection is a constant that list-initialization narrows, which it allows only for a "
                          "constant; the call of the new function, which is not constexpr, would not be one.");
    }
    if (expression_ && constexprKeyword_.empty()) {
        // A constant initialized by the selection would stop being one when the selection is a call of a function
        // that is not constexpr.
        DynTypedNode node = DynTypedNode::create(*expression_);
        while (true) {
            auto parents = context_->getParents(node);
            if (parents.size() != 1) {
                break;
            }
            if (const auto *variable = parents[0].get<VarDecl>()) {
                if (variable->isUsableInConstantExpressions(*context_)) {
                    breakPrecondition(codes::UnsupportedContext,
                                      "The selection initializes `" + variable->getNameAsString() +
                                          "`, which is a constant; it would stop being one, because the new function "
                                          "is not constexpr.",
                                      variable->getLocation());
                }
                break;
            }
            if (!parents[0].get<Expr>()) {
                break;
            }
            node = parents[0];
        }
    }
    if (form_ == Form::MemberDefinedInClass) {
        // Only the bodies of the members of a class see the whole class; the new function's declaration sees the
        // class's member types declared before it.
        std::vector<QualType> declaredTypes;
        declaredTypes.reserve(passedVariables_.size());
        for (const auto *variable : passedVariables_) {
            declaredTypes.push_back(variable->getType());
        }
        if (expression_ && returnType_ != "auto" && returnType_ != "decltype(auto)") {
            declaredTypes.push_back(expression_->getType());
        }
        struct MemberTypeFinder : RecursiveASTVisitor<MemberTypeFinder> {
            std::vector<const NamedDecl *> found;
            bool VisitTagType(TagType *type) {
                found.push_back(type->getDecl());
                return true;
            }
            bool VisitTypedefType(TypedefType *type) {
                found.push_back(type->getDecl());
                return true;
            }
        } members;
        for (auto type : declaredTypes) {
            members.TraverseType(type);
        }
        for (const auto *declaration : members.found) {
            auto location = fileOffsetOfLocation(*context_, declaration->getLocation());
            if (isa<CXXRecordDecl>(declaration->getDeclContext()) && location && location->file == file_ &&
                location->offset >= insertAt_) {
                breakPrecondition(codes::UsesLocalDeclaration,
                                  "The new function's declaration would use `" + declaration->getNameAsString() +
                                      "`, a member of a class that is declared after the place of the new function; "
                                      "only the bodies of the class's members see it there.",
                                  declaration->getLocation());
            }
        }
    }
    // A block-scope declaration of a function or variable declared outside, such as `void g(double);`, hides the
    // other overloads of its name in the enclosing function; it shares its identity with the outer declaration.
    struct LocalExternDeclarationFinder : RecursiveASTVisitor<LocalExternDeclarationFinder> {
        const DeclRefExpr *found = nullptr;
        bool VisitDeclRefExpr(DeclRefExpr *reference) {
            if (!found && reference->getDecl()->isLocalExternDecl()) {
                found = reference;
            }
            return true;
        }
    } localExtern;
    if (expression_) {
        localExtern.TraverseStmt(const_cast<Expr *>(expression_));
    } else {
        for (const auto *statement : statements_) {
            localExtern.TraverseStmt(const_cast<Stmt *>(statement));
        }
    }
    if (localExtern.found && !isInSelection(localExtern.found->getDecl()->getLocation())) {
        breakPrecondition(codes::UsesLocalDeclaration,
                          "The selection uses `" + localExtern.found->getDecl()->getNameAsString() +
                              "` as the enclosing function declares it, which can hide other declarations of the "
                              "name; the new function would not see that declaration.",
                          localExtern.found->getLocation());
    }
    std::set<DeclIdentity> passed;
    for (const auto *variable : passedVariables_) {
        passed.insert(identityOf(variable));
        if (mentionsFunctionLocalTypedef(variable->getType())) {
            breakPrecondition(codes::TypeNotNameable,
                              "The type of `" + variable->getNameAsString() +
                                  "` is written with a type alias that is local to the enclosing function.",
                              variable->getLocation());
        }
    }
    auto functionRange = fileRangeOf(*context_, function_->getSourceRange());
    auto ownIdentity = identityOf(function_);
    bool declaredBeforeItsDefinition = function_->getPreviousDecl() != nullptr;
    for (const auto &[key, identities] : unit_->bindings) {
        if (key.location.file != file_ || key.location.offset < start_ || key.location.offset >= end_) {
            continue;
        }
        for (const auto &identity : identities) {
            if (identity.location.file != file_ || identity.location.offset < functionRange->begin ||
                identity.location.offset >= functionRange->end) {
                continue;
            }
            if ((start_ <= identity.location.offset && identity.location.offset < end_) || passed.contains(identity)) {
                continue;
            }
            auto where = rangeOf(workspace_, key.location);
            if (identity == ownIdentity) {
                if (form_ == Form::FreeFunction && !declaredBeforeItsDefinition && !brokenPrecondition_) {
                    brokenPrecondition_ =
                        makeRefusal(codes::UsesLocalDeclaration,
                                    "The selection uses the enclosing function, which is not declared before the "
                                    "place of the new function.",
                                    where, "Declare the enclosing function earlier in the file.");
                }
                continue;
            }
            if (!brokenPrecondition_) {
                brokenPrecondition_ =
                    makeRefusal(codes::UsesLocalDeclaration,
                                "The selection uses something declared in the enclosing function that is not a "
                                "variable the new function could take as a parameter, such as a local type, a "
                                "static local variable or a local function declaration.",
                                where);
            }
        }
    }
}

std::optional<RefusalReason> MethodPlanner::checkName() {
    if (namesWithARoleByConvention().contains(newName_)) {
        return makeRefusal(codes::ConventionalName,
                           "`" + newName_ +
                               "` is a name that the language, the standard library or a common framework looks up "
                               "by convention, so a new function with that name could be called by code that does "
                               "not call it today.",
                           selectionRange(), "Choose another name.");
    }
    std::set<std::string> editedFiles{file_};
    if (form_ == Form::MemberDefinedOutOfClass) {
        editedFiles.insert(declarationFile_);
    }
    std::vector<const TranslationUnitBindings *> unitsThatSeeIt;
    std::set<std::string> files;
    for (const auto &unit : translationUnits_) {
        if (llvm::any_of(editedFiles, [&](const std::string &file) { return unitCovers(unit, file); })) {
            unitsThatSeeIt.push_back(&unit);
            files.insert(unit.workspaceFiles.begin(), unit.workspaceFiles.end());
            files.insert(unit.mainFile);
        }
    }
    for (const auto *unit : unitsThatSeeIt) {
        if (unit->macroNames.contains(newName_)) {
            return makeRefusal(codes::MacroInvolved, "`" + newName_ + "` is the name of a macro.", selectionRange(),
                               "Choose another name.");
        }
        for (const char *keyword : {
                 "private",
                 "protected",
                 "public",
                 "static",
                 "inline",
                 "constexpr",
                 "consteval",
                 "auto",
                 "decltype",
                 "return",
                 "void",
                 "const",
                 "volatile",
             }) {
            if (unit->macroNames.contains(keyword)) {
                return makeRefusal(codes::MacroInvolved,
                                   std::string("`") + keyword +
                                       "` is the name of a macro, so the declaration the tool writes would not mean "
                                       "what it says.",
                                   selectionRange());
            }
        }
    }
    for (const auto &file : files) {
        auto text = workspace_.read(file);
        if (!text) {
            llvm::consumeError(text.takeError());
            continue;
        }
        std::optional<RefusalReason> refusal;
        forEachRawIdentifier(*text, [&](const RawIdentifier &identifier) {
            if (refusal || identifier.text != newName_) {
                return;
            }
            auto range = rangeOf(workspace_, FileOffset{.file = file, .offset = identifier.offset}, newName_.size());
            for (const auto *unit : unitsThatSeeIt) {
                if (auto skipped = unit->skippedRanges.find(file); skipped != unit->skippedRanges.end()) {
                    for (const auto &[begin, end] : skipped->second) {
                        if (begin <= identifier.offset && identifier.offset < end) {
                            refusal = makeRefusal(codes::PreprocessorRegion,
                                                  "`" + newName_ +
                                                      "` appears in a region that conditional compilation skips, "
                                                      "where the tool cannot tell what it refers to.",
                                                  range, "Choose another name.");
                            return;
                        }
                    }
                }
            }
            if (!identifier.directive.empty()) {
                refusal =
                    makeRefusal(codes::MacroInvolved,
                                "`" + newName_ + "` appears in a `#" + identifier.directive.str() + "` directive.",
                                range, "Choose another name.");
                return;
            }
            refusal = makeRefusal(codes::NameCollision,
                                  "`" + newName_ +
                                      "` is already declared or used where the new function would be visible, so "
                                      "adding it could change what that name means.",
                                  range, "Choose another name.");
        });
        if (refusal) {
            return refusal;
        }
    }
    for (const auto *unit : unitsThatSeeIt) {
        auto &context = unit->unit->getASTContext();
        if (auto location = nameMadeByAMacro(context, files, newName_); location.isValid()) {
            auto expansion =
                fileOffsetOf(context.getSourceManager(), context.getSourceManager().getExpansionLoc(location));
            return makeRefusal(codes::MacroInvolved,
                               "`" + newName_ +
                                   "` is a name that a macro makes, by pasting tokens or in a definition outside "
                                   "the workspace, where the tool cannot tell what it would refer to.",
                               expansion ? rangeOf(workspace_, *expansion) : selectionRange(), "Choose another name.");
        }
    }
    auto declaredElsewhere = [&](const std::string &where) {
        return makeRefusal(codes::NameCollision,
                           "`" + newName_ + "` is declared or used " + where +
                               ", so a new function with that name could be chosen by a call there, or hide what "
                               "the name means.",
                           selectionRange(), "Choose another name.");
    };
    if (form_ == Form::FreeFunction) {
        // Nothing in the translation unit, the headers it includes among them, may have spelled the name: a
        // template there could call it by argument-dependent lookup once it exists.
        for (const auto *unit : unitsThatSeeIt) {
            const auto &identifiers = unit->unit->getPreprocessor().getIdentifierTable();
            if (identifiers.find(newName_) != identifiers.end()) {
                return declaredElsewhere("in a header that the file includes, or is known to the compiler");
            }
        }
        return std::nullopt;
    }
    DeclarationName name(&context_->Idents.get(newName_));
    bool declaredInABase = false;
    bool everyBaseIsKnown = class_->forallBases([&](const CXXRecordDecl *base) {
        declaredInABase = declaredInABase || !base->lookup(name).empty();
        return true;
    });
    if (declaredInABase || !everyBaseIsKnown) {
        return declaredElsewhere("in a base class");
    }
    for (const DeclContext *scope = class_->getDeclContext(); scope; scope = scope->getParent()) {
        if (!scope->lookup(name).empty()) {
            return declaredElsewhere("in a scope around the class");
        }
    }
    return std::nullopt;
}

std::optional<RefusalReason> MethodPlanner::writeEdits() {
    plan_.emplace(workspace_);
    std::string parameters;
    std::vector<unsigned> nameOffsetsInParameters;
    std::string arguments;
    for (const auto &parameter : parameters_) {
        if (!parameters.empty()) {
            parameters += ", ";
            arguments += ", ";
        }
        nameOffsetsInParameters.push_back(parameters.size() +
                                          parameter.declaration.rfind(parameter.variable->getName().str()));
        parameters += parameter.declaration;
        arguments += parameter.variable->getNameAsString();
    }
    std::string memberQualifiers = isStatic_ ? "" : qualifiers_;

    std::string bodyIndentation = functionIndentation_ + indentationUnit_;
    std::string selected = text_.substr(start_, end_ - start_);
    std::vector<Replacement> indentationEdits;
    std::string beforeCopy = bodyIndentation;
    std::string afterCopy = "\n";
    if (expression_) {
        beforeCopy += expression_->isPRValue() ? "return " : "return (";
        afterCopy = expression_->isPRValue() ? ";\n" : ");\n";
    } else {
        auto selectionIndentation = indentationIfFirstOnLine(text_, start_);
        if (!selectionIndentation) {
            return makeRefusal(codes::InvalidSelection, "The selected statements must start their line.",
                               rangeOf(workspace_, FileOffset{.file = file_, .offset = start_}));
        }
        if (*selectionIndentation != bodyIndentation) {
            for (unsigned offset = start_; offset + 1 < end_; ++offset) {
                unsigned lineStart = offset + 1;
                if (text_[offset] != '\n' || text_[lineStart] == '\n' || text_[lineStart] == '\r' ||
                    lineStart + selectionIndentation->size() > end_ ||
                    !llvm::StringRef(text_).substr(lineStart).starts_with(*selectionIndentation)) {
                    continue;
                }
                indentationEdits.push_back(Replacement{
                    .offset = lineStart - start_,
                    .length = static_cast<unsigned>(selectionIndentation->size()),
                    .newText = bodyIndentation,
                });
            }
        }
    }
    EditMap reindent;
    for (const auto &edit : indentationEdits) {
        reindent.add("", edit);
    }
    std::string copy = reindent.apply("", selected);

    std::string head = functionIndentation_;
    if (form_ == Form::FreeFunction || (form_ == Form::MemberDefinedInClass && isStatic_)) {
        head += "static ";
    } else if (form_ == Form::MemberDefinedOutOfClass && isInline_ && constexprKeyword_.empty()) {
        head += "inline ";
    }
    head += constexprKeyword_ + returnTypeBeforeName();
    if (form_ == Form::MemberDefinedOutOfClass) {
        head += qualifierInDefinition_;
    }
    definitionText_ = textBeforeDefinition_ + head;
    nameOffsetInDefinition_ = definitionText_.size();
    definitionText_ += newName_ + "(";
    for (size_t index = 0; index < parameters_.size(); ++index) {
        parameters_[index].nameOffsetInHeader = definitionText_.size() + nameOffsetsInParameters[index];
    }
    definitionText_ += parameters + ")" + memberQualifiers + " {\n" + beforeCopy;
    copyOffsetInDefinition_ = definitionText_.size();
    copyLength_ = copy.size();
    definitionText_ += copy + afterCopy + functionIndentation_ + "}\n\n" + textAfterDefinition_;

    // A call right after a keyword or a name, as in `return(a + b)`, would join it.
    bool followsAnIdentifier =
        start_ > 0 && (isAsciiIdentifierContinue(text_[start_ - 1]) || !isASCII(text_[start_ - 1]));
    callText_ = (followsAnIdentifier ? " " : "") + newName_ + "(" + arguments + ")" + (expression_ ? "" : ";");

    bool added =
        plan_->insert(file_, insertAt_, definitionText_) && plan_->replace(file_, start_, end_ - start_, callText_);
    if (form_ == Form::MemberDefinedOutOfClass) {
        declarationText_ = textBeforeDeclaration_ + declarationIndentation_ + (isStatic_ ? "static " : "") +
                           constexprKeyword_ + returnTypeBeforeName() + newName_ + "(" + parameters + ")" +
                           memberQualifiers + ";\n";
        added = added && plan_->insert(declarationFile_, declarationAt_, declarationText_);
    }
    if (!added) {
        return makeRefusal(codes::InternalVerificationFailed,
                           "The tool's edits overlap, which is a bug in the tool; please report it.", selectionRange());
    }
    plan_->relocate(file_, start_, end_ - start_, file_, insertAt_, 0, copyOffsetInDefinition_, indentationEdits);
    return std::nullopt;
}

bool MethodPlanner::isInsertedOutsideTheCopy(const FileOffset &after) const {
    auto within = [&](unsigned begin, size_t length) { return begin <= after.offset && after.offset < begin + length; };
    if (after.file == file_) {
        unsigned definitionBegin = plan_->afterOffset(file_, insertAt_, 0, 0);
        if (within(definitionBegin, definitionText_.size())) {
            return !within(definitionBegin + copyOffsetInDefinition_, copyLength_);
        }
        if (within(plan_->afterOffset(file_, start_, end_ - start_, 0), callText_.size())) {
            return true;
        }
    }
    return form_ == Form::MemberDefinedOutOfClass && after.file == declarationFile_ &&
           within(plan_->afterOffset(declarationFile_, declarationAt_, 0, 0), declarationText_.size());
}

bool MethodPlanner::dropConstexprThatCanNeverBeUsed() {
    if (!lastFailureWasConstexprNeverConstant_) {
        return false;
    }
    constexprKeyword_.clear();
    checkNewPlaceKeepsMeaning();
    return true;
}

std::optional<RefusalReason> MethodPlanner::verify() {
    lastFailureWasConstexprNeverConstant_ = false;
    const auto &edits = plan_->edits();
    auto failed = [&](const std::string &message) {
        return makeRefusal(codes::InternalVerificationFailed,
                           "The tool's check of its own result failed, which is a bug in the tool; please report it. " +
                               message,
                           selectionRange());
    };
    auto overlay = applyEdits(workspace_, edits);
    auto parsedAfter = parse(workspace_, overlay);
    if (!parsedAfter.parsedEveryTranslationUnit || !parsedAfter.errors.empty()) {
        // A constexpr function whose body can never be evaluated at compile time is an error; the selection could
        // not be evaluated at compile time where it was either, so the new function need not be constexpr.
        lastFailureWasConstexprNeverConstant_ =
            constexprKeyword_ == "constexpr " && llvm::any_of(parsedAfter.errors, [](const std::string &error) {
                return llvm::StringRef(error).contains("never produces a constant expression");
            });
        return failed("The result does not compile: " + (parsedAfter.errors.empty()
                                                             ? std::string("a translation unit could not be parsed")
                                                             : parsedAfter.errors[0]));
    }
    auto after = collectBindings(workspace_, parsedAfter);
    unsigned definitionBegin = plan_->afterOffset(file_, insertAt_, 0, 0);
    unsigned callBegin = plan_->afterOffset(file_, start_, end_ - start_, 0);
    std::map<DeclIdentity, DeclIdentity> parameterOf;
    for (const auto &parameter : parameters_) {
        parameterOf[identityOf(parameter.variable)] = DeclIdentity{
            .location = FileOffset{.file = file_, .offset = definitionBegin + parameter.nameOffsetInHeader},
            .tag = "ParmVar",
        };
    }
    auto expectations = plan_->expectations();
    expectations.substitute = [&](const BindingKey &key, const DeclIdentity &identity) -> std::optional<DeclIdentity> {
        if (key.location.file != file_ || key.location.offset < start_ || key.location.offset >= end_) {
            return std::nullopt;
        }
        if (auto found = parameterOf.find(identity); found != parameterOf.end()) {
            return found->second;
        }
        return std::nullopt;
    };
    expectations.isNew = [&](const BindingKey &key) { return isInsertedOutsideTheCopy(key.location); };
    if (auto difference = compareBindings(translationUnits_, after, edits, expectations)) {
        return failed("A reference would bind differently: " + difference->description + ".");
    }
    for (auto &unit : after) {
        if (!unitCovers(unit, file_)) {
            continue;
        }
        NewFunctionFinder finder;
        finder.sourceManager = &unit.unit->getSourceManager();
        finder.file = file_;
        finder.nameOffset = definitionBegin + nameOffsetInDefinition_;
        finder.callOffset = callBegin + (llvm::StringRef(callText_).starts_with(" ") ? 1 : 0);
        finder.TraverseDecl(unit.unit->getASTContext().getTranslationUnitDecl());
        const auto *definition = finder.definition;
        if (!definition) {
            return failed("The new function was not found.");
        }
        const CallExpr *call = nullptr;
        for (const auto *candidate : finder.callsAtCallOffset) {
            const auto *callee = candidate->getDirectCallee();
            if (callee && callee->getCanonicalDecl() == definition->getCanonicalDecl()) {
                call = candidate;
            }
        }
        if (!call) {
            return failed("The call does not reach the new function.");
        }
        if (constexprKeyword_ == "constexpr ") {
            llvm::SmallVector<PartialDiagnosticAt, 4> notes;
            if (!definition->isConstexpr() || !Expr::isPotentialConstantExpr(definition, notes) ||
                callsFunctionThatIsNotConstexprOnEveryPath(definition->getBody())) {
                // The selection could not be evaluated at compile time where it was either, so the new function
                // need not be constexpr, and some compilers reject a constexpr function that never can be.
                lastFailureWasConstexprNeverConstant_ = true;
                return failed("The new function is constexpr, and its body can never be evaluated at compile time.");
            }
        }
        if (definition->getNumParams() != parameters_.size()) {
            return failed("The new function has another number of parameters.");
        }
        for (size_t index = 0; index < parameters_.size(); ++index) {
            auto type = parameters_[index].variable->getType().getNonReferenceType();
            if (parameters_[index].byReference) {
                type = context_->getLValueReferenceType(type);
            }
            auto expected = type.getCanonicalType().getAsString();
            auto actual = definition->getParamDecl(index)->getType().getCanonicalType().getAsString();
            if (expected != actual) {
                return failed("The parameter `" + parameters_[index].variable->getNameAsString() + "` has the type " +
                              actual + " instead of " + expected + ".");
            }
        }
        const auto *method = dyn_cast<CXXMethodDecl>(definition);
        if (form_ == Form::FreeFunction) {
            if (method || definition->isExternallyVisible()) {
                return failed("The new function does not have internal linkage.");
            }
        } else if (!method || method->getAccess() != AS_private || method->isVirtual() ||
                   method->size_overridden_methods() != 0 || method->isStatic() != isStatic_) {
            return failed("The new member function is not the private, non-virtual member that was planned.");
        }
        if (definition->getExceptionSpecType() != EST_None) {
            return failed("The new function has an exception specification.");
        }
        if (expression_ && unit.mainFile == unit_->mainFile) {
            auto beforeType = expression_->getType().getCanonicalType().getAsString();
            auto afterType = call->getType().getCanonicalType().getAsString();
            if (beforeType != afterType || expression_->getValueKind() != call->getValueKind()) {
                return failed("The call's type or value category (" + afterType + ") differs from the expression's (" +
                              beforeType + ").");
            }
        }
        auto identity = identityOf(definition);
        for (const auto &[key, identities] : unit.bindings) {
            if (identities.contains(identity) && !isInsertedOutsideTheCopy(key.location)) {
                return failed("An existing name would bind to the new function.");
            }
        }
    }
    return std::nullopt;
}

static RefactoringResult extractMethodAnalyzedInOneTranslationUnit(const Workspace &workspace,
                                                                   const ExtractMethodRequest &request) {
    auto refuse = [&](RefusalReason reason) { return RefactoringResult::refused(workspace.root(), std::move(reason)); };
    if (auto refusal = validateNewName("", request.newName)) {
        return refuse(*refusal);
    }
    MethodPlanner planner(workspace, request);
    if (auto refusal = planner.parseAndCollect()) {
        return refuse(*refusal);
    }
    if (auto refusal = planner.analyzeSelection()) {
        return refuse(*refusal);
    }
    if (planner.firstBrokenPrecondition()) {
        return refuse(*planner.firstBrokenPrecondition());
    }
    if (auto refusal = planner.findNewHome()) {
        return refuse(*refusal);
    }
    if (planner.firstBrokenPrecondition()) {
        return refuse(*planner.firstBrokenPrecondition());
    }
    if (auto refusal = planner.checkName()) {
        return refuse(*refusal);
    }
    if (auto refusal = planner.writeEdits()) {
        return refuse(*refusal);
    }
    auto refusal = planner.verify();
    if (refusal && planner.dropConstexprThatCanNeverBeUsed()) {
        if (planner.firstBrokenPrecondition()) {
            return refuse(*planner.firstBrokenPrecondition());
        }
        refusal = planner.writeEdits();
        if (!refusal) {
            refusal = planner.verify();
        }
    }
    if (refusal) {
        return refuse(*refusal);
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, planner.edits()));
}

RefactoringResult extractMethod(const Workspace &workspace, const ExtractMethodRequest &request) {
    return sameInEveryTranslationUnit(workspace, request.file, [&](const Workspace &each) {
        return extractMethodAnalyzedInOneTranslationUnit(each, request);
    });
}

} // namespace riktig
