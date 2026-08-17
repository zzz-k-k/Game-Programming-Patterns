# 命令行游戏模式实验台：系统设计

## 1. 文档目的

本系统为《游戏编程模式》的纯代码示例提供一个统一运行入口。程序编译并启动后，使用者可以在命令行中输入命令，调用编译进程序且已完成注册的 C++ 函数。例如：

```text
> player.move 3 -2
玩家从 (0, 0) 移动到 (3, -2)

> enemy.spawn "dark knight"
已生成敌人 dark knight，当前敌人数量：1
```

这里的“命令”不会启动操作系统 shell，也不会动态执行任意源码。它只负责找到程序启动时注册的处理函数，并在当前进程内同步调用它。这样既能模拟游戏引擎的开发者控制台，又不会为了演示设计模式而引入真正的游戏引擎。

本文采用 **C++17**。参考实现只使用 C++ 标准库和 CMake，不依赖虚构 API 或第三方库。所有展示的项目 API 都已经在 [`example`](./example/) 中实现，并通过实际编译和运行验证。

## 2. 目标与边界

### 2.1 目标

- 将字符串命令映射到普通 C++ 函数或 lambda。
- 支持参数拆分、带空格的引号参数和整数转换。
- 统一处理未知命令、参数数量错误、类型错误和执行异常。
- 自动生成 `help` 信息，避免帮助文本和实际参数规则分离。
- 让不同设计模式只注册自己的命令，不重复实现输入循环。
- 保持同步、确定性的执行流程，便于观察输出和编写测试。

### 2.2 当前不解决的问题

- 不在程序运行期间编译新的 C++ 代码。
- 不提供 Lua、Python 等脚本运行时。
- 不直接调用 PowerShell、CMD 或 Bash。
- 不处理网络远程控制、权限系统和多人并发输入。
- 不承担游戏引擎的渲染、场景管理、资源管理或帧循环职责。

如果以后确实需要运行时脚本，应把“脚本系统”作为独立模块接入命令处理函数，而不是让命令解析器直接执行任意文本。

## 3. 总体结构

```mermaid
flowchart LR
    A["std::getline 读取一行"] --> B["CommandParser 解析 token"]
    B -->|"解析失败"| O["std::ostream 输出错误"]
    B --> C["CommandRegistry 查找定义"]
    C -->|"未知命令或参数数量错误"| O
    C --> D["CommandHandler 执行业务函数"]
    D --> E["CommandResult"]
    E --> O
    E -->|"CommandFlow::Exit"| F["结束输入循环"]
    D --> G["Player / GameWorld / 模式示例对象"]
```

系统分为四层：

| 层次 | 组件 | 职责 |
| --- | --- | --- |
| 输入层 | `ConsoleApplication` | 读取输入、显示提示符、输出结果、决定何时退出 |
| 语法层 | `CommandParser` | 把一行文本拆成命令名和参数 |
| 分发层 | `CommandRegistry` | 注册、查找、列出命令，并检查参数数量 |
| 业务层 | 已注册的 lambda/函数 | 修改游戏状态或运行某个设计模式示例 |

这种分层使解析器不知道 `Player`，注册表不知道状态模式或对象池，业务对象也不需要知道输入来自命令行。

## 4. 目录结构

```text
command/
├── README.md
└── example/
    ├── CMakeLists.txt
    ├── include/command_console/
    │   ├── command_types.hpp
    │   ├── command_parser.hpp
    │   ├── command_registry.hpp
    │   └── console_application.hpp
    └── src/
        ├── command_parser.cpp
        ├── command_registry.cpp
        ├── console_application.cpp
        └── main.cpp
```

`command_console` 目录是可复用的基础设施，`main.cpp` 中的 `GameWorld` 和具体命令则是示例业务代码。未来可以先保持这个结构，等出现第二个可执行示例时，再把基础设施提取成独立 CMake library。

## 5. 核心数据模型

核心类型位于 [`command_types.hpp`](./example/include/command_console/command_types.hpp)。

### 5.1 `CommandDefinition`

一条命令不仅包含处理函数，还包含完成校验和帮助输出所需的元数据：

```cpp
using CommandHandler = std::function<CommandResult(const CommandArguments&)>;

struct CommandDefinition {
    std::string name;
    std::string usage;
    std::string summary;
    std::size_t minimumArguments{0};
    std::size_t maximumArguments{0};
    CommandHandler handler;
};
```

