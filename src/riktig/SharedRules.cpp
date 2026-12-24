#include "SharedRules.h"

#include "FunctionRefactoring.h"
#include "RawTokens.h"
#include "RefusalCodes.h"
#include "Results.h"
#include "Support.h"

#include "clang/AST/ASTContext.h"
#include "clang/AST/DeclTemplate.h"
#include "clang/AST/ExprCXX.h"
#include "clang/AST/RecursiveASTVisitor.h"

namespace riktig {

using namespace clang;
namespace codes = refusal_codes;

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

bool hasRoleByConvention(const NamedDecl *declaration, const std::string &name) {
    static const std::set<std::string> memberTypes{
        "allocator_type",
        "char_type",
        "const_iterator",
        "const_pointer",
        "const_reference",
        "difference_type",
        "element_type",
        "is_always_equal",
        "is_transparent",
        "iterator",
        "iterator_category",
        "iterator_concept",
        "key_type",
        "mapped_type",
        "pointer",
        "promise_type",
        "rebind",
        "reference",
        "result_type",
        "size_type",
        "traits_type",
        "type",
        "value_type",
    };
    if (isa<FunctionDecl, FunctionTemplateDecl>(declaration)) {
        return namesWithARoleByConvention().contains(name);
    }
    bool isType = isa<TypeDecl, ClassTemplateDecl, TypeAliasTemplateDecl>(declaration);
    return isType && declaration->getDeclContext()->isRecord() && memberTypes.contains(name);
}

namespace {

struct CallerInformationFinder : RecursiveASTVisitor<CallerInformationFinder> {
    bool readsSignature = false;
    bool readsFile = false;

    bool VisitPredefinedExpr(PredefinedExpr *expression) {
        switch (expression->getIdentKind()) {
        case PredefinedIdentKind::Func:
        case PredefinedIdentKind::Function:
        case PredefinedIdentKind::LFunction:
            break; // the name alone, which stays
        default:
            readsSignature = true;
        }
        return true;
    }
    bool VisitSourceLocExpr(SourceLocExpr *expression) {
        switch (expression->getIdentKind()) {
        case SourceLocIdentKind::FuncSig:
            readsSignature = true;
            break;
        case SourceLocIdentKind::SourceLocStruct:
            readsSignature = readsFile = true;
            break;
        case SourceLocIdentKind::File:
        case SourceLocIdentKind::FileName:
            readsFile = true;
            break;
        default:
            break;
        }
        return true;
    }
    bool VisitCXXDefaultArgExpr(CXXDefaultArgExpr *argument) { return TraverseStmt(argument->getExpr()); }
};

} // namespace

std::optional<RefusalReason> checkFunctionCanChange(const Workspace &workspace,
                                                    const std::vector<TranslationUnitBindings> &units,
                                                    const std::vector<const NamedDecl *> &declarations,
                                                    bool movesToAnotherFile) {
    for (const auto *declaration : declarations) {
        const auto *function = dyn_cast<FunctionDecl>(declaration);
        if (!function) {
            continue;
        }
        auto &context = function->getASTContext();
        auto name = function->getNameAsString();
        std::optional<FileRange> location;
        if (auto offset = fileOffsetOfLocation(context, function->getLocation())) {
            location = rangeOf(workspace, *offset, name.size());
        }
        if (namesWithARoleByConvention().contains(name)) {
            return makeRefusal(codes::ConventionalName,
                               "`" + name +
                                   "` is a name that the language, the standard library or a common framework looks up "
                                   "by convention, so code that does not name this function could depend on it.",
                               location, "Rename it first.");
        }
        if (!function->doesThisDeclarationHaveABody()) {
            continue;
        }
        if (auto range = fileRangeOf(context, function->getSourceRange())) {
            for (const auto &unit : units) {
                auto skipped = unit.skippedRanges.find(range->file);
                if (skipped != unit.skippedRanges.end() &&
                    llvm::any_of(skipped->second, [&](const std::pair<unsigned, unsigned> &region) {
                        return region.first < range->end && range->begin < region.second;
                    })) {
                    return makeRefusal(codes::PreprocessorRegion,
                                       "`" + name +
                                           "` has code that conditional compilation skips, and the tool cannot change "
                                           "that code with the rest.",
                                       location);
                }
            }
            CallerInformationFinder finder;
            finder.TraverseStmt(function->getBody());
            auto text = workspace.read(range->file);
            if (text && movesToAnotherFile) {
                for (const auto &unit : units) {
                    finder.readsFile =
                        finder.readsFile || (unitCovers(unit, range->file) &&
                                             codeReachesNames(unit.unit->getPreprocessor(),
                                                              text->substr(range->begin, range->end - range->begin),
                                                              {"__FILE__", "__FILE_NAME__", "__INCLUDE_LEVEL__"}));
                }
            } else if (!text) {
                llvm::consumeError(text.takeError());
            }
            if (finder.readsSignature || (finder.readsFile && movesToAnotherFile)) {
                return makeRefusal(codes::FunctionNameObserved,
                                   "`" + name +
                                       "` reads its own signature, class or file, as `__PRETTY_FUNCTION__` and "
                                       "`std::source_location` do, and would get another value.",
                                   location);
            }
        }
    }
    return std::nullopt;
}

bool functionAroundHasDirective(ASTContext &context, const DynTypedNode &statement, const std::string &fileText) {
    const auto *function = enclosingFunctionOf(context, statement);
    // A lambda's body is part of the function around it.
    while (function && function->getParentFunctionOrMethod()) {
        const auto *outer = dyn_cast<FunctionDecl>(function->getParentFunctionOrMethod());
        if (!outer) {
            break;
        }
        function = outer;
    }
    auto body =
        function && function->hasBody() ? fileRangeOf(context, function->getBody()->getSourceRange()) : std::nullopt;
    return body && hasPreprocessorDirective(llvm::StringRef(fileText).slice(body->begin, body->end));
}

} // namespace riktig
