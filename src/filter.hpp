#ifndef BAD_WORD_FILTER_HPP
#define BAD_WORD_FILTER_HPP

#include <array>
#include <cstddef>
#include <istream>
#include <limits>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace badword {

inline constexpr std::size_t alphabetSize = 26;
inline constexpr auto missing = std::numeric_limits<std::size_t>::max();

inline std::size_t letterIndex(unsigned char byte) {
    if (byte >= 'a' && byte <= 'z') {
        return byte - 'a';
    }
    if (byte >= 'A' && byte <= 'Z') {
        return byte - 'A';
    }
    return missing;
}

inline std::vector<std::string> readWords(std::istream& input) {
    std::vector<std::string> words;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
            line.erase(0, 3);
        }
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos) {
            continue;
        }
        const auto last = line.find_last_not_of(" \t\r");
        auto word = line.substr(first, last - first + 1);
        for (char& byte : word) {
            const auto letter = letterIndex(static_cast<unsigned char>(byte));
            if (letter == missing) {
                throw std::runtime_error("expected ASCII letters on word-list line " +
                                         std::to_string(lineNumber));
            }
            byte = static_cast<char>('a' + letter);
        }
        words.push_back(std::move(word));
    }
    if (input.bad()) {
        throw std::runtime_error("error reading word list");
    }
    return words;
}

struct Match {
    std::size_t end;
    std::size_t wordId;

    bool operator==(const Match& other) const {
        return end == other.end && wordId == other.wordId;
    }
};

struct FilteredMessage {
    std::string text;
    std::size_t count;
};

class Filter {
public:
    explicit Filter(std::vector<std::string> words) : words_(std::move(words)), nodes_(1) {
        if (words_.empty()) {
            throw std::invalid_argument("word list is empty");
        }
        std::unordered_set<std::string_view> seen;
        for (std::size_t id = 0; id < words_.size(); ++id) {
            if (!seen.insert(words_[id]).second) {
                throw std::invalid_argument("duplicate word in word list: " + words_[id]);
            }
            insert(id);
        }
        build();
    }

    std::vector<Match> match(std::string_view text) const {
        std::vector<Match> matches;
        std::size_t state = 0;
        for (std::size_t offset = 0; offset < text.size(); ++offset) {
            const auto letter = letterIndex(static_cast<unsigned char>(text[offset]));
            if (letter == missing) {
                state = 0;
                continue;
            }
            state = nodes_[state].next[letter];
            if (nodes_[state].wordId != missing) {
                matches.push_back({offset, nodes_[state].wordId});
            }
            for (auto out = nodes_[state].output; out != missing; out = nodes_[out].output) {
                matches.push_back({offset, nodes_[out].wordId});
            }
        }
        return matches;
    }

    FilteredMessage apply(std::string_view message) const {
        const auto matches = match(message);
        return {mask(message, matches), matches.size()};
    }

private:
    // Combine all matching intervals before modifying the original message.
    std::string mask(std::string_view text, const std::vector<Match>& matches) const {
        std::string masked(text);
        if (matches.empty()) {
            return masked;
        }

        std::vector<std::size_t> endAtStart(text.size());
        for (const auto& found : matches) {
            const auto end = found.end + 1;
            const auto start = end - words_[found.wordId].size();
            if (end > endAtStart[start]) {
                endAtStart[start] = end;
            }
        }

        std::size_t furthestEnd = 0;
        for (std::size_t offset = 0; offset < text.size(); ++offset) {
            if (endAtStart[offset] > furthestEnd) {
                furthestEnd = endAtStart[offset];
            }
            if (offset < furthestEnd) {
                masked[offset] = '*';
            }
        }
        return masked;
    }

    struct Node {
        std::array<std::size_t, alphabetSize> next;
        std::size_t failure = 0;
        std::size_t output = missing;
        std::size_t wordId = missing;

        Node() { next.fill(missing); }
    };

    std::vector<std::string> words_;
    std::vector<Node> nodes_;

    void insert(std::size_t id) {
        if (words_[id].empty()) {
            throw std::invalid_argument("word list contains an empty word");
        }
        std::size_t state = 0;
        for (const unsigned char byte : words_[id]) {
            if (byte < 'a' || byte > 'z') {
                throw std::invalid_argument("expected a normalized word list");
            }
            const auto letter = byte - 'a';
            auto next = nodes_[state].next[letter];
            if (next == missing) {
                next = nodes_.size();
                nodes_[state].next[letter] = next;
                nodes_.emplace_back();
            }
            state = next;
        }
        nodes_[state].wordId = id;
    }

    void build() {
        std::queue<std::size_t> pending;
        for (auto& next : nodes_[0].next) {
            if (next == missing) {
                next = 0;
            } else {
                pending.push(next);
            }
        }

        while (!pending.empty()) {
            const auto state = pending.front();
            pending.pop();
            const auto failure = nodes_[state].failure;
            for (std::size_t letter = 0; letter < alphabetSize; ++letter) {
                auto& next = nodes_[state].next[letter];
                const auto fallback = nodes_[failure].next[letter];
                if (next == missing) {
                    next = fallback;
                } else {
                    nodes_[next].failure = fallback;
                    const auto& suffix = nodes_[fallback];
                    nodes_[next].output = suffix.wordId == missing ? suffix.output : fallback;
                    pending.push(next);
                }
            }
        }
    }
};

}  // namespace badword

#endif
