#include "../include/util/myLog.h"
#include <spdlog/spdlog.h>
#include <iostream>
int main ()
{
    std::cout << "========== 测试1：控制台异步日志（DEBUG级别） ==========" << std::endl;
    myLog::logger::InitLogger("ConsoleLogger", "stdout", spdlog::level::debug);
    LOG_TRACE("TRACE日志：最低级别调试信息");
    LOG_DBG("DEBUG日志：参数测试 -> 数字:{} 字符串:{}", 666, "测试文本");
    LOG_INFO("INFO日志：系统正常运行信息");
    LOG_WARN("WARN日志：警告信息");
    LOG_ERR("ERROR日志：程序错误");
    LOG_CRIT("CRITICAL日志：致命错误");
    LOG_INFO("无参数INFO日志"); 
    myLog::logger::GetLogger()->flush(); 

    std::cout << "\n========== 测试2：文件日志（INFO级别，过滤TRACE/DEBUG） ==========" << std::endl;
    myLog::logger::InitLogger("FileLogger", "./test_log.log", spdlog::level::info);
    LOG_TRACE("TRACE日志（被过滤，不会显示）");
    LOG_DBG("DEBUG日志（被过滤，不会显示）");
    LOG_INFO("INFO日志：写入文件成功");
    LOG_WARN("WARN日志：写入文件成功");
    LOG_ERR("ERROR日志：写入文件成功");
    myLog::logger::GetLogger()->flush(); 

    spdlog::shutdown();
    std::cout << "\n日志测试完成！查看 test_log.log 文件验证输出" << std::endl;
    return 0;
}