#pragma once
#include"character.hpp"

class Command
{

public:
    virtual ~Command() {}
    virtual void execute(Character& character) = 0;

};

class frontCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.movefront();
    }

};
class backCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveback();
    }

};
class leftCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveleft();
    }

};
class rightCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveright();
    }

};