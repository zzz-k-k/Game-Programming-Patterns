#pragma once

#include "command_console/command_types.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace command_console {

class CommandRegistry {
public:
    // 注册失败属于启动配置错误，因此使用异常，而不是用户命令错误。
    void add(CommandDefinition definition);

    const CommandDefinition* find(const std::string& name) const noexcept;

    std::vector<std::reference_wrapper<const CommandDefinition>> list() const;

    CommandResult execute(const std::vector<std::string>& tokens) const;

private:
    std::unordered_map<std::string, CommandDefinition> commands_;
};

}  // namespace command_console
