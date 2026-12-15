#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace mv {

// How well `text` matches a search `query`, ignoring case and extra spaces. 0 = no match.
// Every word of the query must appear in the text; matches at the start of the text or of a
// word score higher than matches in the middle of a word, so "vil" ranks "Village" above "Civil".
int SearchScore(std::string_view query, std::string_view text);

// Indices of `items` that match `query`, best first (ties keep their original order).
// An empty query matches nothing.
std::vector<int> SearchRank(std::string_view query, const std::vector<std::string>& items);

} // namespace mv
