#pragma once

#include <string>
#include <vector>

namespace command_console {

struct ParseResult {
    bool succeeded{false};
    std::vector<std::string> tokens;
    std::string error;
};

class CommandParser {
public:
    static ParseResult parse(const std::string& line);
};

}  // namespace command_console
