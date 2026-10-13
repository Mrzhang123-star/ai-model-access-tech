#include "../include/geminiprovider.h"

namespace ai_chat_sdk {
// 初始化模型
bool GeminiProvider::init_model(
    const std::map<std::string, std::string> &model_config) {
  // 模型初始化逻辑
  // 初始化api_key
  auto it = model_config.find("api_key");
  if (it == model_config.end()) {
    ERR("api_key is not found in model_config");
    return false;
  } else {
    _api_key = it->second;
  }
  it = model_config.find("base_url");
  if (it != model_config.end()) {
    _endpoint = it->second;
  } else {
    _endpoint = "https://generativelanguage.googleapis.com";
  }
  INFO("init success!!! api_key: {}, base_url: {}", _api_key, _endpoint);
  // 设置初始化成功标志
  _isAvailable = true;
  return true;
}
// 判断模型是否被初始化
bool GeminiProvider::is_available() const { return _isAvailable; }
// 获取模型名称
std::string GeminiProvider::get_model_name() const { return "gemini-2.0-flash"; }
// 获取模型描述信息
std::string GeminiProvider::get_model_desc() const {
  return "由谷歌人工智能开发的开源大语言模型系列";
}
// 全量发送消息给模型
std::string GeminiProvider::send_messages(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &request_param) {
  // 1. 检查模型是否被初始化
  if (!_isAvailable) {
    ERR("model is not available");
    return "";
  }
  // 2.获取采样温度和max tokens
  double temperature = 0.7;
  int max_tokens = 2048;
  auto it = request_param.find("temperature");
  if (it != request_param.end()) {
    temperature = std::stod(it->second);
  }
  it = request_param.find("max_tokens");
  if (it != request_param.end()) {
    max_tokens = std::stoi(it->second);
  }
  // 3.构建历史信息
  Json::Value history(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value msg_obj;
    msg_obj["role"] = msg.role;
    msg_obj["content"] = msg.content;
    history.append(msg_obj);
  }
  // 4.构建请求体
  Json::Value request;
  request["model"] = get_model_name();
  request["messages"] = history;
  request["temperature"] = temperature;
  request["max_tokens"] = max_tokens;
  // 5.序列化请求体
  Json::StreamWriterBuilder builder;
  builder["indentation"] = ""; // 紧凑格式
  builder["emitUTF8"] = true;  // 保留 UTF-8 字符
  std::string request_str = Json::writeString(builder, request);
  INFO("request_str: {}", request_str);
  // 6.发送请求
  // 创建httplib client
  httplib::Client client(_endpoint);
  client.set_connection_timeout(30, 0); // 30秒连接超时
  client.set_read_timeout(60, 0);       // 60秒读取超时
  // 设置请求头 - 使用Google Gemini的OpenAI兼容端点
  httplib::Headers headers = {{"Authorization", "Bearer " + _api_key},
                              {"Content-Type", "application/json"}};
  // 发送请求 - 使用OpenAI兼容的v1beta端点
  auto response = client.Post("/v1beta/openai/chat/completions", headers, request_str,
                              "application/json");
  // 检查响应是否有效（网络错误等场景 response 为空
  if (!response) {
    ERR("send_messages failed: no response from server (network error/DNS "
        "error/timeout)");
    return "";
  }
  // 检查响应是否成功
  if (response->status != 200) {
    ERR("send_messages failed, status: {}, body: {}", response->status,
        response->body);
    return "";
  }
  // 解析响应体
  Json::Value json_response;
  Json::CharReaderBuilder reader_builder;
  std::string errs;
  std::istringstream stream(response->body);
  if (!Json::parseFromStream(reader_builder, stream, &json_response, &errs)) {
    ERR("send_messages failed, parse response body failed, error: {}", errs);
    return "";
  }
  // 解析大模型回复内容
  if (!json_response["choices"].isNull() &&
      json_response["choices"].isArray() &&
      !json_response["choices"][0]["message"].isNull()) {
    std::string response_str =
        json_response["choices"][0]["message"]["content"].asString();
    INFO("response_str: {}", response_str);
    return response_str;
  }
  // 解析失败，返回错误信息
  ERR("send_messages to deepseek failed, parse response body failed");
  return "send_messages to deepseek failed, parse response body failed";
}
// 发送消息给模型-流式响应
std::string GeminiProvider::send_messages_stream(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &request_param,
    std::function<void(const std::string &, bool)> callback) {
  // 1. 检查模型是否被初始化
  if (!_isAvailable) {
    ERR("model is not available");
    return "";
  }
  // 2. 检查回调函数是否为空
  if (!callback) {
    ERR("callback function is null");
    return "";
  }
  // 3.设置max tokens和温度
  double temperature = 0.7;
  int max_tokens = 2048;
  auto it = request_param.find("temperature");
  if (it != request_param.end()) {
    temperature = std::stod(it->second);
  }
  it = request_param.find("max_tokens");
  if (it != request_param.end()) {
    max_tokens = std::stoi(it->second);
  }
  // 4.构建历史信息
  Json::Value history(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value msg_obj;
    msg_obj["role"] = msg.role;
    msg_obj["content"] = msg.content;
    history.append(msg_obj);
  }
  // 5.构建请求体
  Json::Value request;
  request["model"] = get_model_name();
  request["messages"] = history;
  request["temperature"] = temperature;
  request["max_tokens"] = max_tokens;
  request["stream"] = true;
  // 6.序列化请求体
  Json::StreamWriterBuilder builder;
  builder["indentation"] = ""; // 紧凑格式
  builder["emitUTF8"] = true;  // 保留 UTF-8 字符
  std::string request_str = Json::writeString(builder, request);
  INFO("request_str: {}", request_str);
  // 7.创建http client
  httplib::Client client(_endpoint);
  client.set_connection_timeout(30, 0); // 30秒连接超时
  client.set_read_timeout(300, 0); // 300秒读取超时, 流式响应可能需要更长的时间
  client.set_proxy("127.0.0.1", 7897);
  // 设置代理
  // 设置请求头
  httplib::Headers headers = {{"Authorization", "Bearer " + _api_key},
                              {"Content-Type", "application/json"},
                              {"Accept", "text/event-stream"}};
  // 流式处理变量
  std::string buffer;        // 接收流式响应的数据块
  bool gotError = false;     // 响应是否成功
  std::string errorMsg;      // 错误描述符
  int statusCode = 0;        // 状态码
  bool streamFinish = false; // 标记流式返回数据是否结束
  std::string fullResponse;  // 累积完整的响应

  // 创建请求对象
  httplib::Request req;
  req.method = "POST";
  req.path = "/v1beta/openai/chat/completions";
  req.headers = headers;
  req.body = request_str;
  // 设置回调
  req.response_handler = [&](const httplib::Response &resp) {
    statusCode = static_cast<int>(resp.status);
    if (resp.status == 200) {
      return true;
    } else {
      gotError = true;
      errorMsg = "HTTP Error:" + std::to_string(statusCode);
      ERR("GeminiProvider stream response_handler error: {}", errorMsg);
      streamFinish = true;
      return false;  // 终止请求，不调用callback，由上层统一处理错误
    }
  };
  req.content_receiver = [&](const char *data, size_t len, uint64_t offset,
                             uint64_t totalLength) {
    if (gotError) {
      return false;
    }
    buffer.append(data, len);
    // 注意：每轮都从缓冲区头部重新查找分隔符并立即移除已处理数据。
    // 若复用上一轮的pos，会在erase之后继续用失效位置查找，导致跳过事件、
    // 多个JSON被拼在一起解析失败从而丢失内容。
    while (true) {
      size_t pos = buffer.find("\n\n");
      if (pos == std::string::npos) {
        break;
      }
      std::string chunk = buffer.substr(0, pos);
      buffer.erase(0, pos + 2);
      // 处理空行和注释
      if (chunk.empty() || chunk[0] == ':') {
        continue;
      }
      // 检查事件类型
      if (chunk.substr(0, 6) == "data: ") {
        std::string str_json = chunk.substr(6);
        if (str_json == "[DONE]") {
          callback("", true);
          streamFinish = true;
          return true;
        }
        // 解析json数据
        Json::Value json_response;
        Json::CharReaderBuilder reader_builder;
        std::string errs;
        std::istringstream iss(str_json);
        if (!Json::parseFromStream(reader_builder, iss, &json_response,
                                   &errs)) {
          ERR("parse json failed: {}", errs);
          continue;
        } else {
          // 提取增量内容
          if (!json_response["choices"].isNull() &&
              json_response["choices"].isArray() &&
              !json_response["choices"][0]["delta"].isNull()) {
            std::string response_str =
                json_response["choices"][0]["delta"]["content"].asString();
            if(!response_str.empty()){
              INFO("response_str: {}", response_str);
              fullResponse += response_str;
              callback(response_str, false);
            }
          }
        }
      }
    }
    return true; // 继续接受数据
  };
  /// 发送请求并处理结果
  auto res = client.send(req);
  if (!res) {
    auto err = res.error();
    ERR("send request failed: {}", httplib::to_string(err));
    // 不调用callback，由上层统一处理错误
    return "";
  }
  // 确保返回完整的响应
  if (!streamFinish) {
    WARN("Stream ended without [DONE] marker");
    callback("", true);
    streamFinish = true;
  }
  return fullResponse;
}

} // namespace ai_chat_sdk
