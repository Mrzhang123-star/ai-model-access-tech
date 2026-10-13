#include "../include/chatSDK.h"
#include "../include/deepseekprovider.h"
#include "../include/chatgptprovider.h"
#include "../include/geminiprovider.h"
#include "../include/ollamallmprovider.h"
#include "../include/util/logger.h"
#include <memory>
#include <unordered_set>

namespace ai_chat_sdk {
// 初始化模型
bool ChatSDK::initModels(const std::vector<std::shared_ptr<Config>> &configs) {
  // 注册所支持的模型
  registerAllProvider(configs);

  // 初始化所支持的模型
  initProviders(configs);

  _initialized = true;
  return true;
}
// 创建会话
std::string ChatSDK::createSession(const std::string &modelName)
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::createSession: SDK is not initialized");
        return "";
    }

    // 检查模型是否可用
    if(!isModelAvailable(modelName)){
        ERR("ChatSDK::createSession: model {} is not available", modelName);
        return "";
    }

    // 通过sessionManager来创建会话
    auto sessionId = _sessionManager.createSession(modelName);
    if(sessionId.empty()){
        ERR("ChatSDK::createSession: create session failed");
        return "";
    }
    INFO("ChatSDK::createSession: create session {} successed", sessionId);
    return sessionId;
}
// 获取指定会话
std::shared_ptr<Session> ChatSDK::getSession(const std::string &sessionId)
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::getSession: SDK is not initialized");
        return nullptr;
    }

    // 通过sessionManager来获取会话
    auto session = _sessionManager.getSession(sessionId);
    if(!session){
        ERR("ChatSDK::getSession: session {} not found", sessionId);
        return nullptr;
    }
    return session;
}
// 获取所有会话列表
std::vector<std::string> ChatSDK::getSessionLists() const
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::getSessionLists: SDK is not initialized");
        return {};
    }

    // 通过sessionManager来获取所有会话
    return _sessionManager.getSessionLists();
}
// 删除指定会话
bool ChatSDK::deleteSession(const std::string &sessionId)
{
      // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::deleteSession: SDK is not initialized");
        return false;
    }

    // 通过sessionManager来删除会话
    bool result = _sessionManager.deleteSession(sessionId);
    if(!result){
        ERR("ChatSDK::deleteSession: delete session {} failed", sessionId);
        return false;
    }
    INFO("ChatSDK::deleteSession: delete session {} successed", sessionId);
    return true;
}
// 获取可用的模型信息
std::vector<ModelInfo> ChatSDK::getAvailableModels() const
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::getAvailableModels: SDK is not initialized");
        return {};
    }

    // 通过llmManager来获取所有可用模型
    return _llmManager.getAvailableModels();
}
// 检查指定模型是否可用
bool ChatSDK::isModelAvailable(const std::string& modelName) const
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::isModelAvailable: SDK is not initialized");
        return false;
    }
    return _llmManager.isModelAvailable(modelName);
}
// 发送消息 - 全量返回
std::string ChatSDK::sendMessage(const std::string &sessionId,
                        const std::string &message)
{
    // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::sendMessage: SDK is not initialized");
        return "";
    }

    // 获取sessionId对应的session对象
    auto session = _sessionManager.getSession(sessionId);
    if(!session){
        ERR("ChatSDK::sendMessage: session {} not found", sessionId);
        return "";
    }

    // 先检查模型配置是否存在，避免在发送失败时污染会话
    auto it = _modelConfigs.find(session->model_name);
    if(it == _modelConfigs.end()){
        ERR("ChatSDK::sendMessage: model {} not found", session->model_name);
        return "";
    }

    // 构造历史消息
    Message userMessage("user", message);
    _sessionManager.addMessage(sessionId, userMessage);
    auto historyMessages = _sessionManager.getHistoryMessages(sessionId);

    // 构建请求参数
    std::map<std::string, std::string> requestParam;
    requestParam["temperature"] = std::to_string(it->second->temperature);
    requestParam["max_tokens"] = std::to_string(it->second->max_tokens);

    // 调用LLMManager发送消息
    auto response = _llmManager.sendMessage(session->model_name, historyMessages, requestParam);
    if(response.empty()){
        ERR("ChatSDK::sendMessage: send message to model {} failed", session->model_name);
        return "";
    }

    // 添加助手消息并更新会话时间
    Message assistantMessage("assistant", response);
    _sessionManager.addMessage(sessionId, assistantMessage);
    _sessionManager.updateSessionTimestamp(sessionId);
    INFO("ChatSDK::sendMessage: send message to model {} successed", session->model_name);
    return response;
}
// 发送消息 - 增量返回 - 流式响应
std::string ChatSDK::sendMessageStream( 
    const std::string &sessionId, const std::string &message,
    std::function<void(const std::string &, bool)>
        callback) 
{
     // 检测SDK是否初始化成功
    if(!_initialized){
        ERR("ChatSDK::sendMessageStream: SDK is not initialized");
        return "";  // 不调用callback，由上层统一处理错误
    }

    // 获取sessionId对应的session对象
    auto session = _sessionManager.getSession(sessionId);
    if(!session){
        ERR("ChatSDK::sendMessageStream: session {} not found", sessionId);
        return "";  // 不调用callback，由上层统一处理错误
    }

    // 先检查模型配置是否存在，避免在发送失败时污染会话
    auto it = _modelConfigs.find(session->model_name);
    if(it == _modelConfigs.end()){
        ERR("ChatSDK::sendMessageStream: model {} not found", session->model_name);
        return "";  // 不调用callback，由上层统一处理错误
    }

    // 构造历史消息
    Message userMessage("user", message);
    _sessionManager.addMessage(sessionId, userMessage);
    auto historyMessages = _sessionManager.getHistoryMessages(sessionId);

    // 构建请求参数
    std::map<std::string, std::string> requestParam;
    requestParam["temperature"] = std::to_string(it->second->temperature);
    requestParam["max_tokens"] = std::to_string(it->second->max_tokens);

    // 调用LLMManager发送消息
    auto response = _llmManager.sendMessageStream(session->model_name, historyMessages, requestParam, callback);
    if(response.empty()){
        ERR("ChatSDK::sendMessageStream: send message to model {} failed", session->model_name);
        // 错误时不调用callback，由ChatServer层统一发送错误信息并结束流
        return "";
    }

    // 添加助手消息并更新会话时间
    Message assistantMessage("assistant", response);
    _sessionManager.addMessage(sessionId, assistantMessage);
    _sessionManager.updateSessionTimestamp(sessionId);
    INFO("ChatSDK::sendMessageStream: send message to model {} successed", session->model_name);
    return response;
}
// 注册所支持的模型
void ChatSDK::registerAllProvider(const std::vector<std::shared_ptr<Config>> &configs)
{
    // deepseek-chat
    if(!_llmManager.isModelAvailable("deepseek-chat")){
        auto deepseekProvider = std::make_unique<DeepSeekProvider>();

        _llmManager.registerProvider("deepseek-chat", std::move(deepseekProvider));
        INFO("deepseek-chat provider registered successed");
    }

    // gpt-4o-mini
    if(!_llmManager.isModelAvailable("gpt-4o-mini")){
        auto gpt4oProvider = std::make_unique<ChatGPTProvider>();

        _llmManager.registerProvider("gpt-4o-mini", std::move(gpt4oProvider));
        INFO("gpt-4o-mini provider registered successed");
    }

    // gemini-2.0-flash
    if(!_llmManager.isModelAvailable("gemini-2.0-flash")){
        auto geminiProvider = std::make_unique<GeminiProvider>();

        _llmManager.registerProvider("gemini-2.0-flash", std::move(geminiProvider));
        INFO("gemini-2.0-flash provider registered successed");
    }

    //ollama TODO
    // Ollama接入本地模型---模型信息通过用户传递 configs
    std::unordered_set<std::string> modelNames;
    for(const auto& config : configs){
        // config是不是OllamaConfig的一个对象呢
        auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config);
        if(ollamaConfig){
            auto modelName = ollamaConfig->model_name;
            if(modelNames.find(modelName) == modelNames.end()){
                // 该模型还没有注册
                modelNames.insert(modelName);

                if(!_llmManager.isModelAvailable(modelName)){
                    // 该模型还没有注册
                    _llmManager.registerProvider(modelName, std::make_unique<OllamaLLMProvider>());
                    INFO("OllamaLLMProvider {} registered successed", modelName);
                }
            }
        }
    }
}
// 初始化所支持的模型
void ChatSDK::initProviders(const std::vector<std::shared_ptr<Config>> &configs)
{
    for(const auto& config : configs){
        if(auto apiConfig = std::dynamic_pointer_cast<ApiConfig>(config)){
            if(apiConfig->model_name == "deepseek-chat" || 
               apiConfig->model_name == "gpt-4o-mini" ||
               apiConfig->model_name == "gemini-2.0-flash"){
                 // 支持的云端模型
                 initAPIModelProviders(apiConfig->model_name,apiConfig);
            }else{
                ERR("Model {} is not supported", apiConfig->model_name);
            }
        }else if(auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config)){
            // 初始化Ollama模型提供者
            initOllamaModelProviders(ollamaConfig->model_name, ollamaConfig);
        }else{
            ERR("Config {} is not supported", config->model_name);
        }
    }
}
// 初始化模型提供者 - API模型提供者
bool ChatSDK::initAPIModelProviders(const std::string &modelName,const std::shared_ptr<ApiConfig> &apiConfig)
{
    // 参数检测
    if(modelName.empty()){
        ERR("ChatSDK::initAPIModelProviders: modelName is empty");
        return false;
    }

    if(!apiConfig || apiConfig->api_key.empty()){
        ERR("ChatSDK::initAPIModelProviders: apiKey is empty");
        return false;
    }

    // 检查模型是否可用
    if(_llmManager.isModelAvailable(modelName)){
        INFO("ChatSDK::initAPIModelProviders: model {} is already available", modelName);
        return true;
    }

    // 初始化模型
    std::map<std::string, std::string> modelParams;
    modelParams["api_key"] = apiConfig->api_key;
    if(!_llmManager.initModel(modelName, modelParams)){
        ERR("ChatSDK::initAPIModelProviders: init model {} failed", modelName);
        return false;
    }

    // 模型配置
    _modelConfigs[modelName] = apiConfig;
    INFO("ChatSDK::initAPIModelProviders: model {} init successed", modelName);
    return true;
}
// 初始化模型提供者 - Ollama模型提供者
bool ChatSDK::initOllamaModelProviders(
    const std::string &modelName,
    const std::shared_ptr<OllamaConfig> &ollamaConfig)
{
    // 参数检测
    if(modelName.empty()){
        ERR("ChatSDK::initOllamaModelProviders: modelName is empty");
        return false;
    }
    if(!ollamaConfig || ollamaConfig->_endpoint.empty()){
        ERR("ChatSDK::initOllamaModelProviders: endpoint is empty");
        return false;
    }

    // 检查模型是否可用
    if(_llmManager.isModelAvailable(modelName)){
        INFO("ChatSDK::initOllamaModelProviders: model {} is already available", modelName);
        return true;
    }

    // 初始化模型
    std::map<std::string, std::string> modelParams;
    modelParams["model_name"] = modelName;
    modelParams["model_desc"] = ollamaConfig->_modelDesc;
    modelParams["endpoint"] = ollamaConfig->_endpoint;
    if(!_llmManager.initModel(modelName, modelParams)){
        ERR("ChatSDK::initOllamaModelProviders: init model {} failed", modelName);
        return false;
    }

    // 模型配置
    _modelConfigs[modelName] = ollamaConfig;
    INFO("ChatSDK::initOllamaModelProviders: model {} init successed", modelName);
    return true;
}
} // namespace ai_chat_sdk
