#include "UnifiedDiff.h"

#include "llvm/ADT/ArrayRef.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace riktig {

namespace {

constexpr int ContextLines = 3;

// Each line with its line break, so that a last line without one differs from the same line with one.
std::vector<llvm::StringRef> linesWithBreaks(llvm::StringRef text) {
    std::vector<llvm::StringRef> lines;
    while (!text.empty()) {
        size_t end = text.find('\n');
        size_t length = end == llvm::StringRef::npos ? text.size() : end + 1;
        lines.push_back(text.take_front(length));
        text = text.drop_front(length);
    }
    return lines;
}

// A line of the diff: ' ' is in both texts, '-' only in the old one, and '+' only in the new one.
struct DiffLine {
    char kind;
    llvm::StringRef text;
};

// The shortest edit script, by Myers' greedy algorithm: furthest[k] is how far into the old lines a path on the
// diagonal k = old index - new index gets with a given number of edits.
std::vector<DiffLine> diffLines(llvm::ArrayRef<llvm::StringRef> before, llvm::ArrayRef<llvm::StringRef> after) {
    int oldSize = static_cast<int>(before.size());
    int newSize = static_cast<int>(after.size());
    int limit = oldSize + newSize;
    std::vector<int> furthest(2 * limit + 3, 0);
    auto on = [&](int diagonal) -> int & { return furthest[diagonal + limit + 1]; };
    // trace[edits] holds the diagonals -edits to edits as they were after that many edits.
    std::vector<std::vector<int>> trace;
    for (bool done = false; !done;) {
        int edits = static_cast<int>(trace.size());
        for (int diagonal = -edits; diagonal <= edits && !done; diagonal += 2) {
            bool inserts = diagonal == -edits || (diagonal != edits && on(diagonal - 1) < on(diagonal + 1));
            int x = edits == 0 ? 0 : inserts ? on(diagonal + 1) : on(diagonal - 1) + 1;
            int y = x - diagonal;
            while (x < oldSize && y < newSize && before[x] == after[y]) {
                ++x;
                ++y;
            }
            on(diagonal) = x;
            done = x >= oldSize && y >= newSize;
        }
        trace.emplace_back(&on(-edits), &on(edits) + 1);
    }

    std::vector<DiffLine> script;
    int x = oldSize;
    int y = newSize;
    for (int edits = static_cast<int>(trace.size()) - 1; edits > 0; --edits) {
        const auto &previous = trace[edits - 1];
        auto at = [&](int diagonal) { return previous[diagonal + edits - 1]; };
        int diagonal = x - y;
        bool inserts = diagonal == -edits || (diagonal != edits && at(diagonal - 1) < at(diagonal + 1));
        int fromX = at(inserts ? diagonal + 1 : diagonal - 1);
        int fromY = fromX - (inserts ? diagonal + 1 : diagonal - 1);
        while (x > fromX + (inserts ? 0 : 1) && y > fromY + (inserts ? 1 : 0)) {
            script.push_back({.kind = ' ', .text = before[--x]});
            --y;
        }
        if (inserts) {
            script.push_back({.kind = '+', .text = after[--y]});
        } else {
            script.push_back({.kind = '-', .text = before[--x]});
        }
    }
    while (x > 0) {
        script.push_back({.kind = ' ', .text = before[--x]});
    }
    std::reverse(script.begin(), script.end());
    // Within a run of changes, the removed lines come first.
    for (auto start = script.begin(); start != script.end();) {
        auto end = std::find_if(start, script.end(), [](const DiffLine &line) { return line.kind == ' '; });
        std::stable_partition(start, end, [](const DiffLine &line) { return line.kind == '-'; });
        start = end == script.end() ? end : end + 1;
    }
    return script;
}

// The start and length of a hunk in one of the texts. An empty one starts at the line before it.
void printRange(llvm::raw_ostream &out, int linesBefore, int count) {
    out << (count == 0 ? linesBefore : linesBefore + 1) << "," << count;
}

} // namespace

void printUnifiedDiff(llvm::raw_ostream &out, llvm::StringRef path, llvm::StringRef before, llvm::StringRef after) {
    auto script = diffLines(linesWithBreaks(before), linesWithBreaks(after));
    out << "--- a/" << path << "\n+++ b/" << path << "\n";
    int size = static_cast<int>(script.size());
    // How many lines of each text come before script[printed].
    int printed = 0;
    int oldBefore = 0;
    int newBefore = 0;
    auto advance = [&](int to) {
        for (; printed < to; ++printed) {
            oldBefore += script[printed].kind != '+';
            newBefore += script[printed].kind != '-';
        }
    };
    for (int index = 0; index < size; ++index) {
        if (script[index].kind == ' ') {
            continue;
        }
        // A hunk goes on while the next change is near enough for the two contexts to touch.
        int lastChange = index;
        for (int next = index + 1; next < size && next - lastChange <= 2 * ContextLines + 1; ++next) {
            if (script[next].kind != ' ') {
                lastChange = next;
            }
        }
        int start = std::max(index - ContextLines, 0);
        int end = std::min(lastChange + ContextLines + 1, size);
        advance(start);
        int oldCount = 0;
        int newCount = 0;
        for (int line = start; line < end; ++line) {
            oldCount += script[line].kind != '+';
            newCount += script[line].kind != '-';
        }
        out << "@@ -";
        printRange(out, oldBefore, oldCount);
        out << " +";
        printRange(out, newBefore, newCount);
        out << " @@\n";
        for (int line = start; line < end; ++line) {
            out << script[line].kind << script[line].text;
            if (!script[line].text.ends_with("\n")) {
                out << "\n\\ No newline at end of file\n";
            }
        }
        advance(end);
        index = end - 1;
    }
}

} // namespace riktig
