#pragma once
#include"playerCommand.hpp"
#include<vector>
#include<chrono>
#include<iostream>

struct instruction
{
    Command* command;
    int commandcount =0;
};

class History
{

public:
    std::vector<instruction> onceInstruction;
    int cursor=0;
    int undotime=0;
    std::chrono::steady_clock::time_point lasttime=std::chrono::steady_clock::now();
    
    void submitCommand(Command* command)
    {
        if(cursor<onceInstruction.size())
        {
            onceInstruction.erase(
                onceInstruction.begin() + cursor,
                onceInstruction.end());
        }
        if(cursor>=1
        &&isCommandSame(command,onceInstruction[cursor-1].command)
        &&std::chrono::steady_clock::now()-lasttime<=std::chrono::milliseconds{150})
        {
            
            onceInstruction[cursor-1].commandcount++;
        }
        else
        {
            onceInstruction.push_back({command, 1});
            cursor++;
        }
        
        lasttime=std::chrono::steady_clock::now();
    }
    void undo()
    {
        if(cursor>=1)
        {
            cursor--;
        }
    }
    void redo()
    {
        if(cursor<onceInstruction.size())
        {
            cursor++;
        }
        //无任何其他可见输出
    }
    void replay()
    {
        if(cursor<onceInstruction.size())
        {
            onceInstruction.erase(
                onceInstruction.begin() + cursor,
                onceInstruction.end());
        }
        for(int i=0;i<onceInstruction.size();i++)
        {
            std::cout<<onceInstruction[i].command->name();
            std::cout<<onceInstruction[i].commandcount;
        }
    }
};
