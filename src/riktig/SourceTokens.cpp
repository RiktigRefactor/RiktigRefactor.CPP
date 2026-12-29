#include "SourceTokens.h"

#include "clang/Lex/Lexer.h"
#include "llvm/ADT/STLExtras.h"

#include <algorithm>

namespace riktig {

namespace {

// How long the line splices at the start of the text are, which clang counts as a part of the token after them.
unsigned lengthOfLineSplices(llvm::StringRef text, bool hasTrigraphs) {
    auto rest = text;
    while (true) {
        auto after = rest;
        if (!after.consume_front("\\") && !(hasTrigraphs && after.consume_front("?\?/"))) {
            break;
        }
        after = after.ltrim(" \t\v\f\r");
        if (!after.consume_front("\n")) {
            break;
        }
        rest = after;
    }
    return static_cast<unsigned>(text.size() - rest.size());
}

} // namespace

std::vector<SourceToken> sourceTokensOf(llvm::StringRef text, const clang::LangOptions &options) {
    // The lexer reads up to a terminating null character.
    std::string terminated = text.str();
    // A valid file location whose raw encoding is 1, so each token's offset is its encoding minus 1.
    clang::Lexer lexer(clang::SourceLocation::getFromRawEncoding(1), options, terminated.c_str(), terminated.c_str(),
                       terminated.c_str() + terminated.size());
    lexer.SetCommentRetentionState(true);
    std::vector<SourceToken> tokens;
    bool isInDirective = false;
    bool isAfterComment = false;
    bool startsLine = false; // the token, or the comments right before it
    clang::Token token;
    while (true) {
        lexer.LexFromRawLexer(token);
        if (token.is(clang::tok::eof)) {
            return tokens;
        }
        unsigned begin = token.getLocation().getRawEncoding() - 1;
        unsigned end = begin + token.getLength();
        begin += lengthOfLineSplices(text.slice(begin, end), options.Trigraphs);
        SourceToken found{.begin = begin, .end = end};
        found.isComment = token.is(clang::tok::comment);
        found.isLiteral = clang::tok::isStringLiteral(token.getKind()) || token.is(clang::tok::char_constant) ||
                          token.is(clang::tok::unknown);
        if (token.isAtStartOfLine()) {
            startsLine = true;
            isInDirective = false;
        } else if (!isAfterComment) {
            startsLine = false;
        }
        found.startsDirective = startsLine && token.is(clang::tok::hash);
        isInDirective = isInDirective || found.startsDirective;
        found.isInDirective = isInDirective;
        found.hasSpaceBefore = token.hasLeadingSpace() || token.isAtStartOfLine() || isAfterComment;
        isAfterComment = found.isComment;
        tokens.push_back(found);
    }
}

SourceLines::SourceLines(llvm::StringRef text) : text_(text), starts_{0} {
    for (unsigned index = 0; index < text.size(); ++index) {
        if (text[index] == '\n') {
            starts_.push_back(index + 1);
        }
    }
}

size_t SourceLines::at(unsigned offset) const {
    return static_cast<size_t>(std::ranges::upper_bound(starts_, offset) - starts_.begin()) - 1;
}

unsigned SourceLines::start(size_t line) const {
    return line == 0 && text_.starts_with("\xEF\xBB\xBF") ? 3 : starts_[line];
}

unsigned SourceLines::next(size_t line) const {
    return line == last() ? static_cast<unsigned>(text_.size()) : starts_[line + 1];
}

unsigned SourceLines::end(size_t line) const {
    auto content = text_.slice(start(line), next(line));
    if (content.consume_back("\n")) {
        content.consume_back("\r");
    }
    return start(line) + static_cast<unsigned>(content.size());
}

bool SourceLines::isBlank(unsigned begin, unsigned end) const { return text_.slice(begin, end).trim(" \t").empty(); }

std::string SourceLines::breakOf(size_t line) const {
    size_t used = next(line) > end(line) ? line : 0;
    return next(used) > end(used) ? text_.slice(end(used), next(used)).str() : "\n";
}

llvm::StringRef directiveNameAt(llvm::StringRef text, const std::vector<SourceToken> &tokens, size_t index) {
    if (index + 1 >= tokens.size() || !tokens[index + 1].isInDirective || tokens[index + 1].isComment) {
        return {};
    }
    return text.slice(tokens[index + 1].begin, tokens[index + 1].end);
}

} // namespace riktig