这里使用的 `std::function`、`std::string` 和 `std::size_t` 都是 C++ 标准库类型。`std::function` 允许注册：

- 普通函数；
- lambda；
- 捕获对象引用的 lambda；
- 通过 lambda 包装的成员函数调用。

`minimumArguments` 和 `maximumArguments` 由注册表统一检查。例如 `help` 接受 0 到 1 个参数，而 `player.move` 必须接受 2 个参数。这两个数字统计的都是**不含命令名**的参数个数，与 `CommandArguments` 的下标体系一致（见 5.2.1）。

`CommandDefinition` 没有自定义构造函数，是一个聚合类型，因此示例代码使用按位置的聚合初始化：

```cpp
CommandDefinition{
    "player.move",                    // name
    "player.move <delta-x> <delta-y>",// usage
    "按给定偏移量移动玩家",             // summary
    2,                                // minimumArguments
    2,                                // maximumArguments
    [&world](const CommandArguments&) { /* ... */ }};  // handler
```

由此产生两条实际约束：

- **字段顺序即调用约定。** 新增字段只能加在末尾，否则所有注册点都要同步修改，而且 `usage` 和 `summary` 类型相同，写反了不会有编译错误，只会让帮助输出错位。
- **`maximumArguments` 默认为 0。** 默认值意味着“不接受任何参数”，而不是“不限制”。只写 `minimumArguments` 而漏掉 `maximumArguments` 会得到 `min > max`，`add()` 会在启动时抛出 `std::invalid_argument`（见 6.2），不会留到运行期才暴露。

### 5.2 `CommandArguments`

`CommandArguments` 是 handler 与解析结果之间唯一的接触面。它有意做得很小：一个私有 `std::vector<std::string>` 加三个公开成员。

```cpp
class CommandArguments {
public:
    explicit CommandArguments(std::vector<std::string> values)
        : values_(std::move(values)) {}

    std::size_t size() const noexcept { return values_.size(); }

    const std::string& at(std::size_t index) const {
        return values_.at(index);
    }

    // 头文件中就地定义，函数体见 5.2.5
    std::optional<int> intAt(std::size_t index) const noexcept;

private:
    std::vector<std::string> values_;
};
```

| 成员 | 返回 | 越界时 | `noexcept` |
| --- | --- | --- | --- |
| `size()` | `std::size_t` | 不适用 | 是 |
| `at(index)` | `const std::string&` | 抛 `std::out_of_range` | 否 |
| `intAt(index)` | `std::optional<int>` | 返回 `std::nullopt` | 是 |

#### 5.2.1 它保存的内容：命令名已经被剥离

`CommandArguments` 由 `CommandRegistry::execute()` 构造，而不是由解析器或 handler 构造：

```cpp
std::vector<std::string> argumentValues(tokens.begin() + 1, tokens.end());
// ...数量校验...
return definition->handler(CommandArguments(std::move(argumentValues)));
```

`tokens.begin() + 1` 是关键：token 0 是命令名，已经被注册表用于查表，不再出现在参数里。

| 输入 | `tokens` | `values_` | `size()` | `at(0)` |
| --- | --- | --- | --- | --- |
| `player.move 3 -2` | `player.move`, `3`, `-2` | `3`, `-2` | 2 | `"3"` |
| `game.status` | `game.status` | 空 | 0 | 抛 `std::out_of_range` |

于是 handler 中的下标 0 永远是第一个真实参数，不需要每个 handler 自己记得跳过命令名——这类“每处都要记得做一次”的偏移量是典型的错误来源，集中到一处后就消失了。

#### 5.2.2 为什么是一个类，而不是直接传 `std::vector<std::string>`

`CommandHandler` 完全可以定义成接收 `const std::vector<std::string>&`，功能不会缺失。选择包一层是为了四件事：

- **收窄接口。** handler 拿到的类型上根本不存在 `push_back()`、`clear()`、`operator[]`，解析结果无法被 handler 改写，也无法被无检查地越界访问。
- **让类型转换只有一份实现。** 如果直接传 vector，每个需要整数的 handler 都得自己调用 `std::stoi` 并自己 `try`/`catch`，转换规则和错误文案会随 handler 数量增长而发散。第 15 节“避免在 handler 中重复解析”的约束，正是靠这个类才有了强制力。
- **预留扩展点。** 以后增加 `boolAt()`、`floatAt()` 不会改变 `CommandHandler` 的签名，已注册的命令一行都不用动（见 5.2.7）。
- **构造函数是 `explicit` 的。** `std::vector<std::string>` 不会隐式转成 `CommandArguments`，参数传递必须是明确的。

