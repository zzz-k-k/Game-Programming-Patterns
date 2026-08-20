#include"playercommand.hpp"
#include"getkey.hpp"

class inputHandler
{
    Character character;
    std::string currentKey=readKey();
public:
    frontCommand* frontButton;
    backCommand* backButton;
    leftCommand* leftButton;
    rightCommand* rightButton;

    void inputhandler()
    {
        if(keypress.w)
        {
            frontButton->execute(character);
        }
        else if()
        {
            backButton->execute(character);
        }
        else if()
        {
            leftButton->execute(character);
        }
        else if()
        {
            rightButton->execute(character);
        }
    }

};