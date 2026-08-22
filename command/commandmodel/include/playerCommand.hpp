#pragma once
#include"character.hpp"
#include<string_view>
#include<typeinfo>

class Command
{

public:
    virtual ~Command() {}
    virtual void execute(Character& character) = 0;
    virtual std::string_view name() const = 0;
};

class frontCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.movefront();
    }
    std::string_view name() const override
    {
        return "front";
    }

};
class backCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveback();
    }
    std::string_view name() const override
    {
        return "back";
    }

};
class leftCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveleft();
    }
    std::string_view name() const override
    {
        return "left";
    }

};
class rightCommand:public Command
{
public:
    virtual void execute(Character& character) override
    {
        character.moveright();
    }
    std::string_view name() const override
    {
        return "right";
    }

};

bool isCommandSame(Command* one,Command* two)
{
    if(typeid(*one)==typeid(*two))
    {
        return true;
    }
    else
    {
        return false;
    }
}