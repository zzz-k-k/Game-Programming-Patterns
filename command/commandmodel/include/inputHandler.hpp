#pragma once
#include"playerCommand.hpp"
#include"getkey.hpp"
#include<map>
#include<iostream>
class inputHandler
{
    
public:
    std::map<std::string,Command*> keyBindings;
    
    

    void handleInput(std::string key,Character& character)
    {
        auto it=keyBindings.find(key);
        if (it == keyBindings.end()) { std::cout << key << " 未绑定\n"; return; }
        it->second->execute(character);
    }

};