#### 5.2.3 所有权与生命周期

`CommandArguments` 是**值类型**：它按值接收 vector 并 move 进 `values_`，自己持有那份字符串，不是指向 `ParseResult` 的视图。因此 handler 执行期间不依赖 token 容器是否还活着，也没有 `std::string_view` 悬垂的问题。

但对象本身是 `execute()` 的一个临时量，handler 拿到的是 `const CommandArguments&`，这次调用结束后它就被销毁。由此得出：

- 可以在 handler 内读取参数，或**按值拷贝**出需要保留的 `std::string`。
- 不能把 `CommandArguments` 的地址、或 `at()` 返回的 `const std::string&` 存进成员变量留待以后使用。

这一点在实现命令模式（第 11 节）时最容易踩到：可撤销的 `MoveCommand` 必须保存**解析后的值**（例如两个 `int`），而不是参数字符串的引用。

#### 5.2.4 两套错误约定，以及为什么不统一

`at()` 越界抛异常，`intAt()` 越界返回 `nullopt`，看起来不一致，实际上对应两类不同的错误来源：

- **`at()` 越界是开发者的 bug。** 注册表在调用 handler 之前已经按 `minimumArguments`/`maximumArguments` 校验过数量了。一个声明 `min = 2` 的 handler 若访问 `at(2)`，说明 handler 与自己的元数据对不上，不是使用者输错了命令。这种情况应该显式响亮地失败，所以沿用 `std::vector::at()` 的 `std::out_of_range`。它会被 `execute()` 的 `catch` 兜住，转换成一条失败结果，控制台继续运行——程序不崩溃，但错误信息足够定位。
- **`intAt()` 失败通常是使用者输错了。** `player.move a b` 是完全正常的用户输入错误，用异常表达代价过高。返回 `std::optional<int>` 让 handler 用一行 `if (!deltaX)` 处理并返回 `CommandResult::failure()`。

`intAt()` 能标 `noexcept`，是因为 `std::from_chars` 本身不抛异常、越界分支也只是返回 `nullopt`，函数体内没有任何可能抛出的操作。这不是随手加的修饰符，而是“转换失败靠返回值表达”这一决定的直接结果。

#### 5.2.5 `intAt()` 的转换规则

```cpp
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
```

两个判断条件各自拦截一类问题：

1. `result.ec != std::errc{}` 覆盖“开头就不是数字”（`std::errc::invalid_argument`）和“数值超出 `int` 范围”（`std::errc::result_out_of_range`）。溢出被明确报错，而不是回绕成一个看起来合理的垃圾值。
2. `result.ptr != end` 拒绝**部分解析**。少了这一行，`12abc` 会变成 `12`、`100%` 会变成 `100`，属于最难发现的一类错误。

以下行为均由 `example` 代码实际运行得出：

| 参数文本 | `intAt()` | 原因 |
| --- | --- | --- |
| `12` | `12` | |
| `-2` | `-2` | `from_chars` 接受前导负号 |
| `007` | `7` | 十进制解析，前导零无特殊含义 |
| `+12` | `nullopt` | 整数版 `from_chars` **不**接受前导正号 |
| `12abc` | `nullopt` | `result.ptr != end` |
| `0x10` | `nullopt` | 默认十进制，在 `x` 处停下，未完整消费 |
| `" 12"`、`"12 "` | `nullopt` | `from_chars` 不跳过空白；只有引号参数才会带上空白 |
| `""` | `nullopt` | 空字符串没有数字 |
| `2147483648` | `nullopt` | 超出 `int` 表示范围（示例平台上 `int` 为 32 位） |
| `-2147483648` | `-2147483648` | 恰好等于下界，合法 |

需要更大范围时不要改 `intAt()` 的返回类型，而应按同样约定新增 `longLongAt()`；改动现有函数会静默改变所有已注册命令的溢出边界。

不使用 `std::stoi` 的原因正是上表中被拒绝的那些情况：`stoi` 默认跳过前导空白、接受合法前缀（`"12abc"` 得到 `12`），并且用异常报告失败，会把 `try`/`catch` 推进每一个 handler。`std::atoi` 更不可用——它无法区分 `"0"` 和 `"abc"`，且溢出是未定义行为。`std::from_chars` 不涉及 locale、不分配内存、不抛异常，是这里唯一需要的语义。

