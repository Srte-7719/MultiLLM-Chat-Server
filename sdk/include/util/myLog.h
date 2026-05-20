#pragma once 
#include <memory>
#include <spdlog/spdlog.h>
#include <string>
#include <mutex>

namespace myLog{
    class logger{
        public:
        static void InitLogger(
                const std::string& loggerName,//日志的名字
                const std::string& loggerFile,//日志存在哪个文件里
                spdlog::level::level_enum loglevel = spdlog::level::info);
        // 获取日志实例
        static std::shared_ptr<spdlog::logger>& GetLogger();
        private:
            logger() {};//单例
            logger(const logger&) = delete;//静止拷贝，静止复制
            logger& operator=(const logger&)=delete;//静止传数据
            static std::shared_ptr<spdlog::logger> s_logger;//定义日志
            static std::mutex s_mutex;
    };
}

#define LOG_TRACE(format, ...)  myLog::logger::GetLogger()->trace(std::string("[{:>10s}:{:<4d}] ")+format, __FILE__, __LINE__,##__VA_ARGS__)
#define LOG_DBG(format, ...)  myLog::logger::GetLogger()->debug(std::string("[{:>10s}:{:<4d}] ") +format, __FILE__, __LINE__,##__VA_ARGS__)
#define LOG_INFO(format, ...)  myLog::logger::GetLogger()->info(std::string("[{:>10s}:{:<4d}] ")+format, __FILE__, __LINE__,##__VA_ARGS__)
#define LOG_WARN(format, ...)  myLog::logger::GetLogger()->warn(std::string("[{:>10s}:{:<4d}] ") +format,  __FILE__, __LINE__,##__VA_ARGS__)
#define LOG_ERR(format, ...)  myLog::logger::GetLogger()->error(std::string("[{:>10s}:{:<4d}] ") +format,  __FILE__, __LINE__,##__VA_ARGS__)
#define LOG_CRIT(format, ...)  myLog::logger::GetLogger()->critical(std::string("[{:>10s}:{:<4d}] ") +format,  __FILE__, __LINE__,##__VA_ARGS__)
