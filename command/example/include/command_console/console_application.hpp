#pragma once

#include "command_console/command_registry.hpp"

#include <iosfwd>
#include <string>

namespace command_console {

class ConsoleApplication {
public:
    ConsoleApplication(
        const CommandRegistry& registry,
        std::istream& input,
        std::ostream& output,
        std::string prompt = "> ");

    int run() const;

private:
    const CommandRegistry& registry_;
    std::istream& input_;
    std::ostream& output_;
    std::string prompt_;
};

}  // namespace command_console