#### 5.2.6 已知取舍：可选参数下 `nullopt` 是二义的

`intAt()` 对“下标越界”和“文本不是整数”返回同一个 `nullopt`。对于 `min == max` 的命令这没有影响，参数一定存在。但可选参数的命令必须先用 `size()` 区分：

```cpp
// pool.acquire [count]，省略时默认为 1
int count = 1;
if (arguments.size() == 1) {
    const auto parsed = arguments.intAt(0);
    if (!parsed) {
        return CommandResult::failure("count 必须是整数");
    }
    count = *parsed;
}
```

保留这个行为，是为了让占多数的固定参数命令保持 `if (!value)` 的简短写法；代价是可选参数要多一次 `size()` 判断。如果将来可选参数的命令变多，应新增 `intAtOr(index, fallback)`，而不是改变 `intAt()` 现有语义——已注册的 handler 依赖它。

#### 5.2.7 如何扩展

新增转换时沿用同一套约定：命名为 `xxxAt(std::size_t)`、返回 `std::optional<T>`、越界与非法都返回 `nullopt`、标 `noexcept`、拒绝部分解析。

```cpp
std::optional<bool> boolAt(std::size_t index) const noexcept {
    if (index >= values_.size()) {
        return std::nullopt;
    }

    const std::string& text = values_[index];
    if (text == "true" || text == "1" || text == "on") {
        return true;
    }
    if (text == "false" || text == "0" || text == "off") {
        return false;
    }
    return std::nullopt;
}
```

浮点需要额外注意：`std::from_chars` 的浮点重载在各标准库中的落地时间差异很大，添加 `doubleAt()` 前应先确认目标编译器是否支持，必要时退回 `std::strtod` 并自行检查结束指针，但对外仍返回 `std::optional<double>`，保持约定一致。

反过来，以下东西**不应该**进入 `CommandArguments`：

- “敌人类型是否在允许列表中”——业务规则，只有业务模块知道，放 handler 或业务对象。
- “参数个数是否正确”——注册表已统一负责（见第 8、9 节），在这里重复检查会产生两处需要同步的规则。
- 输出文案的拼接——那是 `CommandResult` 的职责。

### 5.3 `CommandResult`

处理函数不直接决定控制台循环的行为，而是返回结构化结果：

```cpp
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
```

它同时表达：

- 命令是否成功；
- 要显示给使用者的消息；
- 执行后继续读取，还是退出程序。

因此 `exit` 不需要取得或修改 `ConsoleApplication` 的内部状态。

`succeeded` 和 `flow` 是两个正交的维度，三个静态工厂只覆盖了实际用得到的三种组合：

| 工厂 | `succeeded` | `flow` | 用途 |
| --- | --- | --- | --- |
| `success(msg)` | `true` | `Continue` | 正常完成，`msg` 可省略表示无输出 |
| `failure(msg)` | `false` | `Continue` | 用户输入或业务规则错误，`msg` 必填 |
| `exit(msg)` | `true` | `Exit` | 正常退出 |

第四种组合（失败并退出）没有工厂，需要时按聚合初始化直接写 `CommandResult{false, "致命错误", CommandFlow::Exit}`。之所以不预先提供，是因为在一个教学控制台里“出错就终止会话”应当是个显眼的决定，而不是一个顺手可调的函数。

这三个维度在 `ConsoleApplication::run()` 中各有明确用途：`message` 为空时不打印任何内容（所以 `success()` 可以静默返回）；`succeeded == false` 时消息前会加上 `错误：` 前缀；`flow == Exit` 时循环结束，并用 `succeeded` 决定进程返回码——成功退出返回 0，失败退出返回 1。

## 6. 命令注册

注册发生在输入循环开始之前。以下代码来自可运行示例：

```cpp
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
                return CommandResult::failure(
                    "delta-x 和 delta-y 必须是整数");
            }

            world.player.x += *deltaX;
            world.player.y += *deltaY;
            return CommandResult::success("移动成功");
        }});
}
```

处理函数通过 `[&world]` 捕获真实业务对象的引用。这样 `CommandRegistry` 无须依赖 `GameWorld` 类型，也无须提供 `getPlayer()` 之类假想的引擎 API。

引用捕获要求 `world` 的生命周期长于注册表中的 handler。示例的声明和执行顺序满足这一点：

```cpp
GameWorld world;
CommandRegistry registry;

registerBuiltInCommands(registry);
registerGameCommands(registry, world);

ConsoleApplication application(registry, std::cin, std::cout);
return application.run();
```

如果被捕获对象可能提前销毁，应改用明确的所有权方案，例如捕获 `std::shared_ptr<T>`；不要留下悬空引用。

### 6.1 为什么使用显式注册函数

建议每个模式提供一个明确的注册入口：

```cpp
void registerCommandPatternCommands(CommandRegistry& registry,
                                    CommandPatternDemo& demo);

void registerStatePatternCommands(CommandRegistry& registry,
                                  StatePatternDemo& demo);
```

然后由组合根，也就是 `main()`，决定启用哪些模块。这种方式能直接看出依赖和初始化顺序，也避免全局静态对象初始化顺序以及静态库链接裁剪等问题。

### 6.2 重复注册为什么抛异常

命令重名、名称为空、没有 handler、最小参数数大于最大参数数，都是开发者在程序启动阶段造成的配置错误，不是使用者的输入错误。因此 `CommandRegistry::add()` 抛出 `std::invalid_argument`，让程序尽早失败并指出错误。

## 7. 输入解析规则

[`CommandParser`](./example/src/command_parser.cpp) 使用一个小型状态机，不依赖第三方解析库。当前规则为：

- 空白字符分隔 token；
- 单引号或双引号可以包住带空格的参数；
- `""` 和 `''` 都表示一个空字符串参数；
- 双引号内的 `\"` 表示字面量双引号；
- 双引号内的 `\\` 表示字面量反斜杠；
- 双引号内 `\` 后面若不是 `"` 或 `\`，反斜杠原样保留（没有 `\n`、`\t` 这类转义）；
- 引号外的反斜杠是普通字符；
- 单引号内不处理转义字符，因此可以原样包含 `"`；双引号内也可以原样包含 `'`；
- 引号只切换解析模式，不切分 token，所以引号可以出现在 token 中间；
- 引号未闭合时整条输入失败，不执行任何 handler；
- 空行或全空白行解析成功，但 token 数为 0，控制台直接跳过。

示例（均由实际运行验证）：

| 输入 | 解析结果 |
| --- | --- |
| `player.move 3 -2` | `player.move`, `3`, `-2` |
| `enemy.spawn "dark knight"` | `enemy.spawn`, `dark knight` |
| `enemy.spawn ''` | `enemy.spawn`, 空字符串 |
| `say abc"d e"f` | `say`, `abcd ef` |
| `say "a\"b"` | `say`, `a"b` |
| `say "a\nb"` | `say`, `a\nb`（反斜杠和 `n` 两个字符） |
| `say 'he said "hi"'` | `say`, `he said "hi"` |
| `enemy.spawn "broken` | 错误：引号没有闭合 |

解析器只维护 `QuoteMode` 和一个 `tokenStarted` 标志，没有回溯。`tokenStarted` 单独存在是必要的：`""` 中没有任何字符被写入缓冲区，只有这个标志能区分“出现过一个空参数”和“这里什么都没有”。

转义只支持 `\"` 和 `\\` 是刻意的最小集。控制台参数最终都会走到 `CommandArguments`，由业务 handler 解释；引入 `\n`、`\uXXXX` 会让解析器承担字符串字面量语法的复杂度，却对演示设计模式没有帮助。

命令名称暂时区分大小写。建议统一使用小写的点分命名：

```text
player.move
enemy.spawn
game.status
state.change
pool.stats
```

点号只是命名约定，不具有语法上的特殊含义。

## 8. 查找、校验和执行

`CommandRegistry` 内部使用真实的标准库容器：

```cpp
std::unordered_map<std::string, CommandDefinition> commands_;
```

一次执行的顺序固定如下：

1. 第一个 token 作为命令名称。
2. 使用 `std::unordered_map::find` 查找命令定义。
3. 检查剩余 token 数量是否落在允许范围内。
4. 构造 `CommandArguments`。
5. 同步调用 `std::function` 保存的 handler。
6. 捕获越过 handler 边界的 `std::exception`，转换成失败结果。
7. 控制台显示消息，并根据 `CommandFlow` 决定是否退出。

