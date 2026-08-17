#pragma once

#include <charconv>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace command_console {

enum class CommandFlow {
    Continue,
    Exit
};

struct CommandResult {
    bool succeeded{true};
    std::string message;
    CommandFlow flow{CommandFlow::Continue};

    static CommandResult success(std::string message = {}) {
        return {true, std::move(message), CommandFlow::Continue};
    }

    static CommandResult failure(std::string message) {
        return {false, std::move(message), CommandFlow::Continue};
    }

    static CommandResult exit(std::string message = {}) {
        return {true, std::move(message), CommandFlow::Exit};
    }
};

class CommandArguments {
public:
    explicit CommandArguments(std::vector<std::string> values)
        : values_(std::move(values)) {}

    std::size_t size() const noexcept { return values_.size(); }

    const std::string& at(std::size_t index) const {
        return values_.at(index);
    }

    std::optional<int> intAt(std::size_t index) const noexcept {
        if (index >= values_.size()) {
            return std::nullopt;
        }

        const std::string& text = values_[index];
        int value = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const auto result = std::from_chars(begin, end, value);

        if (result.ec != std::errc{} || result.ptr != end) {
            return std::nullopt;
        }
        return value;
    }

private:
    std::vector<std::string> values_;
};

using CommandHandler = std::function<CommandResult(const CommandArguments&)>;

struct CommandDefinition {
    std::string name;
    std::string usage;
    std::string summary;
    std::size_t minimumArguments{0};
    std::size_t maximumArguments{0};
    CommandHandler handler;
};

}  // namespace command_console
