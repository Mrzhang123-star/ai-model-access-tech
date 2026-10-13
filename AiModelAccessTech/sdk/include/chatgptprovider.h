#pragma once

#include "common.h"
#include "llmprovider.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ai_chat_sdk {
// LLMProvider 类
class ChatGPTProvider : public LLMProvider {
public:
  // 初始化模型
  virtual bool
  init_model(const std::map<std::string, std::string> &model_config) override;
  // 判断模型是否被初始化
  virtual bool is_available() const override;
  // 获取模型名称
  virtual std::string get_model_name() const override;
  // 获取模型描述信息
  virtual std::string get_model_desc() const override;
  // 全量发送消息给模型
  virtual std::string send_messages(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &request_param) override;
  // 发送消息给模型-流式响应
  virtual std::string send_messages_stream(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &request_param,
      std::function<void(const std::string &, bool)> callback) override;
  // callback:
  // 流式响应回调函数，第一个参数为响应内容，第二个参数为是否是最后一个响应
};
} // namespace ai_chat_sdk