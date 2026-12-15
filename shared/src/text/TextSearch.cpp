#include "miravelle/shared/text/TextSearch.h"

#include <algorithm>
#include <cctype>

namespace mv {

namespace {

std::string Lower(std::string_view s)
{
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::vector<std::string> Words(const std::string& s)
{
    std::vector<std::string> words;
    std::string current;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!current.empty()) {
                words.push_back(std::move(current));
                current.clear();
            }
        } else {
            current += c;
        }
    }
    if (!current.empty()) {
        words.push_back(std::move(current));
    }
    return words;
}

bool IsWordStart(const std::string& text, std::size_t at)
{
    return at == 0 || !std::isalnum(static_cast<unsigned char>(text[at - 1]));
}

} // namespace

int SearchScore(std::string_view query, std::string_view text)
{
    const std::vector<std::string> words = Words(Lower(query));
    if (words.empty()) {
        return 0;
    }
    const std::string haystack = Lower(text);

    int score = 0;
    for (const std::string& word : words) {
        // Prefer the best place this word appears.
        int best = 0;
        for (std::size_t at = haystack.find(word); at != std::string::npos; at = haystack.find(word, at + 1)) {
            int s = 10;
            if (IsWordStart(haystack, at)) {
                s = at == 0 ? 40 : 30;
            }
            best = std::max(best, s);
        }
        if (best == 0) {
            return 0; // every word must match
        }
        score += best;
    }
    // An exact match wins outright; otherwise shorter names (closer to the query) come first.
    if (haystack == Lower(query)) {
        score += 100;
    }
    return score * 4 + std::max(0, 3 - static_cast<int>(haystack.size() / 10));
}

std::vector<int> SearchRank(std::string_view query, const std::vector<std::string>& items)
{
    std::vector<std::pair<int, int>> scored; // score, index
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const int s = SearchScore(query, items[static_cast<std::size_t>(i)]);
        if (s > 0) {
            scored.push_back({s, i});
        }
    }
    std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<int> out;
    out.reserve(scored.size());
    for (const auto& [s, i] : scored) {
        out.push_back(i);
    }
    return out;
}

} // namespace mv
