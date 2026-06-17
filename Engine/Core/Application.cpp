#include "Application.h"
#include <iostream>

bool Application::Initialize()
{
    std::cout << "SoulSpider Engine Started\n";
    return true;
}

void Application::Run()
{
    while (true)
    {
    }
}

void Application::Shutdown()
{
    std::cout << "Engine Shutdown\n";
}