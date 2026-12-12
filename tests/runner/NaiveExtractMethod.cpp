#include "Naive.h"

namespace riktig {

RefactoringResult naiveExtractMethod(const Workspace &workspace, const ExtractMethodRequest &request) {
    MethodPlanner planner(workspace, request);
    auto refusal = planner.parseAndCollect();
    if (!refusal) {
        refusal = planner.analyzeSelection();
    }
    if (!refusal) {
        refusal = planner.findNewHome();
    }
    if (!refusal) {
        refusal = planner.writeEdits();
    }
    if (refusal) {
        return RefactoringResult::refused(workspace.root(), *refusal);
    }
    return RefactoringResult::success(workspace.root(), protocolEdits(workspace, planner.edits()));
}

} // namespace riktig
