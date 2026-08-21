#include"playerCommand.hpp"
#include"getkey.hpp"
#include<map>

class inputHandler
{
    Character character;
    std::string currentKey=readKey();
    std::unordered_map<std::string,Command*> keyBindings;
public:
    frontCommand* frontButton;
    backCommand* backButton;
    leftCommand* leftButton;
    rightCommand* rightButton;

    void inputhandler()
    {
        keyBindings["w"] = frontButton;
        keyBindings["s"] = backButton;
        keyBindings["a"] = leftButton;
        keyBindings["d"] = rightButton;
    }

};