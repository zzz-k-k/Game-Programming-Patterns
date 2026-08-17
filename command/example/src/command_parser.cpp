#include "command_console/command_parser.hpp"

#include <cctype>
#include <utility>

namespace command_console {
namespace {

enum class QuoteMode {
    None,
    Single,
    Double
};

}  // namespace

ParseResult CommandParser::parse(const std::string& line) {
    std::vector<std::string> tokens;
    std::string current;
    QuoteMode quoteMode = QuoteMode::None;
    bool tokenStarted = false;

    for (std::size_t index = 0; index < line.size(); ++index) {
        const char character = line[index];

        if (quoteMode == QuoteMode::None) {
            if (std::isspace(static_cast<unsigned char>(character)) != 0) {
                if (tokenStarted) {
                    tokens.push_back(std::move(current));
                    current.clear();
                    tokenStarted = false;
                }
            } else if (character == '\'') {
                quoteMode = QuoteMode::Single;
                tokenStarted = true;
            } else if (character == '"') {
                quoteMode = QuoteMode::Double;
                tokenStarted = true;
            } else {
                current.push_back(character);
                tokenStarted = true;
            }
            continue;
        }

        if (quoteMode == QuoteMode::Single) {
            if (character == '\'') {
                quoteMode = QuoteMode::None;
            } else {
                current.push_back(character);
            }
            continue;
        }

        if (character == '"') {
            quoteMode = QuoteMode::None;
        } else if (character == '\\' && index + 1 < line.size()
                   && (line[index + 1] == '"' || line[index + 1] == '\\')) {
            current.push_back(line[++index]);
        } else {
            current.push_back(character);
        }
    }

    if (quoteMode != QuoteMode::None) {
        return {false, {}, "引号没有闭合"};
    }

    if (tokenStarted) {
        tokens.push_back(std::move(current));
    }

    return {true, std::move(tokens), {}};
}

}  // namespace command_console
