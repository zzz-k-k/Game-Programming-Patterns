#include "command_console/command_registry.hpp"
#include "command_console/console_application.hpp"

#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using command_console::CommandArguments;
using command_console::CommandDefinition;
using command_console::CommandRegistry;
using command_console::CommandResult;

struct Player {
    int x{0};
    int y{0};
};

struct Enemy {
    std::string type;
};

struct GameWorld {
    Player player;
    std::vector<Enemy> enemies;
};



void registerBuiltInCommands(CommandRegistry& registry) {
    registry.add(CommandDefinition{
        "help",
        "help [command]",
        "显示全部命令，或者某个命令的详细用法",
        0,
        1,
        [&registry](const CommandArguments& arguments) {
            std::ostringstream output;
            if (arguments.size() == 1) {
                const auto* definition = registry.find(arguments.at(0));
                if (definition == nullptr) {
                    return CommandResult::failure("没有名为 " + arguments.at(0) + " 的命令");
                }
                output << definition->usage << "\n  " << definition->summary;
                return CommandResult::success(output.str());
            }

            output << "可用命令：";
            for (const auto& reference : registry.list()) {
                const auto& definition = reference.get();
                output << "\n  " << definition.usage << "\n    " << definition.summary;
            }
            return CommandResult::success(output.str());
        }});

    registry.add(CommandDefinition{
        "exit",
        "exit",
        "退出程序",
        0,
        0,
        [](const CommandArguments&) {
            return CommandResult::exit("程序结束");
        }});
}

void registerGameCommands(CommandRegistry& registry, GameWorld& world) {
    registry.add(CommandDefinition{
        "player.move",
        "player.move <delta-x> <delta-y>",
        "按给定偏移量移动玩家",
        2,
        2,
        [&world](const CommandArguments& arguments) {
            const auto deltaX = arguments.intAt(0);
            const auto deltaY = arguments.intAt(1);
            if (!deltaX || !deltaY) {
                return CommandResult::failure("delta-x 和 delta-y 必须是整数");
            }

            const int oldX = world.player.x;
            const int oldY = world.player.y;
            world.player.x += *deltaX;
            world.player.y += *deltaY;

            std::ostringstream output;
            output << "玩家从 (" << oldX << ", " << oldY << ") 移动到 ("
                   << world.player.x << ", " << world.player.y << ")";
            return CommandResult::success(output.str());
        }});

    registry.add(CommandDefinition{
        "enemy.spawn",
        "enemy.spawn <type>",
        "生成一个指定类型的敌人；带空格的类型可以使用引号",
        1,
        1,
        [&world](const CommandArguments& arguments) {
            world.enemies.push_back(Enemy{arguments.at(0)});
            return CommandResult::success(
                "已生成敌人 " + arguments.at(0)
                + "，当前敌人数量：" + std::to_string(world.enemies.size()));
        }});

    registry.add(CommandDefinition{
        "game.status",
        "game.status",
        "显示当前世界状态",
        0,
        0,
        [&world](const CommandArguments&) {
            std::ostringstream output;
            output << "玩家位置：("
                   << world.player.x << ", " << world.player.y << ")\n"
                   << "敌人数量：" << world.enemies.size();
            return CommandResult::success(output.str());
        }});
}



}  // namespace

int main() {
    try {
        GameWorld world;
        CommandRegistry registry;

        registerBuiltInCommands(registry);
        registerGameCommands(registry, world);

        std::cout << "Game Pattern Console\n输入 help 查看可用命令。\n";
        command_console::ConsoleApplication application(
            registry, std::cin, std::cout);
        return application.run();
    } catch (const std::exception& exception) {
        std::cerr << "程序初始化失败：" << exception.what() << '\n';
        return 1;
    }
}
