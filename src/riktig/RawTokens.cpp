#include "RawTokens.h"

#include "clang/Basic/CharInfo.h"
#include "clang/Basic/IdentifierTable.h"
#include "clang/Basic/LangOptions.h"
#include "clang/Lex/Lexer.h"

namespace riktig {

static clang::LangOptions cppLanguageOptions() {
    clang::LangOptions options;
    options.CPlusPlus = options.CPlusPlus11 = options.CPlusPlus14 = options.CPlusPlus17 = options.CPlusPlus20 = 1;
    options.LineComment = 1;
    options.Bool = 1;
    options.CXXOperatorNames = 1;
    options.Digraphs = 1;
    options.WChar = 1;
    options.Char8 = 1;
    options.Coroutines = 1;
    return options;
}

void forEachRawIdentifier(llvm::StringRef unterminatedSource, const std::function<void(const RawIdentifier &)> &visit) {
    // The lexer reads up to a terminating null character.
    std::string terminated = unterminatedSource.str();
    llvm::StringRef source(terminated.c_str(), terminated.size());
    auto options = cppLanguageOptions();
    // A valid file location whose raw encoding is 1, so each token's offset is its encoding minus 1.
    auto base = clang::SourceLocation::getFromRawEncoding(1);
    clang::Lexer lexer(base, options, source.begin(), source.begin(), source.end());
    lexer.SetCommentRetentionState(false);
    clang::Token token;
    bool onDirectiveLine = false;
    bool expectDirectiveName = false;
    llvm::StringRef directive;
    while (true) {
        lexer.LexFromRawLexer(token);
        if (token.is(clang::tok::eof)) {
            break;
        }
        unsigned offset = token.getLocation().getRawEncoding() - 1;
        if (token.isAtStartOfLine()) {
            onDirectiveLine = token.is(clang::tok::hash);
            expectDirectiveName = onDirectiveLine;
            directive = {};
            if (onDirectiveLine) {
                continue;
            }
        }
        if (token.is(clang::tok::raw_identifier)) {
            auto text = source.substr(offset, token.getLength());
            if (expectDirectiveName) {
                directive = text;
                expectDirectiveName = false;
                continue;
            }
            visit(RawIdentifier{
                .offset = offset,
                .text = text,
                .directive = onDirectiveLine ? directive : llvm::StringRef(),
            });
        }
        expectDirectiveName = false;
    }
}

std::vector<CommentRange> commentsIn(llvm::StringRef unterminatedSource) {
    std::string terminated = unterminatedSource.str();
    auto options = cppLanguageOptions();
    clang::Lexer lexer(clang::SourceLocation::getFromRawEncoding(1), options, terminated.c_str(), terminated.c_str(),
                       terminated.c_str() + terminated.size());
    lexer.SetCommentRetentionState(true);
    std::vector<CommentRange> comments;
    clang::Token token;
    while (!lexer.LexFromRawLexer(token) && token.isNot(clang::tok::eof)) {
        if (token.is(clang::tok::comment)) {
            unsigned begin = token.getLocation().getRawEncoding() - 1;
            comments.push_back(CommentRange{.begin = begin, .end = begin + token.getLength()});
        }
    }
    // The lexer says that it is at the end together with the last token.
    if (token.is(clang::tok::comment)) {
        unsigned begin = token.getLocation().getRawEncoding() - 1;
        if (comments.empty() || comments.back().begin != begin) {
            comments.push_back(CommentRange{.begin = begin, .end = begin + token.getLength()});
        }
    }
    return comments;
}

std::string withCommentsBlanked(llvm::StringRef source) {
    std::string text = source.str();
    for (const auto &comment : commentsIn(source)) {
        for (unsigned index = comment.begin; index < comment.end; ++index) {
            if (text[index] != '\n' && text[index] != '\r') {
                text[index] = ' ';
            }
        }
    }
    return text;
}

unsigned startOfCommentsAbove(llvm::StringRef source, unsigned lineStart) {
    auto comments = commentsIn(source.take_front(lineStart));
    unsigned start = lineStart;
    while (!comments.empty()) {
        auto comment = comments.back();
        comments.pop_back();
        auto lineOfComment = source.take_front(comment.begin).rfind('\n');
        unsigned commentLine = lineOfComment == llvm::StringRef::npos ? 0 : static_cast<unsigned>(lineOfComment) + 1;
        bool endsRightAbove = source.slice(comment.end, start).trim(" \t\r") == "\n";
        bool startsItsLine = source.slice(commentLine, comment.begin).trim(" \t").empty();
        if (!endsRightAbove || !startsItsLine) {
            break;
        }
        start = commentLine;
    }
    return start;
}

static bool isIdentifierCharacter(char character) {
    return clang::isAsciiIdentifierContinue(character) || static_cast<unsigned char>(character) >= 0x80;
}

std::optional<std::string> identifierAt(llvm::StringRef source, unsigned offset) {
    if (offset >= source.size() || !clang::isAsciiIdentifierStart(source[offset])) {
        return std::nullopt;
    }
    unsigned end = offset;
    while (end < source.size() && isIdentifierCharacter(source[end])) {
        ++end;
    }
    return source.substr(offset, end - offset).str();
}

std::optional<unsigned> identifierStartAround(llvm::StringRef source, unsigned cursorOffset) {
    unsigned offset = cursorOffset;
    if (offset < source.size() && source[offset] == '~') {
        ++offset;
    }
    if (!(offset < source.size() && isIdentifierCharacter(source[offset]))) {
        if (offset > 0 && isIdentifierCharacter(source[offset - 1])) {
            --offset;
        } else {
            return std::nullopt;
        }
    }
    while (offset > 0 && isIdentifierCharacter(source[offset - 1])) {
        --offset;
    }
    if (!clang::isAsciiIdentifierStart(source[offset])) {
        return std::nullopt;
    }
    return offset;
}

bool hasLiteralSpanningLines(llvm::StringRef unterminatedSource) {
    std::string terminated = unterminatedSource.str();
    llvm::StringRef source(terminated.c_str(), terminated.size());
    auto options = cppLanguageOptions();
    auto base = clang::SourceLocation::getFromRawEncoding(1);
    clang::Lexer lexer(base, options, source.begin(), source.begin(), source.end());
    clang::Token token;
    while (true) {
        lexer.LexFromRawLexer(token);
        if (token.is(clang::tok::eof)) {
            return false;
        }
        if (clang::tok::isStringLiteral(token.getKind()) || token.is(clang::tok::char_constant) ||
            token.is(clang::tok::unknown)) {
            unsigned offset = token.getLocation().getRawEncoding() - 1;
            if (source.substr(offset, token.getLength()).contains('\n')) {
                return true;
            }
        }
    }
}

bool hasPreprocessorDirective(llvm::StringRef source) {
    llvm::SmallVector<llvm::StringRef> lines;
    source.split(lines, '\n');
    return llvm::any_of(lines, [](llvm::StringRef line) { return line.ltrim().starts_with("#"); });
}

bool isCppKeyword(llvm::StringRef name) {
    auto options = cppLanguageOptions();
    clang::IdentifierTable table(options);
    auto &info = table.get(name);
    return info.getTokenID() != clang::tok::identifier || info.isCPlusPlusOperatorKeyword();
}

} // namespace riktig