### 8.1 四个成员函数的分工

| 成员 | 用途 | 失败方式 |
| --- | --- | --- |
| `add(definition)` | 启动阶段注册命令 | 抛 `std::invalid_argument` |
| `find(name)` | 按名字取定义，供 `help` 使用 | 返回 `nullptr`，`noexcept` |
| `list()` | 取全部定义，按名称排序 | 不失败 |
| `execute(tokens)` | 上面的完整七步流程 | 返回失败的 `CommandResult` |

`find()` 返回裸指针而不是引用或 `std::optional`，是因为“命令不存在”是 `help bogus` 这种常见情况，需要一个能表达“没有”的返回值，同时又不希望复制整个 `CommandDefinition`（其中含有一个 `std::function`）。

这个指针的有效期比看上去更稳：`std::unordered_map` 在插入和 rehash 时不会使指向元素的指针和引用失效（只失效迭代器），而且注册表没有提供删除接口。因此只要注册表本身还活着，`find()` 拿到的指针就一直有效。

`list()` 返回 `std::vector<std::reference_wrapper<const CommandDefinition>>` 而不是拷贝：`std::reference_wrapper` 让引用能存进 vector，从而可以排序。排序本身是必需的——`std::unordered_map` 的遍历顺序不作保证，可能随插入历史和实现变化，直接遍历会让 `help` 每次编译后输出顺序都不同，测试也就无从断言。

`execute()` 对空 token 数组返回 `CommandResult::success()`（空消息，不打印任何内容）。`ConsoleApplication` 其实已经提前过滤了空行，这里的分支是为了让 `execute()` 单独作为可测试单元时也有确定行为，不会对空 vector 取 `front()`。

### 8.2 执行时机

handler 默认在控制台输入线程中同步运行。对于这个教学项目，这能保证命令执行顺序和输出顺序一致：

```text
输入 A → A 完成 → 输出 A → 输入 B
```

若某个例子以后需要任务队列或并发，应由该例子的 handler 把任务提交给自己的系统；不应让基础注册表默认为所有命令创建线程。

### 8.3 输入循环如何消费 `CommandResult`

[`ConsoleApplication::run()`](./example/src/console_application.cpp) 是流程的最后一环，本身没有任何命令知识：

```cpp
while (true) {
    output_ << prompt_;
    output_.flush();

    if (!std::getline(input_, line)) {   // EOF（Ctrl+Z / Ctrl+D）或流出错
        output_ << '\n';
        return 0;
    }

    ParseResult parsed = CommandParser::parse(line);
    if (!parsed.succeeded) {             // 引号未闭合，不查注册表
        output_ << "错误：" << parsed.error << '\n';
        continue;
    }
    if (parsed.tokens.empty()) {         // 空行，静默跳过
        continue;
    }

    CommandResult result = registry_.execute(parsed.tokens);
    if (!result.message.empty()) {       // 空消息不产生任何输出
        if (!result.succeeded) {
            output_ << "错误：";
        }
        output_ << result.message << '\n';
    }

    if (result.flow == CommandFlow::Exit) {
        return result.succeeded ? 0 : 1;
    }
}
```

几个容易被忽略的细节：

- **提示符后显式 `flush()`。** `std::cout` 连到终端时通常会及时刷新，但输出重定向到文件或管道时是全缓冲的，不刷新会导致提示符晚于命令输出出现，脚本化测试的期望输出也会乱序。
- **EOF 返回 0，而不是当成错误。** 管道输入结束（`echo ... | command_console`）与用户主动 `exit` 一样属于正常结束；末尾补一个换行是为了让终端提示符从新行开始。
- **只有 `Exit` 能结束循环。** handler 返回失败不会终止会话，这正是第 9 节错误模型成立的前提：使用者输错命令后可以直接重试。
- **成员是 `const CommandRegistry&`。** 循环持有的是 const 引用，因此它自己无法调用 `add()`，命令集在会话期间不会被输入层改动。这只约束了控制台一侧；其他线程若仍持有非 const 引用，依然可能并发修改，所以第 15 节第 2 条的约束仍需人工遵守。

## 9. 错误模型

错误按产生阶段处理：

| 阶段 | 示例 | 处理方式 |
| --- | --- | --- |
| 启动注册 | 命令重复、handler 为空 | 抛 `std::invalid_argument`，启动失败 |
| 文本解析 | 引号未闭合 | 返回 `ParseResult` 错误，不查询注册表 |
| 命令查找 | 命令不存在 | 返回失败的 `CommandResult` |
| 通用参数校验 | 参数数量错误 | 返回实际 `usage` |
| 业务参数校验 | `x` 不能转为整数 | handler 返回失败结果 |
| 业务执行 | handler 抛出异常 | 注册表边界转换成失败结果，循环继续 |

参数数量适合由框架统一验证，而“敌人类型是否存在”“对象池容量是否有效”等语义规则必须留给业务 handler，因为只有业务模块理解这些规则。

最后一行的异常边界由 `execute()` 中两个 catch 组成：`catch (const std::exception&)` 取出 `what()` 拼进消息，`catch (...)` 兜住其余一切并给出“未知异常”。加上第二个是因为一次输错命令不应该结束整个会话——即使 handler 抛出的东西不继承自 `std::exception`，控制台也只是打印一条错误并继续。异常在这里被转换成 `CommandResult`，而不是继续向上传播。`main()` 的 `try` 虽然在语法上也包住了 `run()`，但它的错误文案是“程序初始化失败”，实际针对的是 6.2 描述的注册错误；正因为 `execute()` 已经把 handler 异常拦在里面，运行期通常不会有东西走到那个 `catch`。

`CommandArguments::at()` 越界属于这一行的特例：它是 handler 自身的 bug（见 5.2.4），但同样被转换成失败结果，程序不会崩溃。

## 10. `help` 也是普通命令

`help` 不需要在输入循环中硬编码。它通过捕获 `registry` 查询已注册定义：

```cpp
registry.add(CommandDefinition{
    "help",
    "help [command]",
    "显示全部命令，或者某个命令的详细用法",
    0,
    1,
    [&registry](const CommandArguments& arguments) {
        // registry.find(...) 或 registry.list(...)
        // 拼接完成后返回 CommandResult
    }});
```

`CommandRegistry::list()` 会按名称排序，所以帮助输出不会受到 `std::unordered_map` 迭代顺序的影响。

## 11. 它与“命令模式”的关系

当前基础设施是一个**命令注册与分发系统**，但注册一个 lambda 并不等于完整实现了书中的命令模式。

普通 handler 适合即时操作：

```text
game.status
pool.stats
observer.publish damage
```

当操作需要撤销、重做、排队、保存或回放时，可以在业务层引入命令对象：

```cpp
class GameCommand {
public:
    virtual ~GameCommand() = default;
    virtual void execute(GameWorld& world) = 0;
    virtual void undo(GameWorld& world) = 0;
};
```

然后让控制台 handler 创建并提交对象：

```cpp
registry.add(CommandDefinition{
    "player.move",
    "player.move <delta-x> <delta-y>",
    "创建并执行一个可撤销的移动命令",
    2,
    2,
    [&history, &world](const CommandArguments& arguments) {
        // 解析参数
        // history.execute(std::make_unique<MoveCommand>(dx, dy), world);
        return CommandResult::success("移动命令已执行");
    }});
```

上面的 `GameCommand` 是建议的业务接口；`MoveCommand` 和 `history` 只有在实现命令模式章节时才需要真正创建。基础控制台不应为了潜在的撤销功能，强迫每一条查询命令都成为对象。

## 12. 如何承载其他设计模式示例

每个模式可以持有自己的示例状态，并注册一组操作：

| 模式 | 建议命令 |
| --- | --- |
| 状态模式 | `hero.press-jump`, `hero.press-down`, `hero.state` |
| 观察者模式 | `observer.add`, `observer.remove`, `event.publish` |
| 对象池 | `pool.acquire`, `pool.release`, `pool.stats` |
| 享元模式 | `tree.create`, `tree.list-shared-data` |
| 事件队列 | `event.enqueue`, `event.process-one`, `event.process-all` |
| 服务定位器 | `audio.use`, `audio.play`, `audio.disable` |

设计模式模块只需要知道 `CommandRegistry` 和自己的示例对象。例如：

```cpp
StatePatternDemo stateDemo;
ObjectPoolDemo poolDemo;

registerStatePatternCommands(registry, stateDemo);
registerObjectPoolCommands(registry, poolDemo);
```

不同模块之间不要通过命令名称互相调用。需要复用的行为应提取为普通 C++ 业务函数，命令 handler 只是这些函数的输入适配器。

