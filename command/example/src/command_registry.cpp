#include "command_console/command_registry.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

namespace command_console {

void CommandRegistry::add(CommandDefinition definition) {
    if (definition.name.empty()) {
        throw std::invalid_argument("命令名称不能为空");
    }
    if (!definition.handler) {
        throw std::invalid_argument("命令必须具有处理函数: " + definition.name);
    }
    if (definition.minimumArguments > definition.maximumArguments) {
        throw std::invalid_argument("命令参数范围无效: " + definition.name);
    }

    const std::string name = definition.name;
    const auto inserted = commands_.emplace(name, std::move(definition));
    if (!inserted.second) {
        throw std::invalid_argument("命令重复注册: " + name);
    }
}

const CommandDefinition* CommandRegistry::find(const std::string& name) const noexcept {
    const auto iterator = commands_.find(name);
    return iterator == commands_.end() ? nullptr : &iterator->second;
}

std::vector<std::reference_wrapper<const CommandDefinition>> CommandRegistry::list() const {
    std::vector<std::reference_wrapper<const CommandDefinition>> result;
    result.reserve(commands_.size());

    for (const auto& entry : commands_) {
        result.push_back(std::cref(entry.second));
    }

    std::sort(result.begin(), result.end(), [](const auto& left, const auto& right) {
        return left.get().name < right.get().name;
    });
    return result;
}

CommandResult CommandRegistry::execute(const std::vector<std::string>& tokens) const {
    if (tokens.empty()) {
        return CommandResult::success();
    }

    const CommandDefinition* definition = find(tokens.front());
    if (definition == nullptr) {
        return CommandResult::failure(
            "未知命令：" + tokens.front() + "（输入 help 查看命令列表）");
    }

    std::vector<std::string> argumentValues(tokens.begin() + 1, tokens.end());
    const std::size_t count = argumentValues.size();
    if (count < definition->minimumArguments || count > definition->maximumArguments) {
        return CommandResult::failure("用法：" + definition->usage);
    }

    try {
        return definition->handler(CommandArguments(std::move(argumentValues)));
    } catch (const std::exception& exception) {
        return CommandResult::failure(
            "命令执行时发生异常：" + std::string(exception.what()));
    } catch (...) {
        return CommandResult::failure("命令执行时发生未知异常");
    }
}

}  // namespace command_console
