#include "filter.hpp"

#include <fstream>
#include <iostream>
#include <string>
#include <string_view>

namespace {

void printFiltered(const badword::Filter& filter, std::string_view message) {
    const auto result = filter.apply(message);
    std::cout << result.text << '\n' << "Found " << result.count
              << (result.count == 1 ? " bad word\n" : " bad words\n");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc != 2 && argc != 3) {
        std::cerr << "Usage: filter WORDS.txt [\"message\"]\n";
        return 2;
    }

    try {
        std::ifstream input(argv[1], std::ios::binary);
        if (!input) {
            throw std::runtime_error("cannot open word list: " + std::string(argv[1]));
        }
        const badword::Filter filter(badword::readWords(input));
        if (argc == 3) {
            printFiltered(filter, argv[2]);
        } else {
            std::string message;
            while (std::getline(std::cin, message)) {
                printFiltered(filter, message);
            }
            if (std::cin.bad()) {
                throw std::runtime_error("error reading messages");
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
