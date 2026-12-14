#include "../src/filter.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;

constexpr std::size_t textSize = 20000;
constexpr std::size_t trialCount = 9;
constexpr std::uint32_t seed = 20261214;

class RepeatedKmp {
public:
    explicit RepeatedKmp(const std::vector<std::string>& words) : words_(words) {
        for (const auto& word : words_) {
            std::vector<std::size_t> prefix(word.size());
            std::size_t matched = 0;
            for (std::size_t position = 1; position < word.size(); ++position) {
                while (matched && word[matched] != word[position]) {
                    matched = prefix[matched - 1];
                }
                if (word[matched] == word[position]) {
                    ++matched;
                }
                prefix[position] = matched;
            }
            prefixes_.push_back(std::move(prefix));
        }
    }

    std::vector<badword::Match> match(std::string_view text) const {
        std::vector<badword::Match> matches;
        for (std::size_t id = 0; id < words_.size(); ++id) {
            const auto& word = words_[id];
            const auto& prefix = prefixes_[id];
            std::size_t matched = 0;
            for (std::size_t offset = 0; offset < text.size(); ++offset) {
                const auto letter = badword::letterIndex(static_cast<unsigned char>(text[offset]));
                if (letter == badword::missing) {
                    matched = 0;
                    continue;
                }
                const char normalized = static_cast<char>('a' + letter);
                while (matched && word[matched] != normalized) {
                    matched = prefix[matched - 1];
                }
                if (word[matched] == normalized) {
                    ++matched;
                }
                if (matched == word.size()) {
                    matches.push_back({offset, id});
                    matched = prefix[matched - 1];
                }
            }
        }
        return matches;
    }

private:
    std::vector<std::string> words_;
    std::vector<std::vector<std::size_t>> prefixes_;
};

std::vector<std::string> generatedWords(std::size_t count) {
    std::vector<std::string> words;
    for (std::size_t id = 0; id < count; ++id) {
        std::string word = "qzvkaaaa";
        auto code = id;
        for (std::size_t index = word.size(); index > 4; --index) {
            word[index - 1] = static_cast<char>('a' + code % 26);
            code /= 26;
        }
        words.push_back(std::move(word));
    }
    return words;
}

std::string generatedText(const std::vector<std::string>& words) {
    std::mt19937 random(seed);
    std::string text(textSize, ' ');
    constexpr std::string_view symbols = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ ,.!";
    for (char& byte : text) {
        byte = symbols[random() % symbols.size()];
    }
    for (std::size_t offset = 200, injection = 0; offset + 8 <= text.size(); offset += 997, ++injection) {
        const auto& word = words[(injection * 7) % 50];
        text.replace(offset, word.size(), word);
    }
    return text;
}

struct Trial {
    double construction;
    double search;
    std::vector<badword::Match> matches;
};

template <typename Matcher>
Trial run(const std::vector<std::string>& words, std::string_view text) {
    const auto start = Clock::now();
    const Matcher matcher(words);
    const auto built = Clock::now();
    auto matches = matcher.match(text);
    const auto finished = Clock::now();
    return {Milliseconds(built - start).count(), Milliseconds(finished - built).count(),
            std::move(matches)};
}

void orderMatches(std::vector<badword::Match>& matches) {
    std::sort(matches.begin(), matches.end(), [](const auto& left, const auto& right) {
        return std::tie(left.end, left.wordId) < std::tie(right.end, right.wordId);
    });
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

void benchmark(const std::vector<std::string>& words, std::string_view text) {
    (void)run<badword::Filter>(words, text);
    (void)run<RepeatedKmp>(words, text);

    std::vector<double> ahoBuild, ahoSearch, kmpBuild, kmpSearch;
    std::size_t hits = 0;
    for (std::size_t trial = 0; trial < trialCount; ++trial) {
        Trial aho{};
        Trial kmp{};
        if (trial % 2 == 0) {
            aho = run<badword::Filter>(words, text);
            kmp = run<RepeatedKmp>(words, text);
        } else {
            kmp = run<RepeatedKmp>(words, text);
            aho = run<badword::Filter>(words, text);
        }
        orderMatches(aho.matches);
        orderMatches(kmp.matches);
        if (aho.matches != kmp.matches) {
            throw std::runtime_error("Aho-Corasick and repeated KMP disagreed");
        }
        hits = aho.matches.size();
        ahoBuild.push_back(aho.construction);
        ahoSearch.push_back(aho.search);
        kmpBuild.push_back(kmp.construction);
        kmpSearch.push_back(kmp.search);
    }

    std::cout << words.size() << ',' << text.size() << ',' << hits << ',' << median(ahoBuild) << ','
              << median(ahoSearch) << ',' << median(kmpBuild) << ',' << median(kmpSearch) << '\n';
}

}  // namespace

int main() {
    try {
        const auto words = generatedWords(1000);
        const auto text = generatedText(words);
        std::cout << std::fixed << std::setprecision(4)
                  << "k,n,z,aho_build_ms,aho_search_ms,kmp_build_ms,kmp_search_ms\n";
        for (const auto count : {50, 200, 1000}) {
            benchmark({words.begin(), words.begin() + count}, text);
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
