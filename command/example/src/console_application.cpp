#include "command_console/console_application.hpp"

#include "command_console/command_parser.hpp"

#include <istream>
#include <ostream>
#include <utility>

namespace command_console {

ConsoleApplication::ConsoleApplication(
    const CommandRegistry& registry,
    std::istream& input,
    std::ostream& output,
    std::string prompt)
    : registry_(registry),
      input_(input),
      output_(output),
      prompt_(std::move(prompt)) {}

int ConsoleApplication::run() const {
    std::string line;

    while (true) {
        output_ << prompt_;
        output_.flush();

        if (!std::getline(input_, line)) {
            output_ << '\n';
            return 0;
        }

        ParseResult parsed = CommandParser::parse(line);
        if (!parsed.succeeded) {
            output_ << "错误：" << parsed.error << '\n';
            continue;
        }
        if (parsed.tokens.empty()) {
            continue;
        }

        CommandResult result = registry_.execute(parsed.tokens);
        if (!result.message.empty()) {
            if (!result.succeeded) {
                output_ << "错误：";
            }
            output_ << result.message << '\n';
        }

        if (result.flow == CommandFlow::Exit) {
            return result.succeeded ? 0 : 1;
        }
    }
}

}  // namespace command_console
