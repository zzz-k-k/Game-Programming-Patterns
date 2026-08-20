#include<conio.h>
#include<getkey.hpp>

std::string readKey()
{
    int key=_getch();
    if(key==0||key==0xE0)
    {
        int second=_getch();
        switch(second)
        {
            case 72: return "UP";
            case 80: return "DOWN";
            case 75: return "LEFT";
            case 77: return "RIGHT";
            default: return "UNKNOWN";
        }
    }
    if(key==27)return"ESC";
    return std::string(1,static_cast<char>(key));
}