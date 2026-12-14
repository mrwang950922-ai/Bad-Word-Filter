#include "../src/filter.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t caseCount = 2000;
constexpr std::uint32_t seed = 20261214;
using Position = std::pair<std::size_t, std::size_t>;

struct Expected {
    std::vector<Position> matches;
    std::string masked;
};

char foldAscii(char byte) {
    return byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte + ('a' - 'A')) : byte;
}

Expected findByScanning(const std::vector<std::string>& patterns, const std::string& message) {
    Expected expected{{}, message};
    for (std::size_t id = 0; id < patterns.size(); ++id) {
        const auto& pattern = patterns[id];
        for (std::size_t start = 0; start + pattern.size() <= message.size(); ++start) {
            const auto candidate = message.begin() + start;
            const bool equal = std::equal(pattern.begin(), pattern.end(), candidate,
                [](char patternByte, char messageByte) { return patternByte == foldAscii(messageByte); });
            if (equal) {
                expected.matches.emplace_back(start + pattern.size() - 1, id);
                std::fill_n(expected.masked.begin() + start, pattern.size(), '*');
            }
        }
    }
    std::sort(expected.matches.begin(), expected.matches.end());
    return expected;
}

std::string makePattern(std::mt19937& random, std::size_t size) {
    constexpr std::array<char, 6> letters{'a', 'b', 'c', 'x', 'y', 'z'};
    std::string pattern(size, 'a');
    for (char& byte : pattern) {
        byte = letters[random() % letters.size()];
    }
    return pattern;
}

std::vector<std::string> makeDictionary(std::mt19937& random) {
    const auto stem = makePattern(random, 3);
    std::vector<std::string> patterns{stem, stem.substr(1), stem.substr(2)};
    std::unordered_set<std::string> seen(patterns.begin(), patterns.end());
    const std::size_t count = 3 + random() % 13;
    while (patterns.size() < count) {
        auto pattern = makePattern(random, 1 + random() % 8);
        if (seen.insert(pattern).second) {
            patterns.push_back(std::move(pattern));
        }
    }
    std::shuffle(patterns.begin(), patterns.end(), random);
    return patterns;
}

std::string makeMessage(std::mt19937& random, const std::vector<std::string>& patterns,
                        std::size_t caseIndex) {
    constexpr std::array<char, 25> alphabet{
        'a', 'b', 'c', 'A', 'B', 'C', 'x', 'y', 'z', 'X', 'Y', 'Z', ' ', '\t', '.',
        ',', '-', '*', '!', '0', '7', '\0', '\x80', '\xC3', '\xA9',
    };
    if (caseIndex % 31 == 0) {
        return {};
    }

    std::string message(random() % 96, ' ');
    for (char& byte : message) {
        byte = alphabet[random() % alphabet.size()];
    }
    auto injected = patterns[random() % patterns.size()];
    for (char& byte : injected) {
        if (random() % 2 == 0) {
            byte = static_cast<char>(byte - ('a' - 'A'));
        }
    }
    message.insert(random() % (message.size() + 1), injected);
    message.append("\0\xC3\xA9", 3);
    message.append(patterns.back());
    return message;
}

void compareWithOracle(const std::vector<std::string>& patterns, const std::string& message) {
    const auto expected = findByScanning(patterns, message);
    const badword::Filter filter(patterns);

    std::vector<Position> actual;
    for (const auto& match : filter.match(message)) {
        actual.emplace_back(match.end, match.wordId);
    }
    std::sort(actual.begin(), actual.end());
    if (actual != expected.matches) {
        throw std::runtime_error("match (end, wordId) pairs differ");
    }

    const auto filtered = filter.apply(message);
    if (filtered.text.size() != message.size()) {
        throw std::runtime_error("masked output changed message length");
    }
    if (filtered.text != expected.masked) {
        throw std::runtime_error("masked bytes differ");
    }
    if (filtered.count != expected.matches.size()) {
        throw std::runtime_error("match count differs");
    }
}

}  // namespace

int main() {
    std::mt19937 random(seed);
    for (std::size_t caseIndex = 0; caseIndex < caseCount; ++caseIndex) {
        const auto patterns = makeDictionary(random);
        const auto message = makeMessage(random, patterns, caseIndex);
        try {
            compareWithOracle(patterns, message);
        } catch (const std::exception& error) {
            std::cerr << "Case " << caseIndex << ", seed " << seed << ": " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << "Passed " << caseCount << " randomized oracle cases, seed " << seed << '\n';
}
