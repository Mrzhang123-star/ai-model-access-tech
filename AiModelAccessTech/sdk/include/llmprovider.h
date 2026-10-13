#pragma once

#include "common.h"
#include "util/logger.h"
#include <functional>
#include <httplib.h>
#include <jsoncpp/json/json.h>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ai_chat_sdk {
class LLMProvider {
public:
  // 初始化模型
  virtual bool
  init_model(const std::map<std::string, std::string> &model_config) = 0;
  // 判断模型是否被初始化
  virtual bool is_available() const = 0;
  // 获取模型名称
  virtual std::string get_model_name() const = 0;
  // 获取模型描述信息
  virtual std::string get_model_desc() const = 0;
  // 全量发送消息给模型
  virtual std::string
  send_messages(const std::vector<Message> &messages,
                const std::map<std::string, std::string> &request_param) = 0;
  // 发送消息给模型-流式响应
  virtual std::string send_messages_stream(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &request_param,
      std::function<void(const std::string &, bool)>
          callback) = 0; // callback:
                         // 流式响应回调函数，第一个参数为响应内容，第二个参数为是否是最后一个响应
protected:
  bool _isAvailable = false;
  std::string _api_key;
  std::string _endpoint;
};
} // end of namespace ai_chat_sdk