## 13. 构建与运行

要求：

- 支持 C++17 的编译器；
- CMake 3.16 或更高版本。

在仓库根目录执行：

```powershell
cmake -S .\command\example -B .\build\command-example
cmake --build .\build\command-example --config Release
```

单配置生成器（例如 Ninja）通常生成：

```powershell
.\build\command-example\command_console.exe
```

Visual Studio 等多配置生成器通常生成：

```powershell
.\build\command-example\Release\command_console.exe
```

一次实际交互如下：

```text
Game Pattern Console
输入 help 查看可用命令。
> help player.move
player.move <delta-x> <delta-y>
  按给定偏移量移动玩家
> player.move 3 -2
玩家从 (0, 0) 移动到 (3, -2)
> enemy.spawn "dark knight"
已生成敌人 dark knight，当前敌人数量：1
> game.status
玩家位置：(3, -2)
敌人数量：1
> exit
程序结束
```

## 14. 测试策略

当前类型通过构造函数接收 `std::istream` 和 `std::ostream`，并未把 `std::cin`、`std::cout` 写死：

```cpp
ConsoleApplication(const CommandRegistry& registry,
                   std::istream& input,
                   std::ostream& output,
                   std::string prompt = "> ");
```

因此测试时可以使用标准库的 `std::istringstream` 和 `std::ostringstream`：

```cpp
std::istringstream input(
    "player.move 3 -2\n"
    "game.status\n"
    "exit\n");
std::ostringstream output;

ConsoleApplication app(registry, input, output, "");
const int exitCode = app.run();

// 使用测试框架时，可以断言 exitCode 和 output.str()。
```

这段代码只使用标准库。项目以后选定测试框架后，可以把最后一步替换为该框架真实的断言 API；在尚未选型前，本文不虚构 `ASSERT_*` 接口。

建议至少覆盖：

- 空行；
- 未知命令；
- 参数过少和过多；
- 正整数、负整数、非法整数和溢出整数；
- 单引号、双引号、空字符串和未闭合引号；
- 重复注册；
- handler 主动返回失败；
- handler 抛出 `std::exception`；
- `exit` 结束循环；
- 多条命令对同一业务状态的连续修改。

## 15. 安全性与可维护性约束

1. **不拼接系统命令。** handler 不应把用户输入传给 `std::system`，否则会把一个进程内调试控制台变成 shell 注入入口。
2. **注册结束后再运行。** 当前注册表不保证并发读写安全；进入输入循环后不要再从其他线程调用 `add()`。
3. **控制捕获生命周期。** 引用捕获的对象必须活得比注册表中的 handler 更久。
4. **避免在 handler 中重复解析整行。** 统一使用 `CommandArguments`，让语法错误具有一致表现。
5. **命令只做适配。** 复杂规则放进可独立测试的业务对象，lambda 负责参数转换和调用。
6. **输出是界面，不是状态。** 测试业务结果时优先检查对象状态；端到端测试再检查完整文本。

## 16. 推荐演进顺序

第一阶段维持当前最小能力：同步执行、显式注册、字符串和整数参数、帮助和退出。

出现真实需求后再逐项增加：

1. 为 `CommandParser`、`CommandRegistry` 和控制台循环添加自动化测试。
2. 增加浮点数、布尔值或枚举转换，但仍由业务命令决定具体允许值。
3. 当示例数量增加时，引入命令分组或前缀过滤，例如 `help pool`。
4. 命令模式章节加入历史记录、撤销和重做。
5. 事件队列章节加入延迟执行，但保留同步控制台作为观察入口。
6. 确认多个可执行程序都需要该基础设施后，再提取独立 CMake library。

不要一开始加入反射、自动静态注册、插件加载、网络控制台或复杂类型系统。只有示例真正需要这些能力时再扩展，才能让基础设施服务于设计模式，而不是成为项目中最复杂的部分。

## 17. 当前设计结论

该系统的稳定核心是：

```text
文本输入 → 解析 → 注册表查找 → 参数校验 → 调用已注册函数 → 结构化结果
```

它模拟的是游戏引擎开发者控制台的交互方式，而不是游戏引擎本身。命令注册表保持通用，具体游戏状态由 lambda 显式捕获；简单操作直接使用函数，需要撤销和回放时才在业务层引入命令对象。这一边界足够小，适合教学，也为后续每一种游戏编程模式留下了自然的接入点。
