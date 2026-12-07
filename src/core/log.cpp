#include "log.h"
#include <mutex>

static std::vector<std::string> g_log;
static std::mutex g_logMu;

void Log(const std::string& m) {
    std::lock_guard<std::mutex> lk(g_logMu);
    g_log.push_back(m);
    if (g_log.size() > 200) g_log.erase(g_log.begin());
}
std::vector<std::string> LogSnapshot() { std::lock_guard<std::mutex> lk(g_logMu); return g_log; }
void LogClear() { std::lock_guard<std::mutex> lk(g_logMu); g_log.clear(); }
