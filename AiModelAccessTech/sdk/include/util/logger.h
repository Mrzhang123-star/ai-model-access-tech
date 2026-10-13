#pragma once

#include <memory>
#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

namespace mylog {

extern std::shared_ptr<spdlog::logger> g_logger;

struct logger_setting {
  bool async;            // 是否启用异步写入
  int level;             // 日志等级
  std::string file_path; // 日志文件路径
  std::string pattern;   // 日志格式
};
extern void init_logger(const logger_setting &setting);

#define DBG(fmt, ...)                                                          \
  mylog::g_logger->debug("[{}:{}]:" fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define INFO(fmt, ...)                                                         \
  mylog::g_logger->info("[{}:{}]:" fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define WARN(fmt, ...)                                                         \
  mylog::g_logger->warn("[{}:{}]:" fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define ERR(fmt, ...)                                                          \
  mylog::g_logger->error("[{}:{}]:" fmt, __FILE__, __LINE__, ##__VA_ARGS__)

} // namespace mylog