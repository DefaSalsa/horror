// Log engine (thread-safe), dibaca oleh panel Console.
#pragma once
#include <string>
#include <vector>

void Log(const std::string& m);
std::vector<std::string> LogSnapshot();
void LogClear();
