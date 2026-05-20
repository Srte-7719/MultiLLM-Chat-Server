#include "../../include/util/myLog.h"
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/async.h>

namespace myLog {
    std::shared_ptr<spdlog::logger> logger::s_logger= nullptr;//日志变量
    std::mutex logger::s_mutex;//安全锁
    //日志初始化接口，调用函数
    void logger::InitLogger(const std::string& loggerName, const std::string& loggerFile, spdlog::level::level_enum loglevel )
    {
        //检查锁保证一个线程初始化日志对象
        if(s_logger== nullptr){
            std::lock_guard<std::mutex> lock(s_mutex);//创建互斥锁
            if(s_logger == nullptr)
            {
                spdlog::init_thread_pool(32768,1);//设置默认日志对象为 _logger
                //创建带颜色的日志对象
                if ("stdout" == loggerFile)
                {
                    s_logger = spdlog::stdout_color_mt(loggerName);
                }
                else
                {
                    //创建一个文件输出日志器，写入指定文件中
                    s_logger = spdlog::basic_logger_mt<spdlog::async_factory>(loggerName, loggerFile);
                }
            }
            //日志消息
            s_logger->set_pattern("[%H:%M:%S][%n][%-7l][%v]");
            s_logger->set_level(loglevel);
            spdlog::flush_on(loglevel);

        }
    }
    std::shared_ptr<spdlog::logger>& logger::GetLogger()
    {
        return s_logger;
    }
}
