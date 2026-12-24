#include "OutsideVisibility.h"

#include "RefusalCodes.h"
#include "Results.h"

#include "clang/AST/DeclCXX.h"
#include "clang/AST/DeclTemplate.h"

namespace riktig {

using namespace clang;

static bool isPrivate(const NamedDecl *declaration) {
    for (const Decl *current = declaration; current; current = dyn_cast_or_null<Decl>(current->getDeclContext())) {
        if (current->getAccess() == AS_private) {
            return true;
        }
    }
    return false;
}

static bool canBeNamedOutside(const NamedDecl *declaration) {
    if (declaration->isImplicit() ||
        isa<ParmVarDecl, TemplateTypeParmDecl, NonTypeTemplateParmDecl, TemplateTemplateParmDecl, LabelDecl>(
            declaration) ||
        // They have the name of their class, which is reported.
        isa<CXXConstructorDecl, CXXDestructorDecl, CXXDeductionGuideDecl>(declaration) ||
        declaration->getParentFunctionOrMethod() || declaration->isInAnonymousNamespace() || isPrivate(declaration)) {
        return false;
    }
    if (const auto *functionTemplate = dyn_cast<FunctionTemplateDecl>(declaration)) {
        return canBeNamedOutside(functionTemplate->getTemplatedDecl());
    }
    if (isa<FunctionDecl, VarDecl, TagDecl>(declaration)) {
        return declaration->hasExternalFormalLinkage();
    }
    // A field, enumerator, alias, namespace, concept or template: what declares it decides.
    const auto *container = dyn_cast<TagDecl>(declaration->getDeclContext());
    return !container || container->hasExternalFormalLinkage();
}

std::vector<Warning> warningsForOutsideUsers(const Workspace &workspace,
                                             const std::vector<TranslationUnitBindings> &units,
                                             const std::vector<const NamedDecl *> &declarations,
                                             const std::string &consequence) {
    std::vector<Warning> warnings;
    std::set<std::string> reportedUsrs;
    std::set<FileOffset> reportedLocations;
    for (const auto *declaration : declarations) {
        if (!canBeNamedOutside(declaration)) {
            continue;
        }
        for (const auto *each : declaration->redecls()) {
            auto location = fileOffsetOf(each->getASTContext().getSourceManager(),
                                         each->getASTContext().getSourceManager().getExpansionLoc(each->getLocation()));
            bool isInHeader = location && llvm::none_of(units, [&](const TranslationUnitBindings &unit) {
                                  return unit.mainFile == location->file;
                              });
            if (!isInHeader || reportedLocations.contains(*location) ||
                !reportedUsrs.insert(usrOf(declaration)).second) {
                continue;
            }
            reportedLocations.insert(*location);
            warnings.push_back(Warning{
                .code = warning_codes::VisibleOutsideWorkspace,
                .message = "`" + declaration->getQualifiedNameAsString() +
                           "` is declared in a header, so code outside the workspace could be using it, and " +
                           consequence + ".",
                .location = rangeOf(workspace, *location, declaration->getName().size()),
            });
        }
    }
    return warnings;
}

} // namespace riktig
