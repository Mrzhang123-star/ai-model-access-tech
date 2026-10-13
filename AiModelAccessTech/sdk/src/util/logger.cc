#include "../../include/util/logger.h"

namespace mylog{
std::shared_ptr<spdlog::logger> g_logger=nullptr;

void init_logger(const logger_setting& setting){
    //判断是否异步
    if(setting.async)
    {
        //判断输出到stdout还是文件日志
        if(setting.file_path=="stdout")
        {
            g_logger=spdlog::stdout_color_mt<spdlog::async_factory>("stdout_logger");
        }
        else
        {
            g_logger=spdlog::basic_logger_mt<spdlog::async_factory>("file_logger",setting.file_path);
        }
    }
    else
    {
        if(setting.file_path=="stdout")
        {
            g_logger=spdlog::stdout_color_mt("stdout_logger");
        }
        else
        {
            g_logger=spdlog::basic_logger_mt("file_logger",setting.file_path);
        }
    }
    //设置日志格式
    g_logger->set_pattern(setting.pattern);
    //设置日志级别
    g_logger->set_level(spdlog::level::level_enum(setting.level));
}
}