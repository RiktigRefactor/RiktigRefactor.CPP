#pragma once

// The source of truth for these codes and their meanings is refusal-codes.md.
namespace riktig::refusal_codes {

inline constexpr const char *InputHasErrors = "input-has-errors";
inline constexpr const char *InvalidLocation = "invalid-location";
inline constexpr const char *NoSymbol = "no-symbol";
inline constexpr const char *AmbiguousSymbol = "ambiguous-symbol";
inline constexpr const char *NotRenameable = "not-renameable";
inline constexpr const char *InvalidIdentifier = "invalid-identifier";
inline constexpr const char *ConflictingDeclaration = "conflicting-declaration";
inline constexpr const char *WouldIntroduceErrors = "would-introduce-errors";
inline constexpr const char *BindingWouldChange = "binding-would-change";
inline constexpr const char *MacroInvolved = "macro-involved";
inline constexpr const char *PreprocessorRegion = "preprocessor-region";
inline constexpr const char *UnsupportedReference = "unsupported-reference";
inline constexpr const char *ReferenceOutsideWorkspace = "reference-outside-workspace";
inline constexpr const char *LinkerName = "linker-name";
inline constexpr const char *DynamicAccessPossible = "dynamic-access-possible";
inline constexpr const char *ContextsDiffer = "contexts-differ";
inline constexpr const char *SeveralFileNames = "several-file-names";
inline constexpr const char *GeneratedCode = "generated-code";
inline constexpr const char *UnsupportedLanguage = "unsupported-language";

inline constexpr const char *InvalidSelection = "invalid-selection";
inline constexpr const char *UnsupportedContext = "unsupported-context";
inline constexpr const char *NonLocalControlFlow = "non-local-control-flow";
inline constexpr const char *ContainsCoroutineKeyword = "contains-coroutine-keyword";
inline constexpr const char *TypeNotNameable = "type-not-nameable";
inline constexpr const char *TargetTypedExpression = "target-typed-expression";
inline constexpr const char *TemporaryLifetime = "temporary-lifetime";
inline constexpr const char *DestructorTiming = "destructor-timing";
inline constexpr const char *DeclarationEscapes = "declaration-escapes";
inline constexpr const char *CapturedVariable = "captured-variable";
inline constexpr const char *FunctionNameObserved = "function-name-observed";
inline constexpr const char *UnevaluatedOperand = "unevaluated-operand";
inline constexpr const char *BitField = "bit-field";
inline constexpr const char *MissingReturn = "missing-return";
inline constexpr const char *CopyElision = "copy-elision";
inline constexpr const char *ConstantEvaluation = "constant-evaluation";

inline constexpr const char *NotAnInstanceMethod = "not-an-instance-method";
inline constexpr const char *VirtualDispatch = "virtual-dispatch";
inline constexpr const char *TemplateInvolved = "template-involved";
inline constexpr const char *UnsupportedMethod = "unsupported-method";
inline constexpr const char *MemberFunctionPointer = "member-function-pointer";
inline constexpr const char *ReceiverNotLvalue = "receiver-not-lvalue";
inline constexpr const char *EvaluationOrder = "evaluation-order";
inline constexpr const char *ReceiverCaptured = "receiver-captured";
inline constexpr const char *DeclaredOutsideWorkspace = "declared-outside-workspace";
inline constexpr const char *NameCollision = "name-collision";
inline constexpr const char *UnsupportedOption = "unsupported-option";

inline constexpr const char *NotAStaticMember = "not-a-static-member";
inline constexpr const char *InvalidTarget = "invalid-target";
inline constexpr const char *UnsupportedTarget = "unsupported-target";
inline constexpr const char *DynamicInitialization = "dynamic-initialization";
inline constexpr const char *UnsupportedMember = "unsupported-member";
inline constexpr const char *DiscardedExpression = "discarded-expression";

inline constexpr const char *LinkageWouldChange = "linkage-would-change";
inline constexpr const char *UserDefinedConversion = "user-defined-conversion";

inline constexpr const char *InvalidParameter = "invalid-parameter";
inline constexpr const char *UnsupportedParameter = "unsupported-parameter";
inline constexpr const char *ReceiverConversion = "receiver-conversion";

inline constexpr const char *NonContiguousParameters = "non-contiguous-parameters";
inline constexpr const char *UnsupportedDefault = "unsupported-default";

inline constexpr const char *NotAnUnrollableLoop = "not-an-unrollable-loop";
inline constexpr const char *IterationCount = "iteration-count";
inline constexpr const char *LoopVariableModified = "loop-variable-modified";

inline constexpr const char *NotAReturnedVariable = "not-a-returned-variable";
inline constexpr const char *BranchDoesNotAssign = "branch-does-not-assign";
inline constexpr const char *NotALocalVariable = "not-a-local-variable";
inline constexpr const char *ReturnTypeDiffers = "return-type-differs";
inline constexpr const char *VariableObservable = "variable-observable";

inline constexpr const char *EvaluationCount = "evaluation-count";

inline constexpr const char *NotALiteral = "not-a-literal";

inline constexpr const char *NoCalls = "no-calls";
inline constexpr const char *DifferentValues = "different-values";

inline constexpr const char *BodyNotSimple = "body-not-simple";
inline constexpr const char *ReturnConversion = "return-conversion";

inline constexpr const char *SignatureDiffers = "signature-differs";
inline constexpr const char *NotEquivalent = "not-equivalent";

// Remove Dead Assignment
inline constexpr const char *NotADeadAssignment = "not-a-dead-assignment";
inline constexpr const char *VariableIsRead = "variable-is-read";
inline constexpr const char *ValueHasEffect = "value-has-effect";

// Inline Variable
inline constexpr const char *NotAssignedOnce = "not-assigned-once";
inline constexpr const char *ValueNotStable = "value-not-stable";

// Remove Unused Include
inline constexpr const char *NotAnInclude = "not-an-include";
inline constexpr const char *NameIsUsed = "name-is-used";
inline constexpr const char *IncludeHasSideEffects = "include-has-side-effects";

// Introduce Guard Clause
inline constexpr const char *NoGuardForm = "no-guard-form";
inline constexpr const char *UnsupportedLayout = "unsupported-layout";

// Extract Method
inline constexpr const char *ConventionalName = "conventional-name";
inline constexpr const char *UsesLocalDeclaration = "uses-local-declaration";
inline constexpr const char *AccessWouldBeLost = "access-would-be-lost";
inline constexpr const char *DirectiveInTheWay = "directive-in-the-way";

// Change Comment and Remove Comment
inline constexpr const char *NotOneWholeComment = "not-one-whole-comment";
inline constexpr const char *NewTextNotOneComment = "new-text-not-one-comment";
inline constexpr const char *CommentUnchanged = "comment-unchanged";
inline constexpr const char *CommentReadByLanguage = "comment-read-by-language";
inline constexpr const char *CodeWouldChange = "code-would-change";

// The checks of `selectionPattern`, common to all languages.
inline constexpr const char *SelectionPatternMismatch = "selection-pattern-mismatch";
inline constexpr const char *InvalidSelectionPattern = "invalid-selection-pattern";
inline constexpr const char *PatternNotFound = "pattern-not-found";
inline constexpr const char *PatternAmbiguous = "pattern-ambiguous";

// `--commit`
inline constexpr const char *NotAGitRepository = "not-a-git-repository";
inline constexpr const char *UncommittedChanges = "uncommitted-changes";

inline constexpr const char *ExperimentalRefactoring = "experimental-refactoring";
inline constexpr const char *InternalVerificationFailed = "internal-verification-failed";

} // namespace riktig::refusal_codes

namespace riktig::warning_codes {

inline constexpr const char *VisibleOutsideWorkspace = "visible-outside-workspace";
inline constexpr const char *CommentLost = "comment-lost";
inline constexpr const char *CommitFailed = "commit-failed";
inline constexpr const char *StringMatchesOldName = "string-matches-old-name";
inline constexpr const char *ToolMayReadComment = "tool-may-read-comment";

} // namespace riktig::warning_codes
