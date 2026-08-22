#include "getkey.hpp"

#if defined(_WIN32)
#include <conio.h>
#include <windows.h>
#else
#include <cerrno>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace
{
struct KeyEntry 
{
    int         virtualKey;
    const char* name;
};

// 要检查的键，加新键只改这张表
const KeyEntry KEYS[] = 
{
    {'W',       "w"},
    {'S',       "s"},
    {'A',       "a"},
    {'D',       "d"},
    {'R',       "r"},//replay，undo，redo
    {'Z',       "z"},
    {'X',       "x"},
    {VK_ESCAPE, "ESC"},
};

bool inputMode=true;

std::string arrowName(int key)
{
#if defined(_WIN32)
    switch (key)
    {
        case 72: return "UP";
        case 80: return "DOWN";
        case 75: return "LEFT";
        case 77: return "RIGHT";
        default: return "UNKNOWN";
    }
#else
    switch (key)
    {
        case 'A': return "UP";
        case 'B': return "DOWN";
        case 'C': return "RIGHT";
        case 'D': return "LEFT";
        default: return "UNKNOWN";
    }
#endif
}

#if !defined(_WIN32)
class TerminalSettingsGuard
{
public:
    explicit TerminalSettingsGuard(const termios& settings)
        : settings_(settings)
    {
    }

    ~TerminalSettingsGuard()
    {
        tcsetattr(STDIN_FILENO, TCSANOW, &settings_);
    }

    TerminalSettingsGuard(const TerminalSettingsGuard&) = delete;
    TerminalSettingsGuard& operator=(const TerminalSettingsGuard&) = delete;

private:
    termios settings_;
};

bool readByte(unsigned char& value)
{
    ssize_t result;
    do
    {
        result = read(STDIN_FILENO, &value, 1);
    }
    while (result == -1 && errno == EINTR);

    return result == 1;
}

bool inputAvailable(int timeoutMilliseconds)
{
    pollfd descriptor{};
    descriptor.fd = STDIN_FILENO;
    descriptor.events = POLLIN;

    int result;
    do
    {
        result = poll(&descriptor, 1, timeoutMilliseconds);
    }
    while (result == -1 && errno == EINTR);

    return result > 0 && (descriptor.revents & POLLIN) != 0;
}
#endif
}

void switchMode()
{
    inputMode=!inputMode;
}

std::string readKey()
{
#if defined(_WIN32)
    while(inputMode)
    {
        for (const KeyEntry& entry : KEYS)
        {
            if (GetAsyncKeyState(entry.virtualKey) & 0x8000)   // 当前按下
            {
                Sleep(100);                  // 控制连续触发的速率
                return entry.name;
            }
        }
        Sleep(1);
    }

    if(!inputMode)
    {
        int key = _getch();
        if (key == 0 || key == 0xE0)
        {
            return arrowName(_getch());
        }
    
        if (key == 27)
        {
            return "ESC";
        }
    
        return std::string(1, static_cast<char>(key));
    }
#else
    termios oldSettings{};
    if (tcgetattr(STDIN_FILENO, &oldSettings) == -1)
    {
        return "UNKNOWN";
    }

    termios newSettings = oldSettings;
    newSettings.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
    newSettings.c_cc[VMIN] = 1;
    newSettings.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &newSettings) == -1)
    {
        return "UNKNOWN";
    }

    TerminalSettingsGuard restoreSettings(oldSettings);

    unsigned char key = 0;
    if (!readByte(key))
    {
        return "UNKNOWN";
    }

    if (key != 27)
    {
        return std::string(1, static_cast<char>(key));
    }

    // ESC by itself has no following byte. Arrow keys usually send ESC [ A/B/C/D
    // (or ESC O A/B/C/D in application cursor mode).
    if (!inputAvailable(50))
    {
        return "ESC";
    }

    unsigned char prefix = 0;
    if (!readByte(prefix) || (prefix != '[' && prefix != 'O'))
    {
        return "UNKNOWN";
    }

    unsigned char direction = 0;
    if (!inputAvailable(50) || !readByte(direction))
    {
        return "UNKNOWN";
    }

    return arrowName(direction);
#endif
}
