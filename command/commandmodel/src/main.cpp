#include "inputHandler.hpp"
#include "history.hpp"


struct PlayerCommands {              // 拥有所有命令对象
    frontCommand front;
    backCommand  back;
    leftCommand  left;
    rightCommand right;
};

void initialization(inputHandler& handler, PlayerCommands& commands) {
    handler.keyBindings["w"] = &commands.front;
    handler.keyBindings["s"] = &commands.back;
    handler.keyBindings["a"] = &commands.left;
    handler.keyBindings["d"] = &commands.right;
}



int main()
{
    PlayerCommands commands;
    Character player;
    inputHandler handler;
    History history;

    initialization(handler,commands);
    while(true)
    {
        std::string currentKey=readKey();
        if (currentKey.empty() || currentKey == "q") break;
        
        ////replay，undo，redo
        else if(currentKey=="r")
        {
            history.replay();
        }
        else if(currentKey=="z")
        {
            history.undo();
        }
        else if(currentKey=="x")
        {
            history.redo();
        }
        else
        {

            handler.handleInput(currentKey,player,history);
        }

    }
    
}