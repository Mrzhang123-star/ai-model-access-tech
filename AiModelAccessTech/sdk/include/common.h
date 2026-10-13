#pragma once

#include <string>
#include <vector>
#include <ctime>

namespace ai_chat_sdk {
// 消息结构 
struct Message {
 std::string id; // 消息唯⼀标识符 
 std::string role; // "user" or "assistant"
 std::string content; // 消息内容 
 std::time_t timestamp; // 消息⽣成时间 

 Message(const std::string& r, const std::string& c) 
 : role(r), content(c), timestamp(std::time(nullptr)) {}
 Message()
 {}
};

// 会话结构 
struct Session {
 std::string id; // 会话id
 std::string model_name; // 模型名称 
 std::vector<Message> messages; // 消息列表 
 std::time_t created_at; // 消息创建时间 
 std::time_t updated_at; // 消息更新时间 
 
 Session(const std::string& model) 
 : model_name(model), created_at(std::time(nullptr))
 , updated_at(std::time(nullptr)) 
 {}
};

// 调用模型时配置信息 
struct Config {
 virtual ~Config() = default; // 启用运行时类型识别 
 std::string model_name; // 模型名称 
 double temperature = 0.7; // 采样温度
 int max_tokens = 2048; // 最⼤tokens数 
};

// API配置结构 
// Ollama本地接⼊⼤模型，不需要api key，因此将api key单独拎出来 
struct ApiConfig : public Config {
 std::string api_key; // 接⼊模型时认证信息 
};

// 通过Ollama接入本地模型---不需要apikey
struct OllamaConfig : public Config{
    std::string _modelDesc;       // 模型描述
    std::string _endpoint;        // 模型API endpoint  base url
};

// LLM模型信息 
struct ModelInfo{
 std::string _name; // 模型名称 
 std::string _desc; // 模型描述 
 std::string _provider; // 模型提供者 
 std::string _endpoint; // 模型base url 
 bool _isAvailable; // 模型是否被初始化 
 
 ModelInfo() = default;
 ModelInfo(const std::string& name, const std::string& desc = "", const 
std::string provider = "", const std::string endpoint = "")
 : _name(name)
 , _desc(desc)
 , _provider(provider)
 , _endpoint(endpoint)
 , _isAvailable(false)
 {}
};
} // end ai_chat_sdk